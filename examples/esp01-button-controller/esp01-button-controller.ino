/*
 *  IOSignal device example: ESP-01 one-button controller
 *
 *  The button on GPIO2 controls another device by its CID: a 4-channel relay board
 *  (esp8266-relay4ch), an ESP-01 relay (esp01-relay-button), an iris board (iris-basic),
 *  a Remocon8266 board or a light. No other pin is used.
 *  A press turns all channels off when any is on, else all on (a light or a fan: off, on).
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS and the device's CID in TARGET, then upload.
 *  web-setup/ holds the version that is set from a browser over USB, where the button can also be bound to
 *  one channel, another device or a group channel (README.md: the differences).
 *
 *  GPIO2 is free on the ESP-01 (its blue LED is on GPIO1/TX), so serial (TX GPIO1, RX GPIO3) stays on
 *  for the logs. GPIO2 must be HIGH at boot: do not hold the button while the board powers on or
 *  resets (the internal pull-up keeps it HIGH otherwise).
 *  Written for the ESP-01. On an ESP-01S the button shares GPIO2 with its blue LED; not tested.
 *
 *  [kr] ESP-01의 GPIO2 버튼 하나로 다른 장치(4채널 릴레이, ESP-01 릴레이, iris, Remocon8266, 전등)를 켜고 끕니다.
 *       WIFI_SSID, WIFI_PASS에 공유기 정보를, TARGET에 제어할 장치의 CID를 쓰고 업로드하세요.
 *       전원을 켜거나 리셋할 때는 버튼을 누르지 마세요.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#if !defined(ESP8266)
 #error "Select an ESP8266 board (Generic ESP8266 Module for the ESP-01)."
#endif

#include <ESP8266WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

const char* TARGET = "the-cid";  // the CID of the device to control
const uint8_t BUTTON_PIN = 2;  // the button connects it to GND; HIGH at boot through the pull-up

WiFiClient client;
IOSignal io;
Bounce2::Button button;
bool linked = false;       // the target's state is known
bool hasChannels = false;  // the target has channel keys (r1, s1...)
bool targetOn = false;
char targetState[MAX_CID_LEN + 8];  // "<target>@$state", the tag to watch

// Reads the channel keys (r1, r2... or s1, s2...) and "on" of a state such as "r1=1;r2=0".
// Any channel at 1 counts as on; a light or a fan without channels uses its "on" key.
void readTarget(const char* state) {
  bool channels = false, anyChannel = false, onValue = false;
  for (const char* p = state; p; p = strchr(p, ';')) {
    if (*p == ';') p++;
    const char* eq = strchr(p, '=');
    if (!eq) break;
    const size_t n = eq - p;
    const bool one = eq[1] == '1';
    if ((p[0] == 'r' || p[0] == 's') && isDigit(p[1]) && (n == 2 || (n == 3 && isDigit(p[2])))) {
      channels = true;
      anyChannel |= one;
    } else if (n == 2 && strncmp(p, "on", 2) == 0) {
      onValue = one;
    }
  }
  hasChannels = channels;
  targetOn = channels ? anyChannel : onValue;
}

// The controller's own state: target=?k3vd;link=1;on=1
void publishState() {
  char text[48];
  snprintf(text, sizeof(text), "target=%s;link=%c;on=%c", TARGET, linked ? '1' : '0', targetOn ? '1' : '0');
  io.signal("@$state", text);
}

// Sends the opposite of the target's last state. Nothing is sent before that state is known.
void press() {
  if (!linked) return;
  const char* command = hasChannels ? (targetOn ? "all=0" : "all=1") : (targetOn ? "off" : "on");
  io.signal2(TARGET, "@", command);  // <target>@
  Serial.print("BUTTON sends ");
  Serial.println(command);
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  linked = targetOn = false;
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "ESP01 Button:HOME");  // "name:category"
  io.signal("@$ui", "b1");       // the card's button presses the button
  publishState();
  io.signal("#notify", io.cid);  // tell the apps that are already open
  io.subscribe(targetState);     // the server sends the kept state at once
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", io.cid);
    return;
  }
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* text = (const char*)payload;

  if (strcmp(tag, targetState) == 0) {
    linked = strcmp(text, "close") != 0;  // the server sends "close" when the target disconnects
    readTarget(linked ? text : "");
    publishState();
  } else if (strcmp(tag, "@") == 0) {
    if (strcmp(text, "b1") == 0) press();
    publishState();  // "?" and unknown commands get the state too
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  button.attach(BUTTON_PIN, INPUT_PULLUP);
  button.interval(10);  // debounce, ms
  button.setPressedState(LOW);
  snprintf(targetState, sizeof(targetState), "%s@$state", TARGET);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  io.setRxBuffer(256);  // the target's state
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) io.loop();
  button.update();
  if (button.pressed()) press();
}
