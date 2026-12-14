#pragma once
#include <Arduino.h>

enum TouchType : uint8_t { TOUCH_NONE = 0, TOUCH_TAP, TOUCH_SWIPE_LEFT, TOUCH_SWIPE_RIGHT };
struct TouchEvt { TouchType type = TOUCH_NONE; int x = 0, y = 0; };

bool touch_init();        // false = nao achou o chip de toque (placa sem touch): usa so os botoes
TouchEvt touch_poll();    // chame a cada ~15 ms. Devolve um evento quando o dedo sai da tela.
