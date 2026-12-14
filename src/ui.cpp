#include "ui.h"
#include <TFT_eSPI.h>
#include "config.h"
#include "util.h"

static TFT_eSPI tft;
static TFT_eSprite spr(&tft);

static uint16_t C_BG, C_PANEL, C_LINE, C_TEXT, C_DIM, C_ACC, C_OK, C_BAD, C_DARKRED, C_REDBG, C_REDLN, C_REDTX;

struct Btn { int x, y, w, h; Action a; };
static Btn btns[6];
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
  if (nbtn < 6) btns[nbtn++] = {x, y, w, h, a};
}
// Area de toque sem desenho (o desenho e feito a parte).
static void hot(int x, int y, int w, int h, Action a) {
  if (nbtn < 6) btns[nbtn++] = {x, y, w, h, a};
}
static const int DOT_X0 = SCREEN_W / 2 - SC_COUNT * 6 + 1;   // pontinhos centralizados
static void header(const char* label, const AppState& s, uint32_t now, uint8_t screen) {
  useBmp(2);
  put(label, 12, 8, C_DIM, TL_DATUM);
  uint8_t h, m, sec;
  char t[8] = "--:--";
  if (clockNow(s, now, h, m, sec)) snprintf(t, sizeof(t), "%02u:%02u", h, m);
  put(t, 308, 8, C_DIM, TR_DATUM);
  for (int i = 0; i < SC_COUNT; i++) {  // pontinhos das telas
    bool on = (i == screen);
    spr.fillRoundRect(DOT_X0 + i * 12, 10, on ? 10 : 4, 4, 2, on ? C_ACC : C_LINE);
  }
}
// Desenha uma etiqueta (BT, GPS, OBD) terminando em xRight. Devolve o x da esquerda dela.
static int pill(int xRight, int y, const char* txt, bool on) {
  useBmp(2);
  int w = spr.textWidth(txt) + 12;
  int x = xRight - w;
  uint16_t c = on ? C_OK : C_LINE;
  spr.drawRoundRect(x, y, w, 20, 6, c);
  put(txt, x + w / 2, y + 10, on ? C_OK : C_DIM, MC_DATUM);
  return x;
}
static void fmtTime(float sec, char* out, size_t n) {
  int t = (int)(sec < 0 ? 0 : sec);
  snprintf(out, n, "%d:%02d", t / 60, t % 60);
}
// Quebra o texto em ate 2 linhas (fonte atual), cortando nos espacos. A 2a linha leva ".." se faltar espaco.
static void wrap2(const char* in, int maxW, char* l1, char* l2, size_t n) {
  l1[0] = l2[0] = 0;
  if (spr.textWidth(in) <= maxW) { strlcpy(l1, in, n); return; }
  size_t len = strlen(in), cut = 0;
  for (size_t i = 1; i < len; i++) {
    char tmp[40];
    size_t m = min(i, sizeof(tmp) - 1);
    memcpy(tmp, in, m); tmp[m] = 0;
    if (spr.textWidth(tmp) > maxW) break;
    if (in[i] == ' ') cut = i;
  }
  if (!cut) cut = min(len, n - 1);
  memcpy(l1, in, min(cut, n - 1)); l1[min(cut, n - 1)] = 0;
  const char* rest = in + cut;
  while (*rest == ' ') rest++;
  fit(rest, l2, n, maxW);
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
  int x = pill(308, 4, "BT", s.phoneConn);
  x = pill(x - 6, 4, "GPS", s.gps.fix);
  pill(x - 6, 4, "OBD", s.engine.conn);

  char t[8];
  if (ok) snprintf(t, sizeof(t), "%02u:%02u", h, m); else strcpy(t, "--:--");
  useBmp(8);
  put(t, 160, 78, C_TEXT, MC_DATUM);

  useBmp(2);
  put("MOTOR", 12, 128, C_DIM, TL_DATUM);
  put("BATERIA", 92, 128, C_DIM, TL_DATUM);
  put("FALHAS", 190, 128, C_DIM, TL_DATUM);
  useGfx(&FreeSansBold12pt7b);
  char b[16];
  if (s.engine.hasTemp) snprintf(b, sizeof(b), "%d C", (int)(s.engine.tempC + 0.5f)); else strcpy(b, "--");
  put(b, 12, 142, C_TEXT, TL_DATUM);
  if (s.engine.hasVolt) snprintf(b, sizeof(b), "%.1f V", s.engine.volt); else strcpy(b, "--");
  put(b, 92, 142, C_TEXT, TL_DATUM);
  if (s.diag.has) snprintf(b, sizeof(b), "%u", s.diag.count); else strcpy(b, "--");
  put(b, 190, 142, !s.diag.has ? C_TEXT : (s.diag.count ? C_BAD : C_OK), TL_DATUM);
}

