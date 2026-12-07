// A device that an app finds and controls: the connect sequence, the search reply, the state
// question and the text check that every device sketch repeats. Header only; works on every board.
//
//   IOSignalDevice device(io);
//
//   setup():      device.begin("Lamp:Room 1", "t=light.1");   // $name and $ui (kept by pointer)
//                 device.setState("on=0");                     // the state at start
//                 io.onReady(&onReady); io.onMessage(&onMessage); io.begin(...);
//   onReady():    device.onReady();
//   onMessage():  const char* command = device.command(tag, type, payload, size);
//                 if (!command) return;                        // "#search", "?" and bad payloads are done
//                 if (!strcmp(command, "on")) lamp(true);
//                 device.state(lampOn ? "on=1" : "on=0");      // after every command, changed or not
//
// A momentary event (a button press, motion, a doorbell): put e=1 into the ui ("t=switch2.1;e=1") and call
//
//   device.event("press", "b1");                               // "@event" = "press=b1;n=<0..255>"
//
// The number goes up by one with every event and wraps after 255, so a listener tells two presses apart and
// sees what it missed. An event changes no state: send the state too when it changed.
//
// On ready it sends, in the order the device rules ask for: subscribe "#search", "$panel" and "$view"
// when set, "$name", "$ui", the last "$state", then "#notify" with the CID.
//
// A group (several boards share one channel and one state; the app writes the state, there are no
// commands):
//
//   setup():      device.beginGroup("#switch", "Shared switch:HOME", "t=switch3.1");
//   onMessage():  const char* state = device.groupState(tag, type, payload, size);
//                 if (state) { char v[4]; if (iosignal::stateValue(state, "s1", v, sizeof(v))) out(v[0] == '1'); }
//   A press:      device.state("s1=1;s2=0;s3=0");               // writes the shared state
//
// A group does not send its state on connect (it must not overwrite the shared one).
// Read one key of a state with iosignal::stateValue() (IOSignalBinding.h), never with strstr():
// "s1=" is also found inside "s11=".
#ifndef IOSignalDevice_h
#define IOSignalDevice_h

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "IOSignalUi.h"

// The largest state text kept for "?" and for a reconnect (bytes, without the NUL).
#ifndef IOSIGNAL_DEVICE_STATE_MAX
# if defined(__AVR__)
#  define IOSIGNAL_DEVICE_STATE_MAX 48
# else
#  define IOSIGNAL_DEVICE_STATE_MAX 160
# endif
#endif

// The largest group channel name ("#switch"), without the NUL.
#ifndef IOSIGNAL_DEVICE_CHANNEL_MAX
# define IOSIGNAL_DEVICE_CHANNEL_MAX 23
#endif

namespace iosignal {

// A received payload as text, or nullptr when it is not a NUL-terminated TEXT payload. Check every
// payload with this before it is read as a string.
inline const char* textPayload(uint8_t payloadType, const uint8_t* payload, size_t payloadSize) {
  if (payloadType != 1 /* PAYLOAD_TYPE::TEXT */ || !payload || !payloadSize) return nullptr;
  if (!memchr(payload, 0, payloadSize)) return nullptr;
  return (const char*)payload;
}

}  // namespace iosignal

// IO: IOSignal, or a stand-in with the same subscribe(), signal(tag, text), cid and ready() in host tests.
template <class IO>
class IOSignalDeviceT {
 public:
  explicit IOSignalDeviceT(IO& io) : _io(io) { _state[0] = 0; _channel[0] = 0; }

  // A device with its own CID. name: "name" or "name:category"; ui: buttons ("on,off") or the extended
  // form ("t=light.1"), nullptr or "" for none. Both are kept by pointer: they must stay valid.
  void begin(const char* name, const char* ui = nullptr) {
    _channel[0] = 0;
    _name = name;
    _ui = ui;
  }

  // A group on a channel ("#switch"). ui must be the extended form ("t=switch2.1" or "p=1").
  // Returns false (and stays a plain device) when the channel name is not "#..." or too long.
  bool beginGroup(const char* channel, const char* name, const char* ui) {
    _channel[0] = 0;
    _name = name;
    _ui = ui;
    if (!channel || channel[0] != '#' || !channel[1]) return false;
    const size_t n = strlen(channel);
    if (n > IOSIGNAL_DEVICE_CHANNEL_MAX) return false;
    memcpy(_channel, channel, n + 1);
    return true;
  }

  bool isGroup() const { return _channel[0] != 0; }

  // A new $name ("name:category"), sent at once when connected.
  void name(const char* name) {
    _name = name;
    if (_io.ready() && _name) send("$name", _name);
  }

  // A screen ($panel) and a picture ($view) as JSON text, kept by pointer. Put p=1 / v=1 into the ui.
  // Set them before the connection is ready: they are sent before $name and $ui.
  void panel(const char* json) { _panel = json; }
  void view(const char* json) { _view = json; }

  // Keeps the state without sending it (before the connection, or to prepare the first one).
  // Returns false when the text does not fit IOSIGNAL_DEVICE_STATE_MAX; the old state is kept then.
  bool setState(const char* text) {
    if (!text) return false;
    const size_t n = strlen(text);
    if (n > IOSIGNAL_DEVICE_STATE_MAX) return false;
    memcpy(_state, text, n + 1);
    return true;
  }

