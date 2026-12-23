/*
 *  IOSignal device example: the simplest Wi-Fi client (ESP8266, ESP32)
 *
 *  Joins the shared switch group #switch (switch3.1) and prints the
 *  shared state to serial (115200). No other hardware is needed.
 *  remocon.kr shows the group as one "공유 스위치" card.
 *
 *  Optional hardware: change these constants.
 *    OUT_PIN     a pin that follows s1: an LED, or a relay   (-1: none)
 *    OUT_ON      HIGH: on is HIGH (most relay modules), LOW: on is LOW (on-board LEDs)
 *    BUTTON_PIN  a pin with a button to GND that toggles s1  (-1: none)
 *  For example: ESP-01 relay board OUT_PIN 0 and OUT_ON HIGH, D1 mini OUT_PIN 2 and BUTTON_PIN 14,
 *  ESP32-C3 Super Mini LED OUT_PIN 8.
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS, upload, then open https://remocon.kr
 *  in a browser on the same router.
 *  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
 *
 *  [kr] 공유 스위치 그룹(#switch)에 참여해 상태를 시리얼로 출력합니다. 하드웨어 없이 통신만 확인합니다.
 *       OUT_PIN(s1을 따르는 출력), OUT_ON(켜짐 레벨), BUTTON_PIN(s1 토글)을 정하면 LED·릴레이·버튼 보드가 됩니다.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#elif defined(ESP32)
#include <WiFi.h>
#else
#error "Select an ESP8266 or ESP32 board for this example."
#endif
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

const int OUT_PIN = -1;
const int OUT_ON = LOW;
const int BUTTON_PIN = -1;

#define SWITCH_CH "#switch"

WiFiClient client;
IOSignal io;
Bounce2::Button button;
char lastState[100] = "";  // the group's last $state, for the button

void setOutput(bool on) {
  if (OUT_PIN >= 0) digitalWrite(OUT_PIN, on ? OUT_ON : !OUT_ON);
}

// Where the value of s1 is in "s1=0;s2=1;s3=0", or nullptr when the key is missing.
char* s1Value(char* state) {
  for (char* p = state; p; p = strchr(p, ';')) {
    if (*p == ';') p++;
    if (strncmp(p, "s1=", 3) == 0 && p[3]) return p + 3;
  }
  return nullptr;
}

// A button press: the group's whole state with s1 flipped (s2, s3 kept).
void toggleS1() {
  char* s1 = s1Value(lastState);
  if (s1) *s1 = *s1 == '1' ? '0' : '1';
  else strcpy(lastState, "s1=1;s2=0;s3=0");  // no state yet
  Serial.print("BUTTON ");
  Serial.println(lastState);
  io.signal(SWITCH_CH "$state", lastState);
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  io.subscribe("#search");                         // the web app looks for devices and groups with this
  io.subscribe(SWITCH_CH "$state");                // the shared state; the server sends the kept one at once
  io.signal(SWITCH_CH "$name", "공유 스위치:HOME");  // "name:category", the same on every member
  io.signal(SWITCH_CH "$ui", "t=switch3.1");       // a group's $ui is the extended form (t=...)
  io.signal("#notify", SWITCH_CH);
  // Do not send the state here: a board that starts would overwrite the shared one.
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", SWITCH_CH);  // answer with the channel, not the CID
    return;
  }
  if (strcmp(tag, SWITCH_CH "$state") != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* state = (const char*)payload;
  Serial.print("STATE ");
  Serial.println(state);
  if (strlen(state) >= sizeof(lastState)) return;
  strcpy(lastState, state);
  const char* s1 = s1Value(lastState);
  if (s1) setOutput(*s1 == '1');  // no s1: keep the output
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
  Serial.println();
  if (OUT_PIN >= 0) {
    pinMode(OUT_PIN, OUTPUT);
    setOutput(false);
  }
  if (BUTTON_PIN >= 0) {
    button.attach(BUTTON_PIN, INPUT_PULLUP);
    button.interval(10);  // debounce, ms
    button.setPressedState(LOW);
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (!wifiReady()) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("\nWi-Fi IP: ");
  Serial.println(WiFi.localIP());

  io.setRxBuffer(200);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (wifiReady()) io.loop();
  if (BUTTON_PIN >= 0) {
    button.update();
    if (button.pressed() && io.state == IO_READY) toggleS1();
  }
}
