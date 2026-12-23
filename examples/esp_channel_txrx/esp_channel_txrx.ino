/*
  ESP8266 (General, D1 mini) or ESP32 module + LED + Button

  https://github.com/remocons/iosignal-arduino

  An example of communicating between Arduinos and controlling them with a webapp.
    1. change the LED_PIN and BUTTON_PIN numbers according to your board.
    2. write your Wi-Fi in WIFI_SSID and WIFI_PASS below.
    3. compile and upload to Arduino.
    4. Access https://lab.iosignal.net/channel/ with a modern web browser.
  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).

  [kr] 아두이노들간의 통신과 웹앱으로 제어하는 예제입니다.
    1. 보드에 따라 LED_PIN과 BUTTON_PIN 번호를 변경하세요.
    2. 아래 WIFI_SSID, WIFI_PASS에 공유기 정보를 씁니다.
    3. 아두이노에 컴파일하고 업로딩합니다.
    4. 모던 웹브라우저로 https://lab.iosignal.net/channel/ 에 접속하세요.
 */

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#define BOARD_NAME "esp8266"
#define BUTTON_PIN 14
#elif defined(ESP32)
#include <WiFi.h>
#define BOARD_NAME "esp32"
#define BUTTON_PIN 12
#else
#error "Select an ESP8266 or ESP32 board for this example."
#endif
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

#define LED_PIN 2

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

WiFiClient client;
IOSignal io;
Bounce2::Button button;

// Runs after every connect and reconnect: subscribe again here.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  io.subscribe("#homeButton");
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  Serial.print(">> signal tag: ");
  Serial.print(tag);
  Serial.print(" type: ");
  Serial.print(type);
  Serial.print(" size: ");
  Serial.println(size);
  if (strcmp(tag, "#homeButton") == 0) digitalWrite(LED_PIN, !digitalRead(LED_PIN));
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
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  button.attach(BUTTON_PIN, INPUT_PULLUP);
  button.interval(5);  // debounce, ms
  button.setPressedState(LOW);

  Serial.begin(115200);
  Serial.println();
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
  button.update();
  if (button.pressed()) {
    Serial.println("down");
    io.signal("#homeButton", BOARD_NAME);
  }
}
