#pragma once

#include <stdint.h>

#define RGB_GRB

#define RGB_WIDTH   32
#define RGB_HEIGHT  8
#define RGB_LEDS    (RGB_WIDTH * RGB_HEIGHT)

void RGB_Init(void);
void RGB_Clear(void);
void RGB_Set(uint16_t index, uint8_t r, uint8_t g, uint8_t b);
#if RGB_HEIGHT > 1
uint16_t RGB_MatrixXY(uint8_t x, uint8_t y);
#endif
uint8_t *RGB_GetPtr(void);
void RGB_Update(void);
