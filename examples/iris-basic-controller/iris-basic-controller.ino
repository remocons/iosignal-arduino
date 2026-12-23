// iris ESP32-C3 controller for an iris-basic board.
// It finds the Iris Basic like the web app does (#search, #notify, @$name),
// shows its state on its own four LEDs and sends commands from its buttons.
// Button 1 turns all LEDs on or off. Button 2 lights one more LED each press.
// The status LED (GPIO8) is on while a target is connected.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS below, then upload.
// web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
#include <FastLED.h>
#include <WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>
// USB serial blocks when the cable is in but no monitor reads it.
// Skip a log line when it does not fit, so buttons and commands stay responsive.
void logLine(const char* a, const char* b) {
  if (Serial.availableForWrite() < (int)(strlen(a) + strlen(b) + 2)) return;
  Serial.print(a); Serial.println(b);
}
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
  WiFi.setSleep(false); // Power save delays incoming signals by 100-800 ms.
  io.setRxBuffer(512);
  io.onReady(onReady);
  io.onMessage(onMessage);
  io.setLog([](const char* m) { logLine(m, ""); }); // e.g. no reply from a wrong port
  // io.auth("ID_KEY"); // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}
void pollNetwork() {
  if (wifiReady()) {
    // Send each small signal at once instead of waiting for the previous ACK.
    if (client.connected() && !client.getNoDelay()) client.setNoDelay(true);
    io.loop();
  }
}

const uint8_t DATA_PIN = 4, STATUS_LED = 8;
const uint8_t BUTTON_PINS[] = {1, 2};
const char* TARGET_NAME = "Iris Basic"; // The name part (before ':') of the target's $name.
CRGB leds[4];
Bounce2::Button buttons[2];
char target[MAX_CID_LEN + 1] = ""; // CID of the Iris Basic, empty while searching.
char states[5] = "0000";           // Last state reported by the target.
bool stateKnown = false;
unsigned long lastSearch = 0;

void showState() {
  for (uint8_t i = 0; i < 4; i++) leds[i] = stateKnown && states[i] == '1' ? CRGB(100, 80, 50) : CRGB::Black;
  FastLED.show();
  digitalWrite(STATUS_LED, target[0] ? LOW : HIGH);
}
void search() {
  lastSearch = millis();
  io.signal("#search");
}
void loseTarget() {
  logLine("TARGET lost", "");
  target[0] = 0; stateKnown = false;
  showState();
  search();
}
void onReady() {
  logLine("READY CID: ", io.cid);
  target[0] = 0; stateKnown = false; showState();
  io.subscribe("#notify");
  search();
}
// Tags arrive as <cid>@$name and <cid>@$state. Copies the <cid> part.
bool cidOf(const char* tag, const char* topic, char* cid) {
  const char* at = strstr(tag, topic);
  if (!at || strcmp(at, topic) != 0 || at == tag || at - tag > MAX_CID_LEN) return false;
  memcpy(cid, tag, at - tag); cid[at - tag] = 0;
  return true;
}
// "Iris Basic:HOME" is the device "Iris Basic": compares the part before the first ':'.
bool nameIs(const char* text, const char* name) {
  const size_t n = strlen(name);
  return strncmp(text, name, n) == 0 && (text[n] == 0 || text[n] == ':');
}
void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* text = (const char*)payload;
  char cid[MAX_CID_LEN + 1], sub[MAX_CID_LEN + 8];
  if (strcmp(tag, "#notify") == 0) {
    // Ask every new device for its name until the target is found.
    if (target[0] || !text[0] || text[0] == '#' || strlen(text) > MAX_CID_LEN) return;
    snprintf(sub, sizeof(sub), "%s@$name", text);
    io.subscribe(sub);
  } else if (cidOf(tag, "@$name", cid)) {
    io.unsubscribe(tag); // The name is read once. Do not keep receiving it.
    // "Iris Basic" or "Iris Basic:<category>": the part before ':' must be the whole name.
    if (target[0] || !nameIs(text, TARGET_NAME)) return;
    strcpy(target, cid);
    logLine("TARGET ", target);
    snprintf(sub, sizeof(sub), "%s@$state", target);
    io.subscribe(sub);
    showState();
  } else if (cidOf(tag, "@$state", cid) && strcmp(cid, target) == 0) {
    if (strcmp(text, "close") == 0) { loseTarget(); return; }
    for (uint8_t i = 0; i < 4; i++) {
      char key[4];
      snprintf(key, sizeof(key), "s%u=", i + 1);
      const char* value = strstr(text, key);
      if (value) states[i] = value[3] == '1' ? '1' : '0';
    }
    stateKnown = true;
    logLine("STATE ", text);
    showState();
  }
}
// Sends s1=1 style commands for every LED that differs from the target.
void request(const char* next) {
  for (uint8_t i = 0; i < 4; i++) {
    if (next[i] == states[i]) continue;
    char command[5] = {'s', char('1' + i), '=', next[i], 0};
    io.signal2(target, "@", command);
    logLine("COMMAND ", command);
  }
}
void setup() {
  Serial.begin(115200);
  logLine("iris basic control start", "");
  pinMode(STATUS_LED, OUTPUT); digitalWrite(STATUS_LED, HIGH);
  FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, 4); FastLED.clear(true);
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].attach(BUTTON_PINS[i], INPUT_PULLUP);
    buttons[i].interval(10); buttons[i].setPressedState(LOW);
  }
  connectNetwork();
}
void loop() {
  pollNetwork();
  for (uint8_t i = 0; i < 2; i++) buttons[i].update();
  if (!target[0] && io.state == IO_READY && millis() - lastSearch >= 15000) search();
  if (!target[0] || !stateKnown) return; // Buttons wait for the target's state.
  char next[5];
  if (buttons[0].pressed()) {
    logLine("BUTTON 1: all on/off", "");
    memset(next, strcmp(states, "0000") == 0 ? '1' : '0', 4); next[4] = 0;
    request(next);
  }
  if (buttons[1].pressed()) {
    logLine("BUTTON 2: one more LED", "");
    // 0 -> 1 -> 2 -> 3 -> 4 -> 0 LEDs on, from the first LED.
    uint8_t count = 0;
    while (count < 4 && states[count] == '1') count++;
    count = count == 4 ? 0 : count + 1;
    for (uint8_t i = 0; i < 4; i++) next[i] = i < count ? '1' : '0';
    next[4] = 0;
    request(next);
  }
}
