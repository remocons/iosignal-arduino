// iris ESP32-C3 group lights: boards in one group share an 8-way switch (switch8.1).
// DIP switches (read at boot, LOW = 1): GPIO21, 20, 10 group id 0-7; GPIO7, 6, 5 device id 0-7.
// Each board lights its four WS2812 LEDs (GPIO4) from switch s<device id + 1>.
// Button GPIO1 turns the whole group on or off, GPIO2 toggles this board. Status LED: GPIO8.
// Pins follow iris board v1a.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS below, then upload.
// web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
#include <FastLED.h>
#include <WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>
const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;
WiFiClient client;
IOSignal io;
// True while Wi-Fi is connected. The ESP32 core gives up when the router refuses a join
// (it can, right after a reset), so try again every 10 seconds.
bool wifiReady() {
  static unsigned long triedAt = 0;
  if (WiFi.status() == WL_CONNECTED) { triedAt = millis(); return true; }
  if (millis() - triedAt > 10000) { triedAt = millis(); WiFi.reconnect(); }
  return false;
}
void connectNetwork() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  io.setRxBuffer(256);
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY"); // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}
void pollNetwork() {
  if (wifiReady()) io.loop();
}

const uint8_t DATA_PIN = 4, STATUS_LED = 8;
const uint8_t BUTTON_PINS[] = {1, 2};
const uint8_t DIP_PINS[] = {21, 20, 10, 7, 6, 5};
CRGB leds[4];
Bounce2::Button buttons[2];
uint8_t groupId = 0, deviceId = 0;
char channel[16], stateTag[24], groupName[64];
char states[9] = "00000000";
// Buttons write the whole state, so wait for the stored value. A new group has none.
bool stateKnown = false;
unsigned long readyAt = 0;
// The group's $name "Iris Lights <group id>:iris G<group id>". Every member sends the same $name and $ui.
void makeInfo() {
  snprintf(groupName, sizeof(groupName), "Iris Lights %u:iris G%u", groupId, groupId);
}
void applyState() {
  const bool on = states[deviceId] == '1';
  fill_solid(leds, 4, on ? CRGB(100,80,50) : CRGB::Black);
  FastLED.show();
  digitalWrite(STATUS_LED, on ? LOW : HIGH);
}
// The eight lights share one state: s1=0;s2=1;...
void publishState() {
  applyState();
  char text[40] = "";
  for (uint8_t i = 0; i < 8; i++) {
    char item[6];
    snprintf(item, sizeof(item), "s%u=%c", i + 1, states[i]);
    if (i) strcat(text, ";");
    strcat(text, item);
  }
  io.signal(stateTag, text); // writes the shared state
}
// Runs after every connect and reconnect.
void onReady() {
  readyAt = millis();
  char nameTag[24], uiTag[24];
  io.subscribe("#search"); // an app looks for devices and groups
  io.subscribe(stateTag);  // the shared state; the server sends the kept one at once
  snprintf(nameTag, sizeof(nameTag), "%s$name", channel);
  io.signal(nameTag, groupName);
  snprintf(uiTag, sizeof(uiTag), "%s$ui", channel);
  io.signal(uiTag, "t=switch8.1"); // a group's $ui is the extended form (t=...)
  io.signal("#notify", channel);
  // Do not send the state here: a board that connects would overwrite the shared one.
}
void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) { io.signal("#notify", channel); return; } // the channel, not the CID
  if (strcmp(tag, stateTag) != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* state = (const char*)payload;
  for (uint8_t i = 0; i < 8; i++) {
    char key[5];
    snprintf(key, sizeof(key), "s%u=", i + 1);
    const char* value = strstr(state, key);
    if (value) states[i] = value[3] == '1' ? '1' : '0';
  }
  stateKnown = true;
  applyState();
}
void setup() {
  Serial.begin(115200);
  pinMode(STATUS_LED, OUTPUT); digitalWrite(STATUS_LED, HIGH);
  FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, 4); FastLED.clear(true);
  for (uint8_t i = 0; i < 6; i++) pinMode(DIP_PINS[i], INPUT_PULLUP);
  for (uint8_t i = 0; i < 3; i++) {
    groupId = (groupId << 1) | (digitalRead(DIP_PINS[i]) == LOW);
    deviceId = (deviceId << 1) | (digitalRead(DIP_PINS[i+3]) == LOW);
  }
  snprintf(channel, sizeof(channel), "#Iris-g%u", groupId);
  snprintf(stateTag, sizeof(stateTag), "%s$state", channel);
  makeInfo();
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].attach(BUTTON_PINS[i], INPUT_PULLUP);
    buttons[i].interval(10); buttons[i].setPressedState(LOW);
  }
  connectNetwork();
}
void loop() {
  pollNetwork();
  for (uint8_t i = 0; i < 2; i++) buttons[i].update();
  if (!stateKnown && (!readyAt || millis() - readyAt < 2000)) return;
  if (buttons[0].pressed()) {
    const char next = strcmp(states, "00000000") == 0 ? '1' : '0';
    memset(states, next, 8); publishState();
  }
  if (buttons[1].pressed()) {
    states[deviceId] = states[deviceId] == '1' ? '0' : '1'; publishState();
  }
}
