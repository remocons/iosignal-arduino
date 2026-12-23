# ODROID-GO remocon (휴대용 리모컨)

ODROID-GO가 앱처럼 #search를 보내 같은 공유기의 장치를 찾고, 분류 탭별 목록으로 보여 줍니다. 장치를 열면 공식 타입의 조작(스위치, 슬라이더, 버튼, 선택)이나 버튼 목록을 조이스틱과 A·B 버튼으로 쓰고, 장치의 그림($view 또는 타입의 기본 그림)과 상태를 320x240 화면에 보여 줍니다.

## 준비물

- 보드: ODROID-GO (ESP32, 16MB 플래시, 4MB PSRAM, ILI9341 320x240) (라이브러리 LovyanGFX 1.3.0. 화면은 PSRAM의 320x240 16비트 스프라이트에 그려 한 번에 보냅니다)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 장치 카드의 scan 버튼으로 다시 찾습니다
- 연동: 같은 공유기의 IOSignal 장치: #search에 #notify로 답하는 장치(다른 예제 보드, 가상 장치, bayo.tv 등)를 찾아 제어합니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| 18, 23, 19, 21, 5, 14 | 내장 LCD ILI9341 | SPI SCK, MOSI, MISO, DC, CS와 백라이트(PWM). 리셋 핀은 연결되어 있지 않습니다. |
| 32, 33, 13, 39 | A, B, MENU, START 버튼 | 내부 풀업, 누르면 LOW. VOLUME(0), SELECT(27)는 쓰지 않습니다. |
| 35 (Y), 34 (X) | 조이스틱 | 아날로그. 약 4095면 위·왼쪽, 약 1800이면 아래·오른쪽, 0 근처면 가운데 |
| 36 | 배터리 전압 | 1/2 분압. 머리줄에 전압을 보여 줍니다(배터리 없이 USB로만 켜면 표시하지 않음) |
| 25 | 스피커 앰프 | 잡음이 나지 않게 LOW로 꺼 둡니다 |

## 사용 순서

기본 소스 `odroid-go-remocon.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. Arduino 라이브러리 매니저에서 LovyanGFX를 설치합니다.
2. 스케치를 올리기 전에 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
3. 보드는 ODROID ESP32, Partition Scheme은 Minimal SPIFFS (Large APPS with OTA) 또는 No OTA로 골라 업로드합니다.
4. 배선은 없습니다. 화면과 버튼은 ODROID-GO에 들어 있습니다.
5. 목록: 조이스틱 ↑↓ 이동, ←→ 분류 탭, A 열기, MENU 다시 찾기.
6. 장치: ↑↓ 조작 고르기, A 누르기(스위치, 버튼, 선택 보내기), ←→ 슬라이더·선택 값 바꾸기(누르고 있으면 반복, 손을 떼고 0.3초 뒤 슬라이더 값을 보냄), B 목록으로.
7. START는 화면 밝기를 4단계로 바꿉니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 같은 공유기의 장치 | `#search` |  | 접속할 때, MENU 버튼, 앱 카드의 scan 버튼에서 보냅니다. |
| 다른 장치 | 장치 | `#notify` | `<cid>` | 검색에 자기 CID로 답합니다. 최대 24대까지 목록에 넣습니다. |
| 장치 | 서버 | `<cid>@$name, $ui, $state` | `구독` | 찾은 장치마다 구독합니다. 분류 탭은 $name의 첫 : 뒤에서 만들고, 없으면 미분류입니다. |
| 장치 | 서버 | `<cid>@$view` | `구독` | 연 장치의 $ui에 v=1이 있을 때만 구독합니다. 없으면 공식 타입의 기본 그림을 씁니다. |
| 장치 | 다른 장치 | `<cid>@` | `on, off, s1=1, level=70 …` | 고른 조작의 명령입니다. 장치가 $state로 답하면 '보냄...' 표시가 풀리고, 3초 안에 답이 없으면 '응답 없음'. |
| 서버 | 장치 | `<cid>@$state` | `close` | 장치가 끊기면 목록에 'x 끊김'으로 표시합니다. |
| 장치 | 서버 | `@$name` | `ODROID-GO Remocon:HOME` | 이 보드의 이름과 분류입니다(web-setup은 보드 설정 name). |
| 장치 | 서버 | `@$ui` | `scan` | 앱 카드의 버튼입니다. 누르면 다시 찾습니다. |
| 장치 | 서버 | `@$state` | `devices=3;open=<cid>` | 찾은 장치 수와 열어 본 장치입니다. |

