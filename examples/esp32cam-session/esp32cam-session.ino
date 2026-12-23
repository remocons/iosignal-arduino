// ESP32-CAM (AI Thinker) camera for https://remocon.kr with per-receiver session keys (type camera-session.1).
// Pictures go only encrypted, on <cid>@image, with a session key that one receiver (a remocon.kr card) and the
// camera agree on (X25519, see E2ESession.h). Only that receiver can open them. E2E_KEY proves
// both sides: a receiver without it cannot start a session.
// The session's secrets live in RAM only: a reboot, a new connection or 10 minutes end the session and the
// receiver makes a new one. A key read from flash later does not open pictures recorded before.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS, and the key in E2E_KEY, then upload.
// web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
// Commands on <cid>@: on, off, toggle, interval=<ms>. Sending starts off at every boot. State: on=0;interval=1000;session=0
#include "esp_camera.h"
#include <WiFi.h>
#include <IOSignal.h>
#include <stdlib.h>
#include <string.h>
#include "E2ESession.h"

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

WiFiClient client;
IOSignal io;

// Required: with an empty key no session starts and no pictures are sent. Type the same key on the remocon.kr card.
const char* E2E_KEY = "";
unsigned long intervalMs = 1000;  // between pictures; the app's interval command changes it until a restart

#ifndef E2E_SESSION_MS
#define E2E_SESSION_MS (10UL * 60 * 1000)
#endif
const unsigned long SESSION_MS = E2E_SESSION_MS;  // a session's longest life, then the holder makes a new one
const unsigned long ROTATE_WAIT_MS = 10000;         // after a rotation, how long the holder has to answer
const unsigned long REQUEST_GAP_MS = 300;           // at most one challenge request per this time
const unsigned long HELLO_GAP_MS = 100;             // at most one signed hello per this time (slows key guessing)
// The holder sends a signed keep every 15 s and a release when its page closes. Without a keep for this long the
// holder is gone (browser closed, network lost): the session ends and any card may take it.
const unsigned long HOLDER_SILENT_MS = 40000;

bool sending = false;     // on/off from the app; every boot starts with sending off
bool cameraReady = false;
unsigned long cameraTriedAt = 0;
const unsigned long CAMERA_RETRY_MS = 10000;  // a camera that did not start is tried again this often
unsigned long lastShot = 0;

// The session, in RAM only.
bool sessionActive = false;
char sessionKey[65] = "";
uint8_t nonce[e2esession::NONCE];      // the challenge a hello must sign
uint8_t prevNonce[e2esession::NONCE];  // the one before, to tell a late hello from a wrong key
bool havePrevNonce = false;
uint8_t holder[e2esession::HOLDER] = {0};
unsigned long sessionStart = 0, rotatedAt = 0, lastRequest = 0, lastHello = 0, lastKeep = 0;
uint32_t lastNoticeSeq = 0;
bool requestSeen = false, helloSeen = false;

void publishState() {
  // cam=0: the camera did not start (it is tried again), so no pictures come even with a session.
  char text[56];
  snprintf(text, sizeof(text), "on=%c;interval=%ld;session=%c;cam=%c", sending ? '1' : '0', (long)intervalMs,
           sessionActive ? '1' : '0', cameraReady ? '1' : '0');
  io.signal("@$state", text);
}

// ---------------------------------------------------------------- session
void newNonce() {
  memcpy(prevNonce, nonce, sizeof(nonce));
  esp_fill_random(nonce, sizeof(nonce));  // hardware random numbers (true random while Wi-Fi is on)
}

// to: for REFUSED and BUSY, the holder id of the hello being answered; else the session's holder.
void sendChallenge(e2esession::Reason reason, const uint8_t* to = nullptr) {
  if (io.state != IO_READY || !E2E_KEY[0]) return;
  uint8_t c[e2esession::CHALLENGE_SIZE];
  e2esession::challenge(c, reason, nonce, to ? to : holder);
  io.signal("@e2e-challenge", c, sizeof(c));
}

void endSession(const char* why) {
  if (sessionActive) {
    Serial.print("SESSION end: ");
    Serial.println(why);
  }
  sessionActive = false;
  e2esession::wipe(sessionKey, sizeof(sessionKey));
}

