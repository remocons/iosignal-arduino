# WiFi 공유 스위치 (가장 간단한 예제)

#switch 그룹에 참여해 공유 상태를 시리얼로 출력합니다. 하드웨어 없이 통신만 확인하는 가장 간단한 예제이고, 상수 OUT_PIN과 BUTTON_PIN(web-setup은 보드 설정)으로 출력 핀(LED·릴레이)과 버튼 핀을 정하면 s1을 따르는 릴레이나 s1을 토글하는 버튼 보드가 됩니다.

## 준비물

- 보드: ESP-01 (ESP8266)
- 보드: ESP8266 D1 mini (브라우저 설치는 ESP-01과 같은 ESP8266 펌웨어(1MB)를 씁니다)
- 보드: ESP32 개발 보드
- 보드: ESP32-C3 Super Mini
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| OUT_PIN | LED 또는 릴레이 | s1을 따릅니다. OUT_ON이 LOW면 LOW가 켜짐(내장 LED), HIGH면 HIGH가 켜짐(릴레이 모듈). 예: ESP-01 릴레이 보드 0, D1 mini 내장 LED 2, ESP32-C3 Super Mini 8 |
| BUTTON_PIN | 버튼 (GND로) | 누르면 s1을 바꿔 그룹 상태 전체를 다시 씁니다(s2, s3는 유지). 내부 풀업. 예: ESP-01 GPIO0, 버튼이 RX에 있는 보드 3, D1 mini D5(14) |

## 사용 순서

기본 소스 `wifi-simple.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. LED·릴레이나 버튼을 쓰면 OUT_PIN, OUT_ON, BUTTON_PIN을 바꾸고 업로드합니다. 그냥 두면(-1) 핀을 쓰지 않습니다.
3. 시리얼 모니터 115200을 엽니다.
4. 같은 공유기에 연결한 브라우저로 https://remocon.kr 을 엽니다.
5. 공유 스위치를 눌러 시리얼에 s1=1 같은 값이 나오는지, 출력 핀이 따라오는지 봅니다. 버튼을 누르면 앱의 s1도 바뀝니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#switch$state` | `구독` | 공유 상태를 구독합니다. 보관된 값이 있으면 바로 받습니다. |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `#switch$name` | `공유 스위치:HOME` | 그룹 이름과 분류입니다. 구성원 모두 같은 값을 보냅니다. 분류는 앱이 그룹 카드를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `#switch$ui` | `t=switch3.1` | 공식 타입 switch3.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. 그룹은 확장형만 씁니다. |
| 장치 | 앱 | `#notify` | `#switch` | 그룹은 CID 대신 채널 이름으로 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 그룹을 찾습니다. |
| 장치 | 앱 | `#notify` | `#switch` | 구성원마다 답하고 앱은 하나로 합칩니다. |
| 앱 | 장치 | `#switch$state` | `s1=1;s2=0;s3=0` | 앱이 전체 문자열을 다시 씁니다. 구성원은 자기 키를 읽습니다. |
| 장치 | 그룹 | `#switch$state` | `s1=1;s2=0;s3=0` | button 핀을 누르면 s1만 바꿔 그룹 상태 전체를 씁니다. 구성원 모두와 앱이 받습니다. |

## 참고

- 기본은 값을 출력만 하고 핀은 제어하지 않습니다(OUT_PIN, BUTTON_PIN 모두 -1).
- 비공개 예제 esp-d1-switch-button, esp01-relay-passive, esp01-relay-passive-control, esp01-relay-passive-control-woryboard를 보드 설정으로 합쳤습니다(2026-11-16).
- ESP-01은 GPIO1(TX)을 출력이나 버튼으로 쓰면 시리얼이 멈춥니다. web-setup은 시리얼로 보드 설정을 하므로 다른 핀을 쓰세요.

## 두 소스의 차이

- [`wifi-simple.ino`](wifi-simple.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 출력·버튼 핀 | 상수 `OUT_PIN`, `OUT_ON`, `BUTTON_PIN` | 보드 설정 `out`, `out_high`, `button`. 바꾸면 보드가 재시작합니다 |
| 그룹 이름($name) | 스케치의 `$name` 값 | 보드 설정 `name` |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `공유 스위치:HOME` | 그룹 카드의 이름과 분류 탭을 `이름:분류`로 함께 정합니다. 구성원 모두 이 값을 그룹 `$name`으로 보내므로 같은 그룹의 보드에는 같은 값을 넣으세요. 기본값은 `공유 스위치:HOME`이고, `:`가 없으면 분류 없이 미분류 탭에 나옵니다. 이름을 비우면(`:1층`) 이름은 `공유 스위치`입니다. |
| `out` | `-1` | s1을 따르는 출력 핀(LED나 릴레이)입니다. -1이면 쓰지 않습니다. 예: ESP-01 릴레이 보드 `0`, D1 mini 내장 LED `2`, ESP32-C3 Super Mini 내장 LED `8`. 바꾸면 보드가 재시작합니다. |
| `out_high` | `0` | 출력이 켜질 때의 전압입니다. `1`이면 HIGH가 켜짐(대부분의 릴레이 모듈), `0`이면 LOW가 켜짐(보드 내장 LED). 바꾸면 보드가 재시작합니다. |
| `button` | `-1` | s1을 토글하는 버튼 핀입니다(GND로 연결, 내부 풀업). -1이면 쓰지 않습니다. 누르면 s2, s3는 그대로 두고 s1만 바꿔 그룹 상태를 씁니다. 예: ESP-01 `0`, D1 mini D5 `14`. 바꾸면 보드가 재시작합니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/wifi-simple/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. LED·릴레이나 버튼을 쓰면 보드 설정 out, out_high, button을 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:generic examples/wifi-simple
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/wifi-simple
arduino-cli compile --fqbn esp32:esp32:esp32 examples/wifi-simple
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/wifi-simple
arduino-cli compile --fqbn esp8266:esp8266:generic examples/wifi-simple/web-setup
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/wifi-simple/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32 examples/wifi-simple/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/wifi-simple/web-setup
```
