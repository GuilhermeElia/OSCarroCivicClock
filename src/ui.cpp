#include "ui.h"
#include <TFT_eSPI.h>
#include "config.h"
#include "util.h"

static TFT_eSPI tft;
static TFT_eSprite spr(&tft);

static uint16_t C_BG, C_PANEL, C_LINE, C_TEXT, C_DIM, C_ACC, C_OK, C_BAD, C_DARKRED;

struct Btn { int x, y, w, h; Action a; };
static Btn btns[4];
static uint8_t nbtn = 0;

static const char* DOW[] = {"---", "SEG", "TER", "QUA", "QUI", "SEX", "SAB", "DOM"};
static const char* MON[] = {"---", "JAN", "FEV", "MAR", "ABR", "MAI", "JUN", "JUL", "AGO", "SET", "OUT", "NOV", "DEZ"};

// ---------------------------------------------------------------- ajudantes
static void useGfx(const GFXfont* f) { spr.setFreeFont(f); }
static void useBmp(uint8_t font) { spr.setFreeFont(NULL); spr.setTextFont(font); }
static void put(const char* s, int x, int y, uint16_t c, uint8_t datum) {
  spr.setTextColor(c);
  spr.setTextDatum(datum);
  spr.drawString(s, x, y);
}
// Corta o texto com ".." se passar da largura (a fonte atual ja deve estar escolhida).
static void fit(const char* in, char* out, size_t n, int maxW) {
  strncpy(out, in, n - 1);
  out[n - 1] = 0;
  size_t len = strlen(out);
  while (len > 2 && spr.textWidth(out) > maxW) {
    out[--len] = 0;
    if (len >= 2) { out[len - 1] = '.'; out[len - 2] = '.'; }
  }
}
static void button(int x, int y, int w, int h, uint16_t bg, uint16_t border, Action a) {
  spr.fillRoundRect(x, y, w, h, 8, bg);
  if (border != bg) spr.drawRoundRect(x, y, w, h, 8, border);
  if (nbtn < 4) btns[nbtn++] = {x, y, w, h, a};
}
static void header(const char* label, const AppState& s, uint32_t now, uint8_t screen) {
  useBmp(2);
  put(label, 12, 8, C_DIM, TL_DATUM);
  uint8_t h, m, sec;
  char t[8] = "--:--";
  if (clockNow(s, now, h, m, sec)) snprintf(t, sizeof(t), "%02u:%02u", h, m);
  put(t, 308, 8, C_DIM, TR_DATUM);
  for (int i = 0; i < SC_COUNT; i++) {  // pontinhos das telas
    bool on = (i == screen);
    spr.fillRoundRect(139 + i * 12 - (on ? 0 : 0), 10, on ? 10 : 4, 4, 2, on ? C_ACC : C_LINE);
  }
}
static void pill(int xRight, int y, const char* txt, bool on) {
  useBmp(2);
  int w = spr.textWidth(txt) + 12;
  int x = xRight - w;
  uint16_t c = on ? C_OK : C_LINE;
  spr.drawRoundRect(x, y, w, 20, 6, c);
  put(txt, x + w / 2, y + 10, on ? C_OK : C_DIM, MC_DATUM);
}

