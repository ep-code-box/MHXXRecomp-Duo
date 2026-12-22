// Plant textures by name (grasstex.c), for the see-through grass ([Graphics] GrassSeeThrough).
#pragma once
#include <stdbool.h>
#include <stdint.h>

// true: the uploaded 2D texture whose block-linear level 0 starts at level0 (n bytes), w x h, is a stage plant's
bool grasstex_match(const uint8_t *level0, uint64_t n, uint32_t w, uint32_t h);
uint64_t grasstex_key(const uint8_t *level0, uint64_t n, uint32_t w, uint32_t h);
bool grasstex_ready(void);  // the archives are scanned: a texture uploaded before that is to be matched again