static void iconPrev(int cx, int cy, uint16_t c) {
  spr.fillRect(cx - 11, cy - 9, 3, 18, c);
  spr.fillTriangle(cx + 10, cy - 9, cx + 10, cy + 9, cx - 6, cy, c);
}
static void iconNext(int cx, int cy, uint16_t c) {
  spr.fillRect(cx + 8, cy - 9, 3, 18, c);
  spr.fillTriangle(cx - 10, cy - 9, cx - 10, cy + 9, cx + 6, cy, c);
}

// Botoes com ~8 mm de altura (57 px na tela real de 1,9"): o dedo precisa disso.
static void screenMusic(const AppState& s, uint32_t now) {
  header("TOCANDO AGORA", s, now, SC_MUSIC);
  // capa (so um icone)
  spr.fillRoundRect(16, 40, 33, 33, 6, C_PANEL);
  spr.drawRoundRect(16, 40, 33, 33, 6, C_LINE);
  spr.fillCircle(27, 62, 3, C_ACC);
  spr.fillCircle(37, 59, 3, C_ACC);
  spr.fillRect(29, 47, 2, 15, C_ACC);
  spr.fillRect(39, 45, 2, 14, C_ACC);
  spr.fillRect(29, 46, 12, 2, C_ACC);

  char buf[64];
  if (s.music.have) {
    useGfx(&FreeSansBold12pt7b);
    fit(s.music.title, buf, sizeof(buf), 250);
    put(buf, 58, 38, C_TEXT, TL_DATUM);
    useGfx(&FreeSans9pt7b);
    fit(s.music.artist, buf, sizeof(buf), 250);
    put(buf, 58, 62, C_DIM, TL_DATUM);
  } else {
    useGfx(&FreeSansBold12pt7b);
    put(s.phoneConn ? "Nada tocando" : "iPhone desconectado", 58, 46, C_DIM, TL_DATUM);
  }
  // progresso, com o tempo dos dois lados
  float el = s.music.elapsed;
  if (s.music.playing) el += (now - s.music.stampMs) / 1000.0f;
  if (s.music.duration > 1 && el > s.music.duration) el = s.music.duration;
  float frac = (s.music.duration > 1) ? constrain(el / s.music.duration, 0.0f, 1.0f) : 0;
  useBmp(2);
  fmtTime(el, buf, sizeof(buf));
  put(s.music.have ? buf : "-:--", 16, 85, C_DIM, TL_DATUM);
  fmtTime(s.music.duration, buf, sizeof(buf));
  put(s.music.have && s.music.duration > 1 ? buf : "-:--", 304, 85, C_DIM, TR_DATUM);
  spr.fillRoundRect(46, 92, 228, 4, 2, C_LINE);
  if (frac > 0) spr.fillRoundRect(46, 92, max(4, (int)(228 * frac)), 4, 2, C_ACC);

  const int BY = 103, BH = 57, CY = BY + BH / 2;
  button(17, BY, 62, BH, C_PANEL, C_LINE, A_PLAYLISTS);           // lista de playlists
  spr.fillRect(38, CY - 9, 20, 3, C_TEXT);
  spr.fillRect(38, CY - 1, 20, 3, C_TEXT);
  spr.fillRect(38, CY + 7, 12, 3, C_TEXT);
  button(83, BY, 68, BH, C_PANEL, C_LINE, A_PREV);
  iconPrev(117, CY, C_TEXT);
  button(155, BY, 76, BH, C_ACC, C_ACC, A_PLAYPAUSE);
  if (s.music.playing) {
    spr.fillRect(183, CY - 11, 7, 22, C_BG);
    spr.fillRect(196, CY - 11, 7, 22, C_BG);
  } else {
    spr.fillTriangle(186, CY - 12, 186, CY + 12, 206, CY, C_BG);
  }
  button(235, BY, 68, BH, C_PANEL, C_LINE, A_NEXT);
  iconNext(269, CY, C_TEXT);
}

