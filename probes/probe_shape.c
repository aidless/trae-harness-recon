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
static uint64_t g_srv=0,g_cli=0;
static int MODE=0;
static int CNT=0;
static uint64_t tbl[32];
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
/* 我们自己的 host 回调，只打印 */
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){
    printf("  [HOST on_connected] a=%#lx b=%#lx c=%#lx\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout);
}
static void h_on_message(uint64_t a,uint64_t b,uint64_t c){
    printf("  [HOST on_message] a=%#lx b=%#lx c=%#lx\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout);
}
static void h_on_disconnected(uint64_t a,uint64_t b){
    printf("  [HOST on_disconnected] a=%#lx\n",(unsigned long)a); fflush(stdout);
}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    CNT++;
    const char*nm=(const char*)a;
    uint64_t r=0;
    if(!strcmp(nm,"BB_IPC_SERVER;1.0")) r=g_srv;
    else if(!strcmp(nm,"BB_IPC_CLIENT;1.0")){
        if(MODE==1) r=g_srv;          /* 用 SERVER 形状冒充 */
        else if(MODE==2) r=(uint64_t)tbl;  /* 自建 host 表 */
        else r=0;
    }
    printf("  [ASK#%d] \"%s\" -> %#lx\n",CNT,nm,(unsigned long)r); fflush(stdout);
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):14;
    MODE=argc>3?atoi(argv[3]):1;
    setvbuf(stdout,NULL,_IONBF,0);
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_srv=gi("BP_IPC_SERVER;1.0",17); g_cli=gi("BP_IPC_CLIENT;1.0",17);
    memset(tbl,0,sizeof tbl);
    tbl[0]=(uint64_t)h_on_connected;
    tbl[1]=(uint64_t)h_on_message;
    tbl[2]=(uint64_t)h_on_disconnected;
    /* 把 harness SERVER 表 [3..23] 的 tracing 元数据整段抄过来，保持串指针有效 */
    { uint64_t*p=(uint64_t*)g_srv; for(int i=3;i<24;i++) tbl[i]=p[i]; }
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== MODE=%d srv=%#lx cli=%#lx mytbl=%p ===\n",MODE,(unsigned long)g_srv,(unsigned long)g_cli,(void*)tbl); fflush(stdout);
    int r=ini(0,(void*)cb);
    printf("=== init_ret=%d asks=%d ===\n",r,CNT); fflush(stdout);
    for(int i=0;i<secs*10;i++) usleep(100000);
    printf("=== alive %ds asks=%d ===\n",secs,CNT); printf("PROBE_DONE\n"); return 0;
}
