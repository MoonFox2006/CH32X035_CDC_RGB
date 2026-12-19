#pragma once

#include <inttypes.h>

#define FONT_WIDTH      5
#define FONT_GAP        1

typedef uint16_t utf8_t;

const uint8_t *charPattern(utf8_t c);
