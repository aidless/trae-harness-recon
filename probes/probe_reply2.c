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
static uint64_t g_srv=0,g_cli=0,tbl[32];
static int NF=0;
static FILE*g_fp;
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
/* 候选 BootConfig 逐步加字段 */
static const char*CAND[]={
 /*0*/ "{\"cloudUrl\":\"https://example.invalid\",\"bootConfigVersion\":1,\"agent\":{\"domain\":\"https://example.invalid\",\"appId\":\"probe-app\"}}",
 /*1*/ "{\"cloudUrl\":\"https://example.invalid\",\"bootConfigVersion\":1,\"agent\":{\"domain\":\"https://example.invalid\",\"appId\":\"probe-app\"},\"copilot\":{\"appId\":\"probe-app\"}}",
 /*2*/ "{\"cloudUrl\":\"https://example.invalid\",\"agentDomain\":\"https://example.invalid\",\"agentAppId\":\"probe-app\",\"appId\":\"probe-app\"}",
 0};
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){
    printf("  [on_connected] handle=%#lx b=%#lx c=%#lx\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout);
}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++;
    printf("  [on_message #%d] handle=%#lx len=%lu\n",NF,(unsigned long)h,(unsigned long)n);
    if(n&&n<100000){
        printf("    REQ: %.*s\n",(int)n,(const char*)d);
        int ci=(NF-1)%3;
        char resp[1024];
        snprintf(resp,sizeof resp,"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}",NF-1,CAND[ci]);
        int (*sendfn)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_cli)[0];
        int r=sendfn(h,resp,strlen(resp));
        printf("  -> cand=%d send_ret=%d len=%zu\n",ci,r,strlen(resp));
        if(g_fp){fprintf(g_fp,"CAND%d send_ret=%d\n%s\n",ci,r,resp);fflush(g_fp);}
    }
    fflush(stdout);
}
static void h_on_disconnected(uint64_t a,uint64_t b){
    printf("  [on_disconnected] handle=%#lx\n",(unsigned long)a); fflush(stdout);
}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    const char*nm=(const char*)a; uint64_t r=0;
    if(!strcmp(nm,"BB_IPC_SERVER;1.0")) r=g_srv;
    else if(!strcmp(nm,"BB_IPC_CLIENT;1.0")) r=(uint64_t)tbl;
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):20;
    setvbuf(stdout,NULL,_IONBF,0);
    g_fp=fopen("/tmp/hst/reply2.txt","w");
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_srv=gi("BP_IPC_SERVER;1.0",17); g_cli=gi("BP_IPC_CLIENT;1.0",17);
    memset(tbl,0,sizeof tbl);
    tbl[0]=(uint64_t)h_on_connected; tbl[1]=(uint64_t)h_on_message; tbl[2]=(uint64_t)h_on_disconnected;
    { uint64_t*p=(uint64_t*)g_srv; for(int i=3;i<24;i++) tbl[i]=p[i]; }
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int r=ini(0,(void*)cb);
    printf("=== init_ret=%d cli=%#lx srv=%#lx ===\n",r,(unsigned long)g_cli,(unsigned long)g_srv); fflush(stdout);
    for(int i=0;i<secs*10;i++) usleep(100000);
    printf("=== alive %ds frames=%d ===\n",secs,NF); printf("PROBE_DONE\n"); return 0;
}
