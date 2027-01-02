// MHXX 1.5.1 adaptation of GU d072853 hitsync.c's stable hub-gear check.
// Only remove a unique, consistently identified guest. Never act on damage,
// a single bad frame, a hunter on a quest or a platform-wide account.
#include "../hle.h"
#include "../config.h"
#include "../net/net.h"
#include "../net/hub_friends.h"
#include "../romfs.h"
#include "../game/addr.h"
#include <string.h>

uint32_t hangulfont_decode(const char *in, char *out, uint32_t size);
static bool valid_ptr(uint32_t a) { return a >= 0x08000000u && a < 0xefffe000u && !(a & 3); }

static bool unsupported(unsigned weapon, unsigned style) {
    // The 16-way factory table has a "no object" branch for class 5.
    // If a mod changes the corresponding branch, respect its new class.
    if (weapon == 15 || weapon == 255 || style == 255) return false;
    if (weapon > 15 || 0x472d70u + LD32(0x472d70u + 4*weapon) == 0x47300cu) return true;
    if (style <= 5) return false;
    char path[96];
    snprintf(path, sizeof path, "nativeNX/arc/player/quest/w%02u_m%u.arc", weapon, style);
    return !romfs_host_path(path);
}

static uint32_t record_at(uint32_t players, int slot) {
    uint32_t pl = LD32(players + 0x1c + 4*slot);
    return valid_ptr(pl) ? LD32(pl + 0x13c4) : 0;
}

static bool hunter_name(uint32_t record, char out[100]) {
    if (!valid_ptr(record)) return false;
    char raw[33] = {0};
    memcpy(raw, G2H(record + 0x514), 32);
    if (!*raw) return false;
    if (!hangulfont_decode(raw, out, 100)) memcpy(out, raw, sizeof raw);
    return *out && strlen(out) <= 31;
}

typedef struct {
    uint32_t rec, ip, token;
    uint8_t session[16], weapon, style;
    uint64_t since, last;
} Observation;

void hubgear_tick(void) {
    static Observation watch[4];
    static uint64_t next;
    if (!g_config.auto_remove_gear) return;
    uint64_t now = plat_now_ns();
    if (now < next) return;
    next = now + 500000000ull;
    uint32_t gc = LD32(A_G_GAMECONTROL), players = LD32(A_G_SPLAYER), q = LD32(A_G_SQUEST);
    if (!ldn_hosting() || ldn_crossplay() || !valid_ptr(gc) || !valid_ptr(players) || !valid_ptr(q) ||
        LD32(gc + 0x30) >= 4 || LD8(gc + 0x4c) == 0xff || LD32(q + 0xa4) ||
        LD32(0x472d54) != 0xe5d804d4 || LD32(0x465bfc) != 0xe30113c4 || LD32(0x465c04) != 0xe5d004d9) {
        memset(watch, 0, sizeof watch);
        return;
    }
    int me = LD32(gc + 0x30);
    DuoLobby lobby = {0};
    duo_lobby_status(&lobby);
    for (int i = 0; i < 4; i++) {
        Observation *w = &watch[i];
        uint32_t rec = record_at(players, i);
        if (!lobby.host || i == me || !valid_ptr(rec)) { w->rec = 0; continue; }
        uint8_t weapon = LD8(rec + 0x4d4), style = LD8(rec + 0x4d9);
        char name[100];
        if (!unsupported(weapon, style) || !hunter_name(rec, name)) { w->rec = 0; continue; }
        int target = -1, matches = 0;
        for (int j = 0; j < lobby.guests; ++j)
            if (!strcmp(name, lobby.guest[j].name)) { target = j; ++matches; }
        for (int j = 0; j < 4; ++j) {
            char other[100];
            if (j != i && hunter_name(record_at(players, j), other) && !strcmp(name, other)) ++matches;
        }
        if (matches != 1 || target < 0) { w->rec = 0; continue; }
        uint32_t ip = lobby.guest[target].ip, token = lobby.guest[target].token;
        if (w->rec != rec || w->ip != ip || w->token != token || w->weapon != weapon || w->style != style ||
            memcmp(lobby.session, w->session, 16) || now - w->last > 2000000000ull) {
            *w = (Observation){.rec=rec, .ip=ip, .token=token, .weapon=weapon, .style=style, .since=now};
            memcpy(w->session, lobby.session, 16);
        }
        w->last = now;
        if (now - w->since >= 10000000000ull) {
            LOG("[ldn] removing incompatible hub gear: weapon %u, style %u, slot %d\n", weapon, style, i);
            duo_remove_guest(lobby.session, ip, token);
            w->rec = 0;
        }
    }
}
