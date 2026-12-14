// Ponte com o iPhone por Bluetooth Low Energy.
//
// O iPhone oferece 3 servicos "de fabrica" pra acessorios (a placa e o acessorio):
//   - CTS  (Current Time Service)  -> hora certa
//   - AMS  (Apple Media Service)   -> musica tocando + controles
//   - ANCS (Apple Notification Center Service) -> ligacoes
// A placa anuncia (peripheral), o iPhone conecta, os dois fazem o pareamento
// (bonding) e depois a placa vira cliente GATT do iPhone. Usamos a API do
// NimBLE direto porque a biblioteca NimBLE-Arduino nao repassa as notificacoes
// recebidas quando a placa e o lado "servidor" da conexao.
//
// ATENCAO: escrito e conferido contra o codigo da NimBLE-Arduino 1.4.2, mas
// AINDA NAO TESTADO no hardware. Veja o README (secao "O que ja foi testado").
#include "ios_ble.h"
#include <NimBLEDevice.h>
#include "host/ble_gatt.h"
#include "host/ble_store.h"
#include "os/os_mbuf.h"
#include "config.h"
#include "state.h"
#include "util.h"

static ble_uuid128_t U_ANCS, U_ANCS_NS, U_ANCS_CP, U_ANCS_DS, U_AMS, U_AMS_RC, U_AMS_EU;
static ble_uuid16_t U_CTS, U_CTS_TIME;

static void mkuuid128(ble_uuid128_t* d, const char* s) {
  d->u.type = BLE_UUID_TYPE_128;
  auto hv = [](char c) { return (c <= '9') ? (c - '0') : ((c | 0x20) - 'a' + 10); };
  int idx = 15;
  for (const char* p = s; *p && idx >= 0;) {
    if (*p == '-') { p++; continue; }
    d->value[idx--] = (uint8_t)((hv(p[0]) << 4) | hv(p[1]));
    p += 2;
  }
}

enum Stage : uint8_t { ST_IDLE, ST_MTU, ST_SVCS, ST_CHR_ANCS, ST_CHR_AMS, ST_CHR_CTS, ST_OPS, ST_RUN };

static uint16_t conn = BLE_HS_CONN_HANDLE_NONE;
static volatile Stage stage = ST_IDLE;
static bool setupStarted = false;
struct Range { uint16_t s = 0, e = 0; };
static Range rAncs, rAms, rCts;
static uint16_t hNS, hCP, hDS, hRC, hEU, hCT;
static uint32_t lastTimeRead = 0;

// ------------------------------------------------------------ fila de operacoes
struct Op { bool read; uint16_t h; uint8_t len; uint8_t d[6]; };
static Op ops[16];
static uint8_t nops = 0, opi = 0;

static void addW(uint16_t h, const uint8_t* d, uint8_t len) {
  if (nops >= 16 || !h) return;
  ops[nops].read = false; ops[nops].h = h; ops[nops].len = len;
  memcpy(ops[nops].d, d, len);
  nops++;
}
static void addR(uint16_t h) {
  if (nops >= 16 || !h) return;
  ops[nops].read = true; ops[nops].h = h; ops[nops].len = 0;
  nops++;
}

// ------------------------------------------------------------ interpretacao dos dados
static void onTime(const uint8_t* d, int n) {
  if (n < 8) return;
  Lock l;
  S.clock.month = d[2];
  S.clock.day = d[3];
  S.clock.baseSecs = d[4] * 3600UL + d[5] * 60UL + d[6];
  S.clock.baseMs = millis();
  S.clock.dow = d[7];
  S.clock.valid = true;
}

static void requestTitle(uint32_t uid) {
  uint8_t q[8] = {0, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24), 1, 48, 0};
  if (hCP) ble_gattc_write_flat(conn, hCP, q, sizeof(q), nullptr, nullptr);
}

static void onNS(const uint8_t* d, int n) {
  if (n < 8) return;
  uint8_t ev = d[0], fl = d[1], cat = d[2];
  uint32_t uid = d[4] | (d[5] << 8) | (d[6] << 16) | ((uint32_t)d[7] << 24);
  if (cat != 1) return;                       // 1 = ligacao recebida
  if (ev == 2) {                              // removida: atendeu, recusou ou parou de tocar
    Lock l;
    if (S.call.uid == uid) S.call.active = false;
    return;
  }
  bool isNew;
  {
    Lock l;
    isNew = !S.call.active || S.call.uid != uid;
    if (isNew) S.call.name[0] = 0;
    S.call.active = true;
    S.call.uid = uid;
    S.call.canAnswer = fl & 0x08;             // PositiveAction
    S.call.canDecline = fl & 0x10;            // NegativeAction
  }
  if (isNew) requestTitle(uid);
}

