#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static uint64_t RV;
static int CNT=0;
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    CNT++;
    printf("  >cb#%d rdi=%#lx rsi=%#lx rdx=%#lx rcx=%#lx\n",CNT,
      (unsigned long)a,(unsigned long)b,(unsigned long)c,(unsigned long)d);
    if(a>0x1000&&a<0x800000000000ULL){
        const unsigned char*p=(const unsigned char*)a;char buf[64];int k=0,ok=1;
        for(;k<50;k++){unsigned char ch=p[k];if(!ch)break;if(ch<32||ch>126){ok=0;break;}buf[k]=ch;}
        if(ok&&k>2){buf[k]=0;printf("        str=\"%s\"\n",buf);}
    }
    fflush(stdout);
    return RV;
}
int main(int argc,char**argv){
    if(argc<3){return 2;}
    RV=(uint64_t)strtoull(argv[2],NULL,0);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== RV=%#lx ===\n",(unsigned long)RV); fflush(stdout);
    int r=ini(0,(void*)cb);
    printf("  init_ret=%d  cb_calls=%d\n",r,CNT);
    if(r==0){
        uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
        printf("  post-init: SERVER=%#lx CLIENT=%#lx\n",
          (unsigned long)gi("BP_IPC_SERVER;1.0",17),
          (unsigned long)gi("BP_IPC_CLIENT;1.0",17));
    }
    printf("PROBE_DONE\n");return 0;
}
