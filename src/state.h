#pragma once
#include <Arduino.h>

// Estado compartilhado entre o Bluetooth (outras tarefas) e a tela.
// A tela sempre tira uma copia (snapshot) com travamento curto antes de desenhar.

struct ClockState {
  bool valid = false;
  uint32_t baseSecs = 0;   // segundos desde 00:00 no momento baseMs
  uint32_t baseMs = 0;
  uint8_t day = 1, month = 1, dow = 0;  // dow: 1=segunda ... 7=domingo (padrao Bluetooth)
};

struct MusicState {
  bool have = false, playing = false;
  char title[64] = {0};
  char artist[48] = {0};
  float elapsed = 0, duration = 0;
  uint32_t stampMs = 0;
};

enum TurnType : uint8_t { TURN_NONE = 0, TURN_LEFT, TURN_RIGHT, TURN_STRAIGHT, TURN_UTURN };

struct NavState {
  bool active = false;
  uint8_t turn = TURN_NONE;
  char dist[12] = {0};
  char street[40] = {0};
  char remain[16] = {0};
  char eta[10] = {0};
  char arrive[8] = {0};
};

struct EngineState {
  bool conn = false;
  bool hasTemp = false, hasRpm = false, hasVolt = false, hasKmpl = false;
  float tempC = 0, rpm = 0, volt = 0, kmpl = 0, speed = 0;
};

struct CallState {
  bool active = false;
  uint32_t uid = 0;
  char name[48] = {0};
  bool canAnswer = false, canDecline = false;
};

struct AlertState {
  bool active = false;
  char title[24] = {0};
  char detail[48] = {0};
};

struct AppState {
  bool phoneConn = false;
  ClockState clock;
  MusicState music;
  NavState nav;
  EngineState engine;
  CallState call;
  AlertState alert;
};

extern AppState S;
extern portMUX_TYPE gMux;

struct Lock {
  Lock() { portENTER_CRITICAL(&gMux); }
  ~Lock() { portEXIT_CRITICAL(&gMux); }
};

// Hora atual (h,m,s) a partir do que o iPhone mandou. false se ainda nao sincronizou.
bool clockNow(const AppState& s, uint32_t nowMs, uint8_t& h, uint8_t& m, uint8_t& sec);
