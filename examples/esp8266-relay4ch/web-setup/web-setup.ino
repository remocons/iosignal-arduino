// esp8266-relay4ch, web-setup version: Wi-Fi, server, device key and board settings are set from a browser over USB.
// The installable firmware on https://arduino.iosignal.net is built from this file.
// The plain version, with everything written in the sketch, is ../esp8266-relay4ch.ino. README.md lists the differences.

/*
 *  IOSignal device example: ESP-12F 4-channel relay board
 *
 *  remocon.kr shows it as a 4-channel relay (relay4.1).
 *    Relays 1-4 are on GPIO13, 12, 14 and 16. Commands: r1=1 ... r4=0, all=1, all=0.
 *    The names L (built-in LED, GPIO2) and A-D toggle an output; they are for IR
 *    routers that do not know the state.
 *    A push button between IO5 (GPIO5) and GND toggles all relays: if any relay is on,
 *    all turn off, otherwise all turn on. It works without the server too.
 *    Its $name is the board setting "name" ("Relay4CH:HOME" by default); Remocon8266-button-controller can control this board.
 *
 *  Setup: connect a USB-TTL adapter to the programming port, hold IO0 to GND while
 *  resetting, upload, then release IO0 and reset. Set Wi-Fi over the same adapter on
 *  https://arduino.iosignal.net/wifi/ (the board keeps it), or put it (and an optional device
 *  key) in _secrets.h / edit WIFI_SSID and WIFI_PASS below. The page can also set another
 *  IOSignal server and a device key.
 *
 *  [kr] ESP-12F 4채널 릴레이 보드를 relay4 타입으로 제어합니다. 업로드할 때 IO0을 GND에 연결합니다.
 *       IO5와 GND 사이의 버튼을 누르면 릴레이 전체를 토글합니다(하나라도 켜져 있으면 모두 끔).
 *
 *  Taeo Lee <sixgen@gmail.com>
 *  https://github.com/remocons/iosignal-arduino
 *  MIT License
 */


#include <Arduino.h>
#include <IOSignal.h>
#include <IOSignalConfig.h>
#include <IOSignalDevice.h>
#include <Bounce2.h>

#define BUTTON_PIN 5  // IO5 on the IO header; the other side of the button goes to GND

// Wi-Fi values (and an optional device key) can go in _secrets.h next to this sketch,
// which keeps them out of version control. Leave the placeholders to use the Wi-Fi set over USB.
#if __has_include("_secrets.h")
#include "_secrets.h"
#endif
#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "WIFI_SSID"
#define SECRET_WIFI_PASS "WIFI_PASS"
#endif
const char* WIFI_SSID = SECRET_WIFI_SSID;
const char* WIFI_PASS = SECRET_WIFI_PASS;

WiFiClient client;
IOSignalConfig config;
IOSignal io;
IOSignalDevice device(io);  // the connect sequence, the search reply, "?" and the text check
// $name, the device name and its app tab ("name:category"): board setting 'name'. Empty uses the sketch's
// default; without ':' there is no category (미분류). A change is sent at once.
IOSignalSetting nameSetting(config, "name", "Name & category (name:category)", "Relay4CH:HOME");
char nameText[64];  // $name as sent: the board setting 'name', formatted

Bounce2::Button aBtn = Bounce2::Button();

char states[] = "10000";
char last_states[] = "10000";
uint8_t pinMap[] = { 2, 13, 12, 14, 16};


// Kept by the helper (for "?" and a reconnect) and sent when connected.
void publishState() {
  char text[32];
  snprintf(text, sizeof(text), "r1=%c;r2=%c;r3=%c;r4=%c", states[1], states[2], states[3], states[4]);
  device.state(text);
}

void stateChange(int i){
  //local
  char state = states[i];
  if( state != last_states[i] ){
    digitalWrite( pinMap[i] , states[i] - '0' );
    last_states[i] = state;
  }
  Serial.print("states: ");
  Serial.println( states);

  // for remote peers.
  publishState();
}


