#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#define PLAT_PAGE 4096ull
#define COMMIT_CHUNK 0x10000ull
#define MAX_CHUNKS 65536
static uint64_t g_lo,g_hi;
enum {CHUNK_FREE,CHUNK_BUSY,CHUNK_READY};
static _Atomic unsigned char g_chunk[MAX_CHUNKS];
static uint64_t time_bias;
uint64_t plat_now_ns(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec+time_bias;}
#include "../runtime/platform/write_watch_mprotect.inc"
#include WW_PREAD_IMPL
static void handler(int sig,siginfo_t *si,void *ctx){(void)ctx;if((sig==SIGSEGV||sig==SIGBUS)&&wt_fault((uintptr_t)si->si_addr))return;_exit(90);}
static int query(uint64_t p,uint64_t n){uint64_t pages[512],pg=0;int got=written_mprotect(p,n,pages,512,&pg);assert(pg==4096);for(int i=0;i<got;i++)assert(pages[i]>=p&&pages[i]<p+n);return got;}
static void *writer(void *arg){unsigned id=(uintptr_t)arg;volatile uint32_t *p=(void*)(uintptr_t)(g_lo+0x10000+id*0x4000);for(int i=0;i<100000;i++)*p=(uint32_t)i;return NULL;}
int main(void){
 const uint64_t size=0x100000;void *raw=mmap(NULL,size+COMMIT_CHUNK,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(raw!=MAP_FAILED);
 g_lo=((uintptr_t)raw+COMMIT_CHUNK-1)&~(COMMIT_CHUNK-1);g_hi=g_lo+size;
 for(unsigned i=0;i<size/COMMIT_CHUNK;i++)atomic_store(&g_chunk[i],CHUNK_READY);
 struct sigaction a={0};a.sa_sigaction=handler;a.sa_flags=SA_SIGINFO;sigaction(SIGSEGV,&a,NULL);sigaction(SIGBUS,&a,NULL);
 setenv("MHGU_WRITE_WATCH","mprotect",1);wt_decide();assert(atomic_load(&g_wt));
 uint8_t *mem=(void*)(uintptr_t)g_lo;
 assert(query(g_lo,0x4000)==4);assert(query(g_lo,0x4000)==0);mem[0]=1;
 assert(query(g_lo,0x1000)==1);assert(query(g_lo+0x1000,0x1000)==1);assert(query(g_lo+0x1000,0x1000)==0);
 char cross[64];memset(cross,0xab,64);memcpy(mem+0x3fe0,cross,64);assert(query(g_lo,0x8000)>0);assert(!memcmp(mem+0x3fe0,cross,64));
 for(int i=0;i<8;i++){mem[0]++;time_bias+=10000000;query(g_lo,0x4000);}assert(atomic_load(&wt_state[0])==WT_HOT);
 // Host read path: protect a fresh block, then pread through the actual platform helper.
 uint64_t dst=g_lo+0x80000;assert(query(dst,0x4000)==4);assert(query(dst,0x4000)==0);
 char file[]="/data/local/tmp/write-watch-XXXXXX";
 #ifndef __ANDROID__
 strcpy(file,"/tmp/write-watch-XXXXXX");
 #endif
 int fd=mkstemp(file);assert(fd>=0);assert(write(fd,cross,64)==64);assert(plat_pread_guest(fd,(void*)(uintptr_t)dst,64,0)==64);assert(!memcmp((void*)(uintptr_t)dst,cross,64));assert(query(dst,0x4000)==4);close(fd);unlink(file);
 // IPC/other kernel output is explicitly disarmed before a kernel write.
 dst+=0x4000;query(dst,0x4000);assert(query(dst,0x4000)==0);wt_disarm(dst,64);assert(atomic_load(&wt_state[(dst-g_lo)/WT_BLOCK])==WT_DIRTY);memcpy((void*)(uintptr_t)dst,cross,64);assert(query(dst,0x4000)==4);
 // Explicit protections remain owned by their caller, never swallowed as tracking faults.
 dst+=0x4000;query(dst,0x4000);wt_forget(dst,0x1000);assert(mprotect((void*)(uintptr_t)dst,0x1000,PROT_READ)==0);assert(wt_protected(dst));assert(!wt_fault(dst));assert(query(dst,0x4000)==4);mprotect((void*)(uintptr_t)dst,0x1000,PROT_READ|PROT_WRITE);
 pthread_t t[4];for(uintptr_t i=0;i<4;i++)assert(!pthread_create(&t[i],NULL,writer,(void*)i));
 for(int i=0;i<10000;i++)query(g_lo+0x10000,0x10000);
 for(int i=0;i<4;i++){pthread_join(t[i],NULL);assert(*(uint32_t*)(uintptr_t)(g_lo+0x10000+i*0x4000)==99999);}
 uint64_t pages[4],pg;assert(written_mprotect(g_lo-4096,4096,pages,4,&pg)<0);assert(written_mprotect(g_hi,4096,pages,4,&pg)<0);
 wt_give_up();assert(atomic_load(&g_wt_dead));assert(query(g_lo,0x4000)==4);mem[0]=99;
 puts("PASS: unchanged skip, write detection, partial range, cross-block writes, hot blocks, file/IPC writes, explicit protection, concurrent writes and fallback");
}
