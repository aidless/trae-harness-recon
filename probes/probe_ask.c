#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void*BASE;
static uint64_t g_real_srv=0, g_real_cli=0, g_real_aha=0;
static int CNT=0;
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    CNT++;
    const char*nm=(const char*)a;
    size_t len=(b==0x8000000000000000ULL)?(size_t)c:(size_t)b;
    printf("  [ASK#%d] name=\"%s\" rsi=%#lx rdx=%#lx rcx=%#lx len=%zu\n",
        CNT,nm,(unsigned long)b,(unsigned long)c,(unsigned long)d,len); fflush(stdout);
    if(!strcmp(nm,"BB_IPC_SERVER;1.0")) return g_real_srv;
    if(!strcmp(nm,"BB_IPC_CLIENT;1.0")) return g_real_cli;
    if(!strcmp(nm,"BB_AHANET_SERVER;1.0")) return g_real_aha;
    printf("  [ASK#%d] UNKNOWN -> 0\n",CNT); fflush(stdout);
    return 0;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):6;
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_real_srv=gi("BP_IPC_SERVER;1.0",17);
    g_real_cli=gi("BP_IPC_CLIENT;1.0",17);
    g_real_aha=gi("BP_AHANET_CLIENT;1.0",20);
    printf("tables: SRV=%#lx CLI=%#lx AHANET=%#lx\n",
      (unsigned long)g_real_srv,(unsigned long)g_real_cli,(unsigned long)g_real_aha); fflush(stdout);
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int r=ini(0,(void*)cb);
    printf("init_ret=%d ask_count=%d\n",r,CNT); fflush(stdout);
    printf("--- 让 serve 跑 %d 秒 ---\n",secs); fflush(stdout);
    for(int i=0;i<secs*10;i++){ usleep(100000);
        printf("[t=%.1fs] asks=%d\n",(i+1)/10.0,CNT); fflush(stdout); }
    printf("PROBE_DONE total_asks=%d\n",CNT); return 0;
}