// Lista de playlists: duas linhas inteiras e o comeco da terceira (mostra que rola).
static void screenPlaylists(const AppState& s, uint32_t now) {
  useBmp(2);
  spr.drawLine(14, 17, 8, 11, C_DIM);                  // seta de voltar
  spr.drawLine(8, 11, 14, 5, C_DIM);
  put("PLAYLISTS", 22, 3, C_DIM, TL_DATUM);
  uint8_t hh, mm, ss;
  char t[8] = "--:--";
  if (clockNow(s, now, hh, mm, ss)) snprintf(t, sizeof(t), "%02u:%02u", hh, mm);
  put(t, 308, 3, C_DIM, TR_DATUM);
  hot(0, 0, 100, 32, A_BACK);

  const PlaylistState& p = s.pl;
  if (p.n == 0) {
    useGfx(&FreeSansBold12pt7b);
    put("Em breve", 160, 74, C_DIM, MC_DATUM);
    useBmp(2);
    put("O Spotify do iPhone toca", 160, 106, C_DIM, MC_DATUM);
    put("e a telinha controla.", 160, 124, C_DIM, MC_DATUM);
    return;
  }
  for (int r = 0; r < 3; r++) {
    int idx = p.scroll + r;
    if (idx >= p.n) break;
    int y = 36 + r * 62;
    bool sel = (idx == p.sel);
    spr.fillRoundRect(16, y, 282, 57, 10, C_PANEL);
    spr.drawRoundRect(16, y, 282, 57, 10, sel ? C_ACC : C_LINE);
    spr.fillRoundRect(26, y + 12, 32, 32, 6, C_BG);
    uint16_t ic = sel ? C_ACC : C_DIM;
    spr.fillRect(33, y + 20, 18, 3, ic);
    spr.fillRect(33, y + 27, 18, 3, ic);
    spr.fillRect(33, y + 34, 11, 3, ic);
    useGfx(&FreeSansBold12pt7b);
    char buf[28];
    fit(p.name[idx], buf, sizeof(buf), 160);
    put(buf, 68, y + 28, C_TEXT, ML_DATUM);
    useBmp(2);
    char n[8];
    snprintf(n, sizeof(n), "%u", p.count[idx]);
    put(n, 288, y + 28, C_DIM, MR_DATUM);
    if (r == 0) hot(16, y, 282, 57, A_PL0);
    if (r == 1) hot(16, y, 282, 57, A_PL1);
  }
  // barra de rolagem
  int visible = 2, total = p.n;
  spr.fillRoundRect(307, 36, 4, 124, 2, C_LINE);
  int th = max(14, 124 * visible / max(total, visible));
  int ty = 36 + (total > visible ? (124 - th) * p.scroll / (total - visible) : 0);
  spr.fillRoundRect(307, ty, 4, th, 2, C_ACC);
}

