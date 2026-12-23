# 버튼 2개 제어기

버튼 2개로 다른 장치(4채널 릴레이, 스위치, 전등)를 켜고 끕니다. 대상의 CID와 버튼마다 보낼 명령은 스케치의 상수입니다. 웹 설정판(web-setup)은 이것을 브라우저에서 바꿉니다.

## 준비물

- 보드: ESP8266 D1 mini
- 보드: ESP32 개발 보드
- 보드: ESP32-C3
- 보드: ESP32-S3
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr (제어기 카드의 b1, b2 버튼), 대상 장치
- 연동: esp8266-relay4ch

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| 버튼 1 | 푸시 버튼 → GND | D1 mini D5(GPIO14), ESP32 GPIO13, ESP32-C3 GPIO9(BOOT), ESP32-S3 GPIO0(BOOT) |
| 버튼 2 | 푸시 버튼 → GND | D1 mini D6(GPIO12), ESP32 GPIO14, ESP32-C3 GPIO10, ESP32-S3 GPIO4 |

## 사용 순서

기본 소스 `button-controller.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 제어할 장치(예: esp8266-relay4ch)를 먼저 켜고 CID를 확인합니다.
2. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다. 스케치의 TARGET을 제어할 장치의 CID로 바꿉니다.
3. 스케치를 컴파일해 업로드합니다.
4. 버튼 1은 모두 켜기(all=1), 버튼 2는 모두 끄기(all=0)를 보냅니다. 채널(r1, s1) 없이 on 키가 있는 전등·선풍기는 COMMANDS를 "on", "off"로 바꿉니다. "r1=1"처럼 채널 하나도 됩니다.
5. remocon.kr의 Button Control 카드에서 b1, b2를 눌러도 버튼을 누른 것과 같습니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `@$name` | `Button Control:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `@$ui` | `b1,b2` | 버튼 목록입니다. 앱은 누른 버튼 이름을 그대로 명령으로 보냅니다. 서버에 보관됩니다. |
| 장치 | 서버 | `<대상>@$state` | `구독` | 대상의 상태를 구독합니다. 대상이 끊기면 서버가 close를 보내고 link가 0이 됩니다. |
| 장치 | 대상 | `<대상>@` | `all=1` | 버튼을 누르면 COMMANDS의 명령을 보냅니다(버튼 1 all=1, 버튼 2 all=0). web-setup은 보드 설정 b1, b2대로 보내고, 그룹 대상이면 #<채널>$state를 바꿔 씁니다. |
| 앱 | 장치 | `<cid>@` | `b1` | 누르기입니다. b1과 b2는 그 버튼을 누른 것과 같습니다. 처리 뒤 상태로 답합니다. |
| 장치 | 서버 | `@$state` | `target=?k3vd;link=1` | link는 대상의 상태를 알고 있는지입니다. |

## 참고

- web-setup의 버튼 동작 형식과 기본값은 IOSignal 라이브러리의 IOSignalBinding.h 맨 위에 있습니다. 보드 설정은 최대 8개이고, web-setup은 name, target, b1, b2를 씁니다.
- 실물 버튼 동작은 아직 확인하지 않았습니다(draft).

## 두 소스의 차이

- [`button-controller.ino`](button-controller.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 제어 대상 | 스케치의 상수 `TARGET` | 보드 설정 `target`. 원격 `target=<cid>`로도 바꾸고 저장합니다 |
| 버튼이 하는 일 | 상수 `COMMANDS`의 명령을 그대로 보냅니다(기본: 버튼 1 `all=1`, 버튼 2 `all=0`). 토글은 없습니다 | 보드 설정 `b1`, `b2`. 비우면 대상의 채널 수에 맞춰 고르고, 토글·다른 장치·그룹 채널도 됩니다 |
| 원격 명령 | `b1`, `b2`(누르기)만 | 누르기와 설정 바꾸기(`b2=r3`, `target=<cid>`) |
| 제어기 상태($state) | `target`, `link` | `target`, `link`, `b1`, `b2` |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `Button Control:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Button Control:HOME`이고, 예를 들어 `거실 조명:1층`이면 앱에 "거실 조명"이 1층 탭에 나옵니다. `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면(`:1층`) 이름은 `Button Control`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |
| `target` | `the-cid` | 제어할 장치의 CID입니다(예: `1413`, `?k3vd`). 기본값 `the-cid`는 자리 표시라 실제 CID로 바꿔야 동작합니다. 앱 카드의 Target CID 칸이나 원격 명령 `target=<cid>`로도 바뀝니다. |
| `b1` | (비움) | 버튼 1을 눌렀을 때 할 일입니다. 비우면 기본 동작입니다. 직접 정하려면 `r1`(채널 1 토글), `r2=1`(채널 2 켜기), `all`(하나라도 켜져 있으면 모두 끄고 아니면 모두 켬), `all=0`(모두 끄기), `lamp1:toggle`(다른 장치에 명령), `#lab:s2`(그룹 채널)처럼 씁니다. 원격 명령 `b1=r3`으로도 바뀝니다. 기본 동작: 대상 채널이 3개 이상이면 버튼 1은 `all=1`(모두 켜기), 2채널이면 채널 1 토글입니다. |
| `b2` | (비움) | 버튼 2. 기본 동작: 대상 채널이 3개 이상이면 `all=0`(모두 끄기), 2채널이면 채널 2 토글. 쓰는 법은 b1과 같습니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/button-controller/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 보드 설정 target에 제어할 장치의 CID를 넣습니다. remocon pub "<제어기 cid>@" "target=<cid>" 로도 바꿉니다.
4. b1, b2를 비워 두면 대상 채널이 3개 이상일 때 버튼 1은 모두 켜기, 버튼 2는 모두 끄기, 채널이 2개면 채널 1·2 토글입니다. 채널(r1, s1처럼 r·s와 숫자) 없이 on 키가 있는 전등·선풍기는 켜기·끄기입니다.
5. 버튼마다 다른 일을 시키려면 b1, b2에 'r1'(릴레이 1 토글), 'r2=1'(릴레이 2 켜기), 'all'(모두 토글), 'all=0'(모두 끄기), 'lamp1:toggle'(다른 장치), '#lab:s2'(그룹 채널)처럼 넣습니다. remocon pub "<제어기 cid>@" "b2=r3" 로도 바꿉니다. 형식은 IOSignal 라이브러리의 IOSignalBinding.h 맨 위에 있습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/button-controller
arduino-cli compile --fqbn esp32:esp32:esp32 examples/button-controller
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/button-controller
arduino-cli compile --fqbn esp32:esp32:esp32s3 examples/button-controller
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/button-controller/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32 examples/button-controller/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/button-controller/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32s3 examples/button-controller/web-setup
```
