# ESP8266·ESP32 채널 송수신

버튼을 누르면 #homeButton 채널로 신호를 보내고, 같은 채널의 신호를 받으면 LED를 바꿉니다.

## 준비물

- 보드: ESP8266 D1 mini
- 보드: ESP32 개발 보드
- 네트워크: Wi-Fi 2.4GHz 공유기
- 앱: https://lab.iosignal.net/channel/

## 배선

| 보드 핀 | 연결 | 비고 |
| --- | --- | --- |
| 2 | LED | 수신하면 켜짐과 꺼짐이 바뀝니다. |
| 14 (ESP8266) / 12 (ESP32) | 버튼 | 누르면 GND로 연결됩니다. 내부 풀업을 씁니다. |

## 사용 순서

기본 소스 `esp_channel_txrx.ino`의 순서입니다. 브라우저로 설치하고 설정하려면 아래 "두 소스의 차이"를 보세요.

1. 스케치의 WIFI_SSID와 WIFI_PASS를 자신의 Wi-Fi 값으로 바꿉니다. 다른 IOSignal 서버를 쓰면 IO_HOST와 IO_PORT도 바꿉니다.
2. 보드에 맞게 핀 번호를 확인합니다.
3. 컴파일하고 업로드합니다.
4. 브라우저로 https://lab.iosignal.net/channel/ 에 접속해 확인합니다.

## 시그널 절차

| 보내는 쪽 | 받는 쪽 | 태그 | 값 | 설명 |
| --- | --- | --- | --- | --- |
| 보드 | 서버 | `#homeButton` | `구독` | 접속이 끝나면 채널을 구독합니다. |
| 보드 | 서버 | `#homeButton` | `esp8266 또는 esp32` | 버튼을 누르면 보냅니다. |
| 서버 | 보드 | `#homeButton` |  | LED 상태를 바꿉니다. |

## 참고

- esp32_channel_txrx를 합쳤습니다. 보드에 따라 버튼 핀과 보내는 값이 바뀝니다.

## 두 소스의 차이

- [`esp_channel_txrx.ino`](esp_channel_txrx.ino): 기본 소스(plain). Wi-Fi 라이브러리와 IOSignal만으로 접속하고, 설정값이 모두 코드에 있습니다. 코드를 읽고 고쳐 쓰기에 맞습니다.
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

1. [예제 페이지](https://arduino.iosignal.net/examples/iosignal/esp_channel_txrx/)에서 펌웨어를 설치하거나, `web-setup/web-setup.ino`를 열어 업로드합니다.
2. USB로 연결한 채 https://arduino.iosignal.net/wifi/ 에서 Wi-Fi를 넣습니다(데스크톱 Chrome·Edge). 다른 IOSignal 서버, 장치 키, 위의 보드 설정도 같은 페이지에서 넣습니다.

## 컴파일

```sh
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/esp_channel_txrx
arduino-cli compile --fqbn esp32:esp32:esp32 examples/esp_channel_txrx
arduino-cli compile --fqbn esp8266:esp8266:d1_mini examples/esp_channel_txrx/web-setup
arduino-cli compile --fqbn esp32:esp32:esp32 examples/esp_channel_txrx/web-setup
```
