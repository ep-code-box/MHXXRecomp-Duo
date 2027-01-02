// Run in an empty temporary directory with runtime/arcmerge.c linked.
#include <assert.h>
#include <unistd.h>
#include "../runtime/romfs.c"

void rt_log(const char *fmt, ...) {}
unsigned long plat_process_id(void) { return (unsigned long)getpid(); }
uint64_t plat_now_ns(void) { return 0; }
void plat_sleep_until_ns(uint64_t t) {}

static void fixture(const char *dir, int layer) {
    assert(!mkdir(dir,0700));
    for (int i=0; i<40; ++i) {
        char path[64];
        snprintf(path,sizeof path,"%s/%d.arc",dir,i);
        FILE *f=fopen(path,"wb");
        assert(f);
        int n=layer ? 1 : 2;
        unsigned char a[174]={'A','R','C',0,1,0,n};
        for(int j=0; j<n; ++j) {
            unsigned char *e=a+12+80*j;
            e[0]=layer==2 || j ? 'Y' : 'X';
            e[64]=e[68]=e[72]=1;
            e[76]=12+80*n+j;
            a[e[76]]=layer ? layer*50+i : 0;
        }
        size_t size=12+81*n;
        assert(fwrite(a,1,size,f)==size);
        fclose(f);
    }
}
int main(void) {
    fixture("base",0); fixture("first",1); fixture("last",2);
    for(int pass=0; pass<2; ++pass) {
        Dir *root=scan("base","",0);
        assert(root && root->nfiles==40);
        assert(merge(root,scan("first","",0))==40);
        assert(merge(root,scan("last","",0))==40);
        for(int i=0; i<40; ++i) {
            File *file=root->files[i];
            FILE *f=fopen(file->path,"rb");
            assert(f);
            for(int j=0; j<2; ++j) {
                uint32_t offset=0;
                assert(!fseek(f,12+80*j+76,SEEK_SET));
                assert(fread(&offset,4,1,f)==1);
                assert(!fseek(f,offset,SEEK_SET));
                assert(fgetc(f)==50*(j+1)+atoi(file->name));
            }
            fclose(f);
        }
    }
    puts("parallel ARC merge and cache OK");
}
