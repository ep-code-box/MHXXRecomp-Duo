#pragma once
#include <stdbool.h>
#include <string.h>
// Release numbers plus the Duo revision: network compatibility is deliberately separate.
static bool update_version_parts(const char *v, int out[4]) {
    memset(out, 0, 4 * sizeof *out);
    if (*v == 'v') v++;
    for (int i = 0; i < 4; i++) {
        if (*v < '0' || *v > '9') return false;
        do {
            if (out[i] > 99999) return false;
            out[i] = out[i] * 10 + *v++ - '0';
        } while (*v >= '0' && *v <= '9');
        if (!*v) return true;
        if (i < 2 && *v == '.') v++;
        else if (i == 2 && !strncmp(v, "-duo.", 5)) v += 5;
        else return false;
    }
    return !*v;
}
static bool update_version_newer(const char *a, const char *b) {
    int x[4], y[4];
    if (!update_version_parts(a, x) || !update_version_parts(b, y)) return false;
    for (int i = 0; i < 4; i++) if (x[i] != y[i]) return x[i] > y[i];
    return false;
}
