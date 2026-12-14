#include "touch.h"
#include <Wire.h>
#include "config.h"

static bool present = false;
static bool down = false;
static int sx, sy, lx, ly;
static uint32_t downMs = 0;
static bool holdFired = false;

bool touch_init() {
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, HIGH);
  delay(5);
  digitalWrite(TOUCH_RST, LOW);
  delay(10);
  digitalWrite(TOUCH_RST, HIGH);
  delay(60);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  Wire.setClock(400000);
  Wire.beginTransmission(TOUCH_ADDR);
  present = (Wire.endTransmission() == 0);
  return present;
}

// Le o dedo em coordenadas da tela em paisagem (0..319, 0..169).
static bool readRaw(int& x, int& y) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TOUCH_ADDR, 6) != 6) return false;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  if ((b[1] & 0x0F) == 0) return false;               // nenhum dedo
  int rx = ((b[2] & 0x0F) << 8) | b[3];
  int ry = ((b[4] & 0x0F) << 8) | b[5];
#if TOUCH_DEBUG
  Serial.printf("touch raw x=%d y=%d\n", rx, ry);
#endif
#if TOUCH_SWAP_XY
  x = ry; y = rx;
#else
  x = rx; y = ry;
#endif
#if TOUCH_FLIP_X
  x = 319 - x;
#endif
#if TOUCH_FLIP_Y
  y = 169 - y;
#endif
  x = constrain(x, 0, 319);
  y = constrain(y, 0, 169);
  return true;
}

TouchEvt touch_poll() {
  TouchEvt ev;
  if (!present) return ev;
  int x, y;
  bool fingerOn = readRaw(x, y);
  if (fingerOn) {
    if (!down) { down = true; holdFired = false; downMs = millis(); sx = x; sy = y; }
    lx = x; ly = y;
    // dedo parado por um tempo = "segurar" (usado pra apagar as falhas)
    if (!holdFired && millis() - downMs >= TOUCH_HOLD_MS && abs(lx - sx) < 18 && abs(ly - sy) < 18) {
      holdFired = true;
      ev.type = TOUCH_HOLD;
      ev.x = lx; ev.y = ly;
    }
    return ev;
  }
  if (down) {                 // dedo saiu: decide o que foi
    down = false;
    if (holdFired) return ev;   // ja virou "segurar": nao conta como toque
    int dx = lx - sx, dy = ly - sy;
    if (abs(dx) > 50 && abs(dx) > abs(dy) * 3 / 2) {
      ev.type = (dx < 0) ? TOUCH_SWIPE_LEFT : TOUCH_SWIPE_RIGHT;
    } else if (abs(dy) > 35 && abs(dy) > abs(dx) * 3 / 2) {
      ev.type = (dy < 0) ? TOUCH_SWIPE_UP : TOUCH_SWIPE_DOWN;
    } else if (abs(dx) < 18 && abs(dy) < 18) {
      ev.type = TOUCH_TAP;
      ev.x = lx; ev.y = ly;
    }
  }
  return ev;
}
