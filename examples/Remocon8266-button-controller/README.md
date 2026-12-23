# Remocon8266 버튼 제어기

Remocon8266 보드의 버튼으로 4채널 릴레이 보드(esp8266-relay4ch)를 CID로 제어합니다. 버튼 4개로 릴레이 1~4를, D6 버튼으로 전체를 토글하고 OLED에 상태를 보여 줍니다. 기본 대상은 스케치의 DEFAULT_TARGET(the-cid)이고, 웹앱 카드나 CLI에서 target=<cid>로 재부팅 전까지 바꿀 수 있습니다. 웹 설정판(web-setup)은 대상과 버튼 동작을 브라우저에서 바꾸고 저장합니다.

## 준비물

- 보드: Remocon8266 보드 (D1 mini 기반)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 장치 제어 화면에 Relay Control 카드가 나옵니다. 대상 CID 입력칸은 웹앱의 text 위젯이 필요하고, 없으면 r1~r4 버튼만 나옵니다
- 연동: esp8266-relay4ch 보드: 제어 대상. 기본 CID는 스케치의 DEFAULT_TARGET(the-cid)이며, 장치 키로 고정된 릴레이 보드의 CID로 바꿉니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO16 (D0) | SW1 버튼 → 릴레이 1 | 외부 풀업 |
| GPIO0 (D3) | SW2 버튼 → 릴레이 2 | 내부 풀업 |
| GPIO14 (D5) | SW3 버튼 → 릴레이 3 | 내부 풀업 |
| GPIO13 (D7) | SW4 버튼 → 릴레이 4 | 내부 풀업 |
| GPIO12 (D6) | 외부 버튼, 다른 쪽은 GND → 릴레이 전체 | 내부 풀업. 하나라도 켜져 있으면 전체 끄기, 모두 꺼져 있으면 전체 켜기 |
| GPIO4 (D2), GPIO5 (D1) | SSD1306 128x64 OLED | I2C SDA, SCL. 맨 위는 대상 CID, 가운데는 릴레이 1~4, 맨 아래는 이 제어기의 CID입니다. |

## 사용 순서

