// A controller with two buttons for another device: a 4-channel relay board, a switch, a light...
// Button 1 sends all=1 (all channels on), button 2 all=0 (all off). For a light or a fan without
// channels (r1, s1...) change COMMANDS to "on" and "off"; "r1=1" sets one channel.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS and the device's CID in TARGET, then upload.
// The card in the web app shows the target, and its b1 and b2 buttons press the buttons.
// Buttons connect a pin to GND (internal pull-up).
// web-setup/ holds the version that is set from a browser over USB, where each button can be bound to any
//   action, other devices and group channels (README.md: the differences).
#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

#if defined(ESP8266)
const uint8_t BUTTON_PINS[] = { 14, 12 };  // D1 mini D5, D6
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
const uint8_t BUTTON_PINS[] = { 9, 10 };   // GPIO 9 is the BOOT button on most C3 boards
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
const uint8_t BUTTON_PINS[] = { 0, 4 };    // GPIO 0 is the BOOT button
#else
const uint8_t BUTTON_PINS[] = { 13, 14 };
#endif

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

const char* TARGET = "the-cid";                      // the CID of the device to control
const char* COMMANDS[] = { "all=1", "all=0" };       // what button 1 and button 2 send

WiFiClient client;
IOSignal io;
Bounce2::Button buttons[2];
bool linked = false;  // the target's state is known
char targetState[MAX_CID_LEN + 8];  // "<target>@$state", the tag to watch

// The controller's own state: target=?k3vd;link=1
void publishState() {
  char text[40];
  snprintf(text, sizeof(text), "target=%s;link=%c", TARGET, linked ? '1' : '0');
  io.signal("@$state", text);
}

void press(uint8_t i) {
  io.signal2(TARGET, "@", COMMANDS[i]);  // <target>@
  Serial.print("BUTTON sends ");
  Serial.println(COMMANDS[i]);
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  linked = false;
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "Button Control:HOME");  // "name:category"
  io.signal("@$ui", "b1,b2");  // the card's buttons press button 1 and 2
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
    Serial.print("TARGET ");
    Serial.println(text);
    publishState();
  } else if (strcmp(tag, "@") == 0) {
    if (strcmp(text, "b1") == 0) press(0);
    else if (strcmp(text, "b2") == 0) press(1);
    publishState();  // "?" and unknown commands get the state too
  }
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
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].attach(BUTTON_PINS[i], INPUT_PULLUP);
    buttons[i].interval(10);  // debounce, ms
    buttons[i].setPressedState(LOW);
  }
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
  if (wifiReady()) io.loop();
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].update();
    if (buttons[i].pressed()) press(i);
  }
}
