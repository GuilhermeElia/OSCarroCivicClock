#pragma once
#include "state.h"

enum Screen : uint8_t { SC_CLOCK = 0, SC_MUSIC, SC_NAV, SC_ENGINE, SC_COUNT };
enum Action : uint8_t { A_NONE = 0, A_PREV, A_PLAYPAUSE, A_NEXT, A_ANSWER, A_DECLINE, A_DISMISS };

void ui_init();
void ui_set_brightness(uint8_t b);
void ui_draw(const AppState& s, uint8_t screen, uint32_t nowMs);
Action ui_hit(int x, int y);   // x,y em coordenadas da tela (paisagem 320x170)
