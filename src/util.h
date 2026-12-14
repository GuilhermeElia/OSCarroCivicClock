#pragma once
// Funcoes puras (sem Arduino) - testadas no computador.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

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
