/*
 *  IOSignal device example: Remocon8266 controller for a 4-channel relay board
 *
 *  Controls a board running esp8266-relay4ch by its CID (DEFAULT_TARGET, a fixed
 *  CID from that board's device key). The target can change without new firmware, until a restart:
 *    - this board is a card in the web app, and its card sends "target=<cid>";
 *    - or from a CLI: remocon pub "<controller cid>@" "target=2001".
 *  Buttons SW1-SW4 toggle relays 1-4, and a button on D6 (GPIO12, to GND) turns
 *  all relays off, or all on when every relay is off. The OLED shows the target CID, the
 *  four relay states and this board's CID.
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS and the relay board's CID in DEFAULT_TARGET, then upload.
 *  A device key (io.auth) must be different from the relay board's.
 *  web-setup/ holds the version that is set from a browser over USB, which keeps the target and what
 *  each button does (README.md: the differences).
 *
 *  [kr] CID로 4채널 릴레이 보드를 제어합니다. 버튼 4개, D6 전체 버튼, OLED 상태 표시. 대상 CID는 앱이나 CLI로 바꿉니다.
 *       WIFI_SSID, WIFI_PASS에 공유기 정보를, DEFAULT_TARGET에 릴레이 보드의 CID를 쓰고 업로드하세요.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <ESP8266WiFi.h>
#include <IOSignal.h>
#include <Bounce2.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

// Buttons, in relay order: SW1 -> relay 1 ... SW4 -> relay 4.
#define BTN_UP     16   // D0  SW1 *EXTERNAL HARDWARE PULLUP
#define BTN_LEFT    0   // D3  SW2
#define BTN_DOWN   14   // D5  SW3
#define BTN_RIGHT  13   // D7  SW4
// External button between D6 and GND: all relays on, or all off when any is on.
#define BTN_ALL    12   // D6  (OUT2 on the board), internal pull-up

// I2C OLED: SDA GPIO4 (D2), SCL GPIO5 (D1).

const char* DEFAULT_TARGET = "the-cid"; // CID of the relay board until the card sets another one.

// The card: a CID input and the relay states, kept in <cid>@$panel ("p=1" in the info).
// The "text" widget needs a web app that knows it. An app that does not falls back
// to the ui buttons, which toggle the relays through this board.
const char* devicePanel =
  "{\"schema\":1,\"title\":\"Relay Control\",\"controls\":["
  "{\"widget\":\"text\",\"label\":\"Target CID\",\"key\":\"target\",\"cmd\":\"target={v}\",\"maxLength\":12},"
  "{\"widget\":\"value\",\"label\":\"Relays 1-4\",\"key\":\"relays\"},"
  "{\"widget\":\"value\",\"label\":\"Connected\",\"key\":\"link\"},"
  "{\"widget\":\"buttons\",\"label\":\"Toggle\",\"options\":[\"r1\",\"r2\",\"r3\",\"r4\",\"all\"],\"cmd\":\"{v}\"}"
  "]}";

WiFiClient client;
IOSignal io;
Bounce2::Button buttons[5];
const uint8_t BUTTON_PINS[] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_RIGHT, BTN_ALL };
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

char target[MAX_CID_LEN + 1];        // the relay board
char targetState[MAX_CID_LEN + 8];   // "<target>@$state", the tag to watch
char states[5] = "----";             // the relays from its last $state, "-" while unknown
bool stateKnown = false;

// Watches another relay board. "target=<cid>" is kept until a restart.
void setTarget(const char* cid) {
  if (!cid[0] || strlen(cid) > MAX_CID_LEN || strpbrk(cid, "@#$; ")) return;
  if (targetState[0] && io.state == IO_READY) io.unsubscribe(targetState);
  strcpy(target, cid);
  snprintf(targetState, sizeof(targetState), "%s@$state", target);
  stateKnown = false;
  strcpy(states, "----");
  if (io.state == IO_READY) io.subscribe(targetState);  // the server sends the kept state at once
  Serial.print("TARGET ");
  Serial.println(target);
}

// "r1=0;r2=1;r3=0;r4=0", or "close" when the relay board disconnects.
void readTarget(const char* text) {
  stateKnown = strcmp(text, "close") != 0;
  strcpy(states, stateKnown ? "0000" : "----");
  for (uint8_t i = 0; stateKnown && i < 4; i++) {
    const char key[] = { 'r', char('1' + i), '=', 0 };
    const char* value = strstr(text, key);
    if (value && value[3] == '1') states[i] = '1';
  }
}

void sendToTarget(const char* command) {
  io.signal2(target, "@", command);  // <target>@
  Serial.print("SEND ");
  Serial.println(command);
}

// Toggles send the opposite of the relay board's last state; nothing is sent before it is known.
void toggleRelay(uint8_t i) {
  if (!stateKnown) return;
  const char command[] = { 'r', char('1' + i), '=', states[i] == '1' ? '0' : '1', 0 };
  sendToTarget(command);
}

void toggleAll() {
  if (stateKnown) sendToTarget(strchr(states, '1') ? "all=0" : "all=1");
}

// OLED: target line, four boxes (a filled box is a relay that is on), then this board's CID.
void showState() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_t0_13_mr);
  u8g2.setFontPosTop();
  u8g2.setCursor(0, 0);
  if (WiFi.status() != WL_CONNECTED) u8g2.print("Wi-Fi..");
  else if (io.state != IO_READY) u8g2.print("Connecting..");
  else {
    u8g2.print("Relay ");
    u8g2.print(target);
    if (!stateKnown) u8g2.print(" ?");
  }
  for (uint8_t i = 0; i < 4; i++) {
    const uint8_t x = 4 + i * 31, y = 20, w = 26, h = 30;
    char label[2] = { char('1' + i), 0 };
    if (stateKnown && states[i] == '1') {
      u8g2.drawBox(x, y, w, h);
      u8g2.setDrawColor(0);
      u8g2.drawStr(x + 10, y + 9, label);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawFrame(x, y, w, h);
      u8g2.drawStr(x + 10, y + 9, stateKnown ? label : "?");
    }
  }
  if (io.state == IO_READY) {
    u8g2.setCursor(0, 53);
    u8g2.print("CID ");
    u8g2.print(io.cid);
  }
  u8g2.sendBuffer();
}

// The controller's own state for its card: target=the-cid;relays=0100;link=1
void publishState() {
  char text[48];
  snprintf(text, sizeof(text), "target=%s;relays=%s;link=%c", target, states, stateKnown ? '1' : '0');
  io.signal("@$state", text);
}

// Runs after every connect and reconnect.
void onReady() {
  Serial.print("onReady cid: ");
  Serial.println(io.cid);
  stateKnown = false;
  strcpy(states, "----");
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$panel", devicePanel);  // before $ui, so it is kept when the app sees p=1
  io.signal("@$name", "Relay Control:HOME");  // "name:category"
  io.signal("@$ui", "p=1;b=r1,r2,r3,r4,all");
  publishState();
  io.signal("#notify", io.cid);  // tell the apps that are already open
  io.subscribe(targetState);     // the relay board's state: the server sends the kept one at once
  showState();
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
    readTarget(text);
    showState();
    publishState();
    return;
  }
  if (strcmp(tag, "@") != 0) return;

  // Commands to this controller: target=<cid>, and the card's r1-r4 and all, which toggle on the target.
  // Every command gets the state as a reply, also "?" and unknown ones.
  Serial.print("CMD ");
  Serial.println(text);
  if (strncmp(text, "target=", 7) == 0) setTarget(text + 7);
  else if (strcmp(text, "all") == 0) toggleAll();
  else if (text[0] == 'r' && text[1] >= '1' && text[1] <= '4' && !text[2]) toggleRelay(text[1] - '1');
  showState();
  publishState();
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("Remocon8266 relay control start");

  for (uint8_t i = 0; i < 5; i++) {
    buttons[i].attach(BUTTON_PINS[i], BUTTON_PINS[i] == BTN_UP ? INPUT : INPUT_PULLUP);  // GPIO16: external pull-up
    buttons[i].interval(10);
    buttons[i].setPressedState(LOW);
  }
  setTarget(DEFAULT_TARGET);

  u8g2.begin();
  showState();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  io.setRxBuffer(256); // the target's state
  io.setLog([](const char* line) { Serial.println(line); }); // e.g. no reply from a wrong port
  io.onReady(&onReady);
  io.onMessage(&onMessage);
  // Use a key of its own: the same key as the relay board would log one of them out.
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

bool wasConnected = false;
uint8_t lastIoState = 255;

void loop() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) io.loop();
  if (connected != wasConnected || io.state != lastIoState) {  // the first line follows the connection
    if (connected && !wasConnected) { Serial.print("IP: "); Serial.println(WiFi.localIP()); }
    wasConnected = connected;
    lastIoState = io.state;
    showState();
  }
  for (uint8_t i = 0; i < 5; i++) {
    buttons[i].update();
    if (!buttons[i].pressed()) continue;
    if (i < 4) toggleRelay(i);  // SW1-SW4
    else toggleAll();           // D6
  }
}
