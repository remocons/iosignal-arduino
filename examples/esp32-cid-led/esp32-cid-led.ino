/*
  ESP32: CID LED control (remocon.kr).
  The shortest device: found by the web app, with the buttons on, off, toggle.
  Wiring: GPIO 4 -> 330 ohm resistor -> LED anode; LED cathode -> GND.
  Write your Wi-Fi in WIFI_SSID and WIFI_PASS, upload, then open https://remocon.kr on the same router.
  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).

  [kr] ESP32에 연결한 LED를 웹앱에서 켜고 끕니다. WIFI_SSID, WIFI_PASS에 공유기 정보를 쓰고 업로드하세요.
*/
#include <WiFi.h>
#include <IOSignal.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;
const uint8_t LED_PIN = 4;

WiFiClient client;
IOSignal io;
bool ledOn = false;

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: "); Serial.println(io.cid);
  io.subscribe("#search");                       // an app looks for devices
  io.signal("@$name", "ESP32-LED:HOME");         // name:category
  io.signal("@$ui", "on,off,toggle");            // three buttons
  io.signal("@$state", ledOn ? "on=1" : "on=0"); // the state now
  io.signal("#notify", io.cid);                  // "I am here"
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  // An app searches: answer with the CID.
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", io.cid);
    return;
  }

  // Commands for this device arrive on "@". Read only NUL-terminated text as a string.
  if (strcmp(tag, "@") != 0) return;
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* command = (const char*)payload;
  Serial.print("COMMAND: "); Serial.println(command);

  if (strcmp(command, "on") == 0) ledOn = true;
  else if (strcmp(command, "off") == 0) ledOn = false;
  else if (strcmp(command, "toggle") == 0) ledOn = !ledOn;
  digitalWrite(LED_PIN, ledOn ? HIGH : LOW);

  // Answer every command, also "?" (asks for the state) and unknown ones: the app waits for it.
  io.signal("@$state", ledOn ? "on=1" : "on=0");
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
  // io.auth("ID_KEY"); // optional: your own device key ("id.key"); without it the board is anonymous
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (wifiReady()) io.loop();
}
