// iris ESP32-C3 basic: four onboard RGB LEDs as a 4-way switch.
// Pins: WS2812 data GPIO4, buttons GPIO1 and GPIO2 (iris board v1a). No DIP switches or groups.
// Button 1 turns all LEDs on or off. Button 2 lights one more LED each press.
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
  WiFi.begin(WIFI_SSID, WIFI_PASS); // the buttons work before Wi-Fi connects, so do not wait here
  WiFi.setSleep(false); // Power save delays incoming signals by 100-800 ms.
  io.setRxBuffer(256);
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

const uint8_t DATA_PIN = 4;
const uint8_t BUTTON_PINS[] = {1, 2};
CRGB leds[4];
Bounce2::Button buttons[2];
char states[5] = "0000"; // One character per LED, '1' means on.

// Shows the states and reports them as s1=0;s2=1;s3=0;s4=0.
void publishState() {
  for (uint8_t i = 0; i < 4; i++) leds[i] = states[i] == '1' ? CRGB(100, 80, 50) : CRGB::Black;
  FastLED.show();
  char text[24];
  snprintf(text, sizeof(text), "s1=%c;s2=%c;s3=%c;s4=%c", states[0], states[1], states[2], states[3]);
  io.signal("@$state", text);
  logLine("STATE ", text);
}
// Runs after every connect and reconnect.
void onReady() {
  logLine("READY CID: ", io.cid);
  io.subscribe("#search");                 // the web app looks for devices with this
  io.signal("@$name", "Iris Basic:HOME");  // "name:category"
  io.signal("@$ui", "t=switch4.1");        // the official type
  publishState();
  io.signal("#notify", io.cid);            // tell the apps that are already open
}
void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) { io.signal("#notify", io.cid); return; }
  if (strcmp(tag, "@") != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* c = (const char*)payload;
  // s1=1 sets one LED, all=1 / all=0 all four (device rules). "?" and unknown commands get the state too.
  logLine("COMMAND ", c);
  if (c[0] == 's' && c[1] >= '1' && c[1] <= '4' && c[2] == '=' && (c[3] == '0' || c[3] == '1') && !c[4])
    states[c[1] - '1'] = c[3];
  else if (strcmp(c, "all=1") == 0 || strcmp(c, "all=0") == 0)
    memset(states, c[4], 4);
  publishState();
}
void setup() {
  Serial.begin(115200);
  logLine("iris basic start", "");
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
  if (buttons[0].pressed()) {
    logLine("BUTTON 1: all on/off", "");
    memset(states, strcmp(states, "0000") == 0 ? '1' : '0', 4);
    publishState();
  }
  if (buttons[1].pressed()) {
    logLine("BUTTON 2: one more LED", "");
    // 0 -> 1 -> 2 -> 3 -> 4 -> 0 LEDs on, from the first LED.
    uint8_t count = 0;
    while (count < 4 && states[count] == '1') count++;
    count = count == 4 ? 0 : count + 1;
    for (uint8_t i = 0; i < 4; i++) states[i] = i < count ? '1' : '0';
    publishState();
  }
}
