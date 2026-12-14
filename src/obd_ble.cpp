// Le temperatura, rotacao, bateria e consumo estimado de um leitor ELM327 BLE.
// Roda numa tarefa propria porque procurar e conectar demora varios segundos.
//
// ATENCAO: ainda NAO TESTADO no carro. Depende de o Civic ter a tomada OBD2
// padrao de 16 pinos (veja o README).
#include "obd_ble.h"
#include <NimBLEDevice.h>
#include "config.h"
#include "state.h"
#include "util.h"

static NimBLEClient* cli = nullptr;
static NimBLERemoteCharacteristic* chW = nullptr;
static NimBLERemoteCharacteristic* chN = nullptr;
static char rx[256];
static volatile size_t rxLen = 0;
static volatile bool rxDone = false;

static void notifyCb(NimBLERemoteCharacteristic*, uint8_t* d, size_t n, bool) {
  for (size_t i = 0; i < n && rxLen + 1 < sizeof(rx); i++) {
    char c = (char)d[i];
    if (c == '>') rxDone = true;
    else rx[rxLen++] = c;
  }
  rx[rxLen] = 0;
}

static volatile bool wantRefresh = false, wantClear = false;
void obd_diag_refresh() { wantRefresh = true; }
void obd_diag_clear() { wantClear = true; }

// Manda um comando e espera a resposta (o ELM327 termina com '>').
static bool sendCmd(const char* cmd, uint32_t timeoutMs, char* out, size_t outN) {
  rxLen = 0; rx[0] = 0; rxDone = false;
  char line[24];
  snprintf(line, sizeof(line), "%s\r", cmd);
  bool nr = chW->canWriteNoResponse();
  if (!chW->writeValue((const uint8_t*)line, strlen(line), !nr)) return false;
  uint32_t t0 = millis();
  while (!rxDone && millis() - t0 < timeoutMs) delay(5);
  if (!rxDone) return false;
  strlcpy(out, rx, outN);
  return true;
}

// Falhas do motor. "0101" diz se a luz de injecao esta acesa e quantas falhas existem (barato, serve
// pra ver se mudou); "03" traz os codigos. Com full=true le os codigos mesmo sem mudanca.
static void readDiag(bool full) {
  char r[256];
  uint8_t b[4];
  if (!sendCmd("0101", 3000, r, sizeof(r)) || parseElm(r, "4101", b, 4) < 1) return;
  bool mil = (b[0] & 0x80) != 0;
  uint8_t cnt = b[0] & 0x7F;
  bool changed;
  {
    Lock l;
    changed = !S.diag.has || cnt != S.diag.count;
    S.diag.mil = mil;
    S.diag.count = cnt;
    S.diag.has = true;
    S.diag.stampMs = millis();
    if (cnt == 0) S.diag.nCodes = 0;
  }
  if (cnt == 0 || !(changed || full)) return;
  if (!sendCmd("03", 6000, r, sizeof(r))) return;
  char codes[DIAG_MAX][6];
  int n = parseDtcResponse(r, codes, DIAG_MAX);
  Lock l;
  S.diag.nCodes = n;
  for (int i = 0; i < n; i++) strlcpy(S.diag.codes[i], codes[i], sizeof(S.diag.codes[i]));
}

static bool looksLikeObd(const std::string& name, bool hasSvc) {
  if (OBD_NAME_FILTER[0]) return name == OBD_NAME_FILTER;
  if (hasSvc) return true;
  std::string up;
  for (char c : name) up += (char)toupper((unsigned char)c);
  static const char* hints[] = {"OBD", "VLINK", "V-LINK", "VGATE", "ELM", "ICAR", "VEEPEAK", "KONNWEI", "CARISTA"};
  for (auto h : hints) if (up.find(h) != std::string::npos) return true;
  return false;
}

static bool findChars() {
  chW = chN = nullptr;
  auto* svcs = cli->getServices(true);
  if (!svcs) return false;
  // Prefere os servicos mais comuns de leitor OBD (FFF0 e 18F0), depois qualquer outro.
  for (int pass = 0; pass < 2 && !(chW && chN); pass++) {
    for (auto* svc : *svcs) {
      std::string u = svc->getUUID().toString();
      bool common = (u.find("fff0") != std::string::npos) || (u.find("18f0") != std::string::npos);
      if ((pass == 0) != common) continue;
      if (u.find("1800") != std::string::npos || u.find("1801") != std::string::npos || u.find("180a") != std::string::npos) continue;
      NimBLERemoteCharacteristic *w = nullptr, *n = nullptr;
      auto* chars = svc->getCharacteristics(true);
      if (!chars) continue;
      for (auto* c : *chars) {
        if (!n && (c->canNotify() || c->canIndicate())) n = c;
        if (!w && (c->canWrite() || c->canWriteNoResponse())) w = c;
      }
      if (w && n) { chW = w; chN = n; break; }
    }
  }
  return chW && chN;
}

