# Remocon8266 scanner (주변 장치 목록과 세부 정보)

Remocon8266 보드가 앱처럼 #search를 보내 같은 공유기의 장치를 찾고, 이름 목록을 OLED에 보여 줍니다. 버튼으로 목록을 움직여 고르면 그 장치의 CID, 이름, 분류, 타입(또는 버튼 목록), 상태를 보여 주고 상태가 바뀌면 바로 갱신합니다.

## 준비물

- 보드: Remocon8266 보드 (D1 mini 기반) (폴더의 회로도 PDF 참고)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 장치 카드의 scan 버튼으로 다시 찾습니다
- 연동: 같은 공유기의 IOSignal 장치: #search에 #notify로 답하는 장치(다른 예제 보드, bayo.tv 등)가 목록에 나옵니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO16 (D0) | SW1 위: 목록 위로 / 이전 장치 | 외부 풀업 |
| GPIO0 (D3) | SW2 왼쪽: 다시 찾기 / 목록으로 | 내부 풀업 |
| GPIO14 (D5) | SW3 아래: 목록 아래로 / 다음 장치 | 내부 풀업 |
| GPIO13 (D7) | SW4 오른쪽: 세부 정보 열기 | 내부 풀업 |
| GPIO4, GPIO5 | SSD1306 OLED (SDA, SCL) | I2C |

## 사용 순서

기본 소스 `Remocon8266-scanner.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. 같은 공유기에서 다른 예제 보드나 bayo.tv, remocon.kr 장치를 켜 둡니다.
3. 스케치를 업로드합니다. 접속하면 'Searching...' 뒤에 찾은 장치의 이름이 목록으로 나옵니다(한 화면에 3개).
4. SW1·SW3으로 고르고 SW4로 엽니다. CID, 이름, 분류(cat), 타입(ui), 상태(st)가 나옵니다. 열린 동안 상태가 바뀌면 바로 갱신됩니다.
5. 세부 화면에서 SW1·SW3은 이전·다음 장치, SW2는 목록으로 돌아갑니다. 목록에서 SW2는 다시 찾습니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#notify` | `구독` | 검색에 답하는 장치들의 CID를 받습니다. |
| 장치 | 같은 공유기의 장치 | `#search` |  | 접속할 때와 SW2(다시 찾기), 앱 카드의 scan 버튼에서 보냅니다. |
| 다른 장치 | 장치 | `#notify` | `<cid>` | 검색에 자기 CID로 답합니다. 최대 16대까지 목록에 넣습니다. |
| 장치 | 서버 | `<cid>@$name, $ui` | `구독` | 서버에 보관된 이름(이름:분류)과 화면 정보(t=타입 또는 버튼 목록)를 바로 받습니다. |
| 장치 | 서버 | `<cid>@$state` | `구독` | 세부 화면을 연 장치만 구독합니다. 닫으면 구독을 풉니다. |
| 서버 | 장치 | `<cid>@$state` | `close` | 장치가 끊기면 목록에 x로 표시합니다. |
| 장치 | 서버 | `@$name` | `Remocon8266 Scanner:HOME` | 이 보드의 이름과 분류입니다. |
| 장치 | 서버 | `@$ui` | `scan` | 앱 카드의 버튼입니다. 누르면 다시 찾습니다. |
| 장치 | 서버 | `@$state` | `devices=3;open=<cid>` | 찾은 장치 수와 열어 본 장치입니다. |

## 참고

- #search는 같은 공인 IP(같은 공유기)에만 전달됩니다. 앱(remocon.kr)이 장치를 찾는 방식과 같습니다.
- 타입은 $ui의 t= 값(예: switch3.1), p=1이면 own panel, 버튼 목록이면 btn 뒤에 목록을 보여 줍니다.
- 값이 두 개 이상인 상태(bayo.tv 등)는 첫 값만 보여 줍니다.
- 이름은 u8g2의 unifont 한글 폰트(16px)로 그립니다. 다시 찾기는 모든 구독을 풀고 처음부터 찾습니다.
- (web-setup 소스) 2026-11-17 Remocon8266 보드에서 확인: 접속과 scan 명령에서 #search, 같은 공유기의 bayo.tv와 시험 장치 4대(한글 이름)를 찾아 목록에 표시, SW1~SW4로 이동·열기·뒤로, 세부 화면의 CID·이름·분류·타입·상태(사용자가 OLED로 확인).

## 두 소스의 차이

- [`Remocon8266-scanner.ino`](Remocon8266-scanner.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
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
| `name` | `Remocon8266 Scanner:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Remocon8266 Scanner:HOME`이고, `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면 이름은 `Remocon8266 Scanner`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/Remocon8266-scanner/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-scanner
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-scanner/web-setup
```
