#include "index_max.h"
#if defined(__aarch64__)
#include <arm_neon.h>
// AArch64 always has NEON. Ignore primitive-restart indices, like the scalar path.
uint32_t max_index16_neon(const uint16_t *s, uint32_t n, uint16_t skip) {
    uint16x8_t maximum = vdupq_n_u16(0), restart = vdupq_n_u16(skip);
    uint32_t i = 0;
    for (; n - i >= 8; i += 8) {
        uint16x8_t values = vld1q_u16(s + i);
        values = vbicq_u16(values, vceqq_u16(values, restart));
        maximum = vmaxq_u16(maximum, values);
    }
    uint32_t result = vmaxvq_u16(maximum);
    for (; i < n; i++) if (s[i] != skip && s[i] > result) result = s[i];
    return result;
}
#endif
