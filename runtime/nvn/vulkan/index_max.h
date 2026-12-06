#pragma once
#include <stdint.h>
#if defined(__aarch64__)
uint32_t max_index16_neon(const uint16_t *s, uint32_t n, uint16_t skip);
#endif
