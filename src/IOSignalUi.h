// The device rules v2 (_iosignal/agent-work/device-protocol.ko.md) for a board's own $name and $ui, and for
// reading another device's. No Arduino dependencies (tested on the host).
//
//   $name  "name" or "name:category", split at the first ':' (no category: the apps show 미분류).
//          64 bytes at most is recommended, so a board with the default 80-byte buffer can read it.
//   $ui    a button list "on,off,toggle", or the extended form when its first key is t, p or v:
//          "t=iris.2;p=1;v=1;b=on,off" (t official type, p=1 screen on $panel, v=1 picture on $view, b buttons,
//          e=1 the device sends momentary events)
//   @event "press=b1;n=17": a momentary event, "name" or "name=value" and its sequence number 0..255
//          (formatEvent, parseEvent; IOSignalDevice::event() counts the number for you)
//
//   char name[64];
//   iosignal::formatName(name, sizeof(name), "Iris Basic", "HOME");                 // "Iris Basic:HOME"
//   iosignal::formatNameSetting(name, sizeof(name), nameSetting.value(), "Iris Basic"); // the board setting "name"
//   io.signal("@$name", name);
//   io.signal("@$ui", "t=switch4.1");
#ifndef IOSignalUi_h
#define IOSignalUi_h

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace iosignal {

static const size_t NAME_BYTES = 64;  // the recommended largest $name

// Whether a $ui value is the extended form: it starts (after spaces) with t=, p= or v=.
inline bool isExtendedUi(const char* ui) {
  if (!ui) return false;
  while (*ui == ' ') ui++;
  return (ui[0] == 't' || ui[0] == 'p' || ui[0] == 'v') && ui[1] == '=';
}

// Copies text into out (size n), each of the characters in bad replaced by a space, line breaks too.
inline void copyClean(char* out, size_t n, const char* text, const char* bad) {
  if (!out || !n) return;
  size_t i = 0;
  for (const char* c = text ? text : ""; *c && i + 1 < n; c++, i++) {
    out[i] = (*c == '\r' || *c == '\n' || (bad && strchr(bad, *c))) ? ' ' : *c;
  }
  out[i] = 0;
}

// The name of a person's choosing made safe for $name: ':' (it would start the category), ';' and line
// breaks become spaces.
inline void cleanName(char* name) {
  for (char* c = name; c && *c; c++) if (*c == ':' || *c == ';' || *c == '\r' || *c == '\n') *c = ' ';
}

// "name:category" into out (size n), or just the name when the category is empty. The name loses its ':',
// the category keeps it; both lose ';' and line breaks. A value that does not fit is cut.
inline void formatName(char* out, size_t n, const char* name, const char* category) {
  if (!out || !n) return;
  copyClean(out, n, name, ":;");
  size_t used = strlen(out);
  if (!category || !*category || used + 2 > n) return;
  out[used++] = ':';
  copyClean(out + used, n - used, category, ";");
}

// $name from a board setting that holds the device's "name" or "name:category" (the $name form itself).
// Empty value: defaultName with defaultCategory. Empty name part (":Kitchen"): defaultName. No ':': no category,
// so the apps show it under 미분류. Spaces around the name are dropped; the result is cleaned like formatName.
inline void formatNameSetting(char* out, size_t n, const char* value, const char* defaultName,
                              const char* defaultCategory = nullptr) {
  if (!out || !n) return;
  while (value && *value == ' ') value++;
  if (!value || !*value) { formatName(out, n, defaultName, defaultCategory); return; }
  const char* colon = strchr(value, ':');
  size_t len = colon ? (size_t)(colon - value) : strlen(value);
  while (len && value[len - 1] == ' ') len--;
  char name[NAME_BYTES + 1];
  if (len > NAME_BYTES) len = NAME_BYTES;
  memcpy(name, value, len);
  name[len] = 0;
  formatName(out, n, len ? name : defaultName, colon ? colon + 1 : "");
}

// len bytes of text into out (size n), line breaks as spaces and the spaces around it dropped, as the apps read
// a $name part (device rules: split at the first ':', both parts trimmed).
inline void copyTrimmed(char* out, size_t n, const char* text, size_t len) {
  if (!out || !n) return;
  while (len && (*text == ' ' || *text == '\r' || *text == '\n')) { text++; len--; }
  while (len && (text[len - 1] == ' ' || text[len - 1] == '\r' || text[len - 1] == '\n')) len--;
  if (len >= n) len = n - 1;
  for (size_t i = 0; i < len; i++) out[i] = (text[i] == '\r' || text[i] == '\n') ? ' ' : text[i];
  out[len] = 0;
}

// The name part of a $name (before the first ':') into out (size n), trimmed.
inline void nameOf(const char* text, char* out, size_t n) {
  if (!out || !n) return;
  const char* colon = text ? strchr(text, ':') : nullptr;
  copyTrimmed(out, n, text ? text : "", colon ? (size_t)(colon - text) : (text ? strlen(text) : 0));
}

// The category of a $name (after the first ':') into out (size n), trimmed; "" without one.
inline void categoryOf(const char* text, char* out, size_t n) {
  if (!out || !n) return;
  const char* colon = text ? strchr(text, ':') : nullptr;
  out[0] = 0;
  if (!colon) return;
  copyTrimmed(out, n, colon + 1, strlen(colon + 1));
}

// Whether a $name names the given device: its name part (before ':', spaces around it dropped) is exactly name.
inline bool nameIs(const char* text, const char* name) {
  if (!text || !name) return false;
  while (*text == ' ') text++;
  size_t len = strlen(name);
  if (strncmp(text, name, len) != 0) return false;
  const char* rest = text + len;
  while (*rest == ' ') rest++;
  return *rest == 0 || *rest == ':';
}

// Momentary events on "<cid>@event": "name" or "name=value", then ";n=<0..255>" ("press=b1;n=17").
static const size_t EVENT_NAME_MAX = 15;   // lowercase letters and digits
static const size_t EVENT_VALUE_MAX = 23;  // no ';', no control characters
static const size_t EVENT_BYTES = EVENT_NAME_MAX + 1 + EVENT_VALUE_MAX + 6 + 1;  // the longest event text with its NUL

inline bool eventNameOk(const char* name, size_t len) {
  if (!name || !len || len > EVENT_NAME_MAX) return false;
  for (size_t i = 0; i < len; i++) {
    if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9'))) return false;
  }
  return true;
}

inline bool eventValueOk(const char* value, size_t len) {
  if (len > EVENT_VALUE_MAX) return false;
  for (size_t i = 0; i < len; i++) {
    const unsigned char c = (unsigned char)value[i];
    if (c < 0x20 || c == 0x7f || c == ';') return false;
  }
  return true;
}

// The text of an event into out (size n, EVENT_BYTES always fits). number: 0..255 and beyond (taken modulo 256),
// or negative for an event without a number. Returns false and leaves out empty when the name or the value breaks
// the rule or the text does not fit.
inline bool formatEvent(char* out, size_t n, const char* name, const char* value, int number) {
  if (!out || !n) return false;
  out[0] = 0;
  if (!value) value = "";
  const size_t a = name ? strlen(name) : 0, b = strlen(value);
  if (!eventNameOk(name, a) || !eventValueOk(value, b)) return false;
  char tail[8] = "";
  if (number >= 0) {
    unsigned v = (unsigned)number & 255u;
    char digits[4];
    size_t d = 0;
    do { digits[d++] = (char)('0' + v % 10); v /= 10; } while (v);
    size_t t = 0;
    tail[t++] = ';'; tail[t++] = 'n'; tail[t++] = '=';
    while (d) tail[t++] = digits[--d];
    tail[t] = 0;
  }
  const size_t c = strlen(tail);
  if (a + (b ? b + 1 : 0) + c + 1 > n) return false;
  size_t at = 0;
  memcpy(out, name, a); at = a;
  if (b) { out[at++] = '='; memcpy(out + at, value, b); at += b; }
  memcpy(out + at, tail, c + 1);
  return true;
}

// Reads an event text. name needs EVENT_NAME_MAX + 1 bytes, value EVENT_VALUE_MAX + 1 (smaller buffers make a
// longer part fail). *number is 0..255, or -1 when the event has none (missing, or not such a number).
// Returns false when it is not an event (a bad name or value).
inline bool parseEvent(const char* text, char* name, size_t nameSize, char* value, size_t valueSize, int* number) {
  if (number) *number = -1;
  if (!text || !name || !value) return false;
  const char* end = strchr(text, ';');
  const size_t first = end ? (size_t)(end - text) : strlen(text);
  const char* eq = (const char*)memchr(text, '=', first);
  const size_t a = eq ? (size_t)(eq - text) : first;
  const size_t b = eq ? first - a - 1 : 0;
  if (!eventNameOk(text, a) || !eventValueOk(eq ? eq + 1 : "", b) || a >= nameSize || b >= valueSize) return false;
  memcpy(name, text, a); name[a] = 0;
  if (b) memcpy(value, eq + 1, b);
  value[b] = 0;
  // The pieces after the first: the last "n=" counts, other keys are skipped.
  for (const char* piece = end ? end + 1 : nullptr; piece; ) {
    const char* next = strchr(piece, ';');
    const size_t len = next ? (size_t)(next - piece) : strlen(piece);
    if (len >= 2 && piece[0] == 'n' && piece[1] == '=') {
      int v = -1;
      if (len >= 3 && len <= 5) {
        v = 0;
        for (size_t i = 2; i < len; i++) {
          if (piece[i] < '0' || piece[i] > '9') { v = -1; break; }
          v = v * 10 + (piece[i] - '0');
        }
        if (v > 255) v = -1;
      }
      if (number) *number = v;
    }
    piece = next ? next + 1 : nullptr;
  }
  return true;
}

// Whether a $ui says the device sends events: the extended form with the key e set to 1 ("t=switch2.1;e=1").
inline bool uiHasEvent(const char* ui) {
  if (!isExtendedUi(ui)) return false;
  bool on = false;
  for (const char* piece = ui; piece; ) {
    const char* next = strchr(piece, ';');
    const char* stop = next ? next : piece + strlen(piece);
    const char* eq = (const char*)memchr(piece, '=', (size_t)(stop - piece));
    if (eq) {
      const char* k0 = piece; const char* k1 = eq;
      while (k0 < k1 && *k0 == ' ') k0++;
      while (k1 > k0 && k1[-1] == ' ') k1--;
      if (k1 - k0 == 1 && *k0 == 'e') {
        const char* v0 = eq + 1; const char* v1 = stop;
        while (v0 < v1 && *v0 == ' ') v0++;
        while (v1 > v0 && v1[-1] == ' ') v1--;
        on = (v1 - v0 == 1 && *v0 == '1');
      }
    }
    piece = next ? next + 1 : nullptr;
  }
  return on;
}

}  // namespace iosignal

// Up to 9.23.0 these helpers were in namespace remocon; the alias keeps those sketches compiling.
namespace remocon = iosignal;

#endif
