#pragma once
// Funcoes puras (sem Arduino) - testadas no computador.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

// Converte UTF-8 em ASCII simples (a tela so tem fonte sem acentos).
// "Sao Paulo", "Joao", aspas e travessoes viram o equivalente simples.
inline void foldAscii(const char* in, char* out, size_t n) {
  static const char TAB[] = "aaaaaaaceeeeiiiidnooooo-ouuuuyts"; // 32 letras, para C3 80..BF
  size_t o = 0, i = 0;
  if (n == 0) return;
  while (in[i] && o + 1 < n) {
    uint8_t c = (uint8_t)in[i];
    if (c < 0x80) {
      out[o++] = (c < 0x20) ? ' ' : (char)c;
      i++;
    } else if (c == 0xC3 && in[i + 1]) {
      uint8_t d = (uint8_t)in[i + 1];
      i += 2;
      if (d >= 0x80 && d <= 0xBF) {
        char r = (d == 0xBF) ? 'y' : TAB[d & 0x1F];
        if (d < 0xA0 && r >= 'a' && r <= 'z') r = (char)(r - 32);
        out[o++] = r;
      }
    } else if (c == 0xC2 && in[i + 1]) {
      if ((uint8_t)in[i + 1] == 0xA0) out[o++] = ' ';
      i += 2;
    } else if (c == 0xE2 && in[i + 1] == (char)0x80 && in[i + 2]) {
      uint8_t d = (uint8_t)in[i + 2];
      i += 3;
      if (d >= 0x90 && d <= 0x95) out[o++] = '-';
      else if (d == 0x98 || d == 0x99) out[o++] = '\'';
      else if (d == 0x9C || d == 0x9D) out[o++] = '"';
      else if (d == 0xA6) {
        for (int k = 0; k < 3 && o + 1 < n; k++) out[o++] = '.';
      }
    } else {
      // qualquer outro caractere (emoji, etc.): pula a sequencia inteira
      i++;
      while (in[i] && ((uint8_t)in[i] & 0xC0) == 0x80) i++;
    }
  }
  out[o] = 0;
}

// Resposta do ELM327 -> bytes de dados. Ex.: resp "41 0C 1A F8" prefix "410C" -> {0x1A,0xF8}
// Devolve quantos bytes leu (0 = nao achou / "NO DATA").
inline int parseElm(const char* resp, const char* prefix, uint8_t* out, int maxn) {
  char clean[96];
  size_t k = 0;
  for (size_t i = 0; resp[i] && k + 1 < sizeof(clean); i++) {
    char c = resp[i];
    if (isxdigit((unsigned char)c)) clean[k++] = (char)toupper((unsigned char)c);
  }
  clean[k] = 0;
  const char* p = strstr(clean, prefix);
  if (!p) return 0;
  p += strlen(prefix);
  int n = 0;
  while (p[0] && p[1] && n < maxn) {
    auto hv = [](char ch) { return (ch >= 'A') ? (ch - 'A' + 10) : (ch - '0'); };
    out[n++] = (uint8_t)((hv(p[0]) << 4) | hv(p[1]));
    p += 2;
  }
  return n;
}

// Consumo estimado em litros/hora pelo metodo "densidade de velocidade"
// (usado quando o carro nao tem sensor de fluxo de ar).
inline float estimateLph(float rpm, float mapKpa, float iatC, float dispL, float ve, float afr, float densGL) {
  float iatK = iatC + 273.15f;
  if (iatK < 200.0f || rpm < 300.0f) return 0.0f;
  // Motor 4 tempos: a cada rotacao entra meia cilindrada de ar (gas ideal, n = P*V/(R*T)).
  // Ar (g/s) = VE * rpm * MAP * cilindrada * massa_molar / (120 * R * T)
  float mafGs = ve * rpm * mapKpa * dispL * 28.97f / (120.0f * 8.314f * iatK);
  return mafGs * 3600.0f / (afr * densGL);                        // L/h de combustivel
}

// ---------------------------------------------------------------------------
// OBD2: codigos de falha (DTC)
// ---------------------------------------------------------------------------