// Seta de curva centrada em (cx,cy), tamanho ~ 44 px.
static void drawTurn(int cx, int cy, uint8_t type, uint16_t c) {
  const int T = 7;  // espessura
  switch (type) {
    case TURN_STRAIGHT:
      spr.fillRect(cx - T / 2, cy - 6, T, 28, c);
      spr.fillTriangle(cx, cy - 24, cx - 14, cy - 4, cx + 14, cy - 4, c);
      break;
    case TURN_RIGHT:
      spr.fillRect(cx - 14, cy + 4, T, 20, c);
      spr.fillRect(cx - 14, cy - 3, 24, T, c);
      spr.fillTriangle(cx + 22, cy, cx + 6, cy - 14, cx + 6, cy + 14, c);
      break;
    case TURN_LEFT:
      spr.fillRect(cx + 7, cy + 4, T, 20, c);
      spr.fillRect(cx - 10, cy - 3, 24, T, c);
      spr.fillTriangle(cx - 22, cy, cx - 6, cy - 14, cx - 6, cy + 14, c);
      break;
    case TURN_UTURN:
      spr.fillRect(cx + 4, cy - 10, T, 34, c);
      spr.fillRect(cx - 14, cy - 17, 25, T, c);
      spr.fillRect(cx - 14, cy - 17, T, 22, c);
      spr.fillTriangle(cx - 10, cy + 22, cx - 24, cy + 4, cx + 4, cy + 4, c);
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- telas
static void screenClock(const AppState& s, uint32_t now) {
  uint8_t h, m, sec;
  bool ok = clockNow(s, now, h, m, sec);
  char date[16] = "";
  if (ok && s.clock.dow <= 7 && s.clock.month >= 1 && s.clock.month <= 12)
    snprintf(date, sizeof(date), "%s %u %s", DOW[s.clock.dow], s.clock.day, MON[s.clock.month]);
  useBmp(2);
  put(date, 12, 8, C_DIM, TL_DATUM);
  pill(308, 4, "BT", s.phoneConn);
  pill(308 - 48, 4, "OBD", s.engine.conn);

  char t[8];
  if (ok) snprintf(t, sizeof(t), "%02u:%02u", h, m); else strcpy(t, "--:--");
  useBmp(8);
  put(t, 160, 78, C_TEXT, MC_DATUM);

  useBmp(2);
  put("MOTOR", 12, 128, C_DIM, TL_DATUM);
  put("BATERIA", 112, 128, C_DIM, TL_DATUM);
  useGfx(&FreeSansBold12pt7b);
  char b[16];
  if (s.engine.hasTemp) snprintf(b, sizeof(b), "%d C", (int)(s.engine.tempC + 0.5f)); else strcpy(b, "--");
  put(b, 12, 142, C_TEXT, TL_DATUM);
  if (s.engine.hasVolt) snprintf(b, sizeof(b), "%.1f V", s.engine.volt); else strcpy(b, "--");
  put(b, 112, 142, C_TEXT, TL_DATUM);
}

static void iconPrev(int cx, int cy, uint16_t c) {
  spr.fillRect(cx - 11, cy - 9, 3, 18, c);
  spr.fillTriangle(cx + 10, cy - 9, cx + 10, cy + 9, cx - 6, cy, c);
}
static void iconNext(int cx, int cy, uint16_t c) {
  spr.fillRect(cx + 8, cy - 9, 3, 18, c);
  spr.fillTriangle(cx - 10, cy - 9, cx - 10, cy + 9, cx + 6, cy, c);
}

static void screenMusic(const AppState& s, uint32_t now) {
  header("TOCANDO AGORA", s, now, SC_MUSIC);
  // capa (so um icone)
  spr.fillRoundRect(14, 38, 50, 50, 8, C_PANEL);
  spr.drawRoundRect(14, 38, 50, 50, 8, C_LINE);
  spr.fillCircle(34, 70, 6, C_ACC);
  spr.fillCircle(50, 66, 6, C_ACC);
  spr.fillRect(39, 48, 3, 22, C_ACC);
  spr.fillRect(55, 44, 3, 22, C_ACC);
  spr.fillRect(39, 46, 19, 4, C_ACC);

  char buf[64];
  if (s.music.have) {
    useGfx(&FreeSansBold12pt7b);
    fit(s.music.title, buf, sizeof(buf), 230);
    put(buf, 78, 40, C_TEXT, TL_DATUM);
    useGfx(&FreeSans9pt7b);
    fit(s.music.artist, buf, sizeof(buf), 230);
    put(buf, 78, 70, C_DIM, TL_DATUM);
  } else {
    useGfx(&FreeSansBold12pt7b);
    put(s.phoneConn ? "Nada tocando" : "iPhone desconectado", 78, 48, C_DIM, TL_DATUM);
  }
  // barra de progresso
  float el = s.music.elapsed;
  if (s.music.playing) el += (now - s.music.stampMs) / 1000.0f;
  float frac = (s.music.duration > 1) ? constrain(el / s.music.duration, 0.0f, 1.0f) : 0;
  spr.fillRoundRect(14, 100, 292, 4, 2, C_LINE);
  if (frac > 0) spr.fillRoundRect(14, 100, max(4, (int)(292 * frac)), 4, 2, C_ACC);

  button(34, 116, 64, 44, C_PANEL, C_LINE, A_PREV);
  iconPrev(66, 138, C_TEXT);
  button(108, 116, 104, 44, C_ACC, C_ACC, A_PLAYPAUSE);
  if (s.music.playing) {
    spr.fillRect(150, 128, 7, 20, C_BG);
    spr.fillRect(163, 128, 7, 20, C_BG);
  } else {
    spr.fillTriangle(150, 126, 150, 150, 172, 138, C_BG);
  }
  button(222, 116, 64, 44, C_PANEL, C_LINE, A_NEXT);
  iconNext(254, 138, C_TEXT);
}

static void screenNav(const AppState& s, uint32_t now) {
  header("PROXIMA CURVA", s, now, SC_NAV);
  if (!s.nav.active) {
    useGfx(&FreeSansBold12pt7b);
    put("Sem rota", 160, 74, C_DIM, MC_DATUM);
    useBmp(2);
    put("Abra o Sygic no iPhone", 160, 104, C_DIM, MC_DATUM);
    return;
  }
  spr.fillRoundRect(14, 34, 72, 72, 12, C_PANEL);
  spr.drawRoundRect(14, 34, 72, 72, 12, C_LINE);
  drawTurn(50, 70, s.nav.turn, C_ACC);
  useGfx(&FreeSansBold24pt7b);
  put(s.nav.dist, 100, 28, C_TEXT, TL_DATUM);
  useGfx(&FreeSans12pt7b);
  char buf[40];
  fit(s.nav.street, buf, sizeof(buf), 210);
  put(buf, 100, 90, C_DIM, TL_DATUM);
  spr.drawFastHLine(14, 126, 292, C_LINE);
  useGfx(&FreeSansBold12pt7b);
  put(s.nav.eta, 14, 136, C_TEXT, TL_DATUM);
  put(s.nav.arrive, 306, 136, C_TEXT, TR_DATUM);
  useGfx(&FreeSans9pt7b);
  put(s.nav.remain, 160, 140, C_DIM, TC_DATUM);
}

static void card(int x, int y, const char* label, const char* val, const char* unit, uint16_t barC, float frac) {
  spr.fillRoundRect(x, y, 148, 58, 10, C_PANEL);
  spr.drawRoundRect(x, y, 148, 58, 10, C_LINE);
  useBmp(2);
  put(label, x + 10, y + 6, C_DIM, TL_DATUM);
  useGfx(&FreeSansBold18pt7b);
  put(val, x + 10, y + 22, C_TEXT, TL_DATUM);
  int w = spr.textWidth(val);
  useGfx(&FreeSans9pt7b);
  put(unit, x + 14 + w, y + 36, C_DIM, TL_DATUM);
  if (frac >= 0) {
    spr.fillRoundRect(x + 10, y + 51, 128, 3, 1, C_LINE);
    spr.fillRoundRect(x + 10, y + 51, max(2, (int)(128 * constrain(frac, 0.0f, 1.0f))), 3, 1, barC);
  }
}

static void screenEngine(const AppState& s, uint32_t now) {
  header("MOTOR  OBD2", s, now, SC_ENGINE);
  const EngineState& e = s.engine;
  char b[16];
  if (e.hasTemp) snprintf(b, sizeof(b), "%d", (int)(e.tempC + 0.5f)); else strcpy(b, "--");
  card(8, 28, "TEMPERATURA", b, "C", e.tempC >= TEMP_ALERT_C ? C_BAD : C_OK, (e.tempC - 60) / 60.0f);
  if (e.hasRpm) snprintf(b, sizeof(b), "%d", (int)(e.rpm + 0.5f)); else strcpy(b, "--");
  card(164, 28, "ROTACAO", b, "rpm", C_ACC, e.rpm / 7000.0f);
  if (e.hasVolt) snprintf(b, sizeof(b), "%.1f", e.volt); else strcpy(b, "--");
  card(8, 94, "BATERIA", b, "V", (e.volt < VOLT_LOW || e.volt > VOLT_HIGH) ? C_BAD : C_OK, -1);
  if (e.hasKmpl) snprintf(b, sizeof(b), "%.1f", e.kmpl); else strcpy(b, "--");
  card(164, 94, "CONSUMO EST.", b, "km/l", C_ACC, -1);
}

static void overlayCall(const AppState& s) {
  useBmp(2);
  put("CHAMADA RECEBIDA", 12, 8, C_DIM, TL_DATUM);
  useGfx(&FreeSansBold18pt7b);
  char buf[48];
  fit(s.call.name[0] ? s.call.name : "Desconhecido", buf, sizeof(buf), 296);
  put(buf, 160, 66, C_TEXT, MC_DATUM);
  button(16, 112, 140, 46, C_BAD, C_BAD, A_DECLINE);
  button(164, 112, 140, 46, C_OK, C_OK, A_ANSWER);
  useGfx(&FreeSansBold12pt7b);
  put("Recusar", 86, 135, C_BG, MC_DATUM);
  put("Atender", 234, 135, C_BG, MC_DATUM);
}

static void overlayAlert(const AppState& s) {
  spr.drawRect(0, 0, SCREEN_W, SCREEN_H, C_BAD);
  spr.drawRect(1, 1, SCREEN_W - 2, SCREEN_H - 2, C_BAD);
  spr.drawRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, C_BAD);
  // triangulo de aviso
  spr.fillTriangle(54, 34, 20, 94, 88, 94, C_BAD);
  spr.fillTriangle(54, 46, 32, 88, 76, 88, C_DARKRED);
  spr.fillRect(52, 56, 5, 18, C_BAD);
  spr.fillRect(52, 78, 5, 5, C_BAD);
  char buf[48];
  useGfx(&FreeSansBold18pt7b);
  fit(s.alert.title, buf, sizeof(buf), 210);
  put(buf, 104, 40, C_TEXT, TL_DATUM);
  useGfx(&FreeSans9pt7b);
  fit(s.alert.detail, buf, sizeof(buf), 210);
  put(buf, 104, 80, C_DIM, TL_DATUM);
  button(100, 118, 120, 40, C_PANEL, C_LINE, A_DISMISS);
  useGfx(&FreeSansBold12pt7b);
  put("Dispensar", 160, 138, C_TEXT, MC_DATUM);
}

// ---------------------------------------------------------------- publico
void ui_init() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  spr.setColorDepth(16);
  spr.createSprite(SCREEN_W, SCREEN_H);
  C_BG = tft.color565(11, 11, 12);
  C_PANEL = tft.color565(21, 21, 23);
  C_LINE = tft.color565(52, 52, 56);
  C_TEXT = tft.color565(242, 242, 240);
  C_DIM = tft.color565(163, 163, 158);
  C_ACC = tft.color565(255, 159, 28);
  C_OK = tft.color565(60, 203, 127);
  C_BAD = tft.color565(232, 68, 58);
  C_DARKRED = tft.color565(26, 11, 10);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, BRIGHTNESS_DAY);
}

