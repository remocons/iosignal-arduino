// ESP32-CAM (AI Thinker) camera for https://remocon.kr: the device card shows its pictures (type camera.1).
// Pictures go as binary JPEG on <cid>@image (not kept by the server). With an E2E key they are encrypted
// end to end (signal_e2e) and the card needs the same key; without one they are plain JPEG.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS, and the key in E2E_KEY, then upload.
// web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
// Commands on <cid>@: on, off, toggle, interval=<ms>. Sending starts off at every boot. State: on=0;interval=1000
#include "esp_camera.h"
#include <WiFi.h>
#include <IOSignal.h>
#include <stdlib.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

WiFiClient client;
IOSignal io;
// The key that encrypts the pictures; type the same key on the remocon.kr card.
// Empty: the pictures go as plain JPEG.
const char* E2E_KEY = "";
unsigned long intervalMs = 1000;  // between pictures; the app's interval command changes it until a restart

bool sending = false;     // on/off from the app; every boot starts with sending off
bool cameraReady = false;
unsigned long lastShot = 0;

void publishState() {
  char text[40];
  snprintf(text, sizeof(text), "on=%c;interval=%ld", sending ? '1' : '0', (long)intervalMs);
  io.signal("@$state", text);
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
  if (E2E_KEY[0]) io.signal_e2e("@image", fb->buf, fb->len, E2E_KEY);
  else io.signal("@image", fb->buf, fb->len);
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
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "ESP32-CAM:HOME");  // "name:category"
  io.signal("@$ui", "t=camera.1");
  publishState();
  io.signal("#notify", io.cid);  // tell the apps that are already open
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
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

  cameraReady = cameraSetup();
  if (!cameraReady) Serial.println("Camera init failed: no pictures");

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
  if (!cameraReady || !sending || io.state != IO_READY) return;
  if (millis() - lastShot >= intervalMs) {
    lastShot = millis();
    sendPicture();
  }
}
