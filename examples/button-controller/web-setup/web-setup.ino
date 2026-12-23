// button-controller, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../button-controller.ino. README.md lists the differences.

// A controller with two buttons for another device: a 4-channel relay board, a light, a group...
// What each button does is a board setting (IOSignalButtons.h, IOSignalBinding.h):
//   target  the device to control (CID), e.g. the relay board's
//   b1, b2  empty: the default (two buttons: all on, all off; or channel 1 and 2 of a 2-channel target)
//           "r1"  toggle relay 1      "r2=1"  relay 2 on      "all"  all off when any is on, else all on
//           "lamp1:toggle"  another device      "#lab:s2"  a group channel
// Set them over USB on https://arduino.iosignal.net/wifi/ (with Wi-Fi), or remotely:
//   remocon pub "<this cid>@" "b2=r3"      remocon pub "<this cid>@" "target=?k3vd"
// The card in the web app shows the target and its state, and its b1 and b2 buttons press the buttons.
// Buttons connect a pin to GND (internal pull-up).
#include <IOSignal.h>
#include <IOSignalConfig.h>
// This board's $state holds the target and both settings: more than the helper's default 160 bytes.
#define IOSIGNAL_DEVICE_STATE_MAX 200
#include <IOSignalDevice.h>
#include <IOSignalButtons.h>
#include <string.h>

#if defined(ESP8266)
const uint8_t PIN_B1 = 14, PIN_B2 = 12;   // D1 mini D5, D6
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
const uint8_t PIN_B1 = 9, PIN_B2 = 10;    // GPIO 9 is the BOOT button on most C3 boards
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
const uint8_t PIN_B1 = 0, PIN_B2 = 4;     // GPIO 0 is the BOOT button
#else
const uint8_t PIN_B1 = 13, PIN_B2 = 14;
#endif

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";

WiFiClient client;
IOSignal io;
IOSignalConfig config;
IOSignalDevice device(io);  // the connect sequence, the search reply, "?" and the text check
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "Button Control:HOME");
// The device to control, and what each button does to it (see the top of this file).
IOSignalSetting target(config, "target", "Target CID", "the-cid", IOSignalSetting::CID, IOSignalSetting::REMOTE);
IOSignalSetting b1(config, "b1", "Button 1 (empty: default)", "", IOSignalSetting::TEXT, IOSignalSetting::REMOTE);
IOSignalSetting b2(config, "b2", "Button 2 (empty: default)", "", IOSignalSetting::TEXT, IOSignalSetting::REMOTE);
const IOSignalButtons::Button BUTTONS[] = { { PIN_B1, &b1 }, { PIN_B2, &b2 } };
IOSignalButtons buttons(io, target, BUTTONS, 2);

// $name "name:category" from the board setting 'name'. The helper keeps the pointer.
char nameText[iosignal::NAME_BYTES + 1];
void makeName() { iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "Button Control"); }

// The controller's own state: target=?k3vd;link=1;b1=r1;b2= (link: the target's state is known).
// send false: only kept, for the helper to send in its place of the connect sequence.
void publishState(bool send = true) {
  char text[IOSIGNAL_DEVICE_STATE_MAX + 1];
  snprintf(text, sizeof(text), "target=%s;link=%c;b1=%s;b2=%s", buttons.target(), buttons.state() ? '1' : '0',
           buttons.valid(0) ? b1.value() : "?", buttons.valid(1) ? b2.value() : "?");
  if (send) device.state(text);  // kept, and sent when connected
  else device.setState(text);
}

void stateChanged() { publishState(); }

void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  publishState(false);
  device.onReady();   // subscribe "#search", $name, $ui, $state, "#notify"
  buttons.onReady();  // the targets' states
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  if (buttons.onMessage(tag, type, payload, size)) return;  // a target's state
  // "#search" and "?" are answered in command(); it returns only a command for this board.
  const char* text = device.command(tag, type, payload, size);
  if (!text) return;
  Serial.print("CMD ");
  Serial.println(text);
  buttons.command(text);  // b1, b2 (press), b1=..., b2=..., target=...
  publishState();         // also for unknown commands, so the app stops waiting
}

void setup() {
  Serial.begin(115200);
  Serial.println();
  // Wi-Fi, server and device key: set over USB, or the sketch values.
  config.begin(Serial, "Button Control", WIFI_SSID, WIFI_PASS);
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) { makeName(); device.name(nameText); });  // sent at once when connected
  config.setServer("io.iosignal.net", 55488);
  config.printServer();
  makeName();
  device.begin(nameText, "b1,b2");  // $name and $ui: the card's buttons press button 1 and 2

  buttons.onLog([](const char* line) { Serial.println(line); });
  buttons.onChange(stateChanged);
  buttons.begin();
  Serial.print("TARGET ");
  Serial.println(buttons.target());
  publishState(false);  // the state at start

  io.setRxBuffer(256);  // the targets' states
  io.setLog([](const char* line) { Serial.println(line); });
  io.onReady(onReady);
  io.onMessage(onMessage);
  if (config.key()) io.auth(config.key());  // a device key set over USB, else anonymous
  io.begin(&client, config.host(), config.port());
}

void loop() {
  config.loop();  // USB setup requests, Wi-Fi reconnect
  if (config.connected()) io.loop();
  buttons.loop();
}
