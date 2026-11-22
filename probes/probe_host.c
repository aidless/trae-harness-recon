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
static int CNT=0;
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    CNT++;
    printf("  [ASK#%d] name=\"%s\" arg1=%#lx arg2=%#lx arg3=%#lx -> 0\n",
      CNT,(const char*)a,(unsigned long)b,(unsigned long)c,(unsigned long)d); fflush(stdout);
    return 0;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):8;
    setvbuf(stdout,NULL,_IONBF,0);
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== BP_Initialize(0, host_cb) ===\n");
    int r=ini(0,(void*)cb);
    printf("=== init_ret=%d asks=%d ===\n",r,CNT);
    for(int i=0;i<secs*10;i++) usleep(100000);
    printf("=== alive after %ds, asks=%d ===\n",secs,CNT);
    printf("PROBE_DONE\n"); return 0;
}
