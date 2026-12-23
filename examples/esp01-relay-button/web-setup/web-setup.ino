// esp01-relay-button, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../esp01-relay-button.ino. README.md lists the differences.

/*
 *  IOSignal device example: ESP-01 relay and button
 *
 *  remocon.kr shows it as a 1-channel relay (relay1.1): r1 = the relay on GPIO0.
 *  The button on GPIO2 toggles the relay. Serial (TX GPIO1, RX GPIO3) stays free for the logs and
 *  the board settings page.
 *  GPIO0 and GPIO2 must be HIGH at boot: an active-low relay module keeps the relay off then.
 *  Written for the ESP-01. An ESP-01S has the same pins (its blue LED is on GPIO2) but was not tested.
 *
 *  Set Wi-Fi over the USB-TTL adapter on https://arduino.iosignal.net/wifi/ (the board keeps it);
 *  the page can also set another IOSignal server, a device key and the board setting 'name'.
 *  Or write the Wi-Fi in WIFI_SSID and WIFI_PASS below. Then open https://remocon.kr.
 *
 *  [kr] ESP-01의 릴레이(GPIO0)를 1채널 릴레이(relay1.1)로 제어하고, GPIO2 버튼으로 토글합니다.
 *       시리얼은 늘 켜져 있어 설정 페이지가 언제든 응답합니다.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <string.h>
#include <Bounce2.h>
#include <IOSignalDevice.h>

#define RELAY_PIN    0
#define BUTTON_PIN   2
// Most ESP-01 relay modules turn the relay on with LOW. Use false for a module that turns on with HIGH
// (the relay may then click on for a moment at boot, while GPIO0 is HIGH).
#define RELAY_ACTIVE_LOW true

#define WIFI_SSID    "WIFI_SSID"
#define WIFI_PASS    "WIFI_PASS"

IOSignalConfig config;
WiFiClient client;
IOSignal io;
IOSignalDevice device(io);  // the connect sequence, the search reply, "?" and the text check
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "ESP01-Relay-Btn:HOME");

Bounce2::Button button = Bounce2::Button();
bool relayOn = false;

char nameText[64];  // $name as sent: the board setting 'name', formatted

// Kept by the helper (for "?" and a reconnect) and sent when connected.
void publishState() { device.state(relayOn ? "r1=1" : "r1=0"); }

void setRelay(bool on) {
  relayOn = on;
  digitalWrite(RELAY_PIN, on != RELAY_ACTIVE_LOW ? HIGH : LOW);
  publishState();
}

void onReady() {
  Serial.print("READY CID: ");
  Serial.println(io.cid);
  device.onReady();  // subscribe "#search", $name, $ui, $state, "#notify"
}

void onMessage(char *tag, uint8_t payloadType, uint8_t *payload, size_t payloadSize) {
  // "#search" and "?" are answered in command(); it returns only a command for this device
  // (non-text and unterminated payloads are dropped there).
  const char *c = device.command(tag, payloadType, payload, payloadSize);
  if (!c) return;

  // r1=1 / r1=0, all=1 / all=0 (device rules: channel keys), and on / off / toggle (a device with one channel).
  // Anything else gets the state.
  Serial.print("CMD ");
  Serial.println(c);
  if (strcmp(c, "r1=1") == 0 || strcmp(c, "all=1") == 0 || strcmp(c, "on") == 0) setRelay(true);
  else if (strcmp(c, "r1=0") == 0 || strcmp(c, "all=0") == 0 || strcmp(c, "off") == 0) setRelay(false);
  else if (strcmp(c, "toggle") == 0) setRelay(!relayOn);
  else publishState();
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);  // off

  // GPIO2 must be HIGH at reset; the pull-up keeps it there and the button pulls it to GND.
  button.attach(BUTTON_PIN, INPUT_PULLUP);
  button.interval(5);  // debounce, ms
  button.setPressedState(LOW);

  Serial.begin(115200);  // logs and the board settings page
  // Wi-Fi, server and device key: stored over USB, or the sketch values.
  config.begin(Serial, "ESP01-Relay-Btn", WIFI_SSID, WIFI_PASS);
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) {
    iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "ESP01-Relay-Btn");
    device.name(nameText);  // sent at once when connected
  });
  config.setServer("io.iosignal.net", 55488);
  config.printServer();
  // $name "name:category" (the board setting 'name') and $ui; the helper sends them on ready.
  iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "ESP01-Relay-Btn");
  device.begin(nameText, "t=relay1.1;b=r1=1,r1=0");  // the type, and buttons for apps without it
  publishState();  // kept: the first $state goes out on ready

  io.setRxBuffer(200);
  io.onReady(onReady);
  io.onMessage(onMessage);
  if (config.key()) io.auth(config.key());  // a device key set over USB, else anonymous
  io.begin(&client, config.host(), config.port());
}

void loop() {
  config.loop();  // USB setup requests, Wi-Fi reconnect
  if (config.connected()) io.loop();
  button.update();
  if (button.pressed()) setRelay(!relayOn);
}
