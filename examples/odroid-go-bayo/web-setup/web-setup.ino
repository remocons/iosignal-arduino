// odroid-go-bayo, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../odroid-go-bayo.ino. README.md lists the differences.

/*
 *  IOSignal device example: ODROID-GO bayo.tv remote
 *
 *  ODROID-GO: ESP32 (16 MB flash, 4 MB PSRAM), 320x240 ILI9341 display, game buttons.
 *  Finds the bayo.tv screens (https://bayo.tv open in a browser) on the same router with #search,
 *  shows what the chosen screen plays (title, channel, chapter, category, volume) and controls it:
 *    A        play / pause
 *    B        like the video
 *    ←  →     previous / next (a chapter first when the video has chapters)
 *    ↑  ↓     volume up / down (held down it repeats)
 *    VOLUME   mute on/off
 *    SELECT   previous category        START  next category
 *    MENU     screen list (↑↓ choose, A open, MENU search again, START brightness, B back)
 *  Board setting 'channel': a bayo.tv screen channel (the screen page /1/<channel>) instead of the
 *  same router.
 *  The board is a card in the web app too: its "scan" button searches again.
 *
 *  Board: ODROID ESP32, Partition Scheme: Minimal SPIFFS or No OTA (the Hangul font makes the
 *  program larger than the default 1.2 MB). Library: LovyanGFX.
 *
 *  Wi-Fi: upload, then set it over USB on https://arduino.iosignal.net/wifi/ (the board keeps it),
 *  or put it in _secrets.h next to this sketch.
 *
 *  [kr] 같은 공유기의 bayo.tv 화면을 찾아 지금 나오는 영상(제목, 채널, 챕터, 카테고리, 음량)을
 *       보여 주고, ODROID-GO 버튼으로 재생·일시정지, 이전·다음, 음량, 음소거, 좋아요, 카테고리를
 *       바꿉니다.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <LovyanGFX.hpp>
#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <IOSignalUi.h>
#include <string.h>

struct Screen;   // the Arduino builder puts function prototypes above the first function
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

#define RX_BUFFER 8192     // the server sends nothing larger; $categories (the category names) is up to 4 KB
#define MAX_SCREENS 8
#define MAX_OTHERS 24      // devices that answered but are not screens
#define MAX_CATEGORIES 32
#define LIST_ROWS 8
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
#define LED 2           // blue LED: blinks when a command goes out

OdroidGoLcd lcd;
LGFX_Sprite canvas(&lcd);

IOSignalConfig config;
WiFiClient client;
IOSignal io;
// $name, the device name and its app tab ("name:category"): board setting 'name'.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "ODROID-GO TV Remote:HOME");
// A bayo.tv screen channel (letters, digits, _ and -). Empty: the screens on the same router.
IOSignalSetting channelSetting(config, "channel", "bayo.tv channel (empty: same router)", "");

// ---------------------------------------------------------------- colors
static const uint16_t C_BG = 0x0000, C_TEXT = 0xFFFF, C_DIM = 0x8410, C_LINE = 0x31A6,
                      C_ACCENT = 0x05D3, C_SEL = 0x1A4B, C_WARN = 0xFC60, C_RED = 0xF8A6,
                      C_PANEL = 0x10A2, C_YELLOW = 0xFFE0;

// ---------------------------------------------------------------- screens found
struct Screen {
  char cid[MAX_CID_LEN + 1];
  char name[64];
  char state[16];          // playing, paused, buffering, ended, cued, idle
  char title[160];
  char author[64];
  char chapter[96];        // the chapter playing now
  char category[48];       // category id
  int16_t chapterIndex, chapterCount;
  int8_t volume;           // 0..100, -1 not known
  bool muted, favorite, gone;
};

Screen screens[MAX_SCREENS];
uint8_t screenCount = 0;
char others[MAX_OTHERS][MAX_CID_LEN + 1];   // answered #notify, not a bayo.tv screen
uint8_t otherCount = 0;
int8_t current = -1;                         // the screen being controlled
char lastCid[MAX_CID_LEN + 1] = "";          // chosen before a new search
char categoryIds[MAX_CATEGORIES][40], categoryNames[MAX_CATEGORIES][40];
uint8_t categoryCount = 0;

enum View : uint8_t { PLAYER, LIST };
View view = PLAYER;
uint8_t listSel = 0, listTop = 0;
bool dirty = true;
unsigned long searchedAt = 0, goneAt = 0;
char toastText[48] = "";
unsigned long toastAt = 0, sentAt = 0;

char searchTag[48] = "#search", notifyTag[48] = "#notify";

int screenIndex(const char* cid) {
  for (uint8_t i = 0; i < screenCount; i++) if (strcmp(screens[i].cid, cid) == 0) return i;
  return -1;
}
bool isOther(const char* cid) {
  for (uint8_t i = 0; i < otherCount; i++) if (strcmp(others[i], cid) == 0) return true;
  return false;
}

void watch(const char* cid, const char* part, bool on) {
  char tag[MAX_CID_LEN + 16];
  snprintf(tag, sizeof(tag), "%s@$%s", cid, part);
  if (on) io.subscribe(tag);
  else io.unsubscribe(tag);
}

// A screen calls itself "bayo.tv:tv" (or "screen 1:tv" on a channel). The bayo.tv remote page
// takes a name with screen, bayo.tv, 스크린 or 바플; this board also takes the category "tv".
bool isScreenName(const char* text) {
  char name[64], cat[32];
  iosignal::nameOf(text, name, sizeof(name));
  iosignal::categoryOf(text, cat, sizeof(cat));
  for (char* p = name; *p; p++) *p = tolower((unsigned char)*p);
  return strcmp(cat, "tv") == 0 || strstr(name, "bayo.tv") || strstr(name, "screen") ||
         strstr(name, "스크린") || strstr(name, "바플");
}

// ---------------------------------------------------------------- small JSON reading
// bayo.tv sends $state as two values, ["state=playing",{"title":"…","volume":70,…}].
// These read one field of that object; nested keys (chapters.index) are found by name.
const char* jsonValue(const char* json, const char* key) {
  char pat[32];
  snprintf(pat, sizeof(pat), "\"%s\":", key);
  const char* p = strstr(json, pat);
  if (!p) return nullptr;
  p += strlen(pat);
  while (*p == ' ') p++;
  return p;
}

// A string value with its escapes undone (\uXXXX becomes '?', a line break a space).
void jsonString(const char* json, const char* key, char* out, size_t n) {
  out[0] = 0;
  const char* p = jsonValue(json, key);
  if (!p || *p != '"') return;
  size_t m = 0;
  for (p++; *p && *p != '"' && m + 1 < n; p++) {
    char c = *p;
    if (c == '\\' && p[1]) {
      c = *++p;
      if (c == 'n' || c == 't' || c == 'r') c = ' ';
      else if (c == 'u') { c = '?'; for (int i = 0; i < 4 && p[1]; i++) p++; }
    }
    out[m++] = c;
  }
  // never end inside a UTF-8 character
  while (m && (out[m - 1] & 0x80)) {
    size_t start = m - 1;
    while (start && (out[start] & 0xC0) == 0x80) start--;
    uint8_t lead = out[start], need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (m - start >= need) break;
    m = start;
  }
  out[m] = 0;
}

long jsonNumber(const char* json, const char* key, long fallback) {
  const char* p = jsonValue(json, key);
  return p && (isdigit((unsigned char)*p) || *p == '-') ? atol(p) : fallback;
}

bool jsonTrue(const char* json, const char* key) {
  const char* p = jsonValue(json, key);
  return p && strncmp(p, "true", 4) == 0;
}

// Characters the Hangul fonts do not have (emoji, other scripts) are drawn as boxes. A run of
// them, with the joiners and variation selectors between, becomes one box.
bool hasGlyph(uint32_t u) {
  if (u > 0xFFFF) return false;
  lgfx::FontMetrics m;
  return fonts::efontKR_14.updateFontMetric(&m, u) && fonts::efontKR_24.updateFontMetric(&m, u);
}

void squeezeMissing(char* text, size_t cap) {
  static const char* box = nullptr;
  if (!box) box = hasGlyph(0x25A1) ? "\xE2\x96\xA1" : "\xEF\xBF\xBD";  // □, else U+FFFD (drawn as a box)
  char out[200];
  size_t o = 0;
  bool inRun = false;
  for (const uint8_t* p = (const uint8_t*)text; *p;) {
    uint32_t u = *p;
    size_t len = u < 0x80 ? 1 : u >= 0xF0 ? 4 : u >= 0xE0 ? 3 : u >= 0xC0 ? 2 : 1;
    if (len > 1) {
      u &= 0x3F >> (len - 1);
      for (size_t i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) { len = i; break; }
        u = (u << 6) | (p[i] & 0x3F);
      }
    }
    const bool missing = u >= 0x20 && !hasGlyph(u);
    if (missing) {
      if (!inRun && o + 3 < sizeof(out)) { memcpy(out + o, box, 3); o += 3; }
      inRun = true;
    } else {
      inRun = false;
      if (o + len < sizeof(out)) { memcpy(out + o, p, len); o += len; }
    }
    p += len;
  }
  // never end inside a character
  if (o >= cap) {
    o = cap - 1;
    while (o && (out[o] & 0xC0) == 0x80) o--;
  }
  memcpy(text, out, o);
  text[o] = 0;
}

void readState(Screen& s, const char* text, bool twoValues) {
  // the first value: "state=playing"
  const char* first = twoValues && text[0] == '[' && text[1] == '"' ? text + 2 : text;
  const char* st = strncmp(first, "state=", 6) == 0 ? first + 6 : first;
  size_t m = 0;
  while (st[m] && st[m] != '"' && st[m] != ';' && m + 1 < sizeof(s.state)) { s.state[m] = st[m]; m++; }
  s.state[m] = 0;
  if (!twoValues) return;
  const char* obj = strstr(text, "\",{");
  if (!obj) return;
  obj += 2;
  jsonString(obj, "title", s.title, sizeof(s.title));
  jsonString(obj, "author", s.author, sizeof(s.author));
  jsonString(obj, "chapterTitle", s.chapter, sizeof(s.chapter));
  jsonString(obj, "categoryId", s.category, sizeof(s.category));
  squeezeMissing(s.title, sizeof(s.title));
  squeezeMissing(s.author, sizeof(s.author));
  squeezeMissing(s.chapter, sizeof(s.chapter));
  s.chapterIndex = jsonNumber(obj, "index", -1);
  s.chapterCount = jsonNumber(obj, "chapterCount", 0);
  s.volume = constrain(jsonNumber(obj, "volume", -1), -1, 100);
  s.muted = jsonTrue(obj, "muted");
  s.favorite = jsonTrue(obj, "favorite");
}

// $categories: {"version":1,"items":[{"id":"news","name":"뉴스","kind":"default"},…]}
void readCategories(const char* json) {
  categoryCount = 0;
  const char* p = strstr(json, "\"items\"");
  while (p && categoryCount < MAX_CATEGORIES) {
    p = strstr(p, "{\"id\":");
    if (!p) break;
    const char* end = strchr(p, '}');
    if (!end) break;
    char item[200];
    size_t n = (size_t)(end - p) < sizeof(item) - 1 ? (size_t)(end - p) : sizeof(item) - 1;
    memcpy(item, p, n);
    item[n] = 0;
    jsonString(item, "id", categoryIds[categoryCount], sizeof(categoryIds[0]));
    jsonString(item, "name", categoryNames[categoryCount], sizeof(categoryNames[0]));
    squeezeMissing(categoryNames[categoryCount], sizeof(categoryNames[0]));
    if (categoryIds[categoryCount][0]) categoryCount++;
    p = end;
  }
}

const char* categoryName(const char* id) {
  if (!id[0]) return "";
  if (strcmp(id, "favorite") == 0) return "좋아요";
  if (strcmp(id, "single") == 0) return "선택한 영상";
  for (uint8_t i = 0; i < categoryCount; i++)
    if (strcmp(categoryIds[i], id) == 0) return categoryNames[i][0] ? categoryNames[i] : id;
  return id;
}

// ---------------------------------------------------------------- this board as a device
void sendInfo() {
  char name[64];
  iosignal::formatNameSetting(name, sizeof(name), nameSetting.value(), "ODROID-GO TV Remote");
  io.signal("@$name", name);
  io.signal("@$ui", "scan");  // the card's button: search again
}

void publishState() {
  if (io.state != IO_READY) return;
  char text[48];
  snprintf(text, sizeof(text), "screens=%u;screen=%s", screenCount, current >= 0 ? screens[current].cid : "-");
  io.signal("@$state", text);
}

void setTags() {
  const char* ch = channelSetting.value();
  if (ch[0]) {
    snprintf(searchTag, sizeof(searchTag), "bayo:%s:search", ch);
    snprintf(notifyTag, sizeof(notifyTag), "bayo:%s:notify", ch);
  } else {
    strcpy(searchTag, "#search");
    strcpy(notifyTag, "#notify");
  }
}

// Forget the list and ask again. Each answer's $name tells whether it is a screen.
void search() {
  if (io.state != IO_READY) return;
  if (current >= 0) strlcpy(lastCid, screens[current].cid, sizeof(lastCid));
  io.unsubscribe();  // all tags, then the ones this sketch always needs
  io.subscribe("#search");          // remocon.kr and other apps looking for this board
  io.subscribe(notifyTag);
  if (strcmp(notifyTag, "#notify") != 0) io.subscribe("#notify");
  screenCount = otherCount = 0;
  current = -1;
  categoryCount = 0;
  listSel = listTop = 0;
  searchedAt = millis();
  io.signal(searchTag);
  Serial.print("SEARCH ");
  Serial.println(searchTag);
  publishState();
  dirty = true;
}

void choose(int8_t i) {
  if (current >= 0 && current != i) watch(screens[current].cid, "categories", false);
  current = i;
  categoryCount = 0;
  if (i >= 0) {
    strlcpy(lastCid, screens[i].cid, sizeof(lastCid));
    watch(screens[i].cid, "categories", true);  // names of the category ids in $state
  }
  view = PLAYER;
  publishState();
  dirty = true;
}

void toast(const char* text) {
  strlcpy(toastText, text, sizeof(toastText));
  toastAt = millis();
  dirty = true;
}

// A command to the chosen screen: <cid>@ with the command name (bayo.tv player commands).
void send(const char* cmd, const char* label) {
  if (current < 0 || screens[current].gone || io.state != IO_READY) { toast("스크린이 없습니다. MENU로 찾기"); return; }
  char tag[MAX_CID_LEN + 2];
  snprintf(tag, sizeof(tag), "%s@", screens[current].cid);
  io.signal(tag, cmd);
  digitalWrite(LED, HIGH);
  sentAt = millis();
  Serial.print("SEND ");
  Serial.println(cmd);
  toast(label);
}

// ---------------------------------------------------------------- drawing
// The Hangul font finds each glyph slowly, so text is measured one character at a time (each
// character once) instead of measuring longer and longer strings.
size_t charLen(const char* p) {
  size_t len = 1;
  while (len < 4 && (p[len] & 0xC0) == 0x80) len++;
  return len;
}

// How many bytes of text fit in maxWidth (whole characters).
size_t fitBytes(const char* text, int maxWidth) {
  int w = 0;
  size_t n = 0;
  while (text[n] && n < 150) {
    const size_t len = charLen(text + n);
    char c[5];
    memcpy(c, text + n, len);
    c[len] = 0;
    const int cw = canvas.textWidth(c);
    if (w + cw > maxWidth) break;
    w += cw;
    n += len;
  }
  return n;
}

// One line, cut with ".." when it does not fit.
void drawFit(int x, int y, const char* text, int maxWidth) {
  char buf[160];
  size_t n = fitBytes(text, maxWidth);
  const bool cut = text[n] != 0;
  if (cut) n = fitBytes(text, maxWidth - 8);  // room for ".."
  memcpy(buf, text, n);
  strcpy(buf + n, cut ? ".." : "");
  canvas.drawString(buf, x, y);
}

// Up to 'lines' lines of text wrapped at the width; the last line ends with ".." when cut.
int drawWrapped(int x, int y, const char* text, int maxWidth, int lines, int lineHeight) {
  const char* p = text;
  int line = 0;
  while (*p && line < lines) {
    if (line == lines - 1) { drawFit(x, y + line * lineHeight, p, maxWidth); return line + 1; }
    size_t n = fitBytes(p, maxWidth);
    if (p[n] && p[n] != ' ') {  // break at a space when one is in the second half
      size_t sp = n;
      while (sp > n / 2 && p[sp] != ' ') sp--;
      if (p[sp] == ' ' && sp > n / 2) n = sp;
    }
    if (!n) break;
    char buf[160];
    memcpy(buf, p, n);
    buf[n] = 0;
    canvas.drawString(buf, x, y + line * lineHeight);
    p += n;
    while (*p == ' ') p++;
    line++;
  }
  return line;
}

int headerRight = W;  // where the right part of the header (CID, battery) starts

void drawHeader(const char* title) {
  canvas.fillRect(0, 0, W, 20, C_SEL);
  canvas.setTextColor(C_TEXT);
  drawFit(4, 3, title, 176);
  canvas.setTextColor(C_DIM);
  char right[32];
  // Battery voltage through the 1/2 divider; on USB without a battery it reads near 0.
  int mv = analogReadMilliVolts(BATTERY) * 2;
  if (mv > 2500) snprintf(right, sizeof(right), "%s %d.%dV", io.cid, mv / 1000, mv / 100 % 10);
  else snprintf(right, sizeof(right), "%s", io.cid);
  headerRight = W - 4 - canvas.textWidth(right);
  canvas.setTextDatum(top_right);
  canvas.drawString(right, W - 4, 3);
  canvas.setTextDatum(top_left);
}

void drawHelp(const char* line1, const char* line2) {
  canvas.fillRect(0, H - 36, W, 36, C_SEL);
  canvas.setTextColor(C_DIM);
  drawFit(4, H - 34, line1, W - 8);
  drawFit(4, H - 17, line2, W - 8);
}

void drawPlayIcon(int cx, int cy, int r, const char* state, bool gone) {
  const bool playing = strcmp(state, "playing") == 0;
  const bool waiting = strcmp(state, "buffering") == 0;
  canvas.fillCircle(cx, cy, r, gone ? C_LINE : playing ? C_ACCENT : C_PANEL);
  canvas.drawCircle(cx, cy, r, gone ? C_DIM : C_ACCENT);
  const uint16_t c = playing ? C_BG : C_TEXT;
  if (gone) {
    canvas.drawLine(cx - r / 3, cy - r / 3, cx + r / 3, cy + r / 3, C_DIM);
    canvas.drawLine(cx - r / 3, cy + r / 3, cx + r / 3, cy - r / 3, C_DIM);
  } else if (playing) {  // pause bars: pressing A pauses
    canvas.fillRect(cx - r / 3, cy - r / 3, r / 4, r * 2 / 3, c);
    canvas.fillRect(cx + r / 12, cy - r / 3, r / 4, r * 2 / 3, c);
  } else if (waiting) {  // a turning arc
    const int a = (millis() / 4) % 360;
    canvas.fillArc(cx, cy, r / 2, r / 2 - 4, a, a + 270, C_TEXT);
  } else {               // play triangle
    canvas.fillTriangle(cx - r / 4, cy - r / 3, cx - r / 4, cy + r / 3, cx + r / 3 + 2, cy, c);
  }
}

void drawHeart(int x, int y, bool on) {
  const uint16_t c = on ? C_RED : C_LINE;
  canvas.fillCircle(x + 4, y + 4, 4, c);
  canvas.fillCircle(x + 11, y + 4, 4, c);
  canvas.fillTriangle(x, y + 5, x + 15, y + 5, x + 7, y + 14, c);
}

// A small speaker, 14x10.
void drawSpeaker(int x, int y, bool muted) {
  const uint16_t c = muted ? C_RED : C_DIM;
  canvas.fillRect(x, y + 3, 3, 4, c);
  canvas.fillTriangle(x + 2, y + 5, x + 7, y, x + 7, y + 10, c);
  if (muted) {
    canvas.drawLine(x + 9, y + 3, x + 13, y + 7, c);
    canvas.drawLine(x + 9, y + 7, x + 13, y + 3, c);
  } else {
    canvas.drawArc(x + 7, y + 5, 4, 4, -50, 50, c);
    canvas.drawArc(x + 7, y + 5, 7, 7, -50, 50, c);
  }
}

const char* stateLabel(const Screen& s) {
  if (s.gone) return "연결 끊김";
  if (strcmp(s.state, "playing") == 0) return "재생 중";
  if (strcmp(s.state, "paused") == 0) return "일시정지";
  if (strcmp(s.state, "buffering") == 0) return "불러오는 중";
  if (strcmp(s.state, "ended") == 0) return "끝남";
  if (strcmp(s.state, "cued") == 0) return "준비됨";
  return s.state[0] ? "대기" : "...";
}

// A tag with a rounded box; returns its right edge.
int drawTag(int x, int y, const char* text, uint16_t bg, uint16_t fg) {
  int w = canvas.textWidth(text) + 10;
  if (w > 150) w = 150;
  canvas.fillRoundRect(x, y, w, 18, 4, bg);
  canvas.setTextColor(fg);
  drawFit(x + 5, y + 2, text, w - 8);
  return x + w;
}

void drawPlayer() {
  if (current < 0) {
    drawHeader("bayo.tv 리모컨");
    canvas.setTextColor(C_TEXT);
    const bool looking = millis() - searchedAt < 3000;
    canvas.drawString(looking ? "bayo.tv 화면을 찾는 중..." : "bayo.tv 화면이 없습니다", 12, 46);
    canvas.setTextColor(C_DIM);
    if (channelSetting.value()[0]) {
      char line[64];
      snprintf(line, sizeof(line), "채널 %s 의 화면을 찾습니다", channelSetting.value());
      canvas.drawString(line, 12, 74);
    } else {
      canvas.drawString("같은 공유기의 브라우저에서", 12, 74);
    }
    canvas.drawString("https://bayo.tv 를 열어 두세요.", 12, 94);
    canvas.drawString("MENU: 다시 찾기", 12, 124);
    drawHelp("MENU 다시 찾기   START 밝기", "보드 설정 channel: bayo.tv 채널(비우면 같은 공유기)");
    return;
  }
  const Screen& s = screens[current];
  char line[96];
  iosignal::nameOf(s.name, line, sizeof(line));
  drawHeader(line[0] ? line : s.cid);

  // volume: a small speaker and the number in the header, left of the battery
  if (s.volume >= 0 || s.muted) {
    if (s.muted) strcpy(line, "-");
    else snprintf(line, sizeof(line), "%d", s.volume);
    const int nx = headerRight - 8 - canvas.textWidth(line);
    canvas.setTextColor(s.muted ? C_RED : C_TEXT);
    canvas.drawString(line, nx, 3);
    drawSpeaker(nx - 16, 5, s.muted);
  }

  // one row: play state, category, like, chapter number
  drawPlayIcon(12, 33, 9, s.state, s.gone);
  canvas.setTextColor(s.gone ? C_WARN : C_TEXT);
  canvas.drawString(stateLabel(s), 26, 26);
  int x = 30 + canvas.textWidth(stateLabel(s)) + 4;
  const char* cat = categoryName(s.category);
  if (cat[0]) x = drawTag(x, 25, cat, C_ACCENT, C_BG) + 4;
  drawHeart(x + 2, 27, s.favorite);
  const bool chaptered = s.chapterCount > 0;
  if (chaptered) {
    snprintf(line, sizeof(line), "챕터 %d/%d", s.chapterIndex + 1, s.chapterCount);
    const int w = canvas.textWidth(line) + 10;
    drawTag(W - 6 - w, 25, line, C_PANEL, C_WARN);
  }

  // the text: large first, then the rest in full
  const char* title = s.title[0] ? s.title : "(영상 없음)";
  const int tx = 8, tw = W - 16;
  canvas.setFont(&fonts::efontKR_24);
  canvas.setTextColor(chaptered ? C_WARN : C_TEXT);
  if (chaptered) {
    // the chapter playing now, large; the video title below it, whole
    drawWrapped(tx, 48, s.chapter[0] ? s.chapter : title, tw, 2, 26);
    canvas.setFont(&fonts::efontKR_14);
    canvas.setTextColor(C_YELLOW);
    const int lines = drawWrapped(tx, 104, title, tw, 4, 17);
    canvas.setTextColor(C_DIM);
    if (lines < 4) drawFit(tx, 106 + lines * 17, s.author, tw);
  } else {
    const int lines = drawWrapped(tx, 48, title, tw, 4, 26);
    canvas.setFont(&fonts::efontKR_14);
    canvas.setTextColor(C_DIM);
    if (lines < 4) drawFit(tx, 52 + lines * 26, s.author, tw);
  }

  // what was sent last, or how to find another screen
  if (toastText[0] && millis() - toastAt < 1500) {
    canvas.setTextColor(C_ACCENT);
    drawFit(8, 186, toastText, W - 16);
  } else if (s.gone) {
    canvas.setTextColor(C_WARN);
    drawFit(8, 186, "화면이 닫혔습니다. 다시 찾는 중... (MENU 목록)", W - 16);
  }
  drawHelp("A 재생/정지  B 좋아요  ←→ 이전/다음  ↑↓ 음량",
           "VOL 음소거  SELECT/START 카테고리  MENU 스크린 목록");
}

void drawList() {
  char text[48];
  snprintf(text, sizeof(text), "bayo.tv 스크린 %u", screenCount);
  drawHeader(text);
  drawHelp("↑↓ 고르기  A 제어하기  B 돌아가기", "MENU 다시 찾기  START 화면 밝기");
  if (!screenCount) {
    canvas.setTextColor(C_DIM);
    canvas.drawString(millis() - searchedAt < 3000 ? "찾는 중..." : "답한 화면이 없습니다", 10, 40);
    return;
  }
  for (uint8_t row = 0; row < 6 && listTop + row < screenCount; row++) {
    const uint8_t i = listTop + row;
    const Screen& s = screens[i];
    const int y = 24 + row * 30;
    if (i == listSel) canvas.fillRoundRect(2, y, W - 4, 28, 4, C_SEL);
    char name[64];
    iosignal::nameOf(s.name, name, sizeof(name));
    canvas.setTextColor(i == current ? C_ACCENT : C_TEXT);
    drawFit(8, y + 1, name, 130);
    canvas.setTextColor(s.gone ? C_WARN : C_DIM);
    canvas.setTextDatum(top_right);
    canvas.drawString(stateLabel(s), W - 8, y + 1);
    canvas.setTextDatum(top_left);
    canvas.setTextColor(C_DIM);
    drawFit(8, y + 14, s.title[0] ? s.title : s.cid, W - 16);
  }
}

void show() {
  canvas.fillScreen(C_BG);
  canvas.setTextDatum(top_left);
  if (!config.connected()) {
    drawHeader("bayo.tv 리모컨");
    canvas.setTextColor(C_TEXT);
    canvas.drawString("Wi-Fi 연결 중...", 10, 50);
    canvas.setTextColor(C_DIM);
    canvas.drawString("설정: arduino.iosignal.net/wifi", 10, 76);
  } else if (io.state != IO_READY) {
    drawHeader("bayo.tv 리모컨");
    canvas.setTextColor(C_TEXT);
    canvas.drawString("서버 접속 중...", 10, 50);
    canvas.setTextColor(C_DIM);
    canvas.drawString(config.host(), 10, 76);
  } else if (view == LIST) drawList();
  else drawPlayer();
  canvas.pushSprite(0, 0);
  dirty = false;
}

// ---------------------------------------------------------------- buttons
bool keyDown[KEY_COUNT];
unsigned long keyAt[KEY_COUNT];   // when it went down, then when it last repeated

// The buttons are read every 5 ms by a task of their own, so a short press during drawing or
// network work is not missed. A button counts as pressed after 4 LOW readings in a row (20 ms) and
// as released after 4 HIGH ones: contact bounce never makes a second press.
volatile bool pressed[KEY_COUNT];

void buttonTask(void*) {
  uint8_t run[KEY_COUNT] = {0};
  bool down[KEY_COUNT] = {false};
  for (;;) {
    for (uint8_t k = K_A; k < KEY_COUNT; k++) {
      const bool low = digitalRead(KEY_PIN[k]) == LOW;
      if (low == down[k]) { run[k] = 0; continue; }
      if (++run[k] >= 4) {
        run[k] = 0;
        down[k] = low;
        if (low) pressed[k] = true;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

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

void onList(Key k) {
  if (k == K_UP && listSel > 0) listSel--;
  else if (k == K_DOWN && listSel + 1 < screenCount) listSel++;
  else if (k == K_A && screenCount) { choose(listSel); return; }
  else if (k == K_B) view = PLAYER;
  else if (k == K_MENU) { search(); view = LIST; }
  else if (k == K_START) {
    brightness = (brightness + 1) % sizeof(BRIGHTNESS);
    lcd.setBrightness(BRIGHTNESS[brightness]);
  }
  if (listSel < listTop) listTop = listSel;
  if (listSel >= listTop + 6) listTop = listSel - 5;
  dirty = true;
}

// Every key acts when pressed; commands go out before the screen is drawn again.
void onKey(Key k) {
  if (io.state != IO_READY) return;
  if (view == LIST) { onList(k); return; }
  if (current < 0) {
    if (k == K_MENU) search();
    else if (k == K_START) onList(K_START);
    return;
  }
  switch (k) {
    case K_UP:     send("vol+", "음량 +"); break;
    case K_DOWN:   send("vol-", "음량 -"); break;
    case K_LEFT:   send("left", "< 이전"); break;   // a chapter first, else the video
    case K_RIGHT:  send("right", "다음 >"); break;
    case K_A:      send("playToggle", "재생 / 일시정지"); break;
    case K_B:      send("favorite", "좋아요"); break;
    case K_VOLUME: send("mute", "음소거 바꾸기"); break;
    case K_SELECT: send("up", "이전 카테고리"); break;
    case K_START:  send("down", "다음 카테고리"); break;
    case K_MENU:
      view = LIST;
      listSel = current >= 0 ? current : 0;
      listTop = listSel >= 6 ? listSel - 5 : 0;
      dirty = true;
      break;
    default: break;
  }
}

void pollKeys() {
  bool now[KEY_COUNT];
  readKeys(now);
  const unsigned long t = millis();
  for (uint8_t k = 0; k < KEY_COUNT; k++) {
    const bool repeats = k == K_UP || k == K_DOWN;  // volume, list rows
    if (k >= K_A) {  // buttons: from the button task
      if (pressed[k]) { pressed[k] = false; keyAt[k] = t; onKey((Key)k); }
    } else if (now[k] && !keyDown[k]) { keyAt[k] = t; onKey((Key)k); }
    else if (now[k] && repeats && t - keyAt[k] > 400) { keyAt[k] = t - 220; onKey((Key)k); }  // every 180 ms
    keyDown[k] = now[k];
  }
}

// ---------------------------------------------------------------- IOSignal
void onReady() {
  client.setNoDelay(true);  // small commands go out at once, not held back to join the next packet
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
  size_t n = payload && (type == IOSignal::TEXT || type == IOSignal::MJSON || type == IOSignal::OBJECT)
                 ? (size < sizeof(text) - 1 ? size : sizeof(text) - 1) : 0;
  memcpy(text, payload, n);
  text[n] = 0;

  if (strcmp(tag, "#search") == 0) { io.signal("#notify", io.cid); return; }
  if (strcmp(tag, notifyTag) == 0 || strcmp(tag, "#notify") == 0) {
    if (!text[0] || text[0] == '#' || strcmp(text, io.cid) == 0 || strlen(text) > MAX_CID_LEN) return;
    if (isOther(text)) return;
    const int i = screenIndex(text);
    if (i >= 0) { screens[i].gone = false; dirty = true; return; }
    watch(text, "name", true);  // its $name tells whether it is a screen
    return;
  }

  const char* at = strstr(tag, "@$");
  if (!at) {
    if (strcmp(tag, "@") == 0) {  // the card's "scan" button; every command gets the state back
      if (strcmp(text, "scan") == 0) search();
      publishState();
    }
    return;
  }
  char cid[MAX_CID_LEN + 1];
  const size_t len = (size_t)(at - tag) < sizeof(cid) ? (size_t)(at - tag) : sizeof(cid) - 1;
  memcpy(cid, tag, len);
  cid[len] = 0;
  int i = screenIndex(cid);

  if (strcmp(at, "@$name") == 0) {
    if (i >= 0) {
      strlcpy(screens[i].name, text, sizeof(screens[i].name));
      squeezeMissing(screens[i].name, sizeof(screens[i].name));
      dirty = true;
      return;
    }
    if (!isScreenName(text)) {  // not a screen: stop listening to it
      watch(cid, "name", false);
      if (otherCount < MAX_OTHERS) strlcpy(others[otherCount++], cid, sizeof(others[0]));
      return;
    }
    if (screenCount >= MAX_SCREENS) return;
    Screen& s = screens[screenCount];
    memset(&s, 0, sizeof(s));
    strlcpy(s.cid, cid, sizeof(s.cid));
    strlcpy(s.name, text, sizeof(s.name));
    squeezeMissing(s.name, sizeof(s.name));
    s.volume = -1;
    s.chapterIndex = -1;
    screenCount++;
    watch(cid, "state", true);
    Serial.print("SCREEN ");
    Serial.print(cid);
    Serial.print(" ");
    Serial.println(text);
    // the screen chosen before this search, else the first one
    if (current < 0 && (strcmp(cid, lastCid) == 0 || !lastCid[0] || screenCount == 1)) choose(screenCount - 1);
    publishState();
    dirty = true;
    return;
  }
  if (i < 0) return;
  Screen& s = screens[i];
  if (strcmp(at, "@$state") == 0) {
    if (strcmp(text, "close") == 0) {
      s.gone = true;
      if (i == current) goneAt = millis();
    } else {
      s.gone = false;
      readState(s, text, type == IOSignal::MJSON);
    }
    dirty = true;
  } else if (strcmp(at, "@$categories") == 0 && i == current) {
    readCategories(text);
    dirty = true;
  }
}

void onError(uint8_t code) {
  if (code == CongPacket::OVER_SIZE) Serial.println("a message was larger than the RX buffer");
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("ODROID-GO bayo.tv remote");

  pinMode(SPEAKER_EN, OUTPUT);
  digitalWrite(SPEAKER_EN, LOW);  // no hiss from the speaker
  pinMode(LED, OUTPUT);

  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(BRIGHTNESS[brightness]);
  // Buttons after the display: its setup must not leave them in another mode.
  for (uint8_t k = K_A; k < KEY_COUNT; k++) pinMode(KEY_PIN[k], INPUT_PULLUP);
  // above loop() (priority 1) on the same core: it runs for a moment every 5 ms
  xTaskCreatePinnedToCore(buttonTask, "buttons", 2048, nullptr, 2, nullptr, ARDUINO_RUNNING_CORE);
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

  config.begin(Serial, "ODROID-GO TV Remote", SECRET_WIFI_SSID, SECRET_WIFI_PASS);
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) { if (io.state == IO_READY) sendInfo(); });
  channelSetting.maxLength(32);
  channelSetting.onChange([](const char*) { setTags(); lastCid[0] = 0; search(); });
  setTags();
  config.setServer(SERVER_URL, SERVER_PORT);
  config.printServer();
  io.setRxBuffer(RX_BUFFER);
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(&onReady);
  io.onMessage(&onMessage);
  io.onError(&onError);
  if (config.key()) io.auth(config.key());  // a device key set over USB, else anonymous
  io.begin(&client, config.host(), config.port());
}

bool wasConnected = false;
uint8_t lastIoState = 255;
unsigned long drawnAt = 0, researchAt = 0;

void loop() {
  config.loop();  // USB setup requests, Wi-Fi reconnect
  const bool connected = config.connected();
  pollKeys();  // controls first
  if (connected) io.loop();
  if (connected != wasConnected || io.state != lastIoState) {
    wasConnected = connected;
    lastIoState = io.state;
    dirty = true;
  }

  pollKeys();
  if (sentAt && millis() - sentAt > 80) { digitalWrite(LED, LOW); sentAt = 0; }

  // The chosen screen closed (page reloaded or closed): a reloaded page comes back with a new
  // CID, so search again after 3 s, and every 10 s while nothing answers.
  const bool lost = io.state == IO_READY && view == PLAYER &&
                    (current < 0 ? true : screens[current].gone);
  if (lost && millis() - researchAt > 10000 && (current < 0 || millis() - goneAt > 3000)) {
    researchAt = millis();
    search();
  }

  // Redraw on changes only (drawing the Hangul text takes time), and now and then for the battery.
  // While a screen is buffering its circle turns.
  if (toastText[0] && millis() - toastAt >= 1500) { toastText[0] = 0; dirty = true; }
  static bool searching = false;
  const bool nowSearching = millis() - searchedAt < 3000;  // "찾는 중" turns into "없습니다"
  if (searching != nowSearching) { searching = nowSearching; dirty = true; }
  const bool turning = view == PLAYER && current >= 0 && strcmp(screens[current].state, "buffering") == 0;
  if (dirty || millis() - drawnAt > (turning ? 120UL : 5000UL)) {
    drawnAt = millis();
    show();
  }
}
