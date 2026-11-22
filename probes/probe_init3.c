#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>

/* 被 BP_Initialize 回调时登记 */
static int g_cb_calls=0;
static void my_cb_p(void){ g_cb_calls++; printf("  >> CB(void) hit #%d\n",g_cb_calls); fflush(stdout); }
static void cb1(uint64_t a){ printf("  >> CB1(a=%#lx)\n",(unsigned long)a); fflush(stdout); }
static void cb2(uint64_t a,uint64_t b){ printf("  >> CB2(a=%#lx,b=%#lx)\n",(unsigned long)a,(unsigned long)b); fflush(stdout); }
static void cb3(uint64_t a,uint64_t b,uint64_t c){ printf("  >> CB3(%#lx,%#lx,%#lx)\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout); }

int main(int argc,char**argv){
    if(argc<3)return 2;
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int lv=atoi(argv[2]);
    printf("=== level=%d, 传一个真实函数指针 ===\n",lv); fflush(stdout);
    int r=ini((int32_t)lv,(void*)my_cb_p);
    printf("RET=%d (%#x)  cb_calls=%d\n",r,r,g_cb_calls); fflush(stdout);
    /* 再试别的形状（各起独立进程更安全，但这里先都试一遍） */
    printf("--- 试 cb1 ---\n"); fflush(stdout); ini((int32_t)lv,(void*)cb1);
    printf("--- 试 cb2 ---\n"); fflush(stdout); ini((int32_t)lv,(void*)cb2);
    printf("--- 试 cb3 ---\n"); fflush(stdout); ini((int32_t)lv,(void*)cb3);
    printf("PROBE_DONE\n"); return 0;
}
