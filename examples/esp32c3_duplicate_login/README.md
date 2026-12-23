# ESP32-C3 중복 로그인 확인

같은 ID로 다른 곳에서 로그인했을 때 이 보드가 어떻게 동작하는지 시리얼로 확인합니다.

## 준비물

- 보드: ESP32-C3 Super Mini
- 네트워크: Wi-Fi 2.4GHz 공유기, 직접 운영하는 IOSignal 서버(장치 키를 등록한 서버)
- 앱: 없음
- 연동: 같은 ID로 로그인하는 다른 접속: 이 예제를 올린 다른 보드 또는 iosignal-cli의 io-client

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| 8 | 내장 LED | LOW에서 켜집니다. |
| 9 | BOOT 버튼 | 누르면 다시 로그인합니다. |

## 사용 순서

기본 소스 `esp32c3_duplicate_login.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 이 예제는 직접 운영하는 IOSignal 서버와 그 서버에 등록한 장치 키(id.key)가 필요합니다. 스케치의 ID_KEY("did.key")는 가짜 값이고, 기본 서버 io.iosignal.net은 장치 키를 발급하지 않습니다.
2. 스케치의 WIFI_SSID와 WIFI_PASSWORD, ID_KEY(자신의 서버에 등록한 장치 키), SERVER_HOST와 SERVER_PORT를 자신의 값으로 바꿉니다.
3. 보드는 ESP32C3 Dev Module, USB CDC On Boot는 Enabled로 설정합니다.
4. 업로드 후 시리얼 모니터 115200에서 READY cid를 확인합니다.
5. 같은 장치 키로 다른 곳에서 로그인합니다.
6. 연결이 멈추면 BOOT 버튼, 시리얼 r 입력 또는 리셋으로 다시 로그인합니다.

## 참고

- keepNew 서버는 나중 로그인이 이 보드를 교체하고, keepOld 서버는 나중 로그인을 거부합니다.
- web-setup은 서버와 장치 키를 보드 설정(USB)으로 넣으므로 펌웨어를 다시 빌드하지 않아도 됩니다. 사이트의 펌웨어에는 장치 키가 들어 있지 않습니다.

## 두 소스의 차이

- [`esp32c3_duplicate_login.ino`](esp32c3_duplicate_login.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
- [`web-setup/web-setup.ino`](web-setup/web-setup.ino): 웹 설정판. 도우미 `IOSignalConfig.h`로 Wi-Fi, 서버, 장치 키(id.key)를 브라우저에서 넣고 보드가 저장합니다. arduino.iosignal.net에서 설치하는 펌웨어는 이 소스로 만듭니다.

| 항목 | 기본 소스 | web-setup |
| --- | --- | --- |
| Wi-Fi | 스케치 위쪽의 상수에 쓰고 업로드합니다 | USB로 연결한 브라우저에서 넣으면 보드가 저장합니다 |
| 서버, 장치 키(id.key) | 스케치의 `io.begin()`과 `io.auth()`에 씁니다 | 브라우저에서 넣고, 비우면 스케치의 값을 씁니다 |
| 값을 바꿀 때 | 스케치를 고쳐 다시 업로드합니다 | 다시 업로드하지 않고 브라우저에서 바꿉니다 |
| 펌웨어 설치 | Arduino IDE나 arduino-cli로 컴파일해 올립니다 | 왼쪽 방법과, 예제 페이지의 "펌웨어 설치"(브라우저) 둘 다 됩니다 |
| Wi-Fi 재접속 | 보드 코어의 자동 재접속에 더해, 10초 동안 접속하지 못하면 스케치가 다시 시도합니다 | `IOSignalConfig`가 다시 시도합니다 |

웹 설정판이 저장한 값(Wi-Fi, 서버, 장치 키, 설정)은 기본 소스가 읽지 않습니다. 기본 소스로 바꿔 올릴 때는 필요한 값을 코드에 씁니다.

### 웹 설정판 사용 순서

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/esp32c3_duplicate_login/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.
3. 같은 페이지에서 서버(호스트:포트)와 자신의 서버에 등록한 장치 키(id.key)를 넣습니다. 둘 다 필요합니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/esp32c3_duplicate_login
arduino-cli compile --fqbn esp32:esp32:esp32c3 examples/esp32c3_duplicate_login/web-setup
```
