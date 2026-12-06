#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../runtime/hle/hunterarts.c"
static uint64_t tick=1000000000ull;
static uint32_t player=HEAP_BASE,holder=HEAP_BASE+0x8000,quest=HEAP_BASE+0x9000;
static bool menu,ended;static unsigned calls;
uint64_t plat_now_ns(void){return tick;}
void rt_log(const char *fmt,...){(void)fmt;}
uint32_t hle_register(const char *n,HostFn fn){return 0;}
bool fnhook_set(uint32_t a,uint32_t b){return true;}
bool kernel_mapped(uint64_t a,uint32_t n){return a>=HEAP_BASE&&a+n<=HEAP_BASE+0x10000;}
void guest_call(Cpu *c,uint32_t fn){assert(fn==FN_QUEST_STATE&&c->r[0]==quest&&c->r[1]==5&&c->r[2]==0);c->r[0]=ended;}
void fnhook_call_original(Cpu *c,uint32_t fn){
 calls++;if(fn==FN_NO_INPUT){if(menu){Cpu nested=*c;nested.r[14]=WIPE_LR;req_clear(&nested);}c->r[0]=123;}
 else assert(fn==FN_REQ_CLEAR);
}
static void frame(unsigned lr){Cpu c={0};c.r[0]=player;c.r[14]=lr;no_input(&c);assert(c.r[0]==123);tick+=17000000;}
int main(void){
 assert(mmap((void*)(GUEST_BASE+HEAP_BASE),0x10000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0)!=MAP_FAILED);
 assert(mmap((void*)(GUEST_BASE+(G_QUEST&~16383u)),16384,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0)!=MAP_FAILED);
 ST32(G_QUEST,holder);ST32(holder,quest);ST8(player+0x13cc,1);
 hunterarts_press(2);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0); // overlay permission defaults off
 hunterarts_input_allowed(true);
 for(unsigned slot=0;slot<3;slot++){ST32(player+PL_ART_REQ,0x800);hunterarts_press(slot);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==(0x800|(1u<<slot)));}
 ST32(player+PL_ART_REQ,0);menu=true;hunterarts_press(2);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);menu=false;frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);
 ended=true;hunterarts_press(0);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);ended=false;
 hunterarts_press(0);tick+=TTL_NS;frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);
 hunterarts_press(1);hunterarts_cancel();frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);
 hunterarts_press(0);hunterarts_input_allowed(false);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);
 hunterarts_input_allowed(true);hunterarts_press(1);ST8(player+0x13cc,0);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);ST8(player+0x13cc,1);hunterarts_cancel();
 hunterarts_press(0);frame(0);assert(LD32(player+PL_ART_REQ)==0);hunterarts_cancel();
 hunterarts_press(3);frame(NO_INPUT_LR);assert(LD32(player+PL_ART_REQ)==0);
 assert(calls>12);puts("PASS: exact logical art slots; no face/D-pad input; overlays/native menu/quest-ending/stale/cancel/remote/callsite guards");
}
