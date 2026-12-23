/*
 *  IOSignal device example: ESP-12F 4-channel relay board
 *
 *  remocon.kr shows it as a 4-channel relay (relay4.1).
 *    Relays 1-4 are on GPIO13, 12, 14 and 16. Commands: r1=1 ... r4=0, all=1, all=0.
 *    The names L (built-in LED, GPIO2) and A-D toggle an output; they are for IR
 *    routers that do not know the state.
 *    A push button between IO5 (GPIO5) and GND toggles all relays: if any relay is on,
 *    all turn off, otherwise all turn on. It works without the server too.
 *
 *  Setup: write your Wi-Fi in WIFI_SSID and WIFI_PASS. Connect a USB-TTL adapter to the
 *  programming port, hold IO0 to GND while resetting, upload, then release IO0 and reset.
 *  Then open https://remocon.kr in a browser on the same router.
 *  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
 *
 *  [kr] ESP-12F 4채널 릴레이 보드를 relay4 타입으로 제어합니다. 업로드할 때 IO0을 GND에 연결합니다.
 *       IO5와 GND 사이의 버튼을 누르면 릴레이 전체를 토글합니다(하나라도 켜져 있으면 모두 끔).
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

const uint8_t BUTTON_PIN = 5;  // IO5 on the IO header; the other side of the button goes to GND
const uint8_t PINS[] = { 2, 13, 12, 14, 16 };  // 0: the built-in LED, 1-4: the relays

WiFiClient client;
IOSignal io;
Bounce2::Button button;
char states[] = "10000";  // the pin levels, in the order of PINS (the LED is off at HIGH)

void publishState() {
  char text[32];
  snprintf(text, sizeof(text), "r1=%c;r2=%c;r3=%c;r4=%c", states[1], states[2], states[3], states[4]);
  io.signal("@$state", text);
}

void setOutput(uint8_t i, char value) {
  states[i] = value;
  digitalWrite(PINS[i], value == '1' ? HIGH : LOW);
}

void setAll(char value) {
  for (uint8_t i = 1; i <= 4; i++) setOutput(i, value);
}

void toggle(uint8_t i) { setOutput(i, states[i] == '1' ? '0' : '1'); }

// Any relay on turns all off, otherwise all on.
void toggleAll() { setAll(strcmp(states + 1, "0000") == 0 ? '1' : '0'); }

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  io.subscribe("#search");                // the web app looks for devices with this
  io.signal("@$name", "Relay4CH:HOME");   // "name:category"
  io.signal("@$ui", "t=relay4.1");        // the official type
  publishState();
  io.signal("#notify", io.cid);           // tell the apps that are already open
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

  if (c[0] == 'r' && c[1] >= '1' && c[1] <= '4' && c[2] == '=' && (c[3] == '0' || c[3] == '1') && !c[4]) {
    setOutput(c[1] - '0', c[3]);
  } else if (strcmp(c, "all=1") == 0 || strcmp(c, "all=0") == 0) {
    setAll(c[4]);
  // The name commands below are for IR routers, which do not know the state.
  } else if (strcmp(c, "L") == 0) {
    toggle(0);
  } else if (c[0] >= 'A' && c[0] <= 'D' && !c[1]) {
    toggle(c[0] - 'A' + 1);
  }
  publishState();  // "?" and unknown commands get the state too
}

void setup() {
  for (uint8_t i = 0; i < 5; i++) {
    pinMode(PINS[i], OUTPUT);
    digitalWrite(PINS[i], states[i] == '1' ? HIGH : LOW);
  }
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
  // io.auth("ID_KEY");  // optional: your own device key ("id.key"); the CID then stays the same
  io.begin(&client, IO_HOST, IO_PORT);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) io.loop();
  button.update();
  if (button.pressed()) {
    toggleAll();
    publishState();
  }
}
