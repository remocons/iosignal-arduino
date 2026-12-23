# iris-basic 전용 제어기

iris 보드 한 대가 웹앱처럼 iris-basic 보드를 찾아 제어합니다. 상대 상태를 자기 LED 4개에 그대로 보여 주고, 내장 버튼 2개로 명령을 보냅니다.

## 준비물

- 보드: iris 보드 (ESP32-C3)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: 없음. 같은 네트워크의 iris-basic 보드를 제어합니다. 웹앱으로 동시에 제어해도 됩니다
- 연동: iris-basic 보드: 제어 대상. @$name의 : 앞이 Iris Basic인 첫 장치를 고릅니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO4 | WS2812 4개 | 보드에 내장. 대상의 상태를 보여 줍니다 |
| GPIO8 | 상태 LED | active low. 대상을 찾으면 켜집니다 |
| GPIO1 | 버튼 1: 대상 전체 켜기/끄기 | 내부 풀업 |
| GPIO2 | 버튼 2: 대상의 켜진 LED를 하나씩 늘림, 4개 다음은 모두 끔 | 내부 풀업 |

## 사용 순서

기본 소스 `iris-basic-controller.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 보드 한 대에 iris-basic을 업로드합니다.
2. 다른 보드에 이 스케치를 업로드합니다. 두 스케치 모두 WIFI_SSID와 WIFI_PASS에 같은 공유기의 Wi-Fi 값을 씁니다.
3. 제어기의 상태 LED가 켜지면 대상을 찾은 것입니다.
4. 제어기 버튼을 누르면 두 보드의 LED가 함께 바뀝니다. 대상 보드 버튼이나 웹앱으로 바꿔도 제어기에 반영됩니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 제어기 | 서버 | `#notify` | `구독` | 장치들의 CID 응답을 받습니다. |
| 제어기 | 장치 | `#search` |  | 접속할 때, 그리고 대상이 없으면 15초마다 보냅니다. |
| 장치 | 제어기 | `#notify` | `<cid>` | 검색에 답한 장치마다 받습니다. |
| 제어기 | 서버 | `<cid>@$name` | `구독` | 보관된 이름을 바로 받아 : 앞이 Iris Basic인지 본 뒤 구독을 취소합니다(unsubscribe). |
| 제어기 | 서버 | `<cid>@$state` | `구독` | 대상을 고른 뒤 상태를 구독합니다. 보관된 상태를 바로 받습니다. |
| 제어기 | 장치 | `<cid>@` | `s1=1` | 버튼을 누르면 바뀌어야 할 LED마다 명령을 하나씩 보냅니다. |
| 장치 | 제어기 | `<cid>@$state` | `s1=1;s2=0;s3=0;s4=0` | 제어기 LED는 이 값으로만 바뀝니다. |
| 서버 | 제어기 | `<cid>@$state` | `close` | 대상이 끊기면 상태 LED를 끄고 다시 검색합니다. |

## 참고

- 제어기는 장치로 자신을 알리지 않습니다. 웹앱과 같은 쪽 역할입니다.
- 버튼은 대상의 상태를 받은 뒤부터 동작합니다.
- Iris Basic이 여러 대면 먼저 답한 한 대만 제어합니다.
- 시리얼 로그는 115200입니다. 보드 USB로 보려면 USB CDC On Boot를 Enabled로 컴파일합니다(fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc).
- Wi-Fi 절전을 끄고(WiFi.setSleep(false)) TCP 지연 전송을 끕니다(setNoDelay). 절전이 켜져 있으면 받는 신호가 100~800ms 늦어집니다. 2026-11-09 측정: 명령에서 상태까지 213ms → 23ms.
- IOSignal 9.6.0 이상이 필요합니다(unsubscribe()를 씁니다).

## 두 소스의 차이

- [`iris-basic-controller.ino`](iris-basic-controller.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값과 장치 키를 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/iris-basic-controller/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-basic-controller
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-basic-controller/web-setup
```
