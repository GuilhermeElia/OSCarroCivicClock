// Civic 2000 - relogio inteligente
// LilyGO T-Display S3 Touch (320x170). Veja o README.
#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "ui.h"
#include "touch.h"
#include "util.h"
#if !DEMO_MODE
#include "ios_ble.h"
#include "obd_ble.h"
#include "gps.h"
#endif

static uint8_t screen = SC_CLOCK;
static bool haveTouch = false;
static bool alertDismissed = false;
static uint32_t alertDismissedAt = 0;
static uint32_t lastDraw = 0, lastBright = 0, lastDemo = 0;

// ------------------------------------------------------------ comandos
static void mediaCmd(uint8_t cmd) {
#if DEMO_MODE
  if (cmd == 2) { Lock l; S.music.playing = !S.music.playing; S.music.stampMs = millis(); }
#else
  ios_media_cmd(cmd);
#endif
}
static void volumeCmd(bool up) {
#if !DEMO_MODE
  ios_media_cmd(up ? 5 : 6);          // AMS: 5 = volume +, 6 = volume -
#else
  (void)up;
#endif
}
static void diagRefresh() {
#if DEMO_MODE
  Lock l; S.diag.stampMs = millis();
#else
  obd_diag_refresh();
#endif
}
static void diagClear() {
#if DEMO_MODE
  Lock l; S.diag.count = 0; S.diag.nCodes = 0; S.diag.mil = false;
#else
  obd_diag_clear();
#endif
}
static void callAction(bool accept) {
#if DEMO_MODE
  Lock l; S.call.active = false;
#else
  ios_call_action(accept);
#endif
}

static void selectPlaylist(int row) {
#if DEMO_MODE
  Lock l;
  int idx = S.pl.scroll + row;
  if (idx < S.pl.n) S.pl.sel = idx;
#else
  (void)row;    // so o modo demo tem lista; no carro o Spotify do iPhone escolhe a playlist
#endif
}

static void doAction(Action a) {
  switch (a) {
    case A_PLAYLISTS: screen = SC_PLAYLISTS; break;
    case A_BACK: screen = SC_MUSIC; break;
    case A_PL0: selectPlaylist(0); break;
    case A_PL1: selectPlaylist(1); break;
    case A_DIAG_REFRESH: diagRefresh(); break;
    // A_DIAG_CLEAR so age quando o dedo e segurado (veja handleTouch)
    case A_PREV: mediaCmd(4); break;
    case A_NEXT: mediaCmd(3); break;
    case A_PLAYPAUSE: mediaCmd(2); break;
    case A_ANSWER: callAction(true); break;
    case A_DECLINE: callAction(false); break;
    case A_DISMISS: { Lock l; S.alert.active = false; } alertDismissed = true; alertDismissedAt = millis(); break;
    default: break;
  }
}

static void changeScreen(int dir) {
  if (screen == SC_PLAYLISTS) {            // fora do ciclo: deslizar pra direita volta pra Musica
    if (dir < 0) screen = SC_MUSIC;
    return;
  }
  screen = (screen + SC_COUNT + dir) % SC_COUNT;
}

static void scrollPlaylists(int dir) {
  Lock l;
  int maxScroll = S.pl.n > 2 ? S.pl.n - 2 : 0;
  int v = (int)S.pl.scroll + dir;
  S.pl.scroll = (uint8_t)constrain(v, 0, maxScroll);
}

