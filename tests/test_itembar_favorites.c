#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../runtime/hle/itembar.c"
static uint64_t tick=1000000000ull;
static const uint32_t player=HEAP_BASE, manager=HEAP_BASE+0x8000, holder=HEAP_BASE+0x9000, vt=HEAP_BASE+0xa000, can=0x300000;
static bool busy, remote, allowed=true;
static unsigned next_calls, original_calls;
static const unsigned ring[]={0,1,40};
uint64_t plat_now_ns(void){return tick;}
void rt_log(const char *fmt,...){(void)fmt;}
uint32_t hle_register(const char *name,HostFn fn){return 0;}
bool fnhook_set(uint32_t addr,uint32_t target){return true;}
bool kernel_mapped(uint64_t a,uint32_t n){return a>=HEAP_BASE && a+n<=HEAP_BASE+0x10000;}
void fnhook_call_original(Cpu *c,uint32_t fn){assert(fn==FN_ITEM_BAR);original_calls++;c->r[0]=0x1234;}
void guest_call(Cpu *c,uint32_t fn){
 if(fn==FN_PL_IS_LOCAL)c->r[0]=!remote;
 else if(fn==FN_PL_BUSY)c->r[0]=busy;
 else if(fn==can)c->r[0]=allowed;
 else if(fn==FN_ITEM_NEXT){
  next_calls++;assert(c->r[0]==player);unsigned slot=c->r[1],index=0;
  for(unsigned i=0;i<3;i++)if(ring[i]==slot)index=i;
  int dir=c->r[2]? -1:1;
  for(unsigned i=0;i<3;i++){index=(index+3+dir)%3;unsigned next=ring[index];if(next==40 || LD16(manager+0x1c+4*next)>0){c->r[0]=next;return;}}
  c->r[0]=slot;
 }else assert(!"unexpected guest call");
}
static void frame(void){Cpu c={0};c.r[0]=player;item_bar(&c);assert(c.r[0]==0x1234);tick+=17000000ull;}
static void item(unsigned slot,unsigned id,int qty){ST16(manager+0x1a+4*slot,id);ST16(manager+0x1c+4*slot,qty);}
int main(void){
 assert(mmap((void*)(GUEST_BASE+HEAP_BASE),0x10000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0)!=MAP_FAILED);
 assert(mmap((void*)(GUEST_BASE+(A_ITEMBAR_POUCH_MANAGER_SLOT&~4095u)),4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0)!=MAP_FAILED);
 ST32(A_ITEMBAR_POUCH_MANAGER_SLOT,holder);ST32(holder,manager);ST32(player,vt);ST32(vt+VF_CAN_SELECT,can);
 item(0,100,10);item(1,101,4);item(2,102,5);item(3,103,-1); // slot 2 exists but native selection rejects it
 ItembarSnapshot s;assert(!itembar_snapshot(&s));assert(!itembar_select(100));frame();
 assert(itembar_snapshot(&s));assert(s.ids[0]==100&&s.quantities[0]==10&&s.ids[3]==0&&s.selected==100);
 assert(!itembar_select(0)&&!itembar_select(5000));
 unsigned char before[0xe2];memcpy(before,G2H(manager),sizeof before);
 assert(itembar_select(101));frame();assert(LD16(player+PL_ITEM_SLOT)==1);assert(itembar_snapshot(&s)&&s.result==2&&s.selected==101);
 assert(memcmp(before,G2H(manager),sizeof before)==0); // selection never creates/consumes/rewrites items
 assert(itembar_select(100));frame();assert(LD16(player+PL_ITEM_SLOT)==0);
 unsigned prior=next_calls;assert(itembar_select(102));frame();assert(itembar_snapshot(&s)&&s.result==3);assert(LD16(player+PL_ITEM_SLOT)==0&&next_calls-prior<=ITEMBAR_SLOTS);
 item(1,101,0);assert(itembar_select(101));frame();assert(itembar_snapshot(&s)&&s.result==3&&s.quantities[1]==0);
 item(1,101,4);busy=true;assert(itembar_select(101));frame();assert(itembar_snapshot(&s)&&s.result==4);assert(LD16(player+PL_ITEM_SLOT)==0);
 busy=false;allowed=false;assert(itembar_select(101));frame();assert(LD16(player+PL_ITEM_SLOT)==0);allowed=true;
 assert(itembar_select(101));itembar_cancel_selection();frame();assert(LD16(player+PL_ITEM_SLOT)==0);
 assert(itembar_select(101));tick+=ACTIVE_NS;frame();assert(LD16(player+PL_ITEM_SLOT)==0); // queued while inactive: drop
 assert(itembar_select(101));remote=true;frame();assert(g_requested==101&&LD16(player+PL_ITEM_SLOT)==0);remote=false;frame();assert(LD16(player+PL_ITEM_SLOT)==1);
 tick+=ACTIVE_NS;assert(!itembar_snapshot(&s)&&!itembar_select(100));frame();
 ST16(player+PL_ITEM_SLOT,0);itembar_scroll(1);frame();assert(LD16(player+PL_ITEM_SLOT)==1);
 itembar_scroll(-1);frame();assert(LD16(player+PL_ITEM_SLOT)==0);
 ST32(holder,0);tick+=110000000ull;frame();assert(itembar_snapshot(&s)&&s.ids[0]==0);assert(itembar_select(100));frame();assert(LD16(player+PL_ITEM_SLOT)==0);
 assert(original_calls>15);puts("PASS: live pouch; native selectable ring; no consumption; busy/absent/stale/cancel/remote guards; original wheel behavior");
}
