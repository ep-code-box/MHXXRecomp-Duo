#include "../runtime/nvn/vulkan/index_max.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include <time.h>
static uint32_t random_state = 0x8fad75;
static uint32_t next(void) { random_state ^= random_state << 13; random_state ^= random_state >> 17; return random_state ^= random_state << 5; }
__attribute__((noinline)) static uint32_t reference(const uint16_t *s, uint32_t n, uint16_t skip) {
    uint32_t m = 0; for (uint32_t i = 0; i < n; i++) if (s[i] > m && s[i] != skip) m = s[i]; return m;
}
static double seconds(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(void) {
#if defined(__aarch64__)
    uint16_t *data = malloc(8194 * sizeof *data); assert(data);
    for (int test = 0; test < 20000; test++) {
        uint32_t n = next() % 4097, offset = next() % 8; uint16_t skip = (uint16_t)next();
        for (uint32_t i = 0; i < n; i++) data[offset+i] = test % 7 == 0 ? skip : (uint16_t)next();
        assert(max_index16_neon(data+offset,n,skip) == reference(data+offset,n,skip));
    }
    assert(max_index16_neon(NULL,0,0xffff)==0);
    const uint16_t edge[]={65535,0,65534,32768,1,65535,0,32767,65535};
    assert(max_index16_neon(edge,9,65535)==65534);
    assert(max_index16_neon(edge,9,0)==65535);
    long page = sysconf(_SC_PAGESIZE); unsigned char *guard = mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0); assert(guard!=MAP_FAILED);
    assert(mprotect(guard+page,page,PROT_NONE)==0);
    for(uint32_t n=0;n<32;n++) {
        uint16_t *p=(uint16_t *)(guard+page-2*n); for(uint32_t i=0;i<n;i++)p[i]=(uint16_t)(i*2399);
        assert(max_index16_neon(p,n,0xffff)==reference(p,n,0xffff));
    }
    munmap(guard,2*page);
    for(int i=0;i<4096;i++)data[i]=(uint16_t)next();
    volatile uint32_t sink=0; double a=seconds();for(uint32_t i=0;i<20000;i++)sink^=reference(data,4096,(uint16_t)i);double b=seconds();for(uint32_t i=0;i<20000;i++)sink^=max_index16_neon(data,4096,(uint16_t)i);double c=seconds();
    printf("PASS: 20000 random cases, unaligned vectors, restart-only, zero length, guard-page tails; scalar %.3f ms, NEON %.3f ms (%u)\n",(b-a)*1000,(c-b)*1000,sink);
    free(data);
#else
    puts("SKIP: AArch64 NEON test");
#endif
}
