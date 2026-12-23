# ESP32 그룹 LED

ESP32 두 대가 #lab 그룹을 공유합니다. 앱의 2구 스위치 하나가 각 보드의 LED를 제어합니다. 그룹 기준 예제입니다.

## 준비물

- 보드: ESP32 개발 보드 (2대)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면
- 연동: 두 번째 ESP32: 같은 스케치에서 STATE_KEY를 "s2"로 바꿔 올립니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO4 | 330Ω 저항을 거쳐 LED 양극 | LED 음극은 GND. 두 보드 모두 |

## 사용 순서

기본 소스 `esp32-group-led.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. 첫 보드에 업로드합니다. STATE_KEY를 "s2"로 바꾼 뒤 둘째 보드에 업로드합니다.
3. 같은 공유기에 연결한 브라우저로 https://remocon.kr 을 엽니다.
4. ESP32 LEDs 카드의 스위치를 누릅니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#lab$state` | `구독` | 공유 상태를 구독합니다. 보관된 값이 있으면 바로 받습니다. |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `#lab$name` | `ESP32 LEDs:HOME` | 그룹 이름과 분류입니다. 구성원 모두 같은 값을 보냅니다. 분류는 앱이 그룹 카드를 묶어 보여 주는 탭 이름입니다. 이름과 분류는 스케치의 $name 값에서 바꿉니다(web-setup은 보드 설정 name). 분류가 없으면 앱의 미분류 탭에 나옵니다. |
| 장치 | 서버 | `#lab$ui` | `t=switch2.1` | 공식 타입 switch2.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. 그룹은 확장형만 씁니다. |
| 장치 | 앱 | `#notify` | `#lab` | 그룹은 CID 대신 채널 이름으로 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 그룹을 찾습니다. |
| 장치 | 앱 | `#notify` | `#lab` | 구성원마다 답하고 앱은 하나로 합칩니다. |
| 앱 | 장치 | `#lab$state` | `s1=1;s2=0` | 앱이 전체 문자열을 다시 씁니다. 구성원은 자기 키를 읽습니다. |

## 참고

- 첫 보드는 s1, 둘째 보드는 s2를 읽습니다.
- 접속할 때 공유 상태를 덮어쓰지 않습니다.

## 두 소스의 차이

- [`esp32-group-led.ino`](esp32-group-led.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 두 보드의 구별 | 상수 `STATE_KEY`를 보드마다 다르게("s1", "s2") 고쳐 올립니다 | 같은 펌웨어를 올리고 보드 설정 `index`만 다르게(0, 1) 넣습니다 |
| 그룹 이름($name) | 스케치의 `$name` 값 | 보드 설정 `name` |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | `ESP32 LEDs:HOME` | 그룹 카드의 이름과 분류 탭을 `이름:분류`로 함께 정합니다. 구성원 모두 이 값을 그룹 `$name`으로 보내므로 같은 그룹의 보드에는 같은 값을 넣으세요. 기본값은 `ESP32 LEDs:HOME`이고, `:`가 없으면 분류 없이 미분류 탭에 나옵니다. 이름을 비우면(`:1층`) 이름은 `ESP32 LEDs`입니다. |
| `index` | `0` | 이 보드가 따르는 그룹 상태의 키입니다. `0`이면 `s1`, `1`이면 `s2`. 두 보드 중 하나는 0, 다른 하나는 1로 둡니다. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/esp32-group-led/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 둘째 보드는 보드 설정 index를 1로 바꿉니다(재시작 없이 바로 적용).

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 examples/esp32-group-led
arduino-cli compile --fqbn esp32:esp32:esp32 examples/esp32-group-led/web-setup
```
