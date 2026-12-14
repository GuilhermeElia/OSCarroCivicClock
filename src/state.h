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

// Falhas lidas do carro (OBD2, comando 03).
#define DIAG_MAX 8
struct DiagState {
  bool has = false;            // ja conseguiu ler alguma vez
  bool mil = false;            // luz de injecao acesa
  uint8_t count = 0;           // quantas falhas o carro diz ter
  uint8_t nCodes = 0;          // quantos codigos temos na lista
  char codes[DIAG_MAX][6] = {{0}};
  bool busy = false;           // lendo ou apagando
  uint32_t stampMs = 0;        // quando leu pela ultima vez
};

struct GpsState {
  bool present = false;        // chegou alguma frase do modulo
  bool fix = false;
  uint8_t sats = 0;
  float speedKmh = 0;
  double lat = 0, lon = 0;
  uint32_t lastMs = 0;
};

// Lista de playlists do Spotify. Hoje so o modo demo preenche (veja o README).
#define PL_MAX 6
struct PlaylistState {
  uint8_t n = 0;
  uint8_t sel = 0;             // a que esta tocando
  uint8_t scroll = 0;          // primeira linha visivel
  char name[PL_MAX][28] = {{0}};
  uint16_t count[PL_MAX] = {0};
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
  DiagState diag;
  GpsState gps;
  PlaylistState pl;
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
