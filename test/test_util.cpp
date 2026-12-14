// Teste no computador das funcoes puras (g++ -std=c++11 test/test_util.cpp -Isrc && ./a.out)
#include <cstdio>
#include <cstring>
#include <cmath>
#include "util.h"
static int fails = 0;
#define CHECK(c) do { if(!(c)) { printf("FALHOU linha %d: %s\n", __LINE__, #c); fails++; } } while(0)
int main() {
  char o[64];
  foldAscii("S\xC3\xA3o Paulo", o, sizeof o);          CHECK(!strcmp(o, "Sao Paulo"));
  foldAscii("Jo\xC3\xA3o \xC3\x81vila", o, sizeof o);  CHECK(!strcmp(o, "Joao Avila"));
  foldAscii("Cora\xC3\xA7\xC3\xA3o", o, sizeof o);     CHECK(!strcmp(o, "Coracao"));
  foldAscii("A\xC3\x87\xC3\x8D", o, sizeof o);         CHECK(!strcmp(o, "ACI"));
  foldAscii("\xE2\x80\x9COla\xE2\x80\x9D \xE2\x80\x94 x", o, sizeof o); CHECK(!strcmp(o, "\"Ola\" - x"));
  foldAscii("oi \xF0\x9F\x98\x80 fim", o, sizeof o);   CHECK(!strcmp(o, "oi  fim"));
  foldAscii("S\xC3\xA3o Paulo", o, 6);                  CHECK(!strcmp(o, "Sao P"));
  foldAscii("abc\xC3", o, sizeof o);                    CHECK(!strcmp(o, "abc"));
  uint8_t b[4];
  CHECK(parseElm("41 0C 1A F8 \r", "410C", b, 2) == 2 && b[0] == 0x1A && b[1] == 0xF8);
  CHECK(((b[0] * 256 + b[1]) / 4.0f) == 1726.0f);
  CHECK(parseElm("41 05 7B", "4105", b, 1) == 1 && b[0] == 0x7B);   // 123-40 = 83 C
  CHECK(parseElm("NO DATA", "410C", b, 2) == 0);
  CHECK(parseElm("SEARCHING...\r41 0D 3C", "410D", b, 1) == 1 && b[0] == 60);
  // consumo: 2000 rpm, MAP 45 kPa, 30 C, ~60 km/h deve dar algo plausivel (8 a 18 km/l)
  float lph = estimateLph(2000, 45, 30, 1.59f, 0.80f, 13.6f, 750);
  float kmpl = 60 / lph;
  printf("lph=%.2f kmpl=%.1f\n", lph, kmpl);
  CHECK(kmpl > 8 && kmpl < 18);
  CHECK(estimateLph(0, 40, 30, 1.59f, 0.8f, 13.6f, 750) == 0);
  printf(fails ? "COM ERROS\n" : "tudo certo\n");
  return fails;
}
