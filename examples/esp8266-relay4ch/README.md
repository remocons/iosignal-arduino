# ESP8266 4채널 릴레이

ESP-12F 릴레이 보드의 릴레이 4개를 relay4 타입으로 제어하고, IO5 버튼으로 전체를 토글합니다.

## 준비물

- 보드: ESP-12F 4채널 릴레이 보드
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO2 | 내장 LED | L |
| GPIO13 | 릴레이 A |  |
| GPIO12 | 릴레이 B |  |
| GPIO14 | 릴레이 C |  |
| GPIO16 | 릴레이 D |  |
| GPIO5 | 푸시 버튼 (다른 쪽은 GND) | INPUT_PULLUP. 누르면 전체 토글 |

## 사용 순서

기본 소스 `esp8266-relay4ch.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. USB-TTL 어댑터를 프로그래밍 포트(GND, RX, TX, 5V)에 연결하고 IO0을 GND에 연결한 채 리셋합니다.
3. arduino-cli compile --upload -p <포트> --fqbn esp8266:esp8266:generic 로 업로드합니다(Arduino IDE는 Generic ESP8266 Module).
4. 업로드 후 IO0을 떼고 리셋하면 스케치가 실행됩니다.
5. https://remocon.kr 에서 Relay4CH 카드의 스위치와 모두 켜기/끄기를 눌러 보고, IO5 버튼을 눌러 카드의 상태가 함께 바뀌는지 확인합니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `@$name` | `Relay4CH:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `@$ui` | `t=relay4.1` | 공식 타입 relay4.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. |
| 장치 | 서버 | `@$state` | `r1=0;r2=0;r3=0;r4=0` | 현재 상태입니다. 서버에 보관됩니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 접속했음을 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 시작할 때, 1초 뒤, 이후 15초마다 보냅니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 검색에 자기 CID로 답합니다. |
| 앱 | 서버 | `<cid>@$name, $ui, $state` | `구독` | 보관된 이름, 버튼(타입), 상태를 바로 받아 카드를 만듭니다. |
| 앱 | 장치 | `<cid>@` | `r1=1` | 앱의 스위치가 값을 지정하는 명령을 보냅니다. 장치가 받는 태그는 @입니다. |
| 장치 | 앱 | `@$state` | `r1=1;r2=0;r3=0;r4=0` | 명령을 처리한 뒤 상태를 보냅니다. 앱의 대기 표시가 풀립니다. |
| 서버 | 앱 | `<cid>@$state` | `close` | 장치가 끊기면 서버가 보내고 카드가 사라집니다. |
| 장치 | 앱 | `@$state` | `r1=1;r2=1;r3=1;r4=1` | IO5 버튼을 누르면 릴레이가 하나라도 켜져 있으면 모두 끄고, 모두 꺼져 있으면 모두 켠 뒤 상태를 보냅니다. 서버에 연결되지 않았을 때도 릴레이는 바뀝니다. |

## 참고

- 폴더의 ESP12F_Relay_X4.pdf가 보드 자료입니다.
- 장치 키(id.key)를 io.auth()에 쓰면 그 키로 인증해 CID가 고정됩니다. 제어기 예제 Remocon8266-button-controller은 이 CID로 릴레이 보드를 찾습니다.
- L, A, B, C, D 이름 명령은 상태를 모르는 IR 라우터를 위해 남겼습니다. 화면에는 나오지 않습니다. 내장 LED L은 상태에 넣지 않습니다.
- 버튼은 IO 헤더의 IO5와 GND 사이에 답니다. 내부 풀업을 쓰므로 저항은 필요 없습니다. GPIO0과 GPIO15는 부팅 상태를 정하는 핀이라 버튼으로 쓰지 않았습니다.

## 두 소스의 차이

- [`esp8266-relay4ch.ino`](esp8266-relay4ch.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 맡깁니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값과 장치 키를 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `Relay4CH:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Relay4CH:HOME`이고, 예를 들어 `거실 조명:1층`이면 앱에 "거실 조명"이 1층 탭에 나옵니다. `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면(`:1층`) 이름은 `Relay4CH`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/esp8266-relay4ch/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:generic examples/esp8266-relay4ch
arduino-cli compile --fqbn esp8266:esp8266:generic examples/esp8266-relay4ch/web-setup
```