// ------------------------------------------------------------ alertas do motor
static void updateAlerts() {
  EngineState e;
  { Lock l; e = S.engine; }
  char title[24] = "", detail[48] = "";
  if (e.hasTemp && e.tempC >= TEMP_ALERT_C) {
    strcpy(title, "Motor quente");
    snprintf(detail, sizeof(detail), "Temperatura em %d C. Pare com seguranca.", (int)(e.tempC + 0.5f));
  } else if (e.hasVolt && e.hasRpm && e.rpm > 400 && e.volt < VOLT_LOW) {
    strcpy(title, "Bateria fraca");
    snprintf(detail, sizeof(detail), "Tensao em %.1f V com o motor ligado.", e.volt);
  } else if (e.hasVolt && e.volt > VOLT_HIGH) {
    strcpy(title, "Tensao alta");
    snprintf(detail, sizeof(detail), "Tensao em %.1f V. Veja o alternador.", e.volt);
  }
  Lock l;
  if (!title[0]) { S.alert.active = false; alertDismissed = false; return; }
  if (alertDismissed && millis() - alertDismissedAt < ALERT_REARM_MS) return;
  alertDismissed = false;
  S.alert.active = true;
  strlcpy(S.alert.title, title, sizeof(S.alert.title));
  strlcpy(S.alert.detail, detail, sizeof(S.alert.detail));
}

// ------------------------------------------------------------ entradas
static void handleButtons(uint32_t now) {
  static bool lastA = true, lastB = true;
  static uint32_t tA = 0, tB = 0;
  bool a = digitalRead(PIN_BTN_A), b = digitalRead(PIN_BTN_B);
  bool callOn, alertOn;
  { Lock l; callOn = S.call.active; alertOn = S.alert.active; }
  if (!a && lastA && now - tA > 250) {
    tA = now;
    if (callOn) doAction(A_ANSWER);
    else if (screen == SC_PLAYLISTS) screen = SC_MUSIC;
    else changeScreen(+1);
  }
  if (!b && lastB && now - tB > 250) {
    tB = now;
    if (callOn) doAction(A_DECLINE);
    else if (alertOn) doAction(A_DISMISS);
    else if (screen == SC_MUSIC) doAction(A_PLAYPAUSE);
    else changeScreen(-1);
  }
  lastA = a; lastB = b;
}

static void handleTouch() {
  if (!haveTouch) return;
  TouchEvt ev = touch_poll();
  if (ev.type == TOUCH_NONE) return;
  bool overlay;
  { Lock l; overlay = S.call.active || S.alert.active; }
  if (ev.type == TOUCH_TAP) doAction(ui_hit(ev.x, ev.y));
  else if (ev.type == TOUCH_HOLD) {
    if (!overlay && screen == SC_DIAG && ui_hit(ev.x, ev.y) == A_DIAG_CLEAR) diagClear();
  }
  else if (!overlay && ev.type == TOUCH_SWIPE_LEFT) changeScreen(+1);
  else if (!overlay && ev.type == TOUCH_SWIPE_RIGHT) changeScreen(-1);
  else if (!overlay && screen == SC_MUSIC && ev.type == TOUCH_SWIPE_UP) volumeCmd(true);
  else if (!overlay && screen == SC_MUSIC && ev.type == TOUCH_SWIPE_DOWN) volumeCmd(false);
  else if (!overlay && screen == SC_PLAYLISTS && ev.type == TOUCH_SWIPE_UP) scrollPlaylists(+1);
  else if (!overlay && screen == SC_PLAYLISTS && ev.type == TOUCH_SWIPE_DOWN) scrollPlaylists(-1);
}

// ------------------------------------------------------------ brilho
static void updateBrightness(uint32_t now) {
  if (now - lastBright < 5000) return;
  lastBright = now;
  AppState snap;
  { Lock l; snap = S; }
  uint8_t h, m, s;
  if (!clockNow(snap, now, h, m, s)) { ui_set_brightness(BRIGHTNESS_DAY); return; }
  bool night = (h >= NIGHT_START_H || h < NIGHT_END_H);
  ui_set_brightness(night ? BRIGHTNESS_NIGHT : BRIGHTNESS_DAY);
}

