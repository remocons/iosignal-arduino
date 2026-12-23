// odroid-go-remocon, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../odroid-go-remocon.ino. README.md lists the differences.

/*
 *  IOSignal device example: ODROID-GO remocon (a handheld remote for the devices around it)
 *
 *  ODROID-GO: ESP32 (16 MB flash, 4 MB PSRAM), 320x240 ILI9341 display, game buttons.
 *  The board sends #search, the way the web app does, and lists every device that answers with
 *  #notify (the devices on the same router). It reads each device's $name (name:category), $ui
 *  (official type, buttons) and $state, and controls it from the buttons:
 *    List:    up/down move, left/right category tab, A opens, MENU searches again.
 *    Device:  up/down choose a control, A presses it (switch, button), left/right change a value
 *             (slider, options; held down it repeats), B back to the list.
 *    START changes the display brightness.
 *  Controls come from the official type (t=, a table in this sketch), else the b= buttons or the
 *  old button list. A device's $view (or its type's default picture) is drawn on the left.
 *  The board is a card in the web app too: its "scan" button searches again.
 *
 *  Board: ODROID ESP32, Partition Scheme: Minimal SPIFFS or No OTA (the Hangul font makes the
 *  program larger than the default 1.2 MB). Library: LovyanGFX.
 *
 *  Wi-Fi: upload, then set it over USB on https://arduino.iosignal.net/wifi/ (the board keeps it),
 *  or put it in _secrets.h next to this sketch.
 *
 *  [kr] #search로 같은 공유기의 장치를 찾아 분류 탭별 목록으로 보여 주고, ODROID-GO 버튼으로 골라
 *       켜고 끄고 값을 바꿉니다. 공식 타입은 그 타입의 조작(스위치, 슬라이더, 버튼)과 그림을,
 *       예전 장치는 버튼 목록을 보여 줍니다.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <LovyanGFX.hpp>
#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <IOSignalUi.h>
#include <IOSignalBinding.h>   // stateValue(), forEachPair()
#include <string.h>

struct Device;   // the Arduino builder puts function prototypes above the first function
struct Control;
struct Axis;

// Wi-Fi values can go in _secrets.h next to this sketch, which keeps them out of version control.
// Leave the placeholders to use the Wi-Fi set over USB.
#if __has_include("_secrets.h")
#include "_secrets.h"
#endif
#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "WIFI_SSID"
#define SECRET_WIFI_PASS "WIFI_PASS"
#endif

#define SERVER_URL "io.iosignal.net"
#define SERVER_PORT 55488

#define RX_BUFFER 8192     // the server sends nothing larger; long states (bayo.tv sends the video details)
#define MAX_DEVICES 24
#define MAX_TABS 8
#define MAX_CONTROLS 16
#define LIST_ROWS 8
#define CONTROL_ROWS 8
#define W 320
#define H 240

// ---------------------------------------------------------------- ODROID-GO hardware
// Display: ILI9341 on VSPI (SCK 18, MOSI 23, MISO 19, DC 21, CS 5, no reset pin), backlight 14.
// The panel is set here, not with LGFX_AUTODETECT: detecting other boards changes GPIO33 (B).
class OdroidGoLcd : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
public:
  OdroidGoLcd() {
    auto b = bus.config();
    b.spi_host = VSPI_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.spi_3wire = true;
    b.pin_sclk = 18; b.pin_mosi = 23; b.pin_miso = 19; b.pin_dc = 21;
    bus.config(b);
    panel.setBus(&bus);
    auto p = panel.config();
    p.pin_cs = 5; p.pin_rst = -1; p.pin_busy = -1;
    p.bus_shared = true;  // the microSD card (CS 22) is on the same bus
    panel.config(p);
    auto l = light.config();
    l.pin_bl = 14; l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};

// Buttons (LOW when pressed) and the joystick, read as analog: about 4095 at up/left,
// about 1800 at down/right, near 0 in the middle.
enum Key : uint8_t { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_MENU, K_VOLUME, K_SELECT, K_START, KEY_COUNT };
static const int8_t KEY_PIN[] = { -1, -1, -1, -1, 32, 33, 13, 0, 27, 39 };
#define JOY_X 34
#define JOY_Y 35
#define BATTERY 36      // battery voltage through a 1/2 divider
#define SPEAKER_EN 25   // speaker amplifier, kept off

OdroidGoLcd lcd;
LGFX_Sprite canvas(&lcd);

IOSignalConfig config;
WiFiClient client;
IOSignal io;
// $name, the device name and its app tab ("name:category"): board setting 'name'.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "ODROID-GO Remocon:HOME");

// ---------------------------------------------------------------- colors
static const uint16_t C_BG = 0x0000, C_TEXT = 0xFFFF, C_DIM = 0x8410, C_LINE = 0x31A6,
                      C_ACCENT = 0x05D3, C_SEL = 0x1A4B, C_WARN = 0xFC60, C_OFF = 0x4208;

// ---------------------------------------------------------------- official types
// One control per line: kind|label|key|...
//   S|label|key|cmdOn|cmdOff      switch, on when the key's state is 1/on/true
//   L|label|key|cmd|min|max|step|fallback  slider ({v} in cmd is the value); without its key in
//                                          the state it shows the fallback key (iris.2)
//   B|label|cmd                   button
//   O|label|key|cmd|label:value,… options (key may be empty)
//   V|label|key|unit              value, read only
// The same controls as the web app (https://docs.iosignal.net/docs/devices/types); colors are
// given as options.
struct TypeSpec { const char* name; const char* view; const char* controls; };
static const TypeSpec TYPES[] = {
  { "light.1", "bulb on=on",
    "S|전원|on|on|off\nB|토글|toggle" },
  { "dimmer.1", "bulb on=on level=level",
    "S|전원|on|on|off\nL|밝기|level|level={v}|0|100|5\nO|빠른 설정|level|level={v}|25%:25,50%:50,100%:100" },
  { "rgb-light.1", "bulb on=on level=level color=color",
    "S|전원|on|on|off\nL|밝기|level|level={v}|0|100|5\n"
    "O|색상|color|color={v}|빨강:#ff0000,주황:#ff6000,노랑:#ffc000,초록:#00ff00,하늘:#00c0ff,파랑:#0000ff,보라:#a000ff,흰색:#ffffff" },
  { "fan.1", "fan on=on speed=speed",
    "S|전원|on|on|off\nL|풍량|speed|speed={v}|1|10|1\nS|회전|swing|swing=1|swing=0" },
  { "relay1.1", "relays r1",
    "S|릴레이|r1|r1=1|r1=0" },
  { "relay4.1", "relays r1 r2 r3 r4",
    "S|1번|r1|r1=1|r1=0\nS|2번|r2|r2=1|r2=0\nS|3번|r3|r3=1|r3=0\nS|4번|r4|r4=1|r4=0\nB|모두 켜기|all=1\nB|모두 끄기|all=0" },
  { "switch2.1", "relays s1 s2",
    "S|1번|s1|s1=1|s1=0\nS|2번|s2|s2=1|s2=0" },
  { "switch3.1", "relays s1 s2 s3",
    "S|1번|s1|s1=1|s1=0\nS|2번|s2|s2=1|s2=0\nS|3번|s3|s3=1|s3=0" },
  { "switch4.1", "relays s1 s2 s3 s4",
    "S|1번|s1|s1=1|s1=0\nS|2번|s2|s2=1|s2=0\nS|3번|s3|s3=1|s3=0\nS|4번|s4|s4=1|s4=0" },
  { "switch8.1", "relays s1 s2 s3 s4 s5 s6 s7 s8",
    "S|1번|s1|s1=1|s1=0\nS|2번|s2|s2=1|s2=0\nS|3번|s3|s3=1|s3=0\nS|4번|s4|s4=1|s4=0\n"
    "S|5번|s5|s5=1|s5=0\nS|6번|s6|s6=1|s6=0\nS|7번|s7|s7=1|s7=0\nS|8번|s8|s8=1|s8=0" },
  { "thermo-hygrometer.1", "thermo temp=temp hum=hum",
    "V|온도|temp|°C\nV|습도|hum|%" },
  { "media-remote.1", "",
    "O|재생||{v}|이전:prev,재생/정지:playToggle,다음:next\nO|방향||{v}|위:up,왼쪽:left,확인:ok,오른쪽:right,아래:down\nV|현재 상태|_|" },
  { "iris.1", "",
    "S|전체|on|on|off\n"
    "O|빠른 색상|color|color={v}|빨강:#ff0000,주황:#ff6000,노랑:#ffc000,초록:#00ff00,하늘:#00c0ff,파랑:#0000ff,보라:#a000ff,흰색:#ffffff\n"
    "S|LED 1|s1|s1=1|s1=0\nL|LED 1 밝기|b1|b1={v}|0|100|5\nS|LED 2|s2|s2=1|s2=0\nL|LED 2 밝기|b2|b2={v}|0|100|5\n"
    "S|LED 3|s3|s3=1|s3=0\nL|LED 3 밝기|b3|b3={v}|0|100|5\nS|LED 4|s4|s4=1|s4=0\nL|LED 4 밝기|b4|b4={v}|0|100|5" },
  { "iris.2", "",
    "L|전체 색상|h|h={v}|0|359|15\nL|전체 밝기|b|b={v}|0|100|5\n"
    "L|LED 1 색상|h1|h1={v}|0|359|15|h\nL|LED 1 밝기|b1|b1={v}|0|100|5|b\nL|LED 2 색상|h2|h2={v}|0|359|15|h\nL|LED 2 밝기|b2|b2={v}|0|100|5|b\n"
    "L|LED 3 색상|h3|h3={v}|0|359|15|h\nL|LED 3 밝기|b3|b3={v}|0|100|5|b\nL|LED 4 색상|h4|h4={v}|0|359|15|h\nL|LED 4 밝기|b4|b4={v}|0|100|5|b" },
  { "camera.1", "",
    "S|전송|on|on|off\nO|간격|interval|interval={v}|0.1초:100,0.2초:200,0.5초:500,1초:1000,2초:2000,5초:5000" },
  { "camera-session.1", "",
    "S|전송|on|on|off\nO|간격|interval|interval={v}|0.1초:100,0.2초:200,0.5초:500,1초:1000,2초:2000,5초:5000" },
};

const TypeSpec* findType(const char* name) {
  for (const TypeSpec& t : TYPES)
    if (strcmp(t.name, name) == 0) return &t;
  return nullptr;
}

// ---------------------------------------------------------------- devices
struct Device {
  char cid[MAX_CID_LEN + 1];
  char name[72];      // the whole $name, "name:category"
  char ui[136];       // $ui as sent
  char state[200];    // its $state
  char view[160];     // its $view (v=1), JSON
  bool gone;          // $state "close": the device left
};
Device devices[MAX_DEVICES];
uint8_t count = 0;

char tabs[MAX_TABS][32];   // tab 0: all, then the categories in the order found ("" is 미분류)
uint8_t tabCount = 1, tab = 0;
uint8_t visible[MAX_DEVICES], visibleCount = 0;
uint8_t selected = 0, top = 0;      // in visible[]

enum Screen { LIST, DEVICE };
Screen screen = LIST;
int8_t openIndex = -1;              // devices[] index of the open device

unsigned long searchedAt = 0;
unsigned long sentAt = 0;           // a command waits for the device's $state
bool dirty = true;

int indexOf(const char* cid) {
  for (uint8_t i = 0; i < count; i++)
    if (strcmp(devices[i].cid, cid) == 0) return i;
  return -1;
}

void categoryText(const Device& d, char* out, size_t n) { iosignal::categoryOf(d.name, out, n); }

void watch(const char* cid, const char* part, bool on) {
  char tag[MAX_CID_LEN + 10];
  snprintf(tag, sizeof(tag), "%s@$%s", cid, part);
  if (on) io.subscribe(tag);
  else io.unsubscribe(tag);
}

// One key of an extended $ui ("t=iris.2;p=1;v=1;b=on,off"), or "".
void uiValue(const char* ui, const char* key, char* out, size_t n) {
  out[0] = 0;
  if (!iosignal::isExtendedUi(ui)) return;
  while (*ui == ' ') ui++;
  iosignal::stateValue(ui, key, out, n);
}

void rebuildTabs() {
  tabCount = 1;
  for (uint8_t i = 0; i < count; i++) {
    char cat[32];
    categoryText(devices[i], cat, sizeof(cat));
    bool known = false;
    for (uint8_t t = 1; t < tabCount; t++)
      if (strcmp(tabs[t], cat) == 0) known = true;
    if (!known && tabCount < MAX_TABS) strcpy(tabs[tabCount++], cat);
  }
  if (tab >= tabCount) tab = 0;
  visibleCount = 0;
  for (uint8_t i = 0; i < count; i++) {
    char cat[32];
    categoryText(devices[i], cat, sizeof(cat));
    if (tab == 0 || strcmp(tabs[tab], cat) == 0) visible[visibleCount++] = i;
  }
  if (selected >= visibleCount) selected = visibleCount ? visibleCount - 1 : 0;
  if (selected < top) top = selected;
  if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
}

// ---------------------------------------------------------------- this board as a device
void sendInfo() {
  char name[64];
  iosignal::formatNameSetting(name, sizeof(name), nameSetting.value(), "ODROID-GO Remocon");
  io.signal("@$name", name);
  io.signal("@$ui", "scan");  // the card's button: search again
}

void publishState() {
  if (io.state != IO_READY) return;
  char text[48];
  snprintf(text, sizeof(text), "devices=%u;open=%s", count, openIndex >= 0 ? devices[openIndex].cid : "-");
  io.signal("@$state", text);
}

// Forget the list and ask again: every device on the router answers with #notify.
void search() {
  if (io.state != IO_READY) return;
  io.unsubscribe();  // all tags, then the ones this sketch always needs
  io.subscribe("#search");
  io.subscribe("#notify");
  count = selected = top = 0;
  tab = 0;
  openIndex = -1;
  screen = LIST;
  rebuildTabs();
  searchedAt = millis();
  io.signal("#search");
  Serial.println("SEARCH");
  publishState();
  dirty = true;
}

// ---------------------------------------------------------------- controls of the open device
enum Kind : uint8_t { K_SWITCH, K_SLIDER, K_BUTTON, K_OPTIONS, K_VALUE };
struct Control {
  Kind kind;
  char label[40];
  char key[16];
  char cmd[40];       // switch: on command; slider, options: template; button: the command
  char cmdOff[24];
  char fallback[8];   // slider: the state key to read when key is not in the state
  int min, max, step;
  char options[200];  // label:value,…
  uint8_t option;     // chosen option
  int value;          // slider value while it is being changed
  bool changing;      // slider changed, not sent yet
  unsigned long changedAt;
};
Control controls[MAX_CONTROLS];
uint8_t controlCount = 0, controlSel = 0, controlTop = 0;

// Field i of a "|" line into out.
void field(const char* line, size_t lineLen, int i, char* out, size_t n) {
  const char* p = line;
  const char* end = line + lineLen;
  while (i-- > 0) {
    const char* bar = (const char*)memchr(p, '|', end - p);
    if (!bar) { out[0] = 0; return; }
    p = bar + 1;
  }
  const char* bar = (const char*)memchr(p, '|', end - p);
  size_t m = (bar ? bar : end) - p;
  if (m >= n) m = n - 1;
  memcpy(out, p, m);
  out[m] = 0;
}

void addButton(const char* cmd, size_t len) {
  while (len && *cmd == ' ') { cmd++; len--; }
  while (len && cmd[len - 1] == ' ') len--;
  if (!len || controlCount >= MAX_CONTROLS) return;
  Control& c = controls[controlCount++];
  memset(&c, 0, sizeof(c));
  c.kind = K_BUTTON;
  size_t m = len < sizeof(c.cmd) - 1 ? len : sizeof(c.cmd) - 1;
  memcpy(c.cmd, cmd, m);
  strcpy(c.label, c.cmd);
}

void addButtons(const char* list) {
  const char* p = list;
  while (*p) {
    const char* comma = strchr(p, ',');
    addButton(p, comma ? (size_t)(comma - p) : strlen(p));
    if (!comma) break;
    p = comma + 1;
  }
}

void addTypeControls(const char* spec) {
  const char* p = spec;
  while (*p && controlCount < MAX_CONTROLS) {
    const char* nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    Control& c = controls[controlCount++];
    memset(&c, 0, sizeof(c));
    char kind[4], num[8];
    field(p, len, 0, kind, sizeof(kind));
    field(p, len, 1, c.label, sizeof(c.label));
    switch (kind[0]) {
      case 'S':
        c.kind = K_SWITCH;
        field(p, len, 2, c.key, sizeof(c.key));
        field(p, len, 3, c.cmd, sizeof(c.cmd));
        field(p, len, 4, c.cmdOff, sizeof(c.cmdOff));
        break;
      case 'L':
        c.kind = K_SLIDER;
        field(p, len, 2, c.key, sizeof(c.key));
        field(p, len, 3, c.cmd, sizeof(c.cmd));
        field(p, len, 4, num, sizeof(num)); c.min = atoi(num);
        field(p, len, 5, num, sizeof(num)); c.max = atoi(num);
        field(p, len, 6, num, sizeof(num)); c.step = atoi(num) > 0 ? atoi(num) : 1;
        field(p, len, 7, c.fallback, sizeof(c.fallback));
        break;
      case 'B':
        c.kind = K_BUTTON;
        field(p, len, 2, c.cmd, sizeof(c.cmd));
        break;
      case 'O':
        c.kind = K_OPTIONS;
        field(p, len, 2, c.key, sizeof(c.key));
        field(p, len, 3, c.cmd, sizeof(c.cmd));
        field(p, len, 4, c.options, sizeof(c.options));
        break;
      default:
        c.kind = K_VALUE;
        field(p, len, 2, c.key, sizeof(c.key));
        field(p, len, 3, c.cmd, sizeof(c.cmd));  // the unit
    }
    if (!nl) break;
    p = nl + 1;
  }
}

// Screen choice (device rules): type → b buttons → old button list → none. Own panels (p=1)
// are not read here, so such a device shows its type or its b buttons.
void buildControls(const Device& d) {
  controlCount = controlSel = controlTop = 0;
  char type[32], buttons[136];
  if (iosignal::isExtendedUi(d.ui)) {
    uiValue(d.ui, "t", type, sizeof(type));
    uiValue(d.ui, "b", buttons, sizeof(buttons));
    const TypeSpec* spec = type[0] ? findType(type) : nullptr;
    if (spec) addTypeControls(spec->controls);
    else if (buttons[0]) addButtons(buttons);
  } else {
    addButtons(d.ui);
  }
}

bool isOn(const char* v) {
  return strcmp(v, "1") == 0 || strcasecmp(v, "on") == 0 || strcasecmp(v, "true") == 0;
}

bool stateOf(const char* key, char* out, size_t n) {
  out[0] = 0;
  if (openIndex < 0 || !key[0]) return false;
  return iosignal::stateValue(devices[openIndex].state, key, out, n);
}

// The state value of a control. A device may leave out a key that has the same value as the
// fallback one: iris.2 sends on=1;h=30;b=50 when its four LEDs are alike.
bool controlValue(const Control& c, char* out, size_t n) {
  return stateOf(c.key, out, n) || stateOf(c.fallback, out, n);
}

// Option i of "label:value,…" into label and value. Returns how many options there are.
int option(const char* options, int i, char* label, size_t ln, char* value, size_t vn) {
  int n = 0;
  const char* p = options;
  label[0] = value[0] = 0;
  while (*p) {
    const char* comma = strchr(p, ',');
    size_t len = comma ? (size_t)(comma - p) : strlen(p);
    if (n == i) {
      const char* colon = (const char*)memchr(p, ':', len);
      size_t a = colon ? (size_t)(colon - p) : len;
      size_t b = colon ? len - a - 1 : len;
      memcpy(label, p, a < ln - 1 ? a : ln - 1); label[a < ln - 1 ? a : ln - 1] = 0;
      memcpy(value, colon ? colon + 1 : p, b < vn - 1 ? b : vn - 1); value[b < vn - 1 ? b : vn - 1] = 0;
    }
    n++;
    if (!comma) break;
    p = comma + 1;
  }
  return n;
}

void render(const char* tmpl, const char* value, char* out, size_t n) {
  size_t o = 0;
  for (const char* p = tmpl; *p && o < n - 1; p++) {
    if (p[0] == '{' && p[1] == 'v' && p[2] == '}') {
      for (const char* v = value; *v && o < n - 1; v++) out[o++] = *v;
      p += 2;
    } else out[o++] = *p;
  }
  out[o] = 0;
}

void sendCommand(const char* cmd) {
  if (openIndex < 0 || !cmd[0] || io.state != IO_READY) return;
  char tag[MAX_CID_LEN + 2];
  snprintf(tag, sizeof(tag), "%s@", devices[openIndex].cid);
  io.signal(tag, cmd);
  sentAt = millis();
  Serial.print("SEND ");
  Serial.print(tag);
  Serial.print(' ');
  Serial.println(cmd);
  dirty = true;
}

void sendSlider(Control& c) {
  char v[12], cmd[64];
  snprintf(v, sizeof(v), "%d", c.value);
  render(c.cmd, v, cmd, sizeof(cmd));
  c.changing = false;
  sendCommand(cmd);
}

void press(Control& c) {
  char v[24], label[24], cmd[64];
  switch (c.kind) {
    case K_SWITCH:
      controlValue(c, v, sizeof(v));
      sendCommand(isOn(v) ? c.cmdOff : c.cmd);
      break;
    case K_BUTTON:
      sendCommand(c.cmd);
      break;
    case K_OPTIONS:
      option(c.options, c.option, label, sizeof(label), v, sizeof(v));
      render(c.cmd, v, cmd, sizeof(cmd));
      sendCommand(cmd);
      break;
    case K_SLIDER:
      if (!c.changing) {  // A on a slider: send the value shown
        controlValue(c, v, sizeof(v));
        c.value = v[0] ? atoi(v) : c.min;
      }
      sendSlider(c);
      break;
    default:
      break;
  }
  dirty = true;
}

// Left and right on a control: change a slider or an option.
void adjust(Control& c, int dir) {
  if (c.kind == K_SLIDER) {
    if (!c.changing) {
      char v[12];
      controlValue(c, v, sizeof(v));
      c.value = v[0] ? atoi(v) : c.min;
    }
    c.value += dir * c.step;
    if (c.value < c.min) c.value = c.min;
    if (c.value > c.max) c.value = c.max;
    c.changing = true;
    c.changedAt = millis();  // sent when the button rests (loop)
  } else if (c.kind == K_OPTIONS) {
    char label[24], v[24];
    int n = option(c.options, 0, label, sizeof(label), v, sizeof(v));
    c.option = (c.option + n + dir) % n;
  } else return;
  dirty = true;
}

// ---------------------------------------------------------------- moving around
void openDevice(uint8_t index) {
  if (openIndex >= 0) {
    watch(devices[openIndex].cid, "view", false);
  }
  openIndex = index;
  Device& d = devices[index];
  d.view[0] = 0;
  char v[4];
  uiValue(d.ui, "v", v, sizeof(v));
  if (strcmp(v, "1") == 0) watch(d.cid, "view", true);  // kept by the server: arrives at once
  buildControls(d);
  sentAt = 0;
  screen = DEVICE;
  publishState();
  dirty = true;
}

void closeDevice() {
  if (openIndex >= 0) watch(devices[openIndex].cid, "view", false);
  openIndex = -1;
  screen = LIST;
  publishState();
  dirty = true;
}

void moveList(int step) {
  if (!visibleCount) return;
  selected = (selected + visibleCount + step) % visibleCount;
  if (selected < top) top = selected;
  if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
  dirty = true;
}

void moveControl(int step) {
  if (!controlCount) return;
  controlSel = (controlSel + controlCount + step) % controlCount;
  if (controlSel < controlTop) controlTop = controlSel;
  if (controlSel >= controlTop + CONTROL_ROWS) controlTop = controlSel - CONTROL_ROWS + 1;
  dirty = true;
}

// ---------------------------------------------------------------- drawing helpers
// Draws text from x, cut at the last whole UTF-8 character that fits maxWidth.
void drawFit(int x, int y, const char* text, int maxWidth) {
  char buf[96];
  size_t n = strlen(text);
  if (n >= sizeof(buf)) n = sizeof(buf) - 1;
  memcpy(buf, text, n);
  buf[n] = 0;
  while (n && canvas.textWidth(buf) > maxWidth) {
    do n--; while (n && (buf[n] & 0xC0) == 0x80);  // back to a character start
    buf[n] = 0;
  }
  canvas.drawString(buf, x, y);
}

uint16_t parseColor(const char* hex, uint16_t fallback) {
  if (!hex || hex[0] != '#' || strlen(hex) != 7) return fallback;
  for (int i = 1; i < 7; i++) if (!isxdigit((unsigned char)hex[i])) return fallback;
  long v = strtol(hex + 1, nullptr, 16);
  return canvas.color565((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

// A string field of a small JSON object ({"kind":"bulb","on":"s1"}), or "".
void jsonString(const char* json, const char* key, char* out, size_t n) {
  out[0] = 0;
  char pat[24];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char* p = strstr(json, pat);
  if (!p) return;
  p = strchr(p + strlen(pat), ':');
  if (!p) return;
  while (*++p == ' ') {}
  if (*p != '"') return;
  const char* end = strchr(++p, '"');
  size_t m = end ? (size_t)(end - p) : 0;
  if (m >= n) m = n - 1;
  memcpy(out, p, m);
  out[m] = 0;
}

// The picture of the open device: its $view (v=1), else its type's default, as
// "kind key=name …" (type table) or JSON ($view).
void drawView(int x, int y, int w, int h) {
  const Device& d = devices[openIndex];
  char kind[12] = "", a[16], b[16], c[16], v[24];
  bool json = d.view[0] == '{';
  const TypeSpec* spec = nullptr;
  if (!json) {
    char type[32];
    uiValue(d.ui, "t", type, sizeof(type));
    spec = type[0] ? findType(type) : nullptr;
    if (!spec || !spec->view[0]) {  // no picture: the state as key=value lines
      canvas.setTextColor(C_DIM);
      int line = 0;
      if (!strchr(d.state, '=')) { drawFit(x, y, d.state[0] ? d.state : "...", w); return; }
      iosignal::forEachPair(d.state, [&](const char* k, size_t kl, const char* val, size_t vl) {
        if (line > 8) return;
        char row[48];
        snprintf(row, sizeof(row), "%.*s %.*s", (int)kl, k, (int)vl, val);
        drawFit(x, y + line++ * 17, row, w);
      });
      return;
    }
    sscanf(spec->view, "%11s", kind);
  } else {
    jsonString(d.view, "kind", kind, sizeof(kind));
  }
  // The state key a picture reads: from $view JSON, the type's "name=key", or the default.
  auto keyOf = [&](const char* name, const char* fallback, char* out, size_t n) {
    if (json) jsonString(d.view, name, out, n);
    else {
      char pat[16];
      snprintf(pat, sizeof(pat), " %s=", name);
      const char* p = strstr(spec->view, pat);
      out[0] = 0;
      if (p) sscanf(p + strlen(pat), "%15s", out);
    }
    if (!out[0]) snprintf(out, n, "%s", fallback);
  };
  const int cx = x + w / 2, cy = y + h / 2 - 10;
  if (strcmp(kind, "bulb") == 0) {
    keyOf("on", "on", a, sizeof(a)); keyOf("level", "level", b, sizeof(b)); keyOf("color", "color", c, sizeof(c));
    stateOf(a, v, sizeof(v)); bool on = isOn(v);
    stateOf(b, v, sizeof(v)); int level = v[0] ? constrain(atoi(v), 0, 100) : 100;
    stateOf(c, v, sizeof(v)); uint16_t col = parseColor(v, 0xFFE0);
    int r = 32;
    if (on) {
      for (int g = 3; g > 0; g--) canvas.fillCircle(cx, cy, r + g * 4 * level / 100, canvas.color565(30 * g, 30 * g, 0));
      canvas.fillCircle(cx, cy, r, col);
    } else canvas.drawCircle(cx, cy, r, C_DIM);
    canvas.fillRect(cx - 11, cy + r - 2, 22, 12, C_DIM);
    canvas.setTextColor(on ? C_TEXT : C_DIM);
    snprintf(v, sizeof(v), on ? "%d%%" : "OFF", level);
    canvas.setTextDatum(top_center); canvas.drawString(v, cx, y + h - 18); canvas.setTextDatum(top_left);
  } else if (strcmp(kind, "fan") == 0) {
    keyOf("on", "on", a, sizeof(a)); keyOf("speed", "speed", b, sizeof(b));
    stateOf(a, v, sizeof(v)); bool on = isOn(v);
    stateOf(b, v, sizeof(v)); int speed = v[0] ? constrain(atoi(v), 0, 10) : 0;
    float turn = on ? millis() / 1000.0f * (1 + speed) : 0;
    for (int i = 0; i < 3; i++) {
      float t = turn + i * 2.094f;
      canvas.fillTriangle(cx, cy, cx + cosf(t) * 38, cy + sinf(t) * 38, cx + cosf(t + 0.6f) * 35, cy + sinf(t + 0.6f) * 35,
                          on ? C_ACCENT : C_OFF);
    }
    canvas.fillCircle(cx, cy, 6, C_TEXT);
    canvas.setTextColor(on ? C_TEXT : C_DIM);
    snprintf(v, sizeof(v), on ? "%d단" : "OFF", speed);
    canvas.setTextDatum(top_center); canvas.drawString(v, cx, y + h - 18); canvas.setTextDatum(top_left);
  } else if (strcmp(kind, "relays") == 0) {
    char keys[16][16];
    int n = 0;
    if (json) {
      const char* p = strstr(d.view, "\"keys\"");
      const char* end = p ? strchr(p, ']') : nullptr;
      while (p && end && n < 16 && (p = strchr(p + 1, '"')) && p < end) {
        const char* q = strchr(++p, '"');
        if (!q || q > end) break;
        snprintf(keys[n++], 16, "%.*s", (int)(q - p), p);
        p = q;
      }
      // "keys" itself was matched first: drop it
      if (n && strcmp(keys[0], "keys") == 0) { for (int i = 1; i < n; i++) strcpy(keys[i - 1], keys[i]); n--; }
    } else {
      const char* p = spec->view + strlen(kind);
      while (n < 16 && sscanf(p, " %15s", keys[n]) == 1) { p = strstr(p, keys[n]) + strlen(keys[n]); n++; }
    }
    if (!n) iosignal::forEachPair(d.state, [&](const char* k, size_t kl, const char*, size_t) {
      if (n < 16) snprintf(keys[n++], 16, "%.*s", (int)kl, k);
    });
    const int cols = n > 3 ? 3 : (n ? n : 1), cell = w / cols;
    for (int i = 0; i < n; i++) {
      int px = x + (i % cols) * cell + cell / 2, py = y + 16 + (i / cols) * 40;
      stateOf(keys[i], v, sizeof(v));
      bool on = isOn(v);
      if (on) canvas.fillCircle(px, py, 12, C_ACCENT); else canvas.drawCircle(px, py, 12, C_DIM);
      canvas.setTextColor(C_DIM);
      canvas.setTextDatum(top_center); canvas.drawString(keys[i], px, py + 14); canvas.setTextDatum(top_left);
    }
  } else if (strcmp(kind, "thermo") == 0) {
    keyOf("temp", "temp", a, sizeof(a)); keyOf("hum", "hum", b, sizeof(b));
    canvas.setTextColor(C_TEXT);
    canvas.setTextSize(2);
    stateOf(a, v, sizeof(v)); strncat(v, v[0] ? "°" : "-", sizeof(v) - strlen(v) - 1);
    drawFit(x + 4, y + 14, v, w - 4);
    stateOf(b, v, sizeof(v)); strncat(v, v[0] ? "%" : "-", sizeof(v) - strlen(v) - 1);
    drawFit(x + 4, y + 64, v, w - 4);
    canvas.setTextSize(1);
  } else if (strcmp(kind, "blind") == 0) {
    keyOf("position", "position", a, sizeof(a));
    stateOf(a, v, sizeof(v));
    int pos = v[0] ? constrain(atoi(v), 0, 100) : 0;
    int bh = (h - 30) * (100 - pos) / 100;
    canvas.drawRect(x + 10, y + 4, w - 20, h - 30, C_DIM);
    for (int yy = 0; yy < bh; yy += 5) canvas.drawFastHLine(x + 11, y + 5 + yy, w - 22, C_TEXT);
    snprintf(v, sizeof(v), "%d%%", pos);
    canvas.setTextColor(C_TEXT);
    canvas.setTextDatum(top_center); canvas.drawString(v, cx, y + h - 18); canvas.setTextDatum(top_left);
  } else if (strcmp(kind, "text") == 0) {
    keyOf("key", "", a, sizeof(a));
    char t[64];
    if (a[0]) stateOf(a, t, sizeof(t)); else snprintf(t, sizeof(t), "%s", d.state);
    canvas.setTextColor(C_TEXT);
    drawFit(x, y + 20, t[0] ? t : "...", w);
  }
  // an unknown kind draws nothing (device rules)
}

// ---------------------------------------------------------------- screens
void drawHeader(const char* title) {
  canvas.fillRect(0, 0, W, 20, C_SEL);
  canvas.setTextColor(C_TEXT);
  drawFit(4, 3, title, 200);
  canvas.setTextColor(C_DIM);
  char right[32];
  // Battery voltage through the 1/2 divider; on USB without a battery it reads near 0.
  int mv = analogReadMilliVolts(BATTERY) * 2;
  if (mv > 2500) snprintf(right, sizeof(right), "%s %d.%dV", io.cid, mv / 1000, mv / 100 % 10);
  else snprintf(right, sizeof(right), "%s", io.cid);
  canvas.setTextDatum(top_right);
  canvas.drawString(right, W - 4, 3);
  canvas.setTextDatum(top_left);
}

void drawHelp(const char* text) {
  canvas.fillRect(0, H - 18, W, 18, C_SEL);
  canvas.setTextColor(C_DIM);
  drawFit(4, H - 16, text, W - 8);
}

void drawList() {
  char text[48];
  snprintf(text, sizeof(text), "장치 %u", count);
  drawHeader(text);
  // tabs
  int x = 2;
  for (uint8_t t = 0; t < tabCount && x < W - 4; t++) {
    const char* label = t == 0 ? "전체" : (tabs[t][0] ? tabs[t] : "미분류");
    int w = canvas.textWidth(label) + 10;
    if (w > 96) w = 96;
    if (t == tab) canvas.fillRoundRect(x, 23, w, 18, 4, C_ACCENT);
    canvas.setTextColor(t == tab ? C_BG : C_DIM);
    drawFit(x + 5, 25, label, w - 8);
    x += w + 4;
  }
  canvas.drawFastHLine(0, 43, W, C_LINE);
  drawHelp("A 열기  ←→ 분류  MENU 다시 찾기  START 밝기");
  if (!visibleCount) {
    canvas.setTextColor(C_DIM);
    canvas.drawString(millis() - searchedAt < 3000 ? "찾는 중..." : "답한 장치가 없습니다", 10, 60);
    canvas.drawString("MENU: 다시 찾기", 10, 84);
    return;
  }
  for (uint8_t row = 0; row < LIST_ROWS && top + row < visibleCount; row++) {
    const Device& d = devices[visible[top + row]];
    const int y = 45 + row * 22;
    const bool sel = top + row == selected;
    if (sel) canvas.fillRect(0, y, W, 22, C_SEL);
    char name[48];
    iosignal::nameOf(d.name, name, sizeof(name));
    canvas.setTextColor(d.gone ? C_DIM : C_TEXT);
    drawFit(6, y + 4, name[0] ? name : d.cid, 170);
    canvas.setTextColor(d.gone ? C_WARN : C_DIM);
    drawFit(182, y + 4, d.gone ? "x 끊김" : (d.state[0] ? d.state : ""), 132);
  }
  if (visibleCount > LIST_ROWS) {  // scroll bar
    const int span = LIST_ROWS * 22;
    canvas.fillRect(W - 3, 45 + span * top / visibleCount, 3, span * LIST_ROWS / visibleCount, C_DIM);
  }
}

void drawControls(int x, int y, int w) {
  char v[24], label[24];
  if (!controlCount) {
    canvas.setTextColor(C_DIM);
    canvas.drawString("버튼 없음", x + 6, y + 4);
    return;
  }
  for (uint8_t row = 0; row < CONTROL_ROWS && controlTop + row < controlCount; row++) {
    Control& c = controls[controlTop + row];
    const int yy = y + row * 20;
    const bool sel = controlTop + row == controlSel;
    if (sel) canvas.fillRoundRect(x, yy, w, 19, 4, C_SEL);
    canvas.setTextColor(c.kind == K_VALUE ? C_DIM : C_TEXT);
    drawFit(x + 5, yy + 3, c.label, w / 2 - 8);
    const int vx = x + w / 2 + 4, vw = w / 2 - 8;
    canvas.setTextColor(C_TEXT);
    switch (c.kind) {
      case K_SWITCH: {
        controlValue(c, v, sizeof(v));
        bool on = isOn(v);
        canvas.fillRoundRect(vx, yy + 3, 28, 13, 6, on ? C_ACCENT : C_OFF);
        canvas.fillCircle(on ? vx + 21 : vx + 6, yy + 9, 5, C_TEXT);
        break;
      }
      case K_SLIDER: {
        int val;
        if (c.changing) val = c.value;
        else { controlValue(c, v, sizeof(v)); val = v[0] ? atoi(v) : c.min; }
        int range = c.max > c.min ? c.max - c.min : 1;
        int bw = vw - 34;
        canvas.drawRoundRect(vx, yy + 6, bw, 7, 3, C_DIM);
        canvas.fillRoundRect(vx, yy + 6, bw * constrain(val - c.min, 0, range) / range, 7, 3, c.changing ? C_WARN : C_ACCENT);
        snprintf(v, sizeof(v), "%d", val);
        canvas.drawString(v, vx + bw + 4, yy + 3);
        break;
      }
      case K_OPTIONS:
        option(c.options, c.option, label, sizeof(label), v, sizeof(v));
        snprintf(v, sizeof(v), "< %s >", label);
        drawFit(vx, yy + 3, v, vw);
        break;
      case K_VALUE:
        controlValue(c, v, sizeof(v));
        strncat(v, c.cmd, sizeof(v) - strlen(v) - 1);
        drawFit(vx, yy + 3, v[0] ? v : "-", vw);
        break;
      case K_BUTTON:
        if (strcmp(c.label, c.cmd) != 0) { canvas.setTextColor(C_DIM); drawFit(vx, yy + 3, c.cmd, vw); }
        break;
    }
  }
  if (controlCount > CONTROL_ROWS) {
    const int span = CONTROL_ROWS * 20;
    canvas.fillRect(W - 3, y + span * controlTop / controlCount, 3, span * CONTROL_ROWS / controlCount, C_DIM);
  }
}

void drawDevice() {
  const Device& d = devices[openIndex];
  char name[48], cat[32], line[64];
  iosignal::nameOf(d.name, name, sizeof(name));
  iosignal::categoryOf(d.name, cat, sizeof(cat));
  drawHeader(name[0] ? name : d.cid);
  canvas.setTextColor(C_DIM);
  snprintf(line, sizeof(line), "%s · %s", d.cid, cat[0] ? cat : "미분류");
  drawFit(4, 23, line, 220);
  if (d.gone) { canvas.setTextColor(C_WARN); canvas.drawString("끊김", 270, 23); }
  else if (sentAt) {
    canvas.setTextColor(millis() - sentAt < 3000 ? C_WARN : C_DIM);
    canvas.drawString(millis() - sentAt < 3000 ? "보냄..." : "응답 없음", 245, 23);
  }
  canvas.drawFastHLine(0, 41, W, C_LINE);
  drawView(2, 44, 104, 158);
  canvas.drawFastVLine(108, 44, 158, C_LINE);
  drawControls(111, 43, 205);
  canvas.drawFastHLine(0, 204, W, C_LINE);
  canvas.setTextColor(C_DIM);
  drawFit(4, 206, d.state[0] ? d.state : "...", W - 8);
  drawHelp("A 누르기  ←→ 값 바꾸기  B 목록");
}

void show() {
  canvas.fillSprite(C_BG);
  canvas.setTextDatum(top_left);
  if (!config.connected()) {
    drawHeader("ODROID-GO Remocon");
    canvas.setTextColor(C_TEXT);
    canvas.drawString("Wi-Fi 연결 중...", 10, 50);
    canvas.setTextColor(C_DIM);
    canvas.drawString("설정: arduino.iosignal.net/wifi", 10, 76);
  } else if (io.state != IO_READY) {
    drawHeader("ODROID-GO Remocon");
    canvas.setTextColor(C_TEXT);
    canvas.drawString("서버 접속 중...", 10, 50);
    canvas.setTextColor(C_DIM);
    canvas.drawString(config.host(), 10, 76);
  } else if (screen == LIST || openIndex < 0) drawList();
  else drawDevice();
  canvas.pushSprite(0, 0);
  dirty = false;
}

// ---------------------------------------------------------------- buttons
bool keyDown[KEY_COUNT];
unsigned long keyAt[KEY_COUNT];   // when it went down, then when it last repeated

// One joystick axis: 0 middle, 1 up/left (about 4095), 2 down/right (about 1800).
// Released from up/left, the value falls through the down/right band, so a new reading counts
// only after it has stayed the same for 40 ms.
struct Axis { uint8_t pin, now, seen; unsigned long seenAt; };
Axis axes[2] = { { JOY_Y, 0, 0, 0 }, { JOY_X, 0, 0, 0 } };

uint8_t readAxis(Axis& a) {
  const int v = analogRead(a.pin);
  const uint8_t raw = v > 3000 ? 1 : (v > 1000 ? 2 : 0);
  if (raw != a.seen) { a.seen = raw; a.seenAt = millis(); }
  else if (raw != a.now && millis() - a.seenAt >= 40) a.now = raw;
  return a.now;
}

void readKeys(bool now[KEY_COUNT]) {
  for (uint8_t k = K_A; k < KEY_COUNT; k++) now[k] = digitalRead(KEY_PIN[k]) == LOW;
  const uint8_t y = readAxis(axes[0]), x = readAxis(axes[1]);
  now[K_UP] = y == 1;
  now[K_DOWN] = y == 2;
  now[K_LEFT] = x == 1;
  now[K_RIGHT] = x == 2;
}

uint8_t brightness = 2;
static const uint8_t BRIGHTNESS[] = { 40, 110, 200, 255 };

void onKey(Key k) {
  if (k == K_START) {
    brightness = (brightness + 1) % sizeof(BRIGHTNESS);
    lcd.setBrightness(BRIGHTNESS[brightness]);
    return;
  }
  if (io.state != IO_READY) return;
  if (k == K_MENU) { search(); return; }
  if (screen == LIST) {
    if (k == K_UP) moveList(-1);
    else if (k == K_DOWN) moveList(1);
    else if (k == K_LEFT || k == K_RIGHT) {
      tab = (tab + tabCount + (k == K_LEFT ? -1 : 1)) % tabCount;
      selected = top = 0;
      rebuildTabs();
      dirty = true;
    }
    else if (k == K_A && visibleCount) openDevice(visible[selected]);
    return;
  }
  // DEVICE
  if (k == K_B) { closeDevice(); return; }
  if (!controlCount) return;
  if (k == K_UP) moveControl(-1);
  else if (k == K_DOWN) moveControl(1);
  else if (k == K_LEFT) adjust(controls[controlSel], -1);
  else if (k == K_RIGHT) adjust(controls[controlSel], 1);
  else if (k == K_A) press(controls[controlSel]);
}

// A press acts once; the joystick repeats while held (after 400 ms, every 120 ms).
void pollKeys() {
  bool now[KEY_COUNT];
  readKeys(now);
  const unsigned long t = millis();
  for (uint8_t k = 0; k < KEY_COUNT; k++) {
    if (now[k] && !keyDown[k]) { keyAt[k] = t; onKey((Key)k); }
    else if (now[k] && k <= K_RIGHT && t - keyAt[k] > 400) { keyAt[k] = t - 280; onKey((Key)k); }
    keyDown[k] = now[k];
  }
}

// ---------------------------------------------------------------- IOSignal
void onReady() {
  Serial.print("onReady cid: ");
  Serial.println(io.cid);
  sendInfo();
  search();
  io.signal("#notify", io.cid);
  dirty = true;
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  // A copy with an end: MJSON values (two or more) are a JSON array that is not always terminated.
  static char text[RX_BUFFER];
  size_t n = payload && (type == IOSignal::TEXT || type == IOSignal::MJSON) ? (size < sizeof(text) - 1 ? size : sizeof(text) - 1) : 0;
  memcpy(text, payload, n);
  text[n] = 0;

  if (strcmp(tag, "#search") == 0) { io.signal("#notify", io.cid); return; }
  if (strcmp(tag, "#notify") == 0) {
    if (!text[0] || text[0] == '#' || strcmp(text, io.cid) == 0 || strlen(text) > MAX_CID_LEN) return;
    int i = indexOf(text);
    if (i >= 0) { devices[i].gone = false; dirty = true; return; }
    if (count >= MAX_DEVICES) return;
    Device& d = devices[count++];
    memset(&d, 0, sizeof(d));
    strcpy(d.cid, text);
    watch(d.cid, "name", true);  // kept by the server: they arrive at once
    watch(d.cid, "ui", true);
    watch(d.cid, "state", true);
    Serial.print("FOUND ");
    Serial.println(d.cid);
    rebuildTabs();
    publishState();
    dirty = true;
    return;
  }

  const char* at = strstr(tag, "@$");
  if (at) {
    char cid[MAX_CID_LEN + 1];
    const size_t len = (size_t)(at - tag) < sizeof(cid) ? (size_t)(at - tag) : sizeof(cid) - 1;
    memcpy(cid, tag, len);
    cid[len] = 0;
    int i = indexOf(cid);
    if (i < 0) return;
    Device& d = devices[i];
    if (strcmp(at, "@$name") == 0) {
      strlcpy(d.name, text, sizeof(d.name));
      rebuildTabs();
    } else if (strcmp(at, "@$ui") == 0) {
      strlcpy(d.ui, text, sizeof(d.ui));
      if (i == openIndex) buildControls(d);
    } else if (strcmp(at, "@$view") == 0) {
      strlcpy(d.view, text, sizeof(d.view));
    } else if (strcmp(at, "@$state") == 0) {
      if (strcmp(text, "close") == 0) { d.gone = true; dirty = true; return; }
      d.gone = false;
      // Two or more values come as ["first",{...}]: keep the first one.
      const char* s = text;
      if (type == IOSignal::MJSON && s[0] == '[' && s[1] == '"') {
        s += 2;
        const char* end = strchr(s, '"');
        size_t m = end ? (size_t)(end - s) : strlen(s);
        if (m >= sizeof(d.state)) m = sizeof(d.state) - 1;
        memcpy(d.state, s, m);
        d.state[m] = 0;
      } else strlcpy(d.state, s, sizeof(d.state));
      if (i == openIndex) sentAt = 0;  // the device answered
    }
    dirty = true;
    return;
  }

  if (strcmp(tag, "@") == 0) {  // the card's "scan" button; every command gets the state back
    if (strcmp(text, "scan") == 0) search();
    publishState();
    dirty = true;
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("ODROID-GO remocon");

  pinMode(SPEAKER_EN, OUTPUT);
  digitalWrite(SPEAKER_EN, LOW);  // no hiss from the speaker

  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(BRIGHTNESS[brightness]);
  // Buttons after the display: its setup must not leave them in another mode.
  for (uint8_t k = K_A; k < KEY_COUNT; k++) pinMode(KEY_PIN[k], INPUT_PULLUP);
  pinMode(JOY_X, INPUT_PULLDOWN);
  pinMode(JOY_Y, INPUT_PULLDOWN);

  canvas.setPsram(true);  // 320x240x16 bit = 150 KB, in PSRAM
  canvas.setColorDepth(16);
  if (!canvas.createSprite(W, H)) {
    canvas.setColorDepth(8);
    canvas.createSprite(W, H);
  }
  canvas.setFont(&fonts::efontKR_14);
  show();

  config.begin(Serial, "ODROID-GO Remocon", SECRET_WIFI_SSID, SECRET_WIFI_PASS);
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) { if (io.state == IO_READY) sendInfo(); });
  config.setServer(SERVER_URL, SERVER_PORT);
  config.printServer();
  io.setRxBuffer(RX_BUFFER);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(&onReady);
  io.onMessage(&onMessage);
  if (config.key()) io.auth(config.key());  // a device key set over USB, else anonymous
  io.begin(&client, config.host(), config.port());
}

bool wasConnected = false;
uint8_t lastIoState = 255;
bool searching = false;
unsigned long drawnAt = 0;

void loop() {
  config.loop();  // USB setup requests, Wi-Fi reconnect
  const bool connected = config.connected();
  if (connected) io.loop();
  if (connected != wasConnected || io.state != lastIoState) {
    wasConnected = connected;
    lastIoState = io.state;
    dirty = true;
  }
  const bool nowSearching = millis() - searchedAt < 3000;  // "찾는 중" turns into "답한 장치가 없습니다"
  if (searching != nowSearching) { searching = nowSearching; dirty = true; }

  pollKeys();

  // A slider is sent when its button rests for 300 ms.
  if (screen == DEVICE)
    for (uint8_t i = 0; i < controlCount; i++)
      if (controls[i].changing && millis() - controls[i].changedAt > 300) sendSlider(controls[i]);

  // The device page redraws now and then: the fan turns, "보냄..." turns into "응답 없음".
  const unsigned long period = screen == DEVICE ? 100 : 1000;
  if (dirty || millis() - drawnAt > period) {
    drawnAt = millis();
    show();
  }
}