## 참고

- cardputer-remocon과 같은 규칙과 공식 타입 표를 씁니다: 공식 타입(t=) → b= 버튼 → 예전 버튼 목록. 장치가 직접 정한 화면($panel, p=1)은 읽지 않으므로 그런 장치는 타입이나 b= 버튼으로 보입니다.
- 키보드가 없어 Cardputer의 '명령 직접 입력'은 없습니다.
- 화면 설정을 스케치에 직접 적습니다. LovyanGFX 자동 감지(LGFX_AUTODETECT)를 쓰면 다른 보드를 시험하는 동안 GPIO33(B) 설정이 바뀌어 B가 늘 눌린 것으로 읽힙니다. 버튼 핀은 화면 초기화 뒤에 설정합니다.
- 조이스틱 위·왼쪽을 놓으면 값이 4095에서 0으로 내려가며 아래·오른쪽 구간을 잠깐 지나갑니다. 방향은 40ms 동안 같은 값일 때만 받아들여, 놓을 때 반대 방향이 눌리지 않게 합니다.
- 그림은 bulb, fan, relays, thermo, blind, text를 그립니다. 모르는 kind는 그리지 않습니다. 그림이 없는 장치는 상태를 key value 줄로 보여 줍니다.
- 한글은 LovyanGFX의 efontKR_14 글꼴로 그립니다. 이 글꼴 때문에 프로그램이 1.2MB를 넘어 Minimal SPIFFS 분할이 필요합니다.
- (web-setup 소스) 2026-11-22 ODROID-GO에서 확인: Wi-Fi 접속, #search로 같은 공유기 장치를 찾아 목록에 표시, 조이스틱과 A·B로 장치를 열어 제어하는 것을 화면으로 확인.
- (web-setup 소스) 2026-11-22 remocon.kr에서 확인: ODROID-GO Remocon 카드가 HOME 분류에 나오고 scan 버튼을 누르면 보드가 다시 찾음.
- 업로드가 중간에 실패하면 Upload Speed를 460800으로 낮춥니다.
- 2026-12-23 ODROID-GO에서 확인(Wi-Fi는 보드에 저장된 값을 쓰고, 버튼은 시리얼로 대신 누름): 기본 소스로 #search에 답한 장치 8대 표시, relay1.1 켜기·끄기, iris.2의 압축 상태(on=1;h=30;b=60)를 LED별 값으로 표시, 색상·밝기 바꾸기.

## 두 소스의 차이

- [`odroid-go-remocon.ino`](odroid-go-remocon.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |
| Wi-Fi 연결 화면 | 접속하려는 `WIFI_SSID`를 보여 줍니다 | 보드 설정 페이지의 주소를 보여 줍니다 |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값을 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `ODROID-GO Remocon:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 기본값은 `ODROID-GO Remocon:HOME`이고, `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면 이름은 `ODROID-GO Remocon`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/odroid-go-remocon/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 브라우저 설치가 'Failed to initialize'(BOOT 버튼을 누르라는 안내)로 멈추면: ODROID-GO에는 BOOT 버튼이 따로 없고 VOLUME 버튼(GPIO0)이 그 역할입니다. VOLUME을 누른 채 전원 스위치를 껐다 켜고(화면이 켜지지 않으면 다운로드 모드), 그대로 '이 보드에 설치'를 누릅니다. 설치가 끝나면 전원을 껐다 켭니다. 그 전에 USB 케이블을 다시 꽂고, 보드 설정 페이지 같은 다른 탭의 시리얼 연결을 닫습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:odroid_esp32:PartitionScheme=min_spiffs examples/odroid-go-remocon
arduino-cli compile --fqbn esp32:esp32:odroid_esp32:PartitionScheme=min_spiffs examples/odroid-go-remocon/web-setup
```