// Nobody has the session: a new nonce, no holder, and every open card may answer.
// sendState false: the connect sequence sends the state itself.
void restartSessions(const char* why, bool sendState = true) {
  endSession(why);
  memset(holder, 0, sizeof(holder));
  havePrevNonce = false;
  newNonce();
  rotatedAt = 0;
  sendChallenge(e2esession::START);
  if (sendState) publishState();
}

void onHello(const uint8_t* data, size_t size) {
  const char* key = E2E_KEY;
  if (!key[0] || !size || data[0] != e2esession::VERSION) return;

  if (size == e2esession::REQUEST_SIZE) {  // a receiver asks for the challenge
    if (requestSeen && millis() - lastRequest < REQUEST_GAP_MS) return;
    requestSeen = true;
    lastRequest = millis();
    sendChallenge(e2esession::REQUEST);
    return;
  }
  if (size == e2esession::NOTICE_SIZE) {  // keep or release from the holder
    uint32_t seq;
    if (!sessionActive || !e2esession::noticeValid(sessionKey, holder, lastNoticeSeq, data, &seq)) return;
    lastNoticeSeq = seq;
    if (data[1] == e2esession::RELEASE) restartSessions("released by the holder");
    else lastKeep = millis();
    return;
  }
  if (size != e2esession::HELLO_SIZE) return;
  if (helloSeen && millis() - lastHello < HELLO_GAP_MS) return;
  helloSeen = true;
  lastHello = millis();

  if (!e2esession::helloValid(key, nonce, data)) {
    // Signed for the previous nonce: another receiver was first. Otherwise the key does not match.
    const bool late = havePrevNonce && e2esession::helloValid(key, prevNonce, data);
    Serial.println(late ? "SESSION hello too late (another receiver has it)" : "SESSION hello refused: wrong key");
    uint8_t to[e2esession::HOLDER];
    e2esession::holderOf(to, data + 1);
    sendChallenge(late ? e2esession::BUSY : e2esession::REFUSED, to);
    return;
  }

  uint8_t secret[32], ready[e2esession::READY_SIZE];
  esp_fill_random(secret, sizeof(secret));
  char newKey[65];
  const unsigned long t = millis();
  if (!e2esession::accept(key, nonce, data + 1, secret, ready, newKey)) {
    uint8_t to[e2esession::HOLDER];
    e2esession::holderOf(to, data + 1);
    sendChallenge(e2esession::REFUSED, to);
    return;
  }
  memcpy(sessionKey, newKey, sizeof(sessionKey));
  e2esession::wipe(newKey, sizeof(newKey));
  e2esession::holderOf(holder, data + 1);
  sessionActive = true;
  sessionStart = millis();
  lastKeep = millis();
  lastNoticeSeq = 0;
  rotatedAt = 0;
  io.signal("@e2e-ready", ready, sizeof(ready));
  havePrevNonce = true;
  newNonce();  // a replayed hello no longer matches
  Serial.printf("SESSION new (holder %02x%02x%02x%02x, %lu ms)\n", holder[0], holder[1], holder[2], holder[3], millis() - t);
  publishState();
}

void sessionLoop() {
  if (sessionActive && millis() - lastKeep >= HOLDER_SILENT_MS) {
    restartSessions("holder silent");  // anyone may take it now
  } else if (sessionActive && millis() - sessionStart >= SESSION_MS) {
    endSession("expired");
    havePrevNonce = false;
    newNonce();
    rotatedAt = millis();
    sendChallenge(e2esession::ROTATE);  // the holder answers with a new hello
    publishState();
  } else if (!sessionActive && rotatedAt && millis() - rotatedAt >= ROTATE_WAIT_MS) {
    restartSessions("holder did not answer");  // anyone may take it now
  }
}

// ====== ESP32-CAM (AI Thinker) pins ======
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

