# ESP-01 worynim 버튼

ESP01 worynim 버튼 보드(USB-C, 버튼 SW IO3)의 GPIO3 버튼 하나로 다른 장치(4채널 릴레이, ESP-01 릴레이, iris, Remocon8266, 전등)를 켜고 끕니다. 다른 핀은 쓰지 않습니다. 대상은 스케치의 상수이고, 웹 설정판(web-setup)은 브라우저에서 바꿉니다.

## 준비물

- 보드: ESP-01 (ESP8266) + ESP01 worynim 버튼 보드
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr (제어기 카드의 b1 버튼), 대상 장치
- 연동: esp8266-relay4ch
- 연동: esp01-relay-button
- 연동: iris-basic
- 연동: Remocon8266-basic

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO3 (RX) | 보드의 버튼 SW IO3 → GND | 내부 풀업. 시리얼 RX 핀입니다. |
| USB-C | 보드의 USB 시리얼 | 업로드. OLED, NEO, G4 핀은 쓰지 않습니다. |

## 사용 순서

기본 소스 `esp01-worynim-button.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 제어할 장치(예: esp8266-relay4ch, esp01-relay-button, iris-basic, Remocon8266-basic)를 먼저 켜고 CID를 확인합니다.
2. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다. 스케치의 TARGET을 제어할 장치의 CID로 바꿉니다.
3. ESP-01을 ESP01 worynim 버튼 보드에 꽂고 USB-C로 스케치를 올립니다.
4. remocon.kr에서 ESP01 Worynim 카드가 보이는지, link가 1(대상 상태를 받음)인지 확인합니다. 이 스케치는 시리얼을 쓰지 않습니다.
5. 버튼을 누르면 대상에 명령을 보냅니다. 대상 채널(r1, s1처럼 r·s와 숫자)이 하나라도 켜져 있으면 모두 끄고 아니면 모두 켭니다. 채널 없이 on 키가 있는 전등·선풍기는 켜고 끕니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `@$name` | `ESP01 Worynim:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `@$ui` | `b1` | 버튼 목록입니다. 앱은 누른 버튼 이름을 그대로 명령으로 보냅니다. 서버에 보관됩니다. |
| 장치 | 서버 | `<대상>@$state` | `구독` | 대상의 상태를 구독합니다. 버튼은 마지막 상태의 반대를 보냅니다. |
| 장치 | 대상 | `<대상>@` | `all=1` | 버튼을 누르면 all=1이나 all=0(채널이 없는 대상은 on, off)을 보냅니다. 상태를 받기 전에는 보내지 않습니다. |
| 대상 | 장치 | `<대상>@$state` | `r1=1;r2=1;r3=1;r4=1` | 대상이 바뀐 상태로 답합니다. 제어기는 자기 $state의 on으로 대상의 켜짐을 알립니다. |
| 앱 | 장치 | `<cid>@` | `b1` | 누르기입니다. 버튼을 누른 것과 같습니다. 처리 뒤 상태로 답합니다. |
| 장치 | 서버 | `@$state` | `target=?k3vd;link=1;on=1` | link는 대상 상태를 알고 있는지, on은 대상의 켜짐(채널이 하나라도 켜져 있으면 1)입니다. |

## 참고

- 보드의 버튼 SW IO3(GPIO3, RX) 하나만 씁니다. OLED(GPIO0·GPIO2), NEO, G4 핀은 쓰지 않습니다.
- GPIO3은 시리얼 RX라 기본 소스는 시리얼을 쓰지 않습니다. web-setup은 설정 모드에서만 시리얼을 씁니다.
- GPIO3은 부팅에 쓰이지 않는 핀이라 버튼을 눌러도 부팅에 영향이 없습니다.
- USB를 꽂은 채 버튼을 누르면 USB 시리얼 칩의 TX 출력을 GND로 누르게 됩니다. 짧게 누르는 것은 괜찮지만 오래 누르고 있지 않습니다.
- 2026-11-27 이전 esp01-button-controller(GPIO3 버튼과 GPIO1 LED)에서 LED를 뺀 것입니다.

## 두 소스의 차이

- [`esp01-worynim-button.ino`](esp01-worynim-button.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 맡깁니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 제어 대상 | 스케치의 상수 `TARGET` | 보드 설정 `target`. 원격 `target=<cid>`로도 바꾸고 저장합니다 |
| 버튼이 하는 일 | 대상이 하나라도 켜져 있으면 끄고, 아니면 켭니다(고정) | 보드 설정 `b1`. 비우면 같은 동작이고, 채널 하나·다른 장치·그룹 채널도 됩니다 |
| 시리얼 | 쓰지 않습니다. 접속 확인은 웹앱 카드로 합니다 | 설정 모드(저장된 Wi-Fi가 없거나, 켠 뒤 3초 안에 버튼을 누르고 있을 때)에서만 켜집니다 |
| 원격 명령 | `b1`(누르기)만 | 누르기와 설정 바꾸기(`b1=s2`, `target=<cid>`) |
| 제어기 상태($state) | `target`, `link`, `on` | `target`, `link`, `on`, `b1` |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `ESP01 Worynim:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `ESP01 Worynim:HOME`이고, 예를 들어 `현관 버튼:1층`이면 앱에 "현관 버튼"이 1층 탭에 나옵니다. `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면(`:1층`) 이름은 `ESP01 Worynim`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. |
| `target` | `the-cid` | 제어할 장치의 CID입니다(예: `1413`, `?k3vd`). 기본값 `the-cid`는 자리 표시라 실제 CID로 바꿔야 동작합니다. 앱 카드의 Target CID 칸이나 원격 명령 `target=<cid>`로도 바뀝니다. |
| `b1` | (비움) | 버튼을 눌렀을 때 할 일입니다. 비우면 대상 채널이 하나라도 켜져 있으면 모두 끄고 아니면 모두 켭니다(`all`). 직접 정하려면 `s1`(채널 1 토글), `r2=1`(채널 2 켜기), `all=0`(모두 끄기), `lamp1:toggle`(다른 장치에 명령), `#lab:s2`(그룹 채널)처럼 씁니다. 원격 명령 `b1=s2`로도 바뀝니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/esp01-worynim-button/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 저장된 Wi-Fi가 없으면 설정 모드(시리얼 켜짐, 버튼 꺼짐)로 시작합니다. 설정 모드에서는 버튼을 누르지 마세요(USB 시리얼 칩의 TX 선을 GND로 당깁니다).
4. 보드 설정 target에 제어할 장치의 CID를 넣습니다. 원하면 b1에 'r1'(릴레이 1 토글), 'r2=1'(릴레이 2 켜기), 'all'(모두 토글), 'all=0'(모두 끄기), 'lamp1:toggle'(다른 장치), '#lab:s2'(그룹 채널)처럼 버튼이 할 일을 넣습니다. 형식은 IOSignal 라이브러리의 IOSignalBinding.h 맨 위에 있습니다.
5. 보드 설정 페이지 연결을 끊고 버튼을 누르지 않은 채 리셋하면 일반 모드로 시작합니다. 설정을 저장해도 보드는 다시 시작하지 않으므로 리셋 전까지는 설정 모드입니다.
6. 설정을 다시 바꾸려면 켠 뒤 3초 안에 버튼을 누르고 있어 설정 모드로 들어가거나, remocon pub "<제어기 cid>@" "target=<cid>" 로 원격으로 바꿉니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:generic examples/esp01-worynim-button
arduino-cli compile --fqbn esp8266:esp8266:generic examples/esp01-worynim-button/web-setup
```
