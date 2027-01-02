#include <assert.h>
#include "../runtime/hle.h"
static unsigned char image[0x2000000], heap[0x20000];
#undef G2H
#define G2H(a) ((void *)((uint32_t)(a) >= 0x8000000u ? heap + ((uint32_t)(a)-0x8000000u) : image + (uint32_t)(a)))
#include "../runtime/hle/hubgear.c"

Config g_config;
static DuoLobby view;
static int removed;
static bool cross, mod;
static uint64_t clock_ns;
uint64_t plat_now_ns(void) { return clock_ns; }
bool ldn_hosting(void) { return true; }
bool ldn_crossplay(void) { return cross; }
void duo_lobby_status(DuoLobby *out) { *out = view; }
uint32_t hangulfont_decode(const char *in, char *out, uint32_t size) { return 0; }
const char *romfs_host_path(const char *path) { return mod ? path : NULL; }
void rt_log(const char *fmt, ...) {}
void duo_remove_guest(const uint8_t session[16], uint32_t ip, uint32_t token) {
    assert(ip == 3 && token == 7 && session[0] == 1);
    ++removed;
}
static void ticks(int n) {
    while (n--) { clock_ns += 500000000ull; hubgear_tick(); }
}
int main(void) {
    uint32_t gc=0x8000100, sp=0x8000200, q=0x8000300, pl=0x8001000, rec=0x8003000;
    ST32(A_G_GAMECONTROL,gc); ST32(A_G_SPLAYER,sp); ST32(A_G_SQUEST,q);
    ST32(sp+0x20,pl); ST32(pl+0x13c4,rec);
    ST32(0x472d54,0xe5d804d4); ST32(0x465bfc,0xe30113c4); ST32(0x465c04,0xe5d004d9);
    ST32(0x472d70+20,0x47300c-0x472d70);
    view.host=true; view.session[0]=1; view.guests=1;
    view.guest[0].ip=3; view.guest[0].token=6;
    strcpy(view.guest[0].name,"Guest"); strcpy(G2H(rec+0x514),"Guest");
    ST8(rec+0x4d4,5); ticks(25);
    g_config.auto_remove_gear=1;
    cross=true; ticks(25); cross=false;
    ST32(q+0xa4,0x8000400); ST32(0x8000408,100); ticks(25); ST32(q+0xa4,0);
    ST8(gc+0x4c,0xff); ticks(25); ST8(gc+0x4c,0);
    view.guests=2; view.guest[1]=view.guest[0]; ticks(25); view.guests=1;
    ST32(sp+0x24,pl); ticks(25); ST32(sp+0x24,0);
    ticks(15); ST8(rec+0x4d4,0); ticks(25);
    mod=true; ST8(rec+0x4d9,6); ticks(25); mod=false;
    ticks(15); view.guest[0].token=7; ticks(20); assert(!removed);
    ticks(1); assert(removed==1);
    ST8(rec+0x4d4,15); ticks(25); assert(removed==1);
    puts("hub gear OK");
}