bool cameraSetup() {
  camera_config_t cam = {};
  cam.ledc_channel = LEDC_CHANNEL_0;
  cam.ledc_timer   = LEDC_TIMER_0;
  cam.pin_d0       = Y2_GPIO_NUM;
  cam.pin_d1       = Y3_GPIO_NUM;
  cam.pin_d2       = Y4_GPIO_NUM;
  cam.pin_d3       = Y5_GPIO_NUM;
  cam.pin_d4       = Y6_GPIO_NUM;
  cam.pin_d5       = Y7_GPIO_NUM;
  cam.pin_d6       = Y8_GPIO_NUM;
  cam.pin_d7       = Y9_GPIO_NUM;
  cam.pin_xclk     = XCLK_GPIO_NUM;
  cam.pin_pclk     = PCLK_GPIO_NUM;
  cam.pin_vsync    = VSYNC_GPIO_NUM;
  cam.pin_href     = HREF_GPIO_NUM;
  cam.pin_sccb_sda = SIOD_GPIO_NUM;
  cam.pin_sccb_scl = SIOC_GPIO_NUM;
  cam.pin_pwdn     = PWDN_GPIO_NUM;
  cam.pin_reset    = RESET_GPIO_NUM;
  cam.xclk_freq_hz = 20000000;
  cam.pixel_format = PIXFORMAT_JPEG;
  cam.fb_location  = CAMERA_FB_IN_PSRAM;
  cam.frame_size   = FRAMESIZE_VGA;  // 640x480, usually 20-40 KB per JPEG
  cam.jpeg_quality = 12;             // lower is better quality and larger
  cam.fb_count     = 2;
  cam.grab_mode    = CAMERA_GRAB_LATEST;
  return esp_camera_init(&cam) == ESP_OK;
}

void sendPicture() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return;
  }
  io.signal_e2e("@image", fb->buf, fb->len, sessionKey);  // never plain
  esp_camera_fb_return(fb);
}

// "interval=2000": 100 to 60000 ms. Anything else keeps the value.
void setIntervalText(const char* text) {
  char* end;
  const long ms = strtol(text, &end, 10);
  if (end != text && !*end && ms >= 100 && ms <= 60000) intervalMs = ms;
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  // A new connection may have a new CID: receivers start again.
  restartSessions("connected again", false);
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "ESP32-CAM:HOME");  // "name:category"
  io.signal("@$ui", "t=camera-session.1");
  publishState();
  io.signal("#notify", io.cid);  // tell the apps that are already open
  if (!E2E_KEY[0]) Serial.println("No E2E_KEY in the sketch: no pictures.");
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "@e2e-hello") == 0) {  // binary, not a command: handled here
    if (type == IOSignal::BINARY && payload) onHello(payload, size);
    return;
  }
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", io.cid);
    return;
  }
  if (strcmp(tag, "@") != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* command = (const char*)payload;
  if (strcmp(command, "on") == 0) sending = true;
  else if (strcmp(command, "off") == 0) sending = false;
  else if (strcmp(command, "toggle") == 0) sending = !sending;
  else if (strncmp(command, "interval=", 9) == 0) setIntervalText(command + 9);
  publishState();  // "?", unknown and refused commands get the state too
}

// True while Wi-Fi is connected. The ESP32 core gives up when the router refuses a join
// (it can, right after a reset), so try again every 10 seconds.
bool wifiReady() {
  static unsigned long triedAt = 0;
  if (WiFi.status() == WL_CONNECTED) { triedAt = millis(); return true; }
  if (millis() - triedAt > 10000) { triedAt = millis(); WiFi.reconnect(); }
  return false;
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (!wifiReady()) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("\nWi-Fi IP: ");
  Serial.println(WiFi.localIP());

  newNonce();
  cameraReady = cameraSetup();
  cameraTriedAt = millis();
  if (!cameraReady) Serial.println("Camera init failed: no pictures, trying again");

  io.setRxBuffer(200);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (!wifiReady()) return;
  io.loop();
  if (io.state != IO_READY) return;
  sessionLoop();
  // After a reset the camera sometimes does not start (it is not powered off): try again, and say so in $state.
  if (!cameraReady && millis() - cameraTriedAt >= CAMERA_RETRY_MS) {
    cameraTriedAt = millis();
    esp_camera_deinit();
    cameraReady = cameraSetup();
    Serial.println(cameraReady ? "Camera started" : "Camera init failed again");
    if (cameraReady) publishState();
  }
  if (!cameraReady || !sending || !sessionActive) return;
  if (millis() - lastShot >= intervalMs) {
    lastShot = millis();
    sendPicture();
  }
}