// Sets relays 1-4 to '0' or '1' and sends the state once.
void setAll(char state){
  for(int i = 1; i <= 4; i++){
    states[i] = state;
    if( states[i] != last_states[i] ){
      digitalWrite( pinMap[i], states[i] - '0' );
      last_states[i] = states[i];
    }
  }
  Serial.print("states: ");
  Serial.println( states);
  publishState();
}

// The button: any relay on turns all off, otherwise all on (like the all command of a controller).
void toggleAll(){
  bool anyOn = false;
  for(int i = 1; i <= 4; i++) if( states[i] == '1' ) anyOn = true;
  setAll( anyOn ? '0' : '1' );
}

void toggle(int i){
  char state = states[i];
   if( state == '1'){
      states[i] = '0';
   }else{
      states[i] = '1';
   }
   stateChange(i);
}



void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  pinMode(12, OUTPUT);
  digitalWrite(12, LOW);
  pinMode(13, OUTPUT);
  digitalWrite(13, LOW);
  pinMode(14, OUTPUT);
  digitalWrite(14, LOW);
  pinMode(16, OUTPUT);
  digitalWrite(16, LOW);

  aBtn.attach( BUTTON_PIN, INPUT_PULLUP );
  aBtn.interval(5); // debounce interval in milliseconds
  aBtn.setPressedState(LOW);


  Serial.begin(115200);
  Serial.println();
  // Wi-Fi, server and device key: set over USB, or the sketch values.
  config.begin( Serial, "Relay4CH", WIFI_SSID, WIFI_PASS );
  nameSetting.maxLength(64);
  nameSetting.onChange([](const char*) {
    iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "Relay4CH");
    device.name(nameText);  // sent at once when connected
  });
#ifdef SECRET_ID_KEY
  config.setKey( SECRET_ID_KEY ); // optional key (id.key) from _secrets.h; one set over USB wins
#endif
  config.setServer( "io.iosignal.net", 55488 );
  config.printServer();
  // $name "name:category" (the board setting 'name') and $ui; the helper sends them on ready.
  iosignal::formatNameSetting(nameText, sizeof(nameText), nameSetting.value(), "Relay4CH");
  device.begin(nameText, "t=relay4.1");
  publishState();  // kept: the first $state goes out on ready
  io.setRxBuffer( 200 );
  io.setLog( [](const char* line) { Serial.println(line); } );
  io.onReady( &onReady );
  io.onMessage( &onMessage );
  if ( config.key() ) io.auth( config.key() ); // a device key set over USB, else anonymous
  io.begin( &client, config.host(), config.port() );
}


void loop() {
    aBtn.update();
    if( aBtn.pressed() ) toggleAll(); // works offline; the state is sent only while connected
    config.loop(); // USB setup requests, Wi-Fi reconnect
    if ( config.connected() ) io.loop();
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
  const char *c = device.command(tag, payloadType, payload, payloadSize);
  if (!c) return;

  if( c[0] == 'r' && c[1] >= '1' && c[1] <= '4' && c[2] == '=' && (c[3] == '0' || c[3] == '1') && c[4] == 0 ){
    states[c[1] - '0'] = c[3];
    stateChange(c[1] - '0');
  }else if( strcmp(c, "all=1") == 0 || strcmp(c, "all=0") == 0 ){
    setAll(c[4]);
  // The name commands below are for IR routers, which do not know the state.
  }else if( strcmp(c, "L") == 0){
    toggle(0);
  }else if( strcmp(c, "A") == 0){
    toggle(1);
  }else if( strcmp(c, "B") == 0){
    toggle(2);
  }else if( strcmp(c, "C") == 0){
    toggle(3);
  }else if( strcmp(c, "D") == 0){
    toggle(4);
  }else{
    publishState(); // Unknown commands still get a reply.
  }
}