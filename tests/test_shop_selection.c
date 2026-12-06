#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../runtime/rt.h"
#define __ANDROID__ 1
#include "../runtime/shop_selection.c"
static uint64_t tick=1000000000ull;
uint64_t plat_now_ns(void){return tick;}
void rt_log(const char *f,...){(void)f;}
uint32_t hle_register(const char *n,HostFn f){return 0;}
bool fnhook_set(uint32_t a,uint32_t d){return true;}
bool kernel_mapped(uint64_t p,uint32_t n){return p>=HEAP_BASE && p+n<=HEAP_BASE+0x10000;}
void fnhook_call_original(Cpu *c,uint32_t fn){c->r[0]=0;}
int main(int argc,char **argv){
 assert(argc==2);void *m=mmap((void*)(GUEST_BASE+HEAP_BASE),0x10000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_FIXED,-1,0);assert(m!=(void*)-1);
 FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(G2H(HEAP_BASE),1,0x3300,f)==0x3300);fclose(f);
 ShopSelection s;assert(decode_shop(HEAP_BASE,&s));assert(s.cls==7&&s.id==9&&s.level==3);assert(s.items[0]==323&&s.quantities[0]==2&&s.items[1]==318&&s.quantities[1]==8);assert(s.group==4&&s.points==6);
 Cpu c={0};c.r[0]=HEAP_BASE;shop_update(&c);assert(shop_selection_read(&s));tick+=1600000000ull;assert(!shop_selection_read(&s));
 ST8(HEAP_BASE+0x1f71,1);assert(decode_shop(HEAP_BASE,&s));assert(s.id==17&&s.level==1&&s.items[0]==920);
 ST8(HEAP_BASE+0x1f71,3);assert(!decode_shop(HEAP_BASE,&s));
 ST8(HEAP_BASE+0x1f71,0);ST8(HEAP_BASE+4,0);assert(!decode_shop(HEAP_BASE,&s));assert(!decode_shop(0,&s));
 puts("PASS: live iron-katana recipe, branch target, locked targets, stale frame and screen exit");
}
