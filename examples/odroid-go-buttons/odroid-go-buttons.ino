// ODROID-GO: 버튼을 누르면 화면의 해당 칸이 켜지는 예제
// LCD ILI9341 320x240 (SPI MOSI23 MISO19 SCK18 CS5 DC21, 백라이트 14)
// 버튼 A32 B33 MENU13 VOLUME0 SELECT27 START39 (LOW=눌림), 조이스틱 X34 Y35 (아날로그)
// 자동 감지(LGFX_AUTODETECT)는 쓰지 않음: 다른 보드를 시험하다 GPIO33(B) 설정을 바꿈
#include <LovyanGFX.hpp>

class OdroidGoLcd : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
public:
  OdroidGoLcd() {
    auto b = bus.config();
    b.spi_host = VSPI_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.spi_3wire = true;
    b.pin_sclk = 18; b.pin_mosi = 23; b.pin_miso = 19; b.pin_dc = 21;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 5; p.pin_rst = -1; p.pin_busy = -1;
    p.bus_shared = true;  // SD 카드(CS 22)와 같은 SPI
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 14; l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};

static OdroidGoLcd lcd;
static const int LED_PIN = 2;

struct Btn { const char* name; int pin; int x, y, w, h; bool down; };
static Btn btns[] = {
  {"MENU",   13,  10,  10, 70, 30, false},
  {"VOL",     0,  90,  10, 70, 30, false},
  {"SELECT", 27, 160, 10, 70, 30, false},
  {"START",  39, 240, 10, 70, 30, false},
  {"B",      33, 200, 120, 50, 50, false},
  {"A",      32, 260,  90, 50, 50, false},
};
// 방향키: 0 위, 1 아래, 2 왼쪽, 3 오른쪽
struct Dir { const char* name; int x, y; bool down; };
static Dir dirs[] = {
  {"UP", 60, 75, false}, {"DOWN", 60, 165, false},
  {"LEFT", 15, 120, false}, {"RIGHT", 105, 120, false},
};
static int presses = 0;

void drawBox(int x, int y, int w, int h, const char* label, bool on) {
  lcd.fillRoundRect(x, y, w, h, 6, on ? TFT_ORANGE : TFT_DARKGREY);
  lcd.setTextColor(on ? TFT_BLACK : TFT_WHITE);
  lcd.setTextDatum(middle_center);
  lcd.drawString(label, x + w / 2, y + h / 2);
}

void drawStatus(const char* last) {
  lcd.fillRect(0, 210, 320, 30, TFT_BLACK);
  lcd.setTextColor(TFT_CYAN);
  lcd.setTextDatum(middle_left);
  lcd.setCursor(10, 225);
  lcd.printf("last: %-6s  count: %d", last, presses);
}

// 조이스틱 축: 한쪽 끝은 약 4095, 반대쪽은 약 1800, 가운데는 0 근처
int axis(int pin) {
  int v = analogRead(pin);
  if (v > 3000) return 1;   // 위(Y) / 왼쪽(X)
  if (v > 1000) return 2;   // 아래(Y) / 오른쪽(X)
  return 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  lcd.init();
  // 화면 초기화 뒤에 버튼 핀을 설정
  for (auto& b : btns) pinMode(b.pin, INPUT_PULLUP);
  pinMode(34, INPUT_PULLDOWN);
  pinMode(35, INPUT_PULLDOWN);
  lcd.setRotation(1);
  lcd.setBrightness(200);
  lcd.fillScreen(TFT_BLACK);
  lcd.setFont(&fonts::Font2);

  for (auto& b : btns) drawBox(b.x, b.y, b.w, b.h, b.name, false);
  for (auto& d : dirs) drawBox(d.x, d.y, 45, 40, d.name, false);
  drawStatus("-");
  Serial.println("ODROID-GO button demo ready");
}

void loop() {
  bool any = false;
  for (auto& b : btns) {
    bool down = digitalRead(b.pin) == LOW;
    any |= down;
    if (down != b.down) {
      b.down = down;
      drawBox(b.x, b.y, b.w, b.h, b.name, down);
      if (down) { presses++; drawStatus(b.name); }
      Serial.printf("%s %s\n", b.name, down ? "down" : "up");
    }
  }

  int y = axis(35), x = axis(34);
  bool dnow[4] = { y == 1, y == 2, x == 1, x == 2 };
  for (int i = 0; i < 4; i++) {
    any |= dnow[i];
    if (dnow[i] != dirs[i].down) {
      dirs[i].down = dnow[i];
      drawBox(dirs[i].x, dirs[i].y, 45, 40, dirs[i].name, dnow[i]);
      if (dnow[i]) { presses++; drawStatus(dirs[i].name); }
      Serial.printf("%s %s (x=%d y=%d)\n", dirs[i].name, dnow[i] ? "down" : "up",
                    analogRead(34), analogRead(35));
    }
  }

  digitalWrite(LED_PIN, any ? HIGH : LOW);
  delay(20);
}
