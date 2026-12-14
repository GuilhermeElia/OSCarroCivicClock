#pragma once
#include <Arduino.h>

// Ponte Bluetooth com o iPhone (ANCS = chamadas, AMS = musica, CTS = hora).
void ios_begin();
void ios_loop();                 // chame no loop principal
bool ios_connected();
void ios_media_cmd(uint8_t cmd); // 0=play 1=pause 2=play/pause 3=proxima 4=anterior
void ios_call_action(bool accept);
