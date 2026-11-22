#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static void cb6(uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e,uint64_t f){
    printf("CALLBACK 6-arg frame:\n");
    printf("  rdi = %#lx\n  rsi = %#lx\n  rdx = %#lx\n  rcx = %#lx\n  r8  = %#lx\n  r9  = %#lx\n",
        (unsigned long)a,(unsigned long)b,(unsigned long)c,(unsigned long)d,(unsigned long)e,(unsigned long)f);
    if(a>0x1000 && a<0x800000000000ULL){
        const unsigned char*p=(const unsigned char*)a; char buf[128]; int k=0,ok=1;
        for(;k<110;k++){unsigned char ch=p[k]; if(!ch)break; if(ch<32||ch>126){ok=0;break;} buf[k]=ch;}
        if(ok&&k>=2){buf[k]=0;printf("  *rdi str = \"%s\"\n",buf);}
        else printf("  *rdi 不可打印（首字节 %#x）\n",p[0]);
    }
    fflush(stdout);
}
int main(int argc,char**argv){
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== BP_Initialize(0, cb6) ===\n"); fflush(stdout);
    int r=ini(0,(void*)cb6);
    printf("RET=%d\nPROBE_DONE\n",r);
    return 0;
}
