# iris 기본

iris 보드의 내장 RGB LED 4개를 4구 스위치로 켜고 끕니다. 웹앱에서 하나씩, 내장 버튼 2개로 전체 또는 차례로 제어합니다. DIP 스위치와 그룹은 쓰지 않습니다.

## 준비물

- 보드: iris 보드 (ESP32-C3)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO4 | WS2812 4개 | 보드에 내장 |
| GPIO1 | 버튼 1: 전체 켜기/끄기 | 내부 풀업 |
| GPIO2 | 버튼 2: 켜진 LED를 하나씩 늘림, 4개 다음은 모두 끔 | 내부 풀업 |

## 사용 순서

기본 소스 `iris-basic.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. 스케치를 업로드합니다.
3. 같은 공유기에 연결한 브라우저로 https://remocon.kr 을 엽니다.
4. Iris Basic 카드의 스위치와 보드 버튼을 눌러 봅니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `@$name` | `Iris Basic:HOME` | 이름과 분류(첫 : 뒤)입니다. 서버에 보관됩니다. 분류는 앱이 장치를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `@$ui` | `t=switch4.1` | 공식 타입 switch4.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. |
| 장치 | 서버 | `@$state` | `s1=0;s2=0;s3=0;s4=0` | 현재 상태입니다. 서버에 보관됩니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 접속했음을 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 장치를 찾습니다. |
| 장치 | 앱 | `#notify` | `<cid>` | 검색에 자기 CID로 답합니다. |
| 앱 | 장치 | `<cid>@` | `s2=1` | 스위치 하나를 켜고 끕니다. 장치가 받는 태그는 @입니다. |
| 장치 | 앱 | `@$state` | `s1=0;s2=1;s3=0;s4=0` | 명령과 보드 버튼 뒤에 전체 상태를 보냅니다. 알 수 없는 명령에도 보냅니다. |

## 참고

- iris-group에서 DIP 스위치, 그룹 채널, 상태 LED를 뺀 단독 장치판입니다.
- 재접속하면 보드에 남은 상태를 다시 보냅니다.
- 시리얼 로그는 115200입니다. 보드 USB로 보려면 USB CDC On Boot를 Enabled로 컴파일합니다(fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc).
- Wi-Fi 절전을 끄고(WiFi.setSleep(false)) TCP 지연 전송을 끕니다(setNoDelay). 절전이 켜져 있으면 받는 신호가 100~800ms 늦어집니다. 2026-11-09 측정: 명령에서 상태까지 213ms → 23ms.
- all=1·all=0(모두 켜기·끄기)도 받고 상태를 한 번 보냅니다. 채널 키가 있는 장치의 규칙 명령으로, 버튼 제어기의 'all'이 이 명령 하나를 보냅니다.

## 두 소스의 차이

- [`iris-basic.ino`](iris-basic.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 이름·분류($name) | 스케치의 `$name` 값 | 보드 설정 `name` |
| `_secrets.h` | 읽지 않습니다. 스케치의 상수에 씁니다 | 같은 폴더에 있으면 Wi-Fi 값과 장치 키를 읽습니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `Iris Basic:HOME` | 장치 이름과 앱(remocon.kr 등)의 분류 탭을 `이름:분류`로 함께 정합니다. 장치는 이 값을 그대로 `$name`으로 보냅니다. 기본값은 `Iris Basic:HOME`이고, 예를 들어 `거실 조명:1층`이면 앱에 "거실 조명"이 1층 탭에 나옵니다. `:`가 없으면 분류 없이 이름만 보내 앱의 미분류 탭에 나오고, 이름을 비우면(`:1층`) 이름은 `Iris Basic`입니다. 64바이트까지, 바꾸면 바로 다시 보냅니다. iris 기본 컨트롤러(iris-basic-controller)는 이름 `Iris Basic`으로 이 보드를 찾으므로, 컨트롤러와 함께 쓰려면 이름은 그대로 두세요. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/iris-basic/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-basic
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-basic/web-setup
```
