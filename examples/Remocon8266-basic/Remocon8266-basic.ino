/*
 *  IOSignal device example: Remocon8266 basic (controlled from the web app, state on the OLED)
 *
 *  remocon.kr shows the board as a 3-way switch (switch3.1):
 *    s1 = built-in LED (active low), s2 = OUT1 (GPIO15, D8), s3 = OUT2 (GPIO12, D6).
 *  Every change, from the app, a CLI or a button, is published and drawn on the OLED:
 *  three boxes (filled = on) and the last change with where it came from.
 *  Buttons: SW1-SW3 toggle s1-s3 on the board, SW4 shows this board's CID, IP and server.
 *  Text sent to <cid>@msg is shown on the OLED for a few seconds (Korean too).
 *  See the schematic PDF in this folder.
 *
 *  Write your Wi-Fi in WIFI_SSID and WIFI_PASS below, then upload.
 *  Then open https://remocon.kr in a browser on the same router.
 *
 *  web-setup/ holds the version that is set from a browser over USB (README.md: the differences).
 *
 *  [kr] 웹앱(remocon.kr)에서 Remocon8266 보드의 출력 3개를 3구 스위치로 제어하고,
 *       바뀐 상태와 누가 바꿨는지를 OLED에 보여 줍니다. SW1~SW3은 출력 토글, SW4는 접속 정보입니다.
 *       WIFI_SSID, WIFI_PASS에 공유기 정보를 쓰고 업로드하세요.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <ESP8266WiFi.h>
#include <IOSignal.h>
#include <string.h>
#include <Bounce2.h>
#include <U8g2lib.h>
#include <Wire.h>

// Buttons
#define BTN_UP     16   // D0  SW1 *EXTERNAL HARDWARE PULLUP
#define BTN_LEFT    0   // D3  SW2
#define BTN_DOWN   14   // D5  SW3
#define BTN_RIGHT  13   // D7  SW4

// I2C OLED: SDA GPIO4 (D2), SCL GPIO5 (D1).

// Outputs
#define OUT1       15   // D8  LED, NeoPixel, Servo or else.
#define OUT2       12   // D6

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;

WiFiClient client;
IOSignal io;
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

// 1 means on, whatever the pin polarity.
char states[] = "000";
const bool activeLow[] = { true, false, false };
const uint8_t pinMap[] = { LED_BUILTIN, OUT1, OUT2 };
const char* const LABELS[] = { "LED", "OUT1", "OUT2" };

Bounce2::Button buttons[4];
const uint8_t BUTTON_PINS[] = { BTN_UP, BTN_LEFT, BTN_DOWN, BTN_RIGHT };

char lastChange[32] = "";        // "app s2=1", "SW1 s1=0", shown under the boxes
char message[96] = "";           // the last @msg, shown until messageUntil
unsigned long messageUntil = 0;
bool infoPage = false;           // SW4: CID, IP and server instead of the states

void publishState() {
  char text[30];
  snprintf(text, sizeof(text), "s1=%c;s2=%c;s3=%c", states[0], states[1], states[2]);
  io.signal("@$state", text);
}

// ---------------------------------------------------------------- OLED
void drawStates() {
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setCursor(0, 0);
  if (WiFi.status() != WL_CONNECTED) u8g2.print("Wi-Fi...");
  else if (io.state != IO_READY) u8g2.print("Connecting...");
  else { u8g2.print("CID "); u8g2.print(io.cid); }
  for (uint8_t i = 0; i < 3; i++) {
    const uint8_t x = 2 + i * 42, y = 13, w = 38, h = 30;
    const uint8_t tx = x + (w - u8g2.getStrWidth(LABELS[i])) / 2;
    if (states[i] == '1') {
      u8g2.drawRBox(x, y, w, h, 3);
      u8g2.setDrawColor(0);
      u8g2.drawStr(tx, y + 6, LABELS[i]);
      u8g2.drawStr(x + 13, y + 18, "ON");
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawRFrame(x, y, w, h, 3);
      u8g2.drawStr(tx, y + 6, LABELS[i]);
      u8g2.drawStr(x + 10, y + 18, "off");
    }
  }
  u8g2.setCursor(0, 53);
  u8g2.print(lastChange[0] ? lastChange : "remocon.kr");
}

void drawInfo() {
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.setCursor(0, 0);
  u8g2.print("CID  "); u8g2.print(io.state == IO_READY ? io.cid : "-");
  u8g2.setCursor(0, 13);
  u8g2.print("IP   "); u8g2.print(WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "-");
  u8g2.setCursor(0, 26);
  u8g2.print("SRV  "); u8g2.print(IO_HOST);
  u8g2.setCursor(0, 39);
  u8g2.print("PORT "); u8g2.print(IO_PORT);
  u8g2.setCursor(0, 53);
  u8g2.print("SW4: back");
}

void drawMessage() {
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 0, "msg");
  u8g2.setFont(u8g2_font_unifont_t_korean2);  // 16 px, Hangul included
  // Up to three lines, broken where the next character would not fit. Each character is measured
  // once: glyph lookups in the large Hangul font are slow.
  const char* p = message;
  for (uint8_t line = 0; line < 3 && *p; line++) {
    char buf[64];
    size_t n = 0;
    uint16_t width = 0;
    while (*p && n < sizeof(buf) - 5) {
      size_t len = 1;
      while ((p[len] & 0xC0) == 0x80) len++;  // one UTF-8 character
      char ch[5] = { 0 };
      memcpy(ch, p, len < 4 ? len : 4);
      width += u8g2.getUTF8Width(ch);
      if (n && width > 128) break;
      memcpy(buf + n, p, len);
      n += len;
      p += len;
    }
    buf[n] = 0;
    u8g2.drawUTF8(0, 12 + line * 17, buf);
  }
}

void show() {
  u8g2.clearBuffer();
  u8g2.setFontPosTop();
  if (messageUntil) drawMessage();
  else if (infoPage) drawInfo();
  else drawStates();
  u8g2.sendBuffer();
}

// ---------------------------------------------------------------- outputs
void setOutput(uint8_t i, char value, const char* from) {
  states[i] = value;
  digitalWrite(pinMap[i], (value == '1') != activeLow[i]);
  snprintf(lastChange, sizeof(lastChange), "%s s%u=%c", from, i + 1, value);
  Serial.println(lastChange);
}

void onReady() {
  Serial.print("onReady cid: ");
  Serial.println(io.cid);
  io.subscribe("#search");  // the web app looks for devices with this
  io.signal("@$name", "Remocon8266:HOME");  // "name:category"
  io.signal("@$ui", "t=switch3.1");
  publishState();
  io.signal("#notify", io.cid);  // tell the apps that are already open
  show();
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (strcmp(tag, "#search") == 0) {
    io.signal("#notify", io.cid);
    return;
  }
  // Use the payload as a string only when it is text that ends with a 0.
  if (type != IOSignal::TEXT || !payload || !size || !memchr(payload, 0, size)) return;
  const char* c = (const char*)payload;
  if (strcmp(tag, "@msg") == 0) {
    strncpy(message, c, sizeof(message) - 1);
    message[sizeof(message) - 1] = 0;
    messageUntil = millis() + 6000;
    show();
    return;
  }
  if (strcmp(tag, "@") != 0) return;

  // s1=1 sets an output, all=1 / all=0 sets all three (device rules). "?" and unknown commands get the state too.
  Serial.print("CMD ");
  Serial.println(c);
  int i = c[0] == 's' ? c[1] - '1' : -1;
  if (i >= 0 && i < 3 && c[2] == '=' && (c[3] == '0' || c[3] == '1') && c[4] == 0) {
    setOutput(i, c[3], "app");
  } else if (strcmp(c, "all=1") == 0 || strcmp(c, "all=0") == 0) {
    for (uint8_t k = 0; k < 3; k++) setOutput(k, c[4], "app");
    snprintf(lastChange, sizeof(lastChange), "app all=%c", c[4]);
  }
  publishState();
  infoPage = false;
  show();
}

void setup() {
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(pinMap[i], OUTPUT);
    digitalWrite(pinMap[i], activeLow[i] ? HIGH : LOW);  // off
  }
  for (uint8_t i = 0; i < 4; i++) {
    buttons[i].attach(BUTTON_PINS[i], BUTTON_PINS[i] == BTN_UP ? INPUT : INPUT_PULLUP);  // GPIO16: external pull-up
    buttons[i].interval(5);
    buttons[i].setPressedState(LOW);
  }

  Serial.begin(115200);
  Serial.println();
  Serial.println("Remocon8266 basic");

  u8g2.begin();
  u8g2.enableUTF8Print();
  show();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);  // the OLED and the buttons work before Wi-Fi connects, so do not wait here

  io.setRxBuffer(200);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(&onReady);
  io.onMessage(&onMessage);
  // io.auth("ID_KEY");  // optional: your own device key ("id.key")
  io.begin(&client, IO_HOST, IO_PORT);
}

bool wasConnected = false;
uint8_t lastIoState = 255;

void loop() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) io.loop();
  if (connected != wasConnected || io.state != lastIoState) {  // the first line follows the connection
    wasConnected = connected;
    lastIoState = io.state;
    show();
  }
  if (messageUntil && (long)(millis() - messageUntil) >= 0) { messageUntil = 0; show(); }

  for (uint8_t i = 0; i < 4; i++) {
    buttons[i].update();
    if (!buttons[i].pressed()) continue;
    messageUntil = 0;
    if (i == 3) {
      infoPage = !infoPage;
    } else {
      char label[4] = { 'S', 'W', char('1' + i), 0 };
      setOutput(i, states[i] == '1' ? '0' : '1', label);
      infoPage = false;
      publishState();
    }
    show();
  }
}