static uint8_t dsBuf[160];
static int dsLen = 0;
static void onDS(const uint8_t* d, int n) {
  if (dsLen + n > (int)sizeof(dsBuf)) dsLen = 0;
  memcpy(dsBuf + dsLen, d, n);
  dsLen += n;
  if (dsBuf[0] != 0) { dsLen = 0; return; }   // so tratamos GetNotificationAttributes
  if (dsLen < 8) return;
  uint16_t alen = dsBuf[6] | (dsBuf[7] << 8);
  if (dsLen < 8 + alen) return;               // ainda chegando
  uint32_t uid = dsBuf[1] | (dsBuf[2] << 8) | (dsBuf[3] << 16) | ((uint32_t)dsBuf[4] << 24);
  if (dsBuf[5] == 1) {                        // atributo 1 = Title (nome de quem liga)
    char raw[64];
    size_t c = min((size_t)alen, sizeof(raw) - 1);
    memcpy(raw, dsBuf + 8, c);
    raw[c] = 0;
    Lock l;
    if (S.call.uid == uid) foldAscii(raw, S.call.name, sizeof(S.call.name));
  }
  dsLen = 0;
}

static void onEU(const uint8_t* d, int n) {
  if (n < 3) return;
  uint8_t ent = d[0], attr = d[1];
  char raw[96], val[96];
  size_t vl = min((size_t)(n - 3), sizeof(raw) - 1);
  memcpy(raw, d + 3, vl);
  raw[vl] = 0;
  foldAscii(raw, val, sizeof(val));
  Lock l;
  if (ent == 2) {                              // Track
    if (attr == 0) strlcpy(S.music.artist, val, sizeof(S.music.artist));
    else if (attr == 2) {
      strlcpy(S.music.title, val, sizeof(S.music.title));
      S.music.have = true;
      S.music.elapsed = 0;
      S.music.stampMs = millis();
    } else if (attr == 3) S.music.duration = atof(raw);
  } else if (ent == 0 && attr == 1) {          // Player / PlaybackInfo: "estado,velocidade,tempo"
    int st = 0; float rate = 0, el = 0;
    if (sscanf(raw, "%d,%f,%f", &st, &rate, &el) >= 1) {
      S.music.playing = (st == 1);
      if (el > 0) S.music.elapsed = el;
      S.music.stampMs = millis();
    }
  }
}

static void onNotify(uint16_t h, const uint8_t* d, int n) {
  if (h == hNS) onNS(d, n);
  else if (h == hDS) onDS(d, n);
  else if (h == hEU) onEU(d, n);
  else if (h == hCT) onTime(d, n);
}

// ------------------------------------------------------------ passos de configuracao
static void runOps();
static void readTimeFrom(struct os_mbuf* om) {
  uint8_t buf[16];
  int n = min((int)OS_MBUF_PKTLEN(om), (int)sizeof(buf));
  os_mbuf_copydata(om, 0, n, buf);
  onTime(buf, n);
  lastTimeRead = millis();
}
static int timeCb(uint16_t ch, const struct ble_gatt_error* err, struct ble_gatt_attr* attr, void*) {
  if (ch == conn && err->status == 0 && attr && attr->om) readTimeFrom(attr->om);
  return 0;
}
static int opCb(uint16_t ch, const struct ble_gatt_error* err, struct ble_gatt_attr* attr, void*) {
  if (ch != conn || err->status == BLE_HS_EDONE) return 0;
  if (opi < nops && ops[opi].read && err->status == 0 && attr && attr->om) readTimeFrom(attr->om);
  opi++;
  runOps();
  return 0;
}
static void runOps() {
  while (opi < nops) {
    Op& o = ops[opi];
    int rc = o.read ? ble_gattc_read(conn, o.h, opCb, nullptr)
                    : ble_gattc_write_flat(conn, o.h, o.d, o.len, opCb, nullptr);
    if (rc == 0) return;                       // espera o callback
    opi++;                                     // nao deu pra enviar: pula
  }
  stage = ST_RUN;
}

