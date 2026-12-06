#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include <string.h>
#include "../runtime/hle/itemreceipts.c"
static uint64_t tick=1000000000ull;
static unsigned calls, sent;
static bool blocked;
static ReceiptKind current;
static const uint32_t owner=0x3100000, pad=0x3000000, items=0x3200000, manager=0x3300000;
uint64_t plat_now_ns(void){return tick;}
int config_live_quest_hold_send(void){return 1;}
void rt_log(const char *f,...){(void)f;}
uint32_t hle_register(const char *n,HostFn f){return 0;}
bool fnhook_set(uint32_t a,uint32_t d){return true;}
bool kernel_mapped(uint64_t p,uint32_t n){return p>=0x1000000 && p+n<=0x4000000;}
void fnhook_call_original(Cpu *c,uint32_t fn){
 calls++;
 ReceiptView v;
 if(receipt_view(current,c->r[0],&v) && (LD32(v.trigger)&RECEIPT_A)){
  uint32_t s=receipt_slot(&v,receipt_index(&v));
  if(s && LD16(s) && LD16(s+2) && !blocked){
   uint16_t qty=LD16(s+2);if(qty>1)ST16(s+2,qty-1);else ST32(s,0);sent++;
  }
 }
 c->r[0]=0; // original returns a bool: callers must retain the owner
}
static void frame(uint32_t input,uint32_t dirs,uint64_t delta){
 tick+=delta;
 uint32_t trg=current==RECEIPT_GUEST?pad+0x6bfc:owner+0x80;
 uint32_t d=current==RECEIPT_GUEST?pad+0x6c34:owner+0x84;
 ST32(trg,input);ST32(d,dirs);Cpu c={0};c.r[0]=owner;
 unsigned before=calls;receipt_update(&c,current,current==RECEIPT_GUEST?A_RECEIPTS_FN_GUEST:A_RECEIPTS_FN_TRADE);
 assert(calls==before+1);assert(LD32(trg)==input && LD32(d)==dirs);
}
static ReceiptView setup(ReceiptKind kind){
 memset(G2H(owner),0,0x400);memset(G2H(items),0,0x400);memset(G2H(manager),0,0x1100);
 receipt_run=(ReceiptRun){0};current=kind;blocked=false;sent=0;
 if(kind==RECEIPT_GUEST){ST32(owner+0x4c,3);ST32(owner+0x3c,items);ST32(owner+0x40,8);ST8(owner+0x92,3);ST8(owner+0x93,1);}
 else{ST8(owner+7,1);ST8(owner+0x2ae,10);ST8(owner+0x2af,9);}
 ReceiptView v;assert(receipt_view(kind,owner,&v));return v;
}
static void put(ReceiptView *v,unsigned i,unsigned qty){ST32(receipt_slot(v,i),101u|(qty<<16));}
static void drain(void){for(int i=0;i<150;i++)frame(0,0,20000000ull);}
int main(void){
 void *m=mmap((void*)GUEST_BASE,0x4000000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0);assert(m!=(void*)-1);
 uint32_t pp=0x2f00000;ST32(A_REWARDBOX_G_PAD,pp);ST32(pp,pad);ST32(A_RECEIPTS_TRADE_G_MANAGER,pp+4);ST32(pp+4,manager);
 ReceiptView v=setup(RECEIPT_GUEST);put(&v,0,1);put(&v,2,3);put(&v,7,1);receipt_cursor(&v,2);
 frame(RECEIPT_A,0,1000000000ull);drain();assert(sent==5 && !receipt_run.running);
 for(unsigned i=0;i<v.count;i++)assert(!LD32(receipt_slot(&v,i)));
 v=setup(RECEIPT_TRADE);unsigned indices[]={0,9,29,30,59,60,89};
 for(unsigned i=0;i<7;i++)put(&v,indices[i],1);
 frame(RECEIPT_A,0,1000000000ull);drain();assert(sent==7 && !receipt_run.running);
 // Selling, unavailable boxes and manual cancel cannot send the remaining queue.
 for(unsigned k=0;k<2;k++){
  v=setup((ReceiptKind)k);put(&v,0,1);put(&v,1,1);blocked=true;
  frame(RECEIPT_A,0,1000000000ull);drain();assert(!sent && !receipt_run.running);assert(receipt_index(&v)==0);
  blocked=false;frame(RECEIPT_A,0,1000000000ull);assert(sent==1 && receipt_run.running);
  frame(RECEIPT_B,0,20000000);drain();assert(sent==1 && !receipt_run.running);
  receipt_cursor(&v,1);if(k==0)ST32(owner+0x4c,5);else ST8(owner+7,3);
  frame(RECEIPT_A,0,1000000000ull);drain();assert(sent==1);
  v=setup((ReceiptKind)k);put(&v,0,1);put(&v,1,1);frame(RECEIPT_A,0,1000000000ull);
  frame(0,0x10,20000000);drain();assert(sent==1 && !receipt_run.running);
  v=setup((ReceiptKind)k);put(&v,0,1);put(&v,1,1);frame(RECEIPT_A,0,1000000000ull);
  frame(0,0,600000000);assert(sent==1 && !receipt_run.running);
  v=setup((ReceiptKind)k);put(&v,0,1);put(&v,1,1);frame(RECEIPT_A,0,1000000000ull);
  if(k==0)ST32(owner+0x3c,items+0x100);else ST32(pp+4,manager+0x400);
  frame(0,0,100000000);assert(!receipt_run.running);ST32(pp+4,manager);
 }
 v=setup(RECEIPT_GUEST);ST32(owner+0x40,257);assert(!receipt_view(current,owner,&v));
 v=setup(RECEIPT_TRADE);ST32(pp+4,0);assert(!receipt_view(current,owner,&v));ST32(pp+4,manager);
 v=setup(RECEIPT_TRADE);ST16(v.cursor+4,1);assert(!receipt_view(current,owner,&v));
 puts("PASS: guest multipage, partial stacks, all three trade groups, cancellation, sell exclusion, refused transfer, stale list, lifecycle gap and original call count");
}
