/*
 *  IOSignal device example: ESP8266 D1 mini
 *
 *  remocon.kr shows it as a light (light.1): on, off, toggle.
 *    The built-in LED (GPIO2, active low) is the light.
 *    A button on GPIO14 (D5, to GND) toggles it.
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS, upload, then open https://remocon.kr
 *  in a browser on the same router.
 *  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
 *
 *  [kr] D1 mini의 내장 LED를 전등 타입으로 켜고 끕니다. D5 버튼으로도 토글합니다.
 *       WIFI_SSID, WIFI_PASS에 공유기 정보를 쓰고 업로드하세요.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <ESP8266WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

const uint8_t BUTTON_PIN = 14;
const uint8_t LED_PIN = 2;  // on is LOW

WiFiClient client;
IOSignal io;
Bounce2::Button button;
bool ledOn = false;

void publishState() { io.signal("@$state", ledOn ? "on=1" : "on=0"); }

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? LOW : HIGH);
  publishState();
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  io.subscribe("#search");               // the web app looks for devices with this
  io.signal("@$name", "D1-mini:HOME");   // "name:category"
  io.signal("@$ui", "t=light.1");        // the official type
  publishState();
  io.signal("#notify", io.cid);          // tell the apps that are already open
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
  Serial.print("COMMAND ");
  Serial.println(command);

  if (strcmp(command, "on") == 0) setLed(true);
  else if (strcmp(command, "off") == 0) setLed(false);
  else if (strcmp(command, "toggle") == 0) setLed(!ledOn);
  else publishState();  // "?" and unknown commands get the state too
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // off
  button.attach(BUTTON_PIN, INPUT_PULLUP);
  button.interval(5);  // debounce, ms
  button.setPressedState(LOW);

  Serial.begin(115200);
  Serial.println();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);  // the button works before Wi-Fi connects, so do not wait here

  io.setRxBuffer(200);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) io.loop();
  button.update();
  if (button.pressed()) setLed(!ledOn);
}
