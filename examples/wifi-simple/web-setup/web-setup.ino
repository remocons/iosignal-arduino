// wifi-simple, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../wifi-simple.ino. README.md lists the differences.

/*
 *  IOSignal device example: the simplest Wi-Fi client (ESP8266, ESP32)
 *
 *  Joins the shared switch group #switch (switch3.1) and prints the
 *  shared state to serial (115200). No other hardware is needed.
 *  remocon.kr shows the group as one "공유 스위치" card.
 *
 *  Optional hardware, set as board settings (no rebuild; the board restarts to apply a pin):
 *    out       a pin that follows s1: an LED, or a relay   (-1: none)
 *    out_high  1: on is HIGH (most relay modules), 0: on is LOW (on-board LEDs)
 *    button    a pin with a button to GND that toggles s1  (-1: none)
 *  For example: ESP-01 relay board out=0 out_high=1, ESP-01 button button=0 (or 3 on a board whose
 *  button is on RX), D1 mini LED and button out=2 button=14, ESP32-C3 Super Mini LED out=8.
 *
 *  Setup: upload, then set Wi-Fi and these settings over USB on https://arduino.iosignal.net/wifi/
 *  (the board keeps them), or write WIFI_ID and WIFI_KEY below. Then open https://remocon.kr on the
 *  same router. The same page can set another IOSignal server and a device key.
 *
 *  [kr] 공유 스위치 그룹(#switch)에 참여해 상태를 시리얼로 출력합니다. 하드웨어 없이 통신만 확인합니다.
 *       보드 설정 out(출력 핀, s1을 따름), out_high(켜짐이 HIGH인지), button(버튼 핀, s1 토글)을 넣으면
 *       LED·릴레이·버튼 보드가 됩니다. 예: ESP-01 릴레이 out=0 out_high=1, D1 mini out=2 button=14.
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */

#if !defined(ESP8266) && !defined(ESP32)
 #error "Select an ESP8266 or ESP32 board for this example."
#endif
#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <Bounce2.h>
#include <IOSignalDevice.h>
#include <IOSignalBinding.h>
#include <string.h>
#include <stdlib.h>
#define WIFI_ID  "WIFI_SSID"
#define WIFI_KEY "WIFI_PASS"
#define SERVER_URL "io.iosignal.net"
#define SERVER_PORT 55488
#define SWITCH_CH "#switch"

WiFiClient client;
IOSignal io;
IOSignalConfig config;
// The group's connect sequence (subscribe "#search" and "#switch$state", "#switch$name", "#switch$ui",
// "#notify"), the search reply, the text check and the group's last $state.
IOSignalDevice device(io);
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "공유 스위치:HOME");
// Optional output and button (pins, -1 for none). Read at boot: a change restarts the board.
IOSignalSetting outSetting(config, "out", "Output pin, follows s1 (-1: none)", "-1", IOSignalSetting::INT, IOSignalSetting::RESTART);
IOSignalSetting outHighSetting(config, "out_high", "Output on is HIGH (relay 1, LED 0)", "0", IOSignalSetting::BOOL, IOSignalSetting::RESTART);
IOSignalSetting buttonSetting(config, "button", "Button pin, toggles s1 (-1: none)", "-1", IOSignalSetting::INT, IOSignalSetting::RESTART);

int outPin = -1, buttonPin = -1;
bool outHigh = false;
Bounce2::Button button;

// $name "name:category" from the board setting 'name'. The helper keeps the pointer.
char nameText[iosignal::NAME_BYTES + 1];
void makeName() { iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "공유 스위치"); }

void setOutput(bool on) {
  if (outPin >= 0) digitalWrite(outPin, on == outHigh ? HIGH : LOW);
}

// A button press: the group's state with s1 flipped (s2, s3 kept), or "s1=1;s2=0;s3=0" before any state.
// The helper keeps the group's last $state (device.lastState()).
void toggleS1() {
  char next[IOSIGNAL_DEVICE_STATE_MAX + 1];
  char value[4];
  if (!iosignal::stateValue(device.lastState(), "s1", value, sizeof(value)) || (value[0] != '0' && value[0] != '1')) {
    strcpy(next, "s1=1;s2=0;s3=0");
  } else {
    snprintf(next, sizeof(next), "%s", device.lastState());
    // The key s1 is there: the item that starts with "s1=", at the start or after a ';'.
    char* item = next;
    while (strncmp(item, "s1=", 3) != 0) item = strchr(item, ';') + 1;
    item[3] = (item[3] == '1') ? '0' : '1';
  }
  Serial.print("BUTTON "); Serial.println(next);
  device.state(next);  // writes the shared state
}

void setup() {
  Serial.begin(115200);
  // Wi-Fi, server and device key: set over USB, or the sketch values.
  config.begin( Serial, "Wi-Fi Simple", WIFI_ID, WIFI_KEY );
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) { makeName(); device.name(nameText); }); // sent at once when connected
  makeName();
  device.beginGroup(SWITCH_CH, nameText, "t=switch3.1"); // a group's $ui is the extended form (t=…)
  outSetting.range(-1, 39);
  buttonSetting.range(-1, 39);
  outPin = atoi(outSetting.value());
  outHigh = strcmp(outHighSetting.value(), "1") == 0;
  buttonPin = atoi(buttonSetting.value());
  if (outPin >= 0) { pinMode(outPin, OUTPUT); setOutput(false); }
  if (buttonPin >= 0) {
    button.attach(buttonPin, INPUT_PULLUP);
    button.interval(10);
    button.setPressedState(LOW);
  }
  config.setServer( SERVER_URL, SERVER_PORT );
  config.printServer();
  io.setRxBuffer( 200 );
  io.setLog( [](const char* line) { Serial.println(line); } );
  io.onReady( &onReady );
  io.onMessage( &onMessage );
  if ( config.key() ) io.auth( config.key() ); // a device key set over USB, else anonymous
  io.begin( &client, config.host(), config.port() );
}

void loop() {
  config.loop(); // USB setup requests, Wi-Fi reconnect
  if ( config.connected() ) io.loop();
  if ( buttonPin >= 0 ) {
    button.update();
    if ( button.pressed() && io.state == IO_READY ) toggleS1();
  }
}

void onReady()
{
  Serial.print("onReady cid: "); Serial.println( io.cid );
  // A group does not send its state on connect: the stored one arrives with the subscription.
  device.onReady();
}

void onMessage( char *tag, uint8_t payloadType, uint8_t* payload, size_t payloadSize)
{
  Serial.print(">> signal tag: " ); Serial.print( tag );
  Serial.print(" type: " ); Serial.print( payloadType );
  Serial.print(" size: " ); Serial.println( payloadSize );
  const char* text = iosignal::textPayload( payloadType, payload, payloadSize );
  if( text ){ Serial.print("string payload: " ); Serial.println( text ); }
  // "#search" is answered in groupState(); it returns the shared state when this message brought one.
  const char* state = device.groupState( tag, payloadType, payload, payloadSize );
  if( !state ) return;
  // Read only this device's key, and keep the output if the key is missing.
  char value[4];
  if( iosignal::stateValue( state, "s1", value, sizeof(value) ) ) setOutput( value[0] == '1' );
}