static void buildOps() {
  nops = opi = 0;
  const uint8_t on[2] = {1, 0};
  // A "porta" de ligar notificacoes (CCCD) fica logo depois do valor da caracteristica.
  if (hDS) addW(hDS + 1, on, 2);
  if (hNS) addW(hNS + 1, on, 2);
  if (hRC) addW(hRC + 1, on, 2);
  if (hEU) {
    addW(hEU + 1, on, 2);
    static const uint8_t trk[] = {2, 0, 2, 3};   // Track: artista, titulo, duracao
    static const uint8_t ply[] = {0, 1};         // Player: estado de reproducao
    addW(hEU, trk, sizeof(trk));
    addW(hEU, ply, sizeof(ply));
  }
  if (hCT) {
    addW(hCT + 1, on, 2);
    addR(hCT);
  }
  { Lock l; S.phoneConn = true; }
  stage = ST_OPS;
  runOps();
}

static void chrStep(Stage s);
static int chrCb(uint16_t ch, const struct ble_gatt_error* err, const struct ble_gatt_chr* c, void*) {
  if (ch != conn) return 0;
  if (err->status == 0 && c) {
    const ble_uuid_t* u = &c->uuid.u;
    if (stage == ST_CHR_ANCS) {
      if (!ble_uuid_cmp(u, &U_ANCS_NS.u)) hNS = c->val_handle;
      else if (!ble_uuid_cmp(u, &U_ANCS_CP.u)) hCP = c->val_handle;
      else if (!ble_uuid_cmp(u, &U_ANCS_DS.u)) hDS = c->val_handle;
    } else if (stage == ST_CHR_AMS) {
      if (!ble_uuid_cmp(u, &U_AMS_RC.u)) hRC = c->val_handle;
      else if (!ble_uuid_cmp(u, &U_AMS_EU.u)) hEU = c->val_handle;
    } else if (stage == ST_CHR_CTS) {
      if (!ble_uuid_cmp(u, &U_CTS_TIME.u)) hCT = c->val_handle;
    }
    return 0;
  }
  chrStep((Stage)(stage + 1));                 // terminou (ou deu erro): proximo servico
  return 0;
}
static void chrStep(Stage s) {
  stage = s;
  if (s == ST_OPS) { buildOps(); return; }
  Range* r = (s == ST_CHR_ANCS) ? &rAncs : (s == ST_CHR_AMS) ? &rAms : &rCts;
  if (!r->s || ble_gattc_disc_all_chrs(conn, r->s, r->e, chrCb, nullptr) != 0) chrStep((Stage)(s + 1));
}

static int svcCb(uint16_t ch, const struct ble_gatt_error* err, const struct ble_gatt_svc* svc, void*) {
  if (ch != conn) return 0;
  if (err->status == 0 && svc) {
    if (!ble_uuid_cmp(&svc->uuid.u, &U_ANCS.u)) { rAncs.s = svc->start_handle; rAncs.e = svc->end_handle; }
    else if (!ble_uuid_cmp(&svc->uuid.u, &U_AMS.u)) { rAms.s = svc->start_handle; rAms.e = svc->end_handle; }
    else if (!ble_uuid_cmp(&svc->uuid.u, &U_CTS.u)) { rCts.s = svc->start_handle; rCts.e = svc->end_handle; }
    return 0;
  }
  chrStep(ST_CHR_ANCS);
  return 0;
}

static void startSvcDisc() {
  rAncs = rAms = rCts = Range();
  hNS = hCP = hDS = hRC = hEU = hCT = 0;
  dsLen = 0;
  stage = ST_SVCS;
  if (ble_gattc_disc_all_svcs(conn, svcCb, nullptr) != 0) stage = ST_IDLE;
}
static int mtuCb(uint16_t, const struct ble_gatt_error*, uint16_t, void*) {
  startSvcDisc();
  return 0;
}
static void beginSetup() {
  stage = ST_MTU;
  if (ble_gattc_exchange_mtu(conn, mtuCb, nullptr) != 0) startSvcDisc();
}

// ------------------------------------------------------------ anuncio + eventos
static int gapCb(struct ble_gap_event* ev, void*);

