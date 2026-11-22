#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static int n=0;
static void c0(void){ n++; printf("CB0()  arg0-in-rdi=%#lx (由 asm 桩覆盖)\n",0UL); fflush(stdout); }
static void c1(uint64_t a){ printf("CB1(a=%#lx)\n",(unsigned long)a); fflush(stdout); }
static void c2(uint64_t a,uint64_t b){ printf("CB2(a=%#lx,b=%#lx)\n",(unsigned long)a,(unsigned long)b); fflush(stdout); }
static void c3(uint64_t a,uint64_t b,uint64_t c){ printf("CB3(%#lx,%#lx,%#lx)\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout); }
static void c4(uint64_t a,uint64_t b,uint64_t c,uint64_t d){ printf("CB4(%#lx,%#lx,%#lx,%#lx)\n",(unsigned long)a,(unsigned long)b,(unsigned long)c,(unsigned long)d); fflush(stdout); }
int main(int argc,char**argv){
    if(argc<3)return 2;
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int which=atoi(argv[2]);
    void*F[]={(void*)c0,(void*)c1,(void*)c2,(void*)c3,(void*)c4};
    printf("=== shape=%d ===\n",which); fflush(stdout);
    int r=ini(0,F[which]);
    printf("RET=%d\n",r);
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    uint64_t ts=gi("BP_IPC_SERVER;1.0",17), tc=gi("BP_IPC_CLIENT;1.0",17), ta=gi("BP_AHANET_SERVER;1.0",20);
    printf("post-init tables: SERVER=%#lx CLIENT=%#lx AHANET=%#lx\n",
        (unsigned long)ts,(unsigned long)tc,(unsigned long)ta);
    printf("PROBE_DONE\n"); return 0;
}