// Dois bytes do OBD2 -> texto do codigo. Ex.: 0x01 0x71 -> "P0171". "out" precisa de 6 bytes.
inline void decodeDtc(uint8_t a, uint8_t b, char* out) {
  static const char L[4] = {'P', 'C', 'B', 'U'};
  static const char H[] = "0123456789ABCDEF";
  out[0] = L[(a >> 6) & 3];
  out[1] = (char)('0' + ((a >> 4) & 3));
  out[2] = H[a & 0xF];
  out[3] = H[(b >> 4) & 0xF];
  out[4] = H[b & 0xF];
  out[5] = 0;
}

// Resposta do comando "03" (ler falhas) -> lista de codigos. Devolve quantos achou (max "maxn").
// Aceita o formato dos carros antigos (uma linha "43 01 71 04 20 00 00", ate 3 codigos por linha)
// e o formato CAN de um quadro so ("43 02 01 71 04 20", com o contador logo depois do 43).
// CAN com varios quadros ("0:" "1:") nao foi testado em carro.
inline int parseDtcResponse(const char* resp, char codes[][6], int maxn) {
  uint8_t bytes[64];
  int nb = 0;
  char line[96];
  size_t pos = 0;
  while (resp[pos]) {
    size_t k = 0;
    while (resp[pos] && resp[pos] != '\r' && resp[pos] != '\n' && k + 1 < sizeof(line)) line[k++] = resp[pos++];
    while (resp[pos] && resp[pos] != '\r' && resp[pos] != '\n') pos++;   // linha longa demais: descarta o resto
    while (resp[pos] == '\r' || resp[pos] == '\n') pos++;
    line[k] = 0;
    const char* p = line;
    const char* colon = strchr(line, ':');
    if (colon) p = colon + 1;                                    // tira o "0:" dos quadros CAN
    bool ok = true;
    int digits = 0;
    uint8_t lb[32];
    int nl = 0;
    int hi = -1;
    for (; *p; p++) {
      char c = *p;
      if (c == ' ') continue;
      int v;
      if (c >= '0' && c <= '9') v = c - '0';
      else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
      else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
      else { ok = false; break; }                                // "NO DATA", "SEARCHING..." etc.
      digits++;
      if (hi < 0) hi = v;
      else { if (nl < 32) lb[nl++] = (uint8_t)((hi << 4) | v); hi = -1; }
    }
    if (!ok || digits == 0 || (digits & 1)) continue;            // tambem pula a linha com o tamanho ("006")
    int s = (nl > 0 && lb[0] == 0x43) ? 1 : 0;
    for (int i = s; i < nl && nb < 64; i++) bytes[nb++] = lb[i];
  }
  int start = (nb & 1) ? 1 : 0;                                  // numero impar = o primeiro e o contador (CAN)
  int n = 0;
  for (int i = start; i + 1 < nb && n < maxn; i += 2) {
    if (bytes[i] == 0 && bytes[i + 1] == 0) continue;
    char c[6];
    decodeDtc(bytes[i], bytes[i + 1], c);
    bool dup = false;
    for (int j = 0; j < n; j++) if (!strcmp(codes[j], c)) dup = true;
    if (!dup) { strcpy(codes[n], c); n++; }
  }
  return n;
}

