# ODROID-GO bayo.tv 리모컨

같은 공유기의 bayo.tv 화면을 #search로 찾아, 지금 나오는 영상의 제목·채널·챕터·카테고리·좋아요·음량을 320x240 화면에 보여 주고 ODROID-GO의 버튼으로 재생·일시정지, 이전·다음(챕터 우선), 음량, 음소거, 카테고리 이동, 좋아요를 보냅니다.

## 준비물

- 보드: ODROID-GO (ESP32, 16MB 플래시, 4MB PSRAM, ILI9341 320x240) (라이브러리 LovyanGFX 1.3.0. 화면은 PSRAM의 320x240 16비트 스프라이트에 그려 한 번에 보냅니다)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://bayo.tv 를 같은 공유기의 브라우저에서 열어 둡니다. remocon.kr 장치 카드의 scan 버튼으로 다시 찾습니다
- 연동: bayo.tv 화면: #search에 #notify로 답하고 $name(bayo.tv:tv), $state(state=playing과 영상 정보), $categories를 보관합니다. <cid>@로 받은 명령을 실행합니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| 18, 23, 19, 21, 5, 14 | 내장 LCD ILI9341 | SPI SCK, MOSI, MISO, DC, CS와 백라이트(PWM). 리셋 핀은 연결되어 있지 않습니다. |
| 32, 33 | A, B 버튼 | A 재생/일시정지, B 좋아요. 내부 풀업, 누르면 LOW. 버튼은 5ms마다 읽는 따로 된 작업이 20ms 동안 같은 값일 때만 눌림으로 받아, 화면을 그리는 동안 누른 것도 놓치지 않고 떨림으로 두 번 눌리지 않습니다 |
| 13, 0, 27, 39 | MENU, VOLUME, SELECT, START 버튼 | MENU 스크린 목록, VOLUME 음소거, SELECT 이전 카테고리, START 다음 카테고리(목록 화면에서는 화면 밝기). 내부 풀업, 누르면 LOW |
| 35 (Y), 34 (X) | 조이스틱 | ↑↓ 음량(누르고 있으면 반복), ←→ 이전·다음. 아날로그: 약 4095면 위·왼쪽, 약 1800이면 아래·오른쪽 |
| 2 | 파란 LED | 명령을 보낼 때 잠깐 켜집니다 |
| 36 | 배터리 전압 | 1/2 분압. 머리줄에 전압을 보여 줍니다(배터리 없이 USB로만 켜면 표시하지 않음) |
| 25 | 스피커 앰프 | 잡음이 나지 않게 LOW로 꺼 둡니다 |

## 사용 순서

기본 소스 `odroid-go-bayo.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. Arduino 라이브러리 매니저에서 LovyanGFX를 설치합니다.
2. 스케치를 올리기 전에 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다. bayo.tv 채널의 화면을 찾으려면 BAYO_CHANNEL에 채널 이름을 넣습니다(비우면 같은 공유기).
3. 보드는 ODROID ESP32, Partition Scheme은 Minimal SPIFFS (Large APPS with OTA) 또는 No OTA로 골라 업로드합니다.
4. 같은 공유기의 PC나 TV 브라우저에서 https://bayo.tv 를 열어 둡니다. 보드가 화면을 찾으면 첫 화면을 바로 제어합니다.
5. A 재생/일시정지, B 좋아요, ←→ 이전·다음(챕터가 있는 영상은 챕터), ↑↓ 음량, VOLUME 음소거, SELECT·START 이전·다음 카테고리.
6. MENU는 스크린 목록입니다: ↑↓ 고르기, A 제어하기, MENU 다시 찾기, START 화면 밝기, B 돌아가기.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 같은 공유기의 장치 | `#search` |  | 접속할 때, 목록의 MENU, 앱 카드의 scan 버튼에서 보냅니다. 채널(BAYO_CHANNEL, web-setup은 보드 설정 channel)을 정하면 bayo:<channel>:search로 보냅니다. |
| bayo.tv 화면 | 장치 | `#notify` | `<cid>` | 채널을 정하면 bayo:<channel>:notify. 답한 장치마다 $name을 구독해 화면인지 봅니다(분류 tv, 또는 이름에 bayo.tv·screen·스크린·바플). 화면이 아니면 구독을 끊습니다. |
| 장치 | 서버 | `<cid>@$state` | `구독` | 화면마다 구독합니다. 값은 ["state=playing", {title, author, chapterTitle, chapterCount, chapters.index, categoryId, favorite, volume, muted}] 두 값입니다. |
| 장치 | 서버 | `<cid>@$categories` | `구독` | 제어하는 화면만 구독해 카테고리 id의 이름을 보여 줍니다. 이름을 모르는 카테고리는 id를 보여 줍니다. |
| 장치 | bayo.tv 화면 | `<cid>@` | `playToggle, left, right, vol+, vol-, mute, up, down, favorite` | left·right는 챕터가 있으면 챕터, 없으면 영상을 옮깁니다. up·down은 이전·다음 카테고리입니다. 화면이 $state를 다시 보내면 화면이 바뀝니다. |
| 서버 | 장치 | `<cid>@$state` | `close` | 화면 페이지를 닫거나 새로 고치면 '연결 끊김'으로 보이고, 3초 뒤부터 10초마다 다시 찾습니다(새로 고친 페이지는 CID가 바뀜). |
| 장치 | 서버 | `@$name` | `ODROID-GO TV Remote:HOME` | 이 보드의 이름과 분류입니다(web-setup은 보드 설정 name). |
| 장치 | 서버 | `@$ui` | `scan` | 앱 카드의 버튼입니다. 누르면 다시 찾습니다. |
| 장치 | 서버 | `@$state` | `screens=1;screen=<cid>` | 찾은 화면 수와 제어하는 화면입니다. |

