# Remocon8266 basic (웹앱 제어와 OLED 상태)

웹앱(remocon.kr)에서 Remocon8266 보드의 출력 3개(내장 LED, OUT1, OUT2)를 3구 스위치로 제어하고, 바뀐 상태와 누가 바꿨는지를 OLED에 보여 줍니다. SW1~SW3은 보드에서 출력을 토글하고 SW4는 CID·IP·서버를 보여 줍니다.

## 준비물

- 보드: Remocon8266 보드 (D1 mini 기반) (폴더의 회로도 PDF 참고)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면 (3구 스위치 switch3.1)

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO16 (D0) | SW1: s1(내장 LED) 토글 | 외부 풀업 |
| GPIO0 (D3) | SW2: s2(OUT1) 토글 | 내부 풀업 |
| GPIO14 (D5) | SW3: s3(OUT2) 토글 | 내부 풀업 |
| GPIO13 (D7) | SW4: 접속 정보 화면 | 내부 풀업 |
| GPIO4, GPIO5 | SSD1306 OLED (SDA, SCL) | I2C |
| GPIO15 (D8) | OUT1: LED, 네오픽셀, 서보 등 |  |
| GPIO12 (D6) | OUT2 |  |

## 사용 순서

기본 소스 `Remocon8266-basic.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. 스케치를 업로드합니다. OLED 첫 줄에 CID가 나오고 LED, OUT1, OUT2 상자가 보입니다.
3. 같은 공유기에 연결한 브라우저로 https://remocon.kr 을 엽니다(이 페이지의 직접 해 보기에서도 됩니다).
4. Remocon8266 카드의 1번(LED), 2번(OUT1), 3번(OUT2) 스위치를 누르면 OLED 상자가 채워지고 아래 줄에 'app s2=1'처럼 표시됩니다.
5. 보드의 SW1~SW3을 누르면 출력이 바뀌고 앱 카드도 따라 바뀝니다('SW1 s1=1'). SW4는 CID, IP, 서버를 보여 줍니다.
6. remocon pub "<cid>@msg" "안녕하세요" 처럼 보낸 글은 OLED에 6초 동안 나옵니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `@$name` | `Remocon8266:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `@$ui` | `t=switch3.1` | 공식 타입 switch3.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. |
| 장치 | 서버 | `@$state` | `s1=0;s2=0;s3=0` | 현재 상태입니다. 서버에 보관됩니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 접속했음을 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 시작할 때, 1초 뒤, 이후 15초마다 보냅니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 검색에 자기 CID로 답합니다. |
| 앱 | 서버 | `<cid>@$name, $ui, $state` | `구독` | 보관된 이름, 버튼(타입), 상태를 바로 받아 카드를 만듭니다. |
| 앱 | 장치 | `<cid>@` | `s2=1` | 앱의 스위치가 값을 지정하는 명령을 보냅니다. 장치가 받는 태그는 @입니다. |
| 장치 | 앱 | `@$state` | `s1=0;s2=1;s3=0` | 명령을 처리한 뒤 상태를 보냅니다. 앱의 대기 표시가 풀립니다. |
| 서버 | 앱 | `<cid>@$state` | `close` | 장치가 끊기면 서버가 보내고 카드가 사라집니다. |
| 앱 | 장치 | `<cid>@msg` | `문자열` | OLED에 6초 동안 표시합니다(한글 가능). 규칙 문서에 없는 예제 전용 명령입니다. |
| 장치 | 앱 | `@$state` | `s1=1;s2=1;s3=0` | 보드의 SW1~SW3으로 바꿔도 상태를 보내 앱 카드가 따라 바뀝니다. |

## 참고

- s1은 내장 LED, s2는 OUT1, s3은 OUT2입니다. 내장 LED는 active low라 값을 반전합니다.
- all=1·all=0(모두 켜기·끄기)도 받고 상태를 한 번 보냅니다.
- OLED 아래 줄은 마지막 변경과 출처입니다: app(웹앱·CLI 명령), SW1~SW3(보드 버튼).
- 예전 Remocon8266 예제의 출력 제어 부분입니다. bayo.tv 버튼은 Remocon8266-tv, 주변 장치 목록은 Remocon8266-scanner로 나눴습니다.
- (web-setup 소스) 2026-11-17 Remocon8266 보드에서 확인: 원격 s2=1, s3=1, all=0, all=1, s1=0, @msg(한글), 알 수 없는 명령에 상태 응답.
- (web-setup 소스) 2026-11-17 사용자가 OLED(CID, 출력 상자, 마지막 변경, @msg 한글 표시)와 SW1~SW4, 앱 카드 반영을 확인했습니다.

## 두 소스의 차이

- [`Remocon8266-basic.ino`](Remocon8266-basic.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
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

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `Remocon8266:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Remocon8266:HOME`이고, `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면 이름은 `Remocon8266`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/Remocon8266-basic/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-basic
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-basic/web-setup
```
