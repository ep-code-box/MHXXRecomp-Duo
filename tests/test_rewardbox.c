#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include "../runtime/hle/rewardbox.c"
static uint64_t tick=1000000000ull;
static unsigned sent;
static int blocked;
static unsigned calls;
uint64_t plat_now_ns(void){return tick;}
int config_live_quest_hold_send(void){return 1;}
void rt_log(const char *f,...){(void)f;}
uint32_t hle_register(const char *n,HostFn f){return 0;}
bool fnhook_set(uint32_t a,uint32_t d){return true;}
void fnhook_call_original(Cpu *c,uint32_t a){
 calls++;
 uint32_t p=LD32(LD32(A_REWARDBOX_G_PAD)),o=c->r[0];
 if(LD32(p+PAD_TRG)&B_A){uint32_t s=slot_at(o,c->r[1],LD8(o+0xd8),LD8(o+0xd9));if(s&&LD16(s)&&!blocked){ST16(s,0);sent++;}}
}
int main(void){
 void *m=mmap((void*)GUEST_BASE,0x4000000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0);assert(m!=(void*)-1);
 uint32_t pp=0x1aad920,p=0x3000000,o=0x3100000,b=0x3200000;
 ST32(A_REWARDBOX_G_PAD,pp);ST32(pp,p);ST32(o+0x44,4);ST32(o+0x5c,b);ST32(o+0x60,3);ST8(o+0xda,3);ST8(o+0xdb,1);
 for(int i=0;i<3;i++)ST16(b+4*i,100+i);
 ST32(p+PAD_ON,B_A);ST32(p+PAD_TRG,B_A);
 Cpu c={0};c.r[0]=o;rewards(&c);assert(sent==1);
 ST32(p+PAD_TRG,0);ST32(p+PAD_ON,0);
 for(int i=0;i<100;i++){tick+=20000000;c.r[0]=o;c.r[1]=0;rewards(&c);}
 assert(sent==3);for(int i=0;i<3;i++)assert(!LD16(b+4*i));
 assert(LD32(p+PAD_TRG)==0);ST32(p+PAD_ON,0);c.r[0]=o;c.r[1]=0;rewards(&c);assert(!g_running);
 assert(calls==102); // exactly one original update for every frame, no re-entry
 // A full box / refused send must leave the cursor on the unsent item.
 blocked=1; ST16(b,222); ST16(b+4,223); ST8(o+0xd8,0);
 ST32(p+PAD_ON,B_A);ST32(p+PAD_TRG,B_A);tick+=1000000000;
 c.r[0]=o;c.r[1]=0;rewards(&c);ST32(p+PAD_TRG,0);ST32(p+PAD_ON,0);
 for(int i=0;i<100;i++){tick+=20000000;c.r[0]=o;c.r[1]=0;rewards(&c);}
 assert(LD16(b)==222 && LD16(b+4)==223 && LD8(o+0xd8)==0);
 assert(LD32(p+PAD_TRG)==0 && LD32(p+PAD_DIRS)==0);
 // Palico vector, two pages, cursor starts late: visit earlier and next-page items.
 blocked=0;g_running=false;g_selected=false;sent=0;
 ST32(o+0x74,b);ST32(o+0x78,8);ST8(o+0xda,3);ST8(o+0xdb,1);ST8(o+0xd8,2);ST16(o+0xdc,0);
 for(int i=0;i<8;i++)ST16(b+4*i,0);
 ST16(b,301);ST16(b+8,302);ST16(b+28,303);
 ST32(p+PAD_ON,B_A);ST32(p+PAD_TRG,B_A);tick+=1000000000;c.r[0]=o;c.r[1]=3;rewards(&c);ST32(p+PAD_TRG,0);ST32(p+PAD_ON,0);
 for(int i=0;i<100;i++){tick+=20000000;c.r[0]=o;c.r[1]=3;rewards(&c);}
 assert(sent==3);for(int i=0;i<8;i++)assert(!LD16(b+4*i));
 // Last-page padding is not an item; it is not read past vector bounds.
 ST16(o+0xdc,2);assert(slot_at(o,3,2,0)==0);
 // Cancel after the first transfer; releasing A by itself must NOT cancel.
 ST16(o+0xdc,0);ST8(o+0xd8,0);ST32(o+0x60,3);
 for(int i=0;i<3;i++)ST16(b+4*i,400+i);
 ST32(p+PAD_TRG,B_A);c.r[0]=o;c.r[1]=0;tick+=1000000000;rewards(&c);
 assert(g_running && !LD16(b));
 ST32(p+PAD_TRG,0x4000);c.r[0]=o;c.r[1]=0;rewards(&c);assert(!g_running);
 ST32(p+PAD_TRG,0);tick+=1000000000;c.r[0]=o;c.r[1]=0;rewards(&c);assert(LD16(b+4)==401);
 // A screen/state transition cannot keep the previous automation alive.
 ST32(p+PAD_TRG,B_A);c.r[0]=o;c.r[1]=0;rewards(&c);assert(g_running);
 ST32(o+0x44,2);ST32(p+PAD_TRG,0);c.r[0]=o;c.r[1]=0;rewards(&c);assert(!g_running);
 ST32(o+0x44,4);c.r[0]=o;c.r[1]=0;tick+=1000000000;rewards(&c);assert(!g_running);
 puts("PASS: single press continues after release; normal/Palico multipage; rejected send; cancellation; state exit; one original update/frame");
}