기본 소스 `Remocon8266-button-controller.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다. DEFAULT_TARGET을 릴레이 보드의 CID로 바꿉니다. 제어기에 장치 키를 쓰려면 릴레이와 다른 키를 io.auth()에 씁니다.
2. 릴레이 보드에 esp8266-relay4ch를 올리고 장치 키로 CID를 고정합니다.
3. arduino-cli compile --upload -p <포트> --fqbn esp8266:esp8266:d1_mini 로 업로드합니다(Arduino IDE는 LOLIN(WEMOS) D1 R2 & mini).
4. OLED에 Relay <대상 CID>와 상자 4개가 나오면 버튼을 눌러 봅니다. 맨 아래 줄은 이 제어기의 CID입니다.
5. SW1~SW4는 릴레이 1~4 토글, D6 버튼은 전체 토글(하나라도 켜져 있으면 모두 끔)입니다. 대상의 상태를 받기 전에는 보내지 않습니다.
6. 대상을 잠시 바꾸려면 카드의 Target CID에 입력하거나 remocon pub "<제어기 cid>@" "target=<cid>" 를 보냅니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 제어기 | 서버 | `#search` | `구독` | 앱의 검색에 답합니다. |
| 제어기 | 서버 | `@$panel` | `화면 JSON (text, value, buttons)` | Target CID 입력칸, 릴레이 상태, r1~r4, all 버튼 화면입니다. $ui보다 먼저 보내 보관시킵니다. |
| 제어기 | 서버 | `@$name` | `Relay Control:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 제어기 | 서버 | `@$ui` | `p=1;b=r1,r2,r3,r4,all` | p=1은 자체 화면을 @$panel로 보낸다는 뜻이고, b는 화면을 모르는 앱이 보여 줄 버튼입니다. 서버에 보관됩니다. |
| 제어기 | 서버 | `@$state` | `target=the-cid;relays=0001;link=1` | 대상 CID, 릴레이 상태, 대상 연결 여부입니다. |
| 제어기 | 서버 | `<target>@$state` | `구독` | 보관된 릴레이 상태를 바로 받고, 이후 변경을 받습니다. |
| 앱 | 제어기 | `<cid>@` | `target=2001` | 대상을 바꿉니다. 재부팅하면 DEFAULT_TARGET으로 돌아갑니다(web-setup은 저장). 1~12자, 공백과 @ # $ ; = 은 안 됩니다. |
| 앱 | 제어기 | `<cid>@` | `r1 ~ r4` | 해당 릴레이를 토글합니다. 버튼 SW1~SW4와 같습니다. |
| 앱 | 제어기 | `<cid>@` | `all` | 대상의 r1~r4를 모두 끄거나(하나라도 켜져 있으면) 모두 켭니다. all=0 또는 all=1 명령 하나를 보냅니다. |
| 제어기 | 릴레이 | `<target>@` | `r1=1` | 현재 상태의 반대 값을 보냅니다. |
| 릴레이 | 제어기 | `<target>@$state` | `r1=1;r2=0;r3=0;r4=1` | OLED와 카드 상태를 갱신합니다. |
| 서버 | 제어기 | `<target>@$state` | `close` | 대상이 끊기면 link=0이 되고 버튼이 멈춥니다. 다시 접속하면 이어집니다. |

## 참고

- text 위젯을 모르는 앱은 @$panel 화면 전체를 쓰지 않고 ui의 r1~r4, all 버튼만 보여 줍니다.
- 릴레이 상태를 모르면(link=0) 토글 명령을 보내지 않습니다.
- 릴레이와 같은 키로 인증하면 한쪽이 로그아웃되므로 별도 키를 씁니다.
- web-setup은 저장된 target 설정이 있으면 DEFAULT_TARGET보다 먼저 씁니다. 보드 설정 페이지에서 target의 '스케치 기본값으로'를 고르면 DEFAULT_TARGET으로 돌아갑니다.

## 두 소스의 차이

- [`Remocon8266-button-controller.ino`](Remocon8266-button-controller.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 맡깁니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 제어 대상 | 상수 `DEFAULT_TARGET`. 카드나 CLI의 `target=<cid>`는 재부팅하면 사라집니다 | 보드 설정 `target`. 카드·CLI·브라우저에서 바꾼 값을 저장합니다 |
| 버튼이 하는 일 | 릴레이 1~4 토글, 전체 토글(고정) | 보드 설정 `b1`~`b5`. 비우면 같은 동작이고, 다른 장치·그룹 채널도 됩니다 |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값과 장치 키를 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `Relay Control:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Relay Control:HOME`이고, 예를 들어 `거실 조명:1층`이면 앱에 "거실 조명"이 1층 탭에 나옵니다. `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면(`:1층`) 이름은 `Relay Control`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |
| `target` | `the-cid` | 제어할 릴레이 보드(esp8266-relay4ch)의 CID입니다(예: `1413`). 기본값 `the-cid`는 자리 표시라 실제 CID로 바꿔야 동작합니다. 앱 카드의 Target CID 칸이나 원격 명령 `target=<cid>`로도 바뀝니다. |
| `b1` | (비움) | SW1을 눌렀을 때 할 일입니다. 비우면 대상의 `r1`을 토글합니다. 직접 정하려면 `r1=1`(켜기), `all=0`(모두 끄기), `lamp1:toggle`(다른 장치), `#lab:s2`(그룹 채널)처럼 씁니다. 원격 명령 `b1=r3`으로도 바뀝니다. |
| `b2` | (비움) | SW2. 비우면 `r2` 토글. 쓰는 법은 b1과 같습니다. |
| `b3` | (비움) | SW3. 비우면 `r3` 토글. 쓰는 법은 b1과 같습니다. |
| `b4` | (비움) | SW4. 비우면 `r4` 토글. 쓰는 법은 b1과 같습니다. |
| `b5` | (비움) | D6 버튼. 비우면 `all`: 하나라도 켜져 있으면 모두 끄고, 모두 꺼져 있으면 모두 켭니다. 쓰는 법은 b1과 같습니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/Remocon8266-button-controller/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 보드 설정 target에 릴레이 보드의 CID를 넣습니다. 지우면 DEFAULT_TARGET으로 돌아갑니다. 예전 버전이 EEPROM에 저장한 대상은 처음 부팅할 때 한 번 옮겨집니다.
4. 버튼마다 하는 일은 보드 설정 b1~b5(SW1~SW4, D6 버튼)입니다. 비워 두면 릴레이 1~4 토글과 전체 토글이고, 'r1'(릴레이 1 토글), 'r2=1'(릴레이 2 켜기), 'all'(모두 토글), 'all=0'(모두 끄기), 'lamp1:toggle'(다른 장치), '#lab:s2'(그룹 채널)처럼 넣거나 remocon pub "<제어기 cid>@" "b5=all=0" 으로 바꿉니다. 형식은 IOSignal 라이브러리의 IOSignalBinding.h 맨 위에 있습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-button-controller
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/Remocon8266-button-controller/web-setup
```
