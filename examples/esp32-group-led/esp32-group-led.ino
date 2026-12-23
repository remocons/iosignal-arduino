/*
  ESP32: group channel control (remocon.kr). Two boards share the #lab group,
  which remocon.kr shows as one 2-way switch card (switch2.1).
  Wiring: GPIO 4 -> 330 ohm resistor -> LED anode; LED cathode -> GND.
  Write your Wi-Fi in WIFI_SSID and WIFI_PASS. Upload to the first board, then change STATE_KEY
  to "s2" and upload to the second: s1 lights the first board, s2 the second.
  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).

  [kr] ESP32 두 대가 #lab 그룹을 함께 씁니다. 둘째 보드는 STATE_KEY를 "s2"로 바꿔 올립니다.
*/
#include <WiFi.h>
#include <IOSignal.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;
const uint8_t LED_PIN = 4;

// Which key of the shared state this board follows: "s1" on the first board, "s2" on the second.
const char* STATE_KEY = "s1";
// Keep the channel identical on the two boards.
#define GROUP_CHANNEL "#lab"

WiFiClient client;
IOSignal io;

// The first character of a key's value in "s1=0;s2=1", or 0 when the key is missing.
char valueOf(const char* state, const char* key) {
  const size_t n = strlen(key);
  for (const char* p = state; p; p = strchr(p, ';')) {
    if (*p == ';') p++;
    if (strncmp(p, key, n) == 0 && p[n] == '=') return p[n + 1];
  }
  return 0;
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: "); Serial.println(io.cid);
  io.subscribe("#search");                           // an app looks for devices and groups
  io.subscribe(GROUP_CHANNEL "$state");              // the shared state; the server sends the kept one at once
  // Both boards send the same $name and $ui. A group's $ui is the extended form (t=...).
  io.signal(GROUP_CHANNEL "$name", "ESP32 LEDs:HOME");
  io.signal(GROUP_CHANNEL "$ui", "t=switch2.1");
  io.signal("#notify", GROUP_CHANNEL);
  // Do not send the state here: a board that starts would overwrite the shared one.
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", GROUP_CHANNEL); // answer with the channel, not the CID
    return;
  }
  if (strcmp(tag, GROUP_CHANNEL "$state") != 0) return;
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* state = (const char*)payload;
  Serial.print("STATE: "); Serial.println(state);
  const char value = valueOf(state, STATE_KEY);
  if (value) digitalWrite(LED_PIN, value == '1' ? HIGH : LOW); // no key for this board: keep the LED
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
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Wi-Fi: connecting");
  while (!wifiReady()) { delay(500); Serial.print('.'); }
  Serial.print("\nWi-Fi: "); Serial.println(WiFi.localIP());

  io.setRxBuffer(256);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  // io.auth("ID_KEY"); // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (wifiReady()) io.loop();
}
