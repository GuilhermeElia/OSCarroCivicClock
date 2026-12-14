#pragma once
// Modulo GPS NMEA na UART1 (veja GPS_RX_PIN em config.h). So le posicao, velocidade e satelites;
// a rota ainda nao existe (veja o README).
void gps_begin();
void gps_loop();   // chame no loop principal
