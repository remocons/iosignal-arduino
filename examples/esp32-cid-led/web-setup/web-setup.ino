// esp32-cid-led, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../esp32-cid-led.ino. README.md lists the differences.

/*
  ESP32: device discovery (remocon.kr), direct CID commands and state publication.
  Wiring: GPIO 4 -> 330 ohm resistor -> LED anode; LED cathode -> GND.
  Uses an external active-high LED; no assumption about onboard LEDs.
  Wi-Fi: leave WIFI_SSID as it is and set it from https://arduino.iosignal.net/wifi/ over USB,
  or write your SSID and password below (then the sketch values are used at every boot).
  The same page can set another IOSignal server (host, port) and a device key (id.key);
  those stored values win over IO_HOST, IO_PORT below. Without a key the board is anonymous.
*/
#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <IOSignalDevice.h>
#include <string.h>

const char* WIFI_SSID = "WIFI_SSID";
const char* WIFI_PASS = "WIFI_PASS";
const char* IO_HOST = "io.iosignal.net";
const uint16_t IO_PORT = 55488;
const uint8_t LED_PIN = 4;

WiFiClient client;
IOSignal io;
IOSignalConfig config;
IOSignalDevice device(io);  // the connect sequence, the search reply, "?" and the text check
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "ESP32-LED:HOME");
// $name "name:category" from the board setting 'name'. The helper keeps the pointer.
char nameText[iosignal::NAME_BYTES + 1];
void makeName() { iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "ESP32-LED"); }
bool ledOn = false;

void publishState() { device.state(ledOn ? "on=1" : "on=0"); }  // kept, and sent when connected

void onReady() {
  Serial.print("READY CID: "); Serial.println(io.cid);
  device.onReady(); // subscribe "#search", $name, $ui, $state, "#notify"
}

void onMessage(char* tag, uint8_t type, uint8_t* payload, size_t size) {
  // "#search" and "?" are answered in command(); it returns only a command for this device
  // (NUL-terminated TEXT on "@"; anything else is dropped).
  const char* command = device.command(tag, type, payload, size);
  if (!command) return;
  if (strcmp(command, "on") == 0) ledOn = true;
  else if (strcmp(command, "off") == 0) ledOn = false;
  else if (strcmp(command, "toggle") == 0) ledOn = !ledOn;
  digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  publishState(); // Sent for every command, unknown ones too: the app waits for it.
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  config.begin(Serial, "ESP32-LED", WIFI_SSID, WIFI_PASS);
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) { makeName(); device.name(nameText); }); // sent at once when connected
  config.setServer(IO_HOST, IO_PORT);
  config.printServer();
  makeName();
  device.begin(nameText, "on,off,toggle"); // $name and $ui: three buttons
  device.setState("on=0");                 // the state at start
  io.setRxBuffer(256);
  io.setLog([](const char* line) { Serial.println(line); }); // e.g. no reply from a wrong port
  io.onReady(onReady);
  io.onMessage(onMessage);
  if (config.key()) io.auth(config.key()); // device key set over USB, or anonymous
  io.begin(&client, config.host(), config.port());
}

void loop() {
  config.loop(); // browser Wi-Fi setup over USB, reconnect while offline
  if (config.connected()) io.loop();
}