// Descricao curta (sem acento: a fonte da tela nao tem). Lista parcial; os codigos que comecam
// com P1 sao especificos da Honda e vieram de listas publicas, nao do manual do seu carro.
inline const char* dtcDescription(const char* code) {
  struct E { const char* c; const char* t; };
  static const E T[] = {
    {"P0107", "MAP: sinal baixo"}, {"P0108", "MAP: sinal alto"},
    {"P0112", "Temp. ar admissao: baixa"}, {"P0113", "Temp. ar admissao: alta"},
    {"P0117", "Temp. motor: sinal baixo"}, {"P0118", "Temp. motor: sinal alto"},
    {"P0122", "TPS: sinal baixo"}, {"P0123", "TPS: sinal alto"},
    {"P0130", "Sonda O2 B1S1: circuito"}, {"P0133", "Sonda O2 B1S1: lenta"},
    {"P0135", "Aquecedor da sonda O2"}, {"P0141", "Aquecedor da sonda O2 (B1S2)"},
    {"P0171", "Mistura pobre (banco 1)"}, {"P0172", "Mistura rica (banco 1)"},
    {"P0300", "Falha de ignicao aleatoria"}, {"P0301", "Falha de ignicao cil. 1"},
    {"P0302", "Falha de ignicao cil. 2"}, {"P0303", "Falha de ignicao cil. 3"},
    {"P0304", "Falha de ignicao cil. 4"}, {"P0325", "Sensor de detonacao"},
    {"P0335", "Sensor de rotacao (CKP)"}, {"P0340", "Sensor de fase (CMP)"},
    {"P0420", "Eficiencia do catalisador baixa"}, {"P0441", "EVAP: fluxo de purga"},
    {"P0442", "EVAP: vazamento pequeno"}, {"P0443", "EVAP: valvula de purga"},
    {"P0500", "Sensor de velocidade"}, {"P0505", "Controle da marcha lenta"},
    {"P0506", "Marcha lenta baixa"}, {"P0507", "Marcha lenta alta"},
    {"P1259", "Sistema VTEC (Honda)"}, {"P1361", "Sensor TDC intermitente"},
    {"P1362", "Sensor TDC sem sinal"}, {"P1456", "EVAP: vazamento no tanque"},
    {"P1457", "EVAP: vazamento no canister"}, {"P1491", "EGR: abertura insuficiente"},
    {"P1498", "EGR: sensor de abertura alto"},
  };
  for (const E& e : T) if (!strcmp(e.c, code)) return e.t;
  return "Sem descricao";
}

// ---------------------------------------------------------------------------
// GPS (frases NMEA do modulo)
// ---------------------------------------------------------------------------

// Confere o checksum de "$....*HH". false se faltar ou estiver errado.
inline bool nmeaChecksumOk(const char* s) {
  if (s[0] != '$') return false;
  uint8_t x = 0;
  const char* p = s + 1;
  while (*p && *p != '*') x ^= (uint8_t)*p++;
  if (*p != '*' || !p[1] || !p[2]) return false;
  auto hv = [](char c) { return (c >= 'A') ? (c >= 'a' ? c - 'a' + 10 : c - 'A' + 10) : c - '0'; };
  return x == (uint8_t)((hv(p[1]) << 4) | hv(p[2]));
}

// Separa a frase em campos (troca as virgulas por fim de texto). Devolve quantos campos.
inline int nmeaSplit(char* line, char** f, int maxf) {
  char* star = strchr(line, '*');
  if (star) *star = 0;
  int n = 0;
  f[n++] = line;
  for (char* p = line; *p && n < maxf; p++) if (*p == ',') { *p = 0; f[n++] = p + 1; }
  return n;
}

// "ddmm.mmmm" + hemisferio -> graus decimais
inline double nmeaDeg(const char* v, char hemi, int degDigits) {
  if (!v[0]) return 0;
  double raw = atof(v);
  int deg = (int)(raw / 100.0);
  double r = deg + (raw - deg * 100.0) / 60.0;
  (void)degDigits;
  return (hemi == 'S' || hemi == 'W') ? -r : r;
}

// $xxRMC: posicao, velocidade e se ha fix. false se nao for uma frase RMC valida.
inline bool parseRmc(const char* in, bool& valid, float& speedKmh, double& lat, double& lon) {
  if (!nmeaChecksumOk(in) || strlen(in) < 7 || strncmp(in + 3, "RMC", 3)) return false;
  char buf[120];
  strncpy(buf, in, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = 0;
  char* f[14];
  int n = nmeaSplit(buf, f, 14);
  if (n < 8) return false;
  valid = (f[2][0] == 'A');
  speedKmh = (float)(atof(f[7]) * 1.852);
  lat = nmeaDeg(f[3], f[4][0], 2);
  lon = nmeaDeg(f[5], f[6][0], 3);
  return true;
}

// $xxGGA: numero de satelites em uso.
inline bool parseGga(const char* in, int& sats) {
  if (!nmeaChecksumOk(in) || strlen(in) < 7 || strncmp(in + 3, "GGA", 3)) return false;
  char buf[120];
  strncpy(buf, in, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = 0;
  char* f[16];
  int n = nmeaSplit(buf, f, 16);
  if (n < 8) return false;
  sats = atoi(f[7]);
  return true;
}
