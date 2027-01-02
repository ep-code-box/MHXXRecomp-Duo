// No game image or network: exercise production hooks on simulated MHXX guest memory.
#include <assert.h>
#include "../runtime/hle.h"
static unsigned char memory[0x2000000];
#undef G2H
#define G2H(a) ((void *)&memory[(uint32_t)(a)])
#include "../runtime/hle/latejoin.c"

Config g_config;
static uint64_t now = 30000000000ull;
static bool online = true, occupied;
static int hooks, fail_at, sent;
static Hello last;
uint64_t plat_now_ns(void) { return now; }
bool ldn_crossplay(void) { return false; }
bool ldn_net_up(void) { return online; }
void rt_log(const char *fmt, ...) { (void)fmt; }
int config_language(void) { return 0; }
void guest_call(Cpu *c, uint32_t addr) { (void)c; (void)addr; assert(0); }
void fnhook_call_original(Cpu *c, uint32_t addr) { (void)c; (void)addr; }
uint32_t fnhook_get(uint32_t f) { return occupied && f == FN_BOARD; }
bool fnhook_set(uint32_t f, uint32_t dest) {
    (void)f;
    if (dest && fail_at && hooks + 1 == fail_at) return false;
    hooks += dest ? 1 : -1;
    return true;
}
uint32_t hle_register(const char *name, HostFn fn) { assert(name && fn); return 1; }
uint32_t hle_alloc(uint32_t size) { static uint32_t p = 0x30000; p += size; return p - size; }
GuestFn dispatch_lookup(uint32_t addr) { assert(addr >= MAIN_BASE); return board; }
void ldn_send_aux(const void *data, uint32_t len) {
    assert(len == sizeof last);
    memcpy(&last, data, len);
    ++sent;
}

int main(void) {
    Cpu cpu = {0};
    latejoin_init();
    assert(!installed && !hooks);
    g_config.late_join = 1;
    latejoin_init();
    assert(!installed && !hooks);
    ST32(0x3e0028, 0xe3020028); ST32(0x3df340, 0xe3020058);
    ST32(0x5ba330, 0xe3080f18); ST32(0x5ba864, 0xe30a0f50);
    ST32(0x808ff0, 0xe3a02023); ST32(0x5bcbfc, 0xe5950d84); ST32(0x3e0034, 0xe59000b8);
    ST32(G_HALL, G_SELECTOR); ST32(G_SQUEST, A_G_SQUEST); ST32(G_SPLAYER, A_G_SPLAYER);
    ST32(G_NETWORK_P, G_NETWORK);
    occupied = true;
    latejoin_init();
    assert(!installed && !hooks);
    occupied = false;
    fail_at = 4;
    latejoin_init();
    assert(!installed && !hooks);
    fail_at = 0;
    latejoin_init();
    assert(installed && hooks == 15);
    ST32(G_GAMECONTROL, 0x40000); ST32(G_SELECTOR, 0x50000);
    ST32(0x50000 + HALL_NET, 0x60000); ST32(A_G_SQUEST, 0x70000);
    ST32(G_NETWORK, 0x80000);
    assert(record(0) == 0x60000 && record(1) == 0x62028 && !record(4));
    ST32(record(0) + REC_STATE, 1); ST32(record(0) + REC_QUEST, 257);
    ST32(record(0) + REC_PLACES, 4);
    keep_records(&cpu);
    ST32(record(0) + REC_STATE, 2);
    ST32(0x70000 + SQ_ACTIVE, 1); ST8(0x70000 + SQ_STATE, 2);
    ST32(0x80000 + NET_MEMBER + 4, 3);
    assert(!quest_open());
    Hello peer = {MAGIC, 1, VERSION + 1, 0, 0, 0, 0};
    latejoin_aux_received(&peer, sizeof peer);
    assert(!quest_open());
    peer.version = VERSION;
    latejoin_aux_received(&peer, sizeof peer - 1);
    assert(!quest_open());
    latejoin_aux_received(&peer, sizeof peer);
    assert(quest_open());
    keep_records(&cpu);
    assert(LD32(record(0) + REC_STATE) == 1);
    say_hello(now);
    assert(sent == 1 && last.open && last.quest == 257);
    now += STALE_NS + 1;
    keep_records(&cpu);
    assert(!quest_open() && LD32(record(0) + REC_STATE) == 2);
    online = false;
    assert(!active());
    puts("late join: opt-in, layout, hook rollback, mixed versions, reopening and timeout OK");
}
