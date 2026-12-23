// d1-mini-led-button, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../d1-mini-led-button.ino. README.md lists the differences.

/*
 *  IOSignal device example: ESP8266 D1 mini
 *
 *  remocon.kr shows it as a light (light.1): on, off, toggle.
 *    The built-in LED (GPIO2, active low) is the light.
 *    A button on GPIO14 (D5, to GND) toggles it.
 *
 *  Wi-Fi: upload, then set it over USB on https://arduino.iosignal.net/wifi/ (the board keeps it),
 *  or write it in the sketch (then the sketch values are used at every boot). The same page can
 *  set another IOSignal server and a device key.
 *  Then open https://remocon.kr in a browser on the same router.
 *
 *  [kr] D1 mini의 내장 LED를 전등 타입으로 켜고 끕니다. D5 버튼으로도 토글합니다.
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
#define BUTTON_PIN    14
#define BUILTIN_LED   2

Bounce2::Button aBtn = Bounce2::Button();
IOSignalConfig config;
WiFiClient client;
IOSignal io;
IOSignalDevice device(io);  // the connect sequence, the search reply, "?" and the text check
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "D1-mini:HOME");
char nameText[64];  // $name as sent: the board setting 'name', formatted

// Kept by the helper (for "?" and a reconnect) and sent when connected.
void publishState() { device.state(digitalRead(BUILTIN_LED) == LOW ? "on=1" : "on=0"); }

void deviceOn(){
  digitalWrite(BUILTIN_LED, LOW);
  device.state("on=1");
}

void deviceOff(){
  digitalWrite(BUILTIN_LED, HIGH);
  device.state("on=0");
}

void deviceToggle(){
  int nextState = !digitalRead(BUILTIN_LED);
  Serial.println( nextState);
  digitalWrite(BUILTIN_LED, nextState);
   if( !nextState){  // active low
    deviceOn();
   }else{
    deviceOff();
   }
}


void setup() {  
  pinMode( BUILTIN_LED , OUTPUT);
  digitalWrite( BUILTIN_LED , HIGH);  //
  
  aBtn.attach( BUTTON_PIN, INPUT_PULLUP ); 
  aBtn.interval(5); // debounce interval in milliseconds
  aBtn.setPressedState(LOW); 

  Serial.begin(115200);
  Serial.println();
  // Wi-Fi, server and device key: set over USB, or the sketch values.
  config.begin( Serial, "D1-mini", "WIFI_SSID", "WIFI_PASS" );
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) {
    iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "D1-mini");
    device.name(nameText);  // sent at once when connected
  });
  config.setServer( "io.iosignal.net", 55488 );
  config.printServer();
  // $name "name:category" (the board setting 'name') and $ui; the helper sends them on ready.
  iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "D1-mini");
  device.begin(nameText, "t=light.1");
  device.setState("on=0");  // the first $state goes out on ready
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
  aBtn.update();
  if ( aBtn.pressed() ) {
    deviceToggle();
    Serial.println("button");
    delay(100);
  }  
}

void onReady()
{
  Serial.print("onReady cid: ");
  Serial.println( io.cid );
  device.onReady(); // subscribe "#search", $name, $ui, $state, "#notify"
}

void onMessage( char *tag, uint8_t payloadType, uint8_t* payload, size_t payloadSize)
{
  // signal message info
  Serial.print(">> signal tag: " );
  Serial.print( tag );
  Serial.print(" type: " );
  Serial.print( payloadType );
  Serial.print(" size: " );
  Serial.println( payloadSize );

  if( iosignal::textPayload(payloadType, payload, payloadSize) ){
    Serial.print("string payload: " );
    Serial.println( (char *)payload  );
  }

  // "#search" and "?" are answered in command(); it returns only a command for this device
  // (non-text and unterminated payloads are dropped there).
  const char *command = device.command(tag, payloadType, payload, payloadSize);
  if (!command) return;

  if( strcmp(command, "on") == 0){
    deviceOn();
  }else if( strcmp(command, "off") == 0){
    deviceOff();
  }else if( strcmp(command, "toggle") == 0){
    deviceToggle();
  } else {
    publishState(); // Unknown commands still get a reply.
  }
}