  // The device's state now: kept, and sent when connected. Call it after every command, also when
  // nothing changed (the app's waiting mark clears on it). For a group it writes the shared state.
  bool state(const char* text) {
    if (!setState(text)) return false;
    if (_io.ready()) send("$state", _state);
    return true;
  }

  // A momentary event on "@event": name (1 to 15 lowercase letters and digits) and an optional value (up to 23
  // bytes, no ';'), numbered here. Returns false when it was not sent: not connected, a group (groups send no
  // events), or a name or value that breaks the rule. The ui must carry e=1 for apps to listen.
  bool event(const char* name, const char* value = nullptr) {
    if (isGroup() || !_io.ready()) return false;
    char text[iosignal::EVENT_BYTES];
    if (!iosignal::formatEvent(text, sizeof(text), name, value, _eventNumber)) return false;
    _eventNumber++;
    _io.signal("@event", text);
    return true;
  }

  // The last state given to state() or setState(), or received for the group.
  const char* lastState() const { return _state; }

  // Call from the sketch's ready callback.
  void onReady() {
    _io.subscribe("#search");
    if (isGroup()) {
      char tag[IOSIGNAL_DEVICE_CHANNEL_MAX + 8];
      _io.subscribe(tagOf(tag, sizeof(tag), "$state"));
    }
    if (_panel) send("$panel", _panel);
    if (_view) send("$view", _view);
    if (_name) send("$name", _name);
    // An empty $ui clears one stored by an earlier sketch.
    send("$ui", _ui ? _ui : "");
    if (!isGroup() && _state[0]) send("$state", _state);
    notify();
  }

  // Call for every message. Returns a command for this device ("on", "level=70", a button name), or
  // nullptr when the message was something else or was handled here: "#search" is answered, "?" gets
  // the last state again, and a payload that is not NUL-terminated text is dropped.
  // A group has no commands: use groupState().
  const char* command(const char* tag, uint8_t payloadType, const uint8_t* payload, size_t payloadSize) {
    if (!tag) return nullptr;
    if (!strcmp(tag, "#search")) { notify(); return nullptr; }
    if (isGroup() || strcmp(tag, "@")) return nullptr;
    const char* text = iosignal::textPayload(payloadType, payload, payloadSize);
    if (!text) return nullptr;
    if (!strcmp(text, "?")) {
      send("$state", _state);
      return nullptr;
    }
    return text;
  }

  // Call for every message of a group device. Returns the shared state when this message brought
  // one (it is kept: lastState()), or nullptr. "#search" is answered here.
  const char* groupState(const char* tag, uint8_t payloadType, const uint8_t* payload, size_t payloadSize) {
    if (!tag) return nullptr;
    if (!strcmp(tag, "#search")) { notify(); return nullptr; }
    if (!isGroup()) return nullptr;
    char own[IOSIGNAL_DEVICE_CHANNEL_MAX + 8];
    if (strcmp(tag, tagOf(own, sizeof(own), "$state"))) return nullptr;
    const char* text = iosignal::textPayload(payloadType, payload, payloadSize);
    if (!text || !setState(text)) return nullptr;
    return _state;
  }

 private:
  // "@$name" for a device, "#ch$name" for a group.
  const char* tagOf(char* out, size_t n, const char* suffix) const {
    const char* head = isGroup() ? _channel : "@";
    const size_t a = strlen(head), b = strlen(suffix);
    if (a + b + 1 > n) { out[0] = 0; return out; }
    memcpy(out, head, a);
    memcpy(out + a, suffix, b + 1);
    return out;
  }

  void send(const char* suffix, const char* text) {
    char tag[IOSIGNAL_DEVICE_CHANNEL_MAX + 8];
    _io.signal(tagOf(tag, sizeof(tag), suffix), text);
  }

  void notify() { _io.signal("#notify", isGroup() ? _channel : _io.cid); }

  IO& _io;
  const char* _name = nullptr;
  const char* _ui = nullptr;
  const char* _panel = nullptr;
  const char* _view = nullptr;
  uint8_t _eventNumber = 0;
  char _channel[IOSIGNAL_DEVICE_CHANNEL_MAX + 1];
  char _state[IOSIGNAL_DEVICE_STATE_MAX + 1];
};

#if defined(ARDUINO)
#include <IOSignal.h>

// IOSignal with the ready() the helper asks for.
struct IOSignalDeviceLink {
  explicit IOSignalDeviceLink(IOSignal& io) : io(io), cid(io.cid) {}
  IOSignal& io;
  const char* cid;
  bool ready() const { return io.state == IO_READY; }
  void subscribe(const char* tag) { io.subscribe(tag); }
  void signal(const char* tag, const char* text) { io.signal(tag, text); }
};

class IOSignalDevice : public IOSignalDeviceT<IOSignalDeviceLink> {
 public:
  explicit IOSignalDevice(IOSignal& io) : IOSignalDeviceT<IOSignalDeviceLink>(_link), _link(io) {}

 private:
  IOSignalDeviceLink _link;
};
#endif

#endif
