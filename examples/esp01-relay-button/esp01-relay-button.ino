/*
 *  IOSignal device example: ESP-01 relay and button
 *
 *  remocon.kr shows it as a 1-channel relay (relay1.1): r1 = the relay on GPIO0.
 *  The button on GPIO2 toggles the relay. Serial (TX GPIO1, RX GPIO3) stays free for the logs.
 *  GPIO0 and GPIO2 must be HIGH at boot: an active-low relay module keeps the relay off then.
 *  Written for the ESP-01. An ESP-01S has the same pins (its blue LED is on GPIO2) but was not tested.
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS, upload, then open https://remocon.kr
 *  in a browser on the same router.
 *  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
 *
 *  [kr] ESP-01의 릴레이(GPIO0)를 1채널 릴레이(relay1.1)로 제어하고, GPIO2 버튼으로 토글합니다.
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

const uint8_t RELAY_PIN = 0;
const uint8_t BUTTON_PIN = 2;
// Most ESP-01 relay modules turn the relay on with LOW. Use false for a module that turns on with HIGH
// (the relay may then click on for a moment at boot, while GPIO0 is HIGH).
const bool RELAY_ACTIVE_LOW = true;

WiFiClient client;
IOSignal io;
Bounce2::Button button;
bool relayOn = false;

void publishState() { io.signal("@$state", relayOn ? "r1=1" : "r1=0"); }

void setRelay(bool on) {
  relayOn = on;
  digitalWrite(RELAY_PIN, on != RELAY_ACTIVE_LOW ? HIGH : LOW);
  publishState();
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  io.subscribe("#search");                         // the web app looks for devices with this
  io.signal("@$name", "ESP01-Relay-Btn:HOME");     // "name:category"
  io.signal("@$ui", "t=relay1.1;b=r1=1,r1=0");     // the type, and buttons for apps without it
  publishState();
  io.signal("#notify", io.cid);                    // tell the apps that are already open
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", io.cid);
    return;
  }
  if (strcmp(tag, "@") != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* c = (const char*)payload;
  Serial.print("COMMAND ");
  Serial.println(c);

  // r1=1 / r1=0, all=1 / all=0 (channel keys), and on / off / toggle (a device with one channel).
  if (strcmp(c, "r1=1") == 0 || strcmp(c, "all=1") == 0 || strcmp(c, "on") == 0) setRelay(true);
  else if (strcmp(c, "r1=0") == 0 || strcmp(c, "all=0") == 0 || strcmp(c, "off") == 0) setRelay(false);
  else if (strcmp(c, "toggle") == 0) setRelay(!relayOn);
  else publishState();  // "?" and unknown commands get the state too
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);  // off
  // GPIO2 must be HIGH at reset; the pull-up keeps it there and the button pulls it to GND.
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
  if (button.pressed()) setRelay(!relayOn);
}