// ------------------------------------------------------------ modo de demonstracao (bancada)
#if DEMO_MODE
static uint32_t demoHotUntil = 0;
static void demoInit() {
  Lock l;
  S.phoneConn = true;
  S.clock.valid = true;
  S.clock.baseSecs = 9 * 3600UL + 12 * 60UL;
  S.clock.baseMs = millis();
  S.clock.day = 14; S.clock.month = 12; S.clock.dow = 1;
  S.music.have = true; S.music.playing = true;
  strcpy(S.music.title, "Nome da faixa");
  strcpy(S.music.artist, "Nome do artista");
  S.music.duration = 215; S.music.elapsed = 82; S.music.stampMs = millis();
  S.nav.active = true; S.nav.turn = TURN_RIGHT;
  strcpy(S.nav.dist, "350 m"); strcpy(S.nav.street, "Av. Paulista");
  strcpy(S.nav.eta, "12 min"); strcpy(S.nav.arrive, "09:24"); strcpy(S.nav.remain, "4,8 km");
  S.engine.conn = true;
  S.engine.hasTemp = S.engine.hasRpm = S.engine.hasVolt = S.engine.hasKmpl = true;
  S.gps.present = S.gps.fix = true; S.gps.sats = 9; S.gps.speedKmh = 48;
  S.diag.has = true; S.diag.mil = true; S.diag.count = 2; S.diag.nCodes = 2;
  strcpy(S.diag.codes[0], "P0171"); strcpy(S.diag.codes[1], "P0420");
  static const char* names[] = {"Musicas curtidas", "Estrada", "Rock anos 90", "Treino", "Sertanejo"};
  static const uint16_t counts[] = {482, 96, 64, 38, 120};
  S.pl.n = 5; S.pl.sel = 0; S.pl.scroll = 0;
  for (int i = 0; i < 5; i++) { strcpy(S.pl.name[i], names[i]); S.pl.count[i] = counts[i]; }
}
static void demoStep(uint32_t now) {
  if (now - lastDemo < 200) return;
  lastDemo = now;
  float t = now / 1000.0f;
  Lock l;
  S.engine.tempC = (now < demoHotUntil) ? 108.0f : 92 + 3 * sinf(t / 7);
  S.engine.rpm = 2350 + 220 * sinf(t / 2);
  S.engine.volt = 14.1f + 0.1f * sinf(t);
  S.engine.kmpl = 11.8f + 0.6f * sinf(t / 5);
  S.gps.speedKmh = 48 + 6 * sinf(t / 4);
}
static void demoSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    Lock l;
    if (c == 'c') {                // liga/desliga ligacao falsa
      S.call.active = !S.call.active;
      strcpy(S.call.name, "Nome do contato");
    } else if (c == 'a') {         // alerta falso: esquenta o motor
      demoHotUntil = millis() + 10000;
    } else if (c == 'n') changeScreen(+1);
    else if (c == 'd') {           // liga/desliga as duas falhas de exemplo
      bool on = (S.diag.count == 0);
      S.diag.count = on ? 2 : 0; S.diag.nCodes = on ? 2 : 0; S.diag.mil = on;
    }
  }
}
#endif

// ------------------------------------------------------------ setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);
  pinMode(PIN_BTN_A, INPUT_PULLUP);
  pinMode(PIN_BTN_B, INPUT_PULLUP);
  ui_init();
  haveTouch = touch_init();
  Serial.println(haveTouch ? "touch: ok" : "touch: nao encontrado (usando so os botoes)");
#if DEMO_MODE
  demoInit();
  Serial.println("DEMO: c=ligacao  a=alerta  n=proxima tela  d=falhas de exemplo");
#else
  ios_begin();
  obd_begin();
  gps_begin();
#endif
}

void loop() {
  uint32_t now = millis();
  handleButtons(now);
  handleTouch();
#if DEMO_MODE
  demoStep(now);
  demoSerial();
#else
  ios_loop();
  gps_loop();
#endif
  updateAlerts();
  updateBrightness(now);
  if (now - lastDraw >= 100) {
    lastDraw = now;
    AppState snap;
    { Lock l; snap = S; }
    ui_draw(snap, screen, now);
  }
  delay(10);
}
