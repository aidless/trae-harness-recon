#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
static void*BASE;
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc;
    uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
static uint64_t g_mode=0;
static uint64_t g_real=0;
static uint64_t fake[24];
static int CNT=0;
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    CNT++;
    if(CNT==1){
        printf("  >cb#1 name=\"%s\" rsi=%#lx rdx=%#lx rcx=%#lx\n",
          (const char*)a,(unsigned long)b,(unsigned long)c,(unsigned long)d);
        fflush(stdout);
        if(g_mode==1){ printf("  -> 返回真实 BP_IPC_SERVER 表 %#lx\n",(unsigned long)g_real); fflush(stdout); return g_real; }
        if(g_mode==2){ printf("  -> 返回零填充假表 %p\n",(void*)fake); fflush(stdout); return (uint64_t)fake; }
    }
    return g_real;
}
int main(int argc,char**argv){
    if(argc<3)return 2;
    g_mode=strtoull(argv[2],NULL,0);
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_real=gi("BP_IPC_SERVER;1.0",17);
    memset(fake,0,sizeof fake);
    /* 假表前三项填成「无害 stub」——先留空，看它是否 deref */
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== mode=%lu real_table=%#lx ===\n",(unsigned long)g_mode,(unsigned long)g_real); fflush(stdout);
    int r=ini(0,(void*)cb);
    printf("  init_ret=%d cb_calls=%d\n",r,CNT); fflush(stdout);
    if(r==0) printf("  SUCCESS: 宿主回调被采用\n");
    printf("PROBE_DONE\n"); return 0;
}
