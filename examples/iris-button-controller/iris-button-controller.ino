// iris ESP32-C3 as a controller for another device (a 4-channel relay board, a switch, a light...).
// Button 1 sends all=1 (all channels on), button 2 all=0 (all off). For a light or a fan without
// channels (r1, s1...) change COMMANDS to "on" and "off"; "r1=1" sets one channel.
// Write your Wi-Fi in WIFI_SSID and WIFI_PASS and the device's CID in TARGET, then upload.
// The card's b1 and b2 buttons press the buttons.
// The four WS2812 LEDs (GPIO4) show the target's first four channels (r1-r4, s1-s4...), the status
// LED (GPIO8) is on while the target's state is known. Buttons GPIO1 and GPIO2. Pins follow iris board v1a.
// web-setup/ holds the version that is set from a browser over USB, where each button can be bound to any
//   action, other devices and group channels (README.md: the differences).
#include <FastLED.h>
#include <WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <string.h>

const uint8_t DATA_PIN = 4, STATUS_LED = 8;
const uint8_t BUTTON_PINS[] = { 1, 2 };

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

const char* TARGET = "the-cid";                      // the CID of the device to control
const char* COMMANDS[] = { "all=1", "all=0" };       // what button 1 and button 2 send

WiFiClient client;
IOSignal io;
Bounce2::Button buttons[2];
CRGB leds[4];
bool linked = false;  // the target's state is known
char targetState[MAX_CID_LEN + 8];  // "<target>@$state", the tag to watch

// USB serial blocks when the cable is in but no monitor reads it.
// Skip a log line when it does not fit, so buttons and commands stay responsive.
void logLine(const char* a, const char* b = "") {
  if (Serial.availableForWrite() < (int)(strlen(a) + strlen(b) + 2)) return;
  Serial.print(a);
  Serial.println(b);
}

// The target's first four channel keys on the four LEDs; all dark while its state is unknown ("").
void showTarget(const char* state) {
  fill_solid(leds, 4, CRGB::Black);
  uint8_t n = 0;
  for (const char* p = state; p && n < 4; p = strchr(p, ';')) {
    if (*p == ';') p++;
    if ((p[0] != 'r' && p[0] != 's') || !isDigit(p[1])) continue;  // channel keys: r1, s1, r12...
    const char* eq = p + (isDigit(p[2]) ? 3 : 2);
    if (*eq != '=') continue;
    if (eq[1] == '1') leds[n] = CRGB(100, 80, 50);
    n++;
  }
  FastLED.show();
  digitalWrite(STATUS_LED, linked ? LOW : HIGH);  // active low
}

// The controller's own state: target=?k3vd;link=1
void publishState() {
  char text[40];
  snprintf(text, sizeof(text), "target=%s;link=%c", TARGET, linked ? '1' : '0');
  io.signal("@$state", text);
}

void press(uint8_t i) {
  io.signal2(TARGET, "@", COMMANDS[i]);  // <target>@
  logLine("BUTTON sends ", COMMANDS[i]);
}

// Runs after every connect and reconnect.
void onReady() {
  logLine("READY CID: ", io.cid);
  linked = false;
  showTarget("");
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "Iris Button Control:HOME");  // "name:category"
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
    logLine("TARGET ", text);
    showTarget(linked ? text : "");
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
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);
  FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, 4);
  FastLED.clear(true);
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].attach(BUTTON_PINS[i], INPUT_PULLUP);
    buttons[i].interval(10);  // debounce, ms
    buttons[i].setPressedState(LOW);
  }
  snprintf(targetState, sizeof(targetState), "%s@$state", TARGET);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  WiFi.setSleep(false);  // Power save delays incoming signals by 100-800 ms.

  io.setRxBuffer(256);  // the target's state
  io.setLog([](const char* line) { logLine(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (wifiReady()) {
    // Send each small signal at once instead of waiting for the previous ACK.
    if (client.connected() && !client.getNoDelay()) client.setNoDelay(true);
    io.loop();
  }
  for (uint8_t i = 0; i < 2; i++) {
    buttons[i].update();
    if (buttons[i].pressed()) press(i);
  }
}