static bool connectObd() {
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setActiveScan(true);
  sc->setInterval(100);
  sc->setWindow(99);
  NimBLEScanResults res = sc->start(5, false);
  for (int i = 0; i < res.getCount(); i++) {
    NimBLEAdvertisedDevice d = res.getDevice(i);
    std::string name = d.haveName() ? d.getName() : "";
    bool hasSvc = d.isAdvertisingService(NimBLEUUID("FFF0")) || d.isAdvertisingService(NimBLEUUID("18F0"));
    if (!looksLikeObd(name, hasSvc)) continue;
    if (!cli) cli = NimBLEDevice::createClient();
    if (!cli->connect(&d)) continue;
    if (!findChars() || !chN->subscribe(true, notifyCb)) { cli->disconnect(); continue; }
    return true;
  }
  sc->clearResults();
  return false;
}

static void obdTask(void*) {
  char r[256];
  uint8_t b[4];
  float kmplEma = 0;
  uint32_t lastDiag = 0;
  int fails = 0;
  for (;;) {
    if (!cli || !cli->isConnected()) {
      { Lock l; S.engine = EngineState(); S.diag = DiagState(); }
      if (!connectObd()) { delay(6000); continue; }
      // inicializa o ELM327; "0100" faz ele descobrir o protocolo do carro (pode levar ~10 s)
      sendCmd("ATZ", 2500, r, sizeof(r));
      sendCmd("ATE0", 800, r, sizeof(r));
      sendCmd("ATL0", 800, r, sizeof(r));
      sendCmd("ATS0", 800, r, sizeof(r));
      sendCmd("ATH0", 800, r, sizeof(r));
      sendCmd("ATSP0", 800, r, sizeof(r));
      sendCmd("0100", 12000, r, sizeof(r));
      { Lock l; S.engine.conn = true; }
      fails = 0;
    }
    bool any = false;
    float rpm = -1, speed = -1, mapKpa = -1, iat = -1;

    if (sendCmd("010C", 1500, r, sizeof(r)) && parseElm(r, "410C", b, 2) == 2) {
      rpm = (b[0] * 256 + b[1]) / 4.0f; any = true;
      Lock l; S.engine.rpm = rpm; S.engine.hasRpm = true;
    }
    if (sendCmd("0105", 1500, r, sizeof(r)) && parseElm(r, "4105", b, 1) == 1) {
      float t = b[0] - 40.0f; any = true;
      Lock l; S.engine.tempC = t; S.engine.hasTemp = true;
    }
    if (sendCmd("ATRV", 1500, r, sizeof(r))) {         // tensao medida pelo proprio leitor
      float v = atof(r);
      if (v > 5 && v < 20) { any = true; Lock l; S.engine.volt = v; S.engine.hasVolt = true; }
    }
    if (sendCmd("010D", 1500, r, sizeof(r)) && parseElm(r, "410D", b, 1) == 1) { speed = b[0]; any = true; }
    if (sendCmd("010B", 1500, r, sizeof(r)) && parseElm(r, "410B", b, 1) == 1) mapKpa = b[0];
    if (sendCmd("010F", 1500, r, sizeof(r)) && parseElm(r, "410F", b, 1) == 1) iat = b[0] - 40.0f;

    if (rpm >= 0 && mapKpa >= 0 && iat > -40 && speed >= 0) {
      float lph = estimateLph(rpm, mapKpa, iat, ENGINE_DISPLACEMENT_L, VOLUMETRIC_EFF, AIR_FUEL_RATIO, FUEL_DENSITY_G_L);
      Lock l;
      S.engine.speed = speed;
      if (speed >= 5 && lph > 0.2f) {
        float k = speed / lph;
        kmplEma = (kmplEma == 0) ? k : (kmplEma * 0.8f + k * 0.2f);
        S.engine.kmpl = constrain(kmplEma, 0.0f, 40.0f);
        S.engine.hasKmpl = true;
      } else {
        S.engine.hasKmpl = false;
        kmplEma = 0;
      }
    }

    // diagnostico: olha de tempos em tempos e quando o usuario pede
    if (wantClear) {
      wantClear = false;
      { Lock l; S.diag.busy = true; }
      sendCmd("04", 6000, r, sizeof(r));          // o carro responde "44" quando apaga
      readDiag(true);
      { Lock l; S.diag.busy = false; }
      lastDiag = millis();
    } else if (wantRefresh || !lastDiag || millis() - lastDiag > DIAG_POLL_MS) {
      bool manual = wantRefresh;
      wantRefresh = false;
      if (manual) { Lock l; S.diag.busy = true; }
      readDiag(manual);
      if (manual) { Lock l; S.diag.busy = false; }
      lastDiag = millis();
    }

    fails = any ? 0 : fails + 1;
    if (fails >= 3) {                 // sem resposta: derruba e reconecta
      if (cli && cli->isConnected()) cli->disconnect();
      fails = 0;
    }
    delay(OBD_POLL_PAUSE_MS);
  }
}

void obd_begin() {
  xTaskCreatePinnedToCore(obdTask, "obd", 8192, nullptr, 1, nullptr, 0);
}