static void screenNav(const AppState& s, uint32_t now) {
  header(s.nav.active ? "PROXIMA CURVA" : "NAVEGACAO", s, now, SC_NAV);
  char gp[10];
  snprintf(gp, sizeof(gp), "GPS %u", s.gps.sats);
  pill(258, 4, s.gps.fix ? gp : "GPS", s.gps.fix);
  if (!s.nav.active) {
    if (!s.gps.present) {
      useGfx(&FreeSansBold12pt7b);
      put("Sem GPS", 160, 74, C_DIM, MC_DATUM);
      useBmp(2);
      put("Ligue o modulo GPS na placa", 160, 106, C_DIM, MC_DATUM);
    } else if (!s.gps.fix) {
      useGfx(&FreeSansBold12pt7b);
      put("Buscando satelites", 160, 74, C_DIM, MC_DATUM);
      useBmp(2);
      char b[24];
      snprintf(b, sizeof(b), "%u em uso", s.gps.sats);
      put(b, 160, 106, C_DIM, MC_DATUM);
    } else {
      char b[8];
      snprintf(b, sizeof(b), "%d", (int)(s.gps.speedKmh + 0.5f));
      useBmp(8);
      put(b, 160, 76, C_TEXT, MC_DATUM);
      useBmp(2);
      put("km/h", 160, 124, C_DIM, MC_DATUM);
      put("Sem rota", 160, 148, C_DIM, MC_DATUM);
    }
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

// Scanner: falhas do motor lidas do carro. Apagar exige segurar o dedo (TOUCH_HOLD_MS).
static void screenDiag(const AppState& s, uint32_t now) {
  header(s.diag.busy ? "DIAGNOSTICO  LENDO..." : "DIAGNOSTICO  OBD2", s, now, SC_DIAG);
  const DiagState& d = s.diag;
  uint16_t edge = !d.has ? C_LINE : (d.count ? C_ACC : C_OK);
  spr.fillRoundRect(16, 38, 77, 67, 10, C_PANEL);
  spr.drawRoundRect(16, 38, 77, 67, 10, edge);
  // icone do motor (luz de injecao)
  int ix = 54, iy = 44;
  spr.drawRoundRect(ix - 10, iy + 4, 20, 12, 2, edge);
  spr.fillRect(ix - 5, iy, 10, 3, edge);
  spr.drawFastHLine(ix - 14, iy + 8, 4, edge);
  spr.drawFastHLine(ix + 10, iy + 8, 4, edge);
  char b[8];
  if (d.has) snprintf(b, sizeof(b), "%u", d.count); else strcpy(b, "--");
  useGfx(&FreeSansBold24pt7b);
  put(b, 54, 77, C_TEXT, MC_DATUM);
  useBmp(2);
  put(d.has && d.count == 0 ? "sem falhas" : "falhas", 54, 96, C_DIM, MC_DATUM);

  if (!d.has || d.nCodes == 0) {
    spr.fillRoundRect(101, 38, 203, 67, 10, C_PANEL);
    spr.drawRoundRect(101, 38, 203, 67, 10, C_LINE);
    useBmp(2);
    const char* msg = !d.has ? "Sem leitura do OBD2" : (d.count ? "Toque em Ler de novo" : "Nenhuma falha");
    put(msg, 202, 71, C_DIM, MC_DATUM);
  } else {
    for (int i = 0; i < 2 && i < d.nCodes; i++) {
      int y = 38 + i * 36;
      spr.fillRoundRect(101, y, 203, 31, 8, C_PANEL);
      spr.drawRoundRect(101, y, 203, 31, 8, C_LINE);
      useGfx(&FreeSansBold9pt7b);
      put(d.codes[i], 108, y + 16, C_ACC, ML_DATUM);
      useBmp(1);
      char l1[24], l2[24];
      wrap2(dtcDescription(d.codes[i]), 130, l1, l2, sizeof(l1));
      if (l2[0]) {
        put(l1, 170, y + 8, C_TEXT, ML_DATUM);
        put(l2, 170, y + 22, C_TEXT, ML_DATUM);
      } else {
        put(l1, 170, y + 16, C_TEXT, ML_DATUM);
      }
    }
  }
  button(16, 112, 140, 50, C_PANEL, C_LINE, A_DIAG_REFRESH);
  useGfx(&FreeSansBold9pt7b);
  put("Ler de novo", 86, 137, C_TEXT, MC_DATUM);
  button(164, 112, 140, 50, C_REDBG, C_REDLN, A_DIAG_CLEAR);
  useGfx(&FreeSansBold12pt7b);
  put("Apagar", 234, 130, C_REDTX, MC_DATUM);
  useBmp(1);
  put("segure o dedo", 234, 149, C_REDTX, MC_DATUM);
}

static void overlayCall(const AppState& s) {
  useBmp(2);
  put("CHAMADA RECEBIDA", 12, 8, C_DIM, TL_DATUM);
  useGfx(&FreeSansBold18pt7b);
  char buf[48];
  fit(s.call.name[0] ? s.call.name : "Desconhecido", buf, sizeof(buf), 296);
  put(buf, 160, 58, C_TEXT, MC_DATUM);
  button(16, 97, 139, 63, C_BAD, C_BAD, A_DECLINE);
  button(165, 97, 139, 63, C_OK, C_OK, A_ANSWER);
  useGfx(&FreeSansBold12pt7b);
  put("Recusar", 86, 129, C_BG, MC_DATUM);
  put("Atender", 235, 129, C_BG, MC_DATUM);
}

static void overlayAlert(const AppState& s) {
  spr.drawRect(0, 0, SCREEN_W, SCREEN_H, C_BAD);
  spr.drawRect(1, 1, SCREEN_W - 2, SCREEN_H - 2, C_BAD);
  spr.drawRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, C_BAD);
  // triangulo de aviso
  spr.fillTriangle(54, 30, 20, 88, 88, 88, C_BAD);
  spr.fillTriangle(54, 42, 32, 82, 76, 82, C_DARKRED);
  spr.fillRect(52, 52, 5, 18, C_BAD);
  spr.fillRect(52, 74, 5, 5, C_BAD);
  char buf[48];
  useGfx(&FreeSansBold18pt7b);
  fit(s.alert.title, buf, sizeof(buf), 210);
  put(buf, 104, 34, C_TEXT, TL_DATUM);
  useGfx(&FreeSans9pt7b);
  fit(s.alert.detail, buf, sizeof(buf), 210);
  put(buf, 104, 72, C_DIM, TL_DATUM);
  button(53, 108, 214, 52, C_PANEL, C_LINE, A_DISMISS);
  useGfx(&FreeSansBold12pt7b);
  put("Dispensar", 160, 134, C_TEXT, MC_DATUM);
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
  C_REDBG = tft.color565(42, 18, 16);
  C_REDLN = tft.color565(90, 42, 39);
  C_REDTX = tft.color565(255, 138, 128);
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
      case SC_DIAG: screenDiag(s, now); break;
      case SC_PLAYLISTS: screenPlaylists(s, now); break;
    }
    if (screen == SC_CLOCK) {
      // pontinhos de pagina no rodape (as outras telas desenham no cabecalho)
      for (int i = 0; i < SC_COUNT; i++)
        spr.fillRoundRect(DOT_X0 + i * 12, 162, i == screen ? 10 : 4, 4, 2, i == screen ? C_ACC : C_LINE);
    }
  }
  spr.pushSprite(0, 0);
}

Action ui_hit(int x, int y) {
  for (uint8_t i = 0; i < nbtn; i++)
    if (x >= btns[i].x && x < btns[i].x + btns[i].w && y >= btns[i].y && y < btns[i].y + btns[i].h) return btns[i].a;
  return A_NONE;
}
