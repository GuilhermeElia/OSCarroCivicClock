#include "gps.h"
#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "util.h"

static char line[120];
static size_t len = 0;

void gps_begin() {
  Serial1.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
}

void gps_loop() {
  while (Serial1.available()) {
    char c = (char)Serial1.read();
    if (c == '\n' || c == '\r') {
      if (len > 6) {
        line[len] = 0;
        bool valid; float sp; double la, lo; int sats;
        if (parseRmc(line, valid, sp, la, lo)) {
          Lock l;
          S.gps.present = true;
          S.gps.fix = valid;
          S.gps.speedKmh = valid ? sp : 0;
          if (valid) { S.gps.lat = la; S.gps.lon = lo; }
          S.gps.lastMs = millis();
        } else if (parseGga(line, sats)) {
          Lock l;
          S.gps.present = true;
          S.gps.sats = (uint8_t)constrain(sats, 0, 99);
          S.gps.lastMs = millis();
        }
      }
      len = 0;
    } else if (len + 1 < sizeof(line)) {
      line[len++] = c;
    } else {
      len = 0;      // linha longa demais: lixo, recomeca
    }
  }
  // sem frases por um tempo: o modulo sumiu
  Lock l;
  if (S.gps.present && millis() - S.gps.lastMs > GPS_STALE_MS) { S.gps.present = false; S.gps.fix = false; }
}