## 참고

- bayo.tv 리모컨 페이지와 같은 명령을 씁니다. 명령 결과(<cid>@result)는 요청 ID를 보내지 않으므로 받지 않고, 바뀐 $state로 확인합니다.
- 보드 이름에 bayo.tv나 screen을 넣지 않습니다. bayo.tv 리모컨 페이지가 이 보드를 화면으로 잘못 알 수 있습니다.
- 화면 설정을 스케치에 직접 적습니다. LovyanGFX 자동 감지(LGFX_AUTODETECT)를 쓰면 GPIO33(B) 설정이 바뀌어 B가 늘 눌린 것으로 읽힙니다. 버튼 핀은 화면 초기화 뒤에 설정합니다.
- 조이스틱 방향은 40ms 동안 같은 값일 때만 받아들여, 위·왼쪽을 놓을 때 반대 방향이 눌리지 않게 합니다(odroid-go-remocon과 같음).
- 화면: 제목을 가장 크게 보여 줍니다. 챕터가 있는 영상은 지금 챕터 제목을 큰 글씨(efontKR_24) 2줄로, 영상 제목을 그 아래 보통 글씨 4줄까지 전부 보여 주고, 챕터가 없으면 영상 제목을 큰 글씨 4줄까지 보여 줍니다. 음량은 머리줄 오른쪽에 작은 스피커 그림과 숫자로만 보여 주고, 그 오른쪽에 이 보드의 CID와 배터리 전압을 보여 줍니다. 글꼴에 없는 글자(이모지, 다른 문자)가 이어지면 네모 하나로 줄입니다(받을 때 한 번 검사). 챕터가 있으면 영상 제목은 노랑.
- 한글은 LovyanGFX의 efontKR_14와 efontKR_24 글꼴로 그립니다. 이 글꼴 때문에 프로그램이 1.8MB가 되어 Minimal SPIFFS 분할이 필요합니다.
- 제어를 화면보다 먼저 합니다: 버튼은 5ms마다 읽는 따로 된 작업(우선순위 2)이 잡고 loop 처음에 명령을 보낸 뒤 화면을 그립니다. 화면은 바뀔 때만 다시 그리고(한글 글꼴은 글자 폭을 재는 데 시간이 걸려 글자마다 한 번만 잼), 연결에는 TCP 지연(Nagle)을 끕니다.
- (web-setup 소스) 2026-11-22 ODROID-GO에서 확인: Wi-Fi 접속, bayo.tv 화면 표시와 배치, 글꼴에 없는 글자를 네모 하나로 줄이는 것, A 재생/일시정지가 바로 되고 한 번 누르면 한 번만 동작하는 것.
- 버튼을 인터럽트로 읽으면 뗄 때의 떨림을 두 번째 눌림으로 받을 수 있어, 5ms마다 읽는 작업을 씁니다.
- 업로드가 중간에 실패하면 Upload Speed를 460800으로 낮춥니다.
- 2026-12-23 ODROID-GO에서 확인(Wi-Fi는 보드에 저장된 값을 쓰고, 버튼은 시리얼로 대신 누름): 기본 소스로 bayo.tv 화면 찾기, 카테고리 이름 27개 받기, 시험용 화면에 명령 9가지(playToggle, favorite, vol+, vol-, mute, left, right, up, down)를 보내고 바뀐 상태 받기.

## 두 소스의 차이

- [`odroid-go-bayo.ino`](odroid-go-bayo.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |
| bayo.tv 채널 | 상수 `BAYO_CHANNEL` | 보드 설정 `channel`. 바꾸면 바로 다시 찾습니다 |
| Wi-Fi 연결 화면 | 접속하려는 `WIFI_SSID`를 보여 줍니다 | 보드 설정 페이지의 주소를 보여 줍니다 |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값을 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `ODROID-GO TV Remote:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 기본값은 `ODROID-GO TV Remote:HOME`이고, `:`가 없으면 분류 없이 이름만 보냅니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |
| `channel` | (비움) | bayo.tv 화면 채널입니다(화면 주소 https://bayo.tv/1/<채널>의 <채널>, 글자·숫자·_·-). 비우면 같은 공유기의 화면을 찾습니다. 바꾸면 바로 다시 찾습니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/odroid-go-bayo/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 브라우저 설치가 'Failed to initialize'(BOOT 버튼을 누르라는 안내)로 멈추면: ODROID-GO에는 BOOT 버튼이 따로 없고 VOLUME 버튼(GPIO0)이 그 역할입니다. VOLUME을 누른 채 전원 스위치를 껐다 켜고(화면이 켜지지 않으면 다운로드 모드), 그대로 '이 보드에 설치'를 누릅니다. 설치가 끝나면 전원을 껐다 켭니다. 그 전에 USB 케이블을 다시 꽂고, 보드 설정 페이지 같은 다른 탭의 시리얼 연결을 닫습니다.
4. 원하면 보드 설정 channel에 bayo.tv 채널을 넣습니다. 비우면 같은 공유기의 화면을 찾습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:odroid_esp32:PartitionScheme=min_spiffs examples/odroid-go-bayo
arduino-cli compile --fqbn esp32:esp32:odroid_esp32:PartitionScheme=min_spiffs examples/odroid-go-bayo/web-setup
```
