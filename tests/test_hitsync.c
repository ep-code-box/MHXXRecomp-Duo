// Use the production hit hooks and wire parser with simulated MHXX memory.
#include <assert.h>
#include "../runtime/hle.h"
static unsigned char image[0x2000000], heap[0x20000];
#undef G2H
#define G2H(a) ((void *)((uint32_t)(a) >= 0x8000000u ? heap + ((uint32_t)(a)-0x8000000u) : image + (uint32_t)(a)))
#include "../runtime/net/hitsync.c"

Config g_config;
static int hooks, sent;
static uint64_t now = 12000000000ull;
static bool online = true;
static uint32_t en = 0x8001000, info = 0x800a000;
static Report msg;
uint64_t plat_now_ns(void) { return now; }
bool ldn_crossplay(void) { return false; }
bool ldn_net_up(void) { return online; }
void rt_log(const char *fmt, ...) { (void)fmt; }
void guest_call(Cpu *c, uint32_t addr) { assert(addr == FN_RANK); c->r[0] = 1; }
void fnhook_call_original(Cpu *c, uint32_t addr) {
    if (addr == FN_HIT) add16(info + P_PARTS, 11);
}
uint32_t fnhook_get(uint32_t f) { return 0; }
bool fnhook_set(uint32_t f, uint32_t dest) { hooks += dest ? 1 : -1; return true; }
uint32_t hle_register(const char *name, HostFn fn) { assert(name && fn); return 1; }
GuestFn dispatch_lookup(uint32_t addr) { return hit; }
void ldn_send_aux(const void *data, uint32_t len) {
    if (len == sizeof msg) { memcpy(&msg, data, len); ++sent; }
}
int main(void) {
    Cpu c = {0};
    hitsync_init(); assert(!hooks);
    g_config.lag_compensation = 1;
    hitsync_init(); assert(!hooks);
    ST32(FN_HIT,0xe92d41f0); ST32(FN_EN_APPLY,0xe92d4ff0); ST32(FN_AGGRO,0xe92d47f0);
    ST32(FN_RANK+4,0xe351004b); ST32(0x296d1c,0xe3010428); ST32(0x296d3c,0xe3070420);
    ST32(0x297098,0xe3001488); ST32(0x297dac,0xe5d10444); ST32(0x36dfc0,0xe5d6006d);
    hitsync_init(); assert(hooks == 3);
    uint32_t sp=0x8000100, me=0x8000200, peer=0x8000300, attack=0x8000400, gc=0x8000500;
    ST32(G_SPLAYER,sp); ST32(G_MEMBER,gc); ST32(sp+0x1c,me); ST32(sp+0x20,peer);
    ST32(en+EN_INFO,info); ST8(en+EN_RUNS,1);
    ST8(attack+AT_KIND,KIND_HUNTER); ST32(attack+AT_OWNER,peer);
    c.r[0]=en; c.r[1]=attack; c.r[2]=en;
    hit(&c); assert(LD16(info+P_PARTS)==11);
    ST32(G_SQUEST,0x8000700); ST32(0x80007a4,0x8000800); ST32(0x8000808,99);
    Hello h={MAGIC,M_HELLO,1,1,HELLO_SHOTS,{0},99};
    hitsync_tick(); hitsync_aux_received(&h,sizeof h);
    hit(&c); assert(LD16(info+P_PARTS)==11);
    Report r={.quest=99,.magic=MAGIC,.kind=M_REPORT,.slot=1,.mount=0xff,.parts={15}};
    r.quest=100; hitsync_aux_received(&r,sizeof r); assert(!g_nq); r.quest=99;
    hitsync_aux_received(&r,sizeof r-1);
    r.mount=5; hitsync_aux_received(&r,sizeof r);
    r.mount=0xff; r.parts[0]=MAX_ADD+1; hitsync_aux_received(&r,sizeof r);
    assert(!g_nq);
    r.parts[0]=15;
    hitsync_aux_received(&r,sizeof r); hitsync_aux_received(&r,sizeof r);
    assert(g_nq==1);
    en_apply(&c); assert(!g_nq && LD16(info+P_PARTS)==26);
    ST32(sp+0x20,0); r.seq++;
    hitsync_aux_received(&r,sizeof r); en_apply(&c);
    assert(!g_nq && LD16(info+P_PARTS)==26);
    ST32(sp+0x20,peer);
    now+=HELLO_STALE+1;
    hit(&c); assert(LD16(info+P_PARTS)==37);
    ST8(en+EN_RUNS,0); ST32(attack+AT_OWNER,me);
    hit(&c); assert(sent==1 && msg.parts[0]==11 && msg.kind==M_REPORT);
    ST8(attack+AT_VIA,1); ST32(attack+AT_OWNER,0x8000600);
    ST32(0x8000600,SHOT_VT[1]); ST32(attack+AT_SHOOTER,me);
    hit(&c); assert(sent==2 && msg.kind==M_SHOT);
    online=false; hitsync_tick(); assert(!g_hello[1]);
    puts("Hit sync: opt-in, mixed peers, melee, shots, duplicate, malformed, quest scope and timeout OK");
}
