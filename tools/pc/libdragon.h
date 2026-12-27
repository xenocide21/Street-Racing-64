/* What src/render.h and src/city.h need of libdragon's types, so that tools/racesim.c can have src/traffic.c on a PC. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
typedef struct { uint8_t r, g, b, a; } color_t;
typedef struct { int raw; } joypad_buttons_t;
typedef struct sprite_s sprite_t;
typedef struct rspq_block_s rspq_block_t;
