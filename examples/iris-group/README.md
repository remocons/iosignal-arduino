# iris 그룹 조명

iris 조명 보드 여러 대가 8구 스위치 상태를 공유합니다. DIP 스위치로 그룹과 장치 번호를 정하고, 버튼과 웹앱으로 WS2812를 켭니다.

## 준비물

- 보드: iris 보드 (ESP32-C3)
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://remocon.kr 또는 https://app.iosignal.net 장치 화면
- 연동: 같은 그룹의 iris 최대 8대: #Iris-g<번호> 상태를 공유합니다

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| GPIO4 | WS2812 4개 | 보드에 내장 |
| GPIO8 | 상태 LED | active low |
| GPIO1 | 버튼 1: 전체 켜기/끄기 | 내부 풀업 |
| GPIO2 | 버튼 2: 자기 조명 토글 | 내부 풀업 |
| GPIO21, 20, 10 | DIP 스위치: 그룹 번호 | LOW가 1, 부팅 때 읽습니다 |
| GPIO7, 6, 5 | DIP 스위치: 장치 번호 | LOW가 1, 부팅 때 읽습니다 |

## 사용 순서

기본 소스 `iris-group.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. DIP 스위치로 그룹과 장치 번호를 정합니다.
3. 스케치를 업로드합니다.
4. 같은 공유기에 연결한 브라우저로 https://remocon.kr 을 엽니다.
5. Iris Lights 카드의 스위치와 보드 버튼을 눌러 봅니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 장치 | 서버 | `#Iris-g0$state` | `구독` | 공유 상태를 구독합니다. 보관된 값이 있으면 바로 받습니다. |
| 장치 | 서버 | `#search` | `구독` | 앱의 검색 요청을 받도록 구독합니다. |
| 장치 | 서버 | `#Iris-g0$name` | `Iris Lights <그룹 번호>:iris G<그룹 번호>` | 그룹 이름과 분류입니다. 구성원 모두 같은 값을 보냅니다. DIP 스위치의 그룹 번호로 만듭니다(web-setup은 보드 설정 name으로 바꿀 수 있음). |
| 장치 | 서버 | `#Iris-g0$ui` | `t=switch8.1` | 공식 타입 switch8.1입니다(확장형: 첫 키가 t). 앱이 그 타입의 화면을 그립니다. 서버에 보관됩니다. 그룹은 확장형만 씁니다. |
| 장치 | 앱 | `#notify` | `#Iris-g0` | 그룹은 CID 대신 채널 이름으로 알립니다. |
| 앱 | 장치 | `#search` |  | 앱이 그룹을 찾습니다. |
| 장치 | 앱 | `#notify` | `#Iris-g0` | 구성원마다 답하고 앱은 하나로 합칩니다. |
| 앱 | 장치 | `#Iris-g0$state` | `s1=1;s2=0;...;s8=0` | 앱이 전체 문자열을 다시 씁니다. 구성원은 자기 키를 읽습니다. |
| 장치 | 앱 | `#Iris-g0$state` | `s1=1;...;s8=1` | 보드 버튼은 전체 상태를 다시 씁니다. |

## 참고

- 보드 버튼은 앱처럼 공유 상태를 씁니다. 그룹 규칙의 예외입니다.
- 버튼은 보관된 상태를 받은 뒤, 또는 보관 값이 없을 때를 대비해 접속 2초 뒤부터 동작합니다.

## 두 소스의 차이

- [`iris-group.ino`](iris-group.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |
| 시그널 | `io.subscribe()`, `io.signal()`로 직접 보냅니다 | 도우미 `IOSignalDevice.h`가 접속 순서와 `#search`, `?` 답을 맡습니다 |
| 그룹 이름($name) | DIP 스위치의 그룹 번호로 만듭니다 | 같음. 보드 설정 `name`에 값이 있으면 그 이름 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판의 보드 설정

| 설정 | 기본값 | 설명 |
| --- | --- | --- |
| `name` | (비움) | 그룹 카드의 이름과 분류 탭을 `이름:분류`로 함께 정합니다. 비우면(기본) `Iris Lights <그룹 번호>:iris G<그룹 번호>`이고, 이름을 비우면(`:거실`) 이름은 `Iris Lights <그룹 번호>`입니다. 그룹 번호는 DIP 스위치로 정합니다. 같은 그룹의 보드에는 같은 값을 넣으세요. |

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/iris-group/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-group
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/iris-group/web-setup
```