static void startAdv() {
  uint8_t ad[31];
  int n = 0;
  ad[n++] = 2; ad[n++] = 0x01; ad[n++] = 0x06;                       // flags
  const char* nm = DEVICE_NAME;
  uint8_t l = strlen(nm);
  ad[n++] = l + 1; ad[n++] = 0x09; memcpy(ad + n, nm, l); n += l;     // nome
  ad[n++] = 17; ad[n++] = 0x15; memcpy(ad + n, U_ANCS.value, 16); n += 16;  // "quero ANCS" (service solicitation)
  ble_gap_adv_set_data(ad, n);
  struct ble_gap_adv_params p;
  memset(&p, 0, sizeof(p));
  p.conn_mode = BLE_GAP_CONN_MODE_UND;
  p.disc_mode = BLE_GAP_DISC_MODE_GEN;
  ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &p, gapCb, NULL);
}

static int gapCb(struct ble_gap_event* ev, void*) {
  switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
      if (ev->connect.status == 0) {
        conn = ev->connect.conn_handle;
        stage = ST_IDLE;
        setupStarted = false;
        ble_gap_security_initiate(conn);       // pede o pareamento (o iPhone mostra o aviso)
      } else {
        startAdv();
      }
      break;
    case BLE_GAP_EVENT_DISCONNECT:
      conn = BLE_HS_CONN_HANDLE_NONE;
      stage = ST_IDLE;
      {
        Lock l;
        S.phoneConn = false;
        S.call.active = false;
        S.music.have = false;
        S.music.playing = false;
      }
      startAdv();
      break;
    case BLE_GAP_EVENT_ENC_CHANGE:
      if (ev->enc_change.status == 0 && ev->enc_change.conn_handle == conn && !setupStarted) {
        setupStarted = true;
        beginSetup();
      }
      break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
      struct ble_gap_conn_desc d;
      if (ble_gap_conn_find(ev->repeat_pairing.conn_handle, &d) == 0) ble_store_util_delete_peer(&d.peer_id_addr);
      return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_NOTIFY_RX: {
      uint8_t buf[255];
      int n = min((int)OS_MBUF_PKTLEN(ev->notify_rx.om), (int)sizeof(buf));
      os_mbuf_copydata(ev->notify_rx.om, 0, n, buf);
      onNotify(ev->notify_rx.attr_handle, buf, n);
      break;
    }
    default: break;
  }
  return 0;
}

// ------------------------------------------------------------ API publica
void ios_begin() {
  mkuuid128(&U_ANCS, "7905F431-B5CE-4E99-A40F-4B1E122D00D0");
  mkuuid128(&U_ANCS_NS, "9FBF120D-6301-42D9-8C58-25E699A21DBD");
  mkuuid128(&U_ANCS_CP, "69D1D8F3-45E1-49A8-9821-9BBDFDAA9D0D");
  mkuuid128(&U_ANCS_DS, "22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB");
  mkuuid128(&U_AMS, "89D3502B-0F36-433A-8EF4-C502AD55F8DC");
  mkuuid128(&U_AMS_RC, "9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2");
  mkuuid128(&U_AMS_EU, "2F7CABCE-808D-411F-9A0C-BB92BA96C102");
  U_CTS.u.type = BLE_UUID_TYPE_16; U_CTS.value = 0x1805;
  U_CTS_TIME.u.type = BLE_UUID_TYPE_16; U_CTS_TIME.value = 0x2A2B;

  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setSecurityAuth(true, false, true);                 // pareamento guardado, sem PIN
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  startAdv();
}

bool ios_connected() { return conn != BLE_HS_CONN_HANDLE_NONE && stage == ST_RUN; }

void ios_loop() {
  // Relê a hora de tempos em tempos (corrige a deriva do relógio da placa).
  if (ios_connected() && hCT && millis() - lastTimeRead > 600000UL) {
    lastTimeRead = millis();
    ble_gattc_read(conn, hCT, timeCb, nullptr);
  }
}

void ios_media_cmd(uint8_t cmd) {
  if (ios_connected() && hRC) ble_gattc_write_flat(conn, hRC, &cmd, 1, nullptr, nullptr);
}

void ios_call_action(bool accept) {
  uint32_t uid;
  { Lock l; uid = S.call.uid; }
  if (!ios_connected() || !hCP) return;
  uint8_t q[6] = {2, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24), (uint8_t)(accept ? 0 : 1)};
  ble_gattc_write_flat(conn, hCP, q, sizeof(q), nullptr, nullptr);
}