void ui_set_brightness(uint8_t b) { ledcWrite(0, b); }

void ui_draw(const AppState& s, uint8_t screen, uint32_t now) {
  nbtn = 0;
  spr.fillSprite(s.alert.active && !s.call.active ? C_DARKRED : C_BG);
  if (s.call.active) {
    spr.fillSprite(C_BG);
    overlayCall(s);
  } else if (s.alert.active) {
    overlayAlert(s);
  } else {
    switch (screen) {
      case SC_CLOCK: screenClock(s, now); break;
      case SC_MUSIC: screenMusic(s, now); break;
      case SC_NAV: screenNav(s, now); break;
      case SC_ENGINE: screenEngine(s, now); break;
    }
    if (screen == SC_CLOCK || screen == SC_ENGINE || screen == SC_NAV) {
      // pontinhos de pagina no rodape/topo (as outras telas desenham no header)
      if (screen == SC_CLOCK) {
        for (int i = 0; i < SC_COUNT; i++)
          spr.fillRoundRect(139 + i * 12, 162, i == screen ? 10 : 4, 4, 2, i == screen ? C_ACC : C_LINE);
      }
    }
  }
  spr.pushSprite(0, 0);
}

Action ui_hit(int x, int y) {
  for (uint8_t i = 0; i < nbtn; i++)
    if (x >= btns[i].x && x < btns[i].x + btns[i].w && y >= btns[i].y && y < btns[i].y + btns[i].h) return btns[i].a;
  return A_NONE;
}
