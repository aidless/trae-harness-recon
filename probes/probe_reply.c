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
static uint64_t tbl[32];
static int NF=0;
static FILE*g_fp;
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout); _exit(139);
}
static int send_reply(uint64_t handle,const char*json){
    size_t n=strlen(json);
    /* CLIENT 表 [0] = client send：rdi=handle rsi=data rdx=len */
    int (*fn)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_cli)[0];
    printf("  -> 尝试 [0](%#lx, json[%zu]) ...\n",(unsigned long)handle,n); fflush(stdout);
    int r=fn(handle,json,n);
    printf("  -> send_ret=%d\n",r); fflush(stdout);
    return r;
}
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){
    printf("  [on_connected] handle=%#lx b=%#lx c=%#lx\n",(unsigned long)a,(unsigned long)b,(unsigned long)c); fflush(stdout);
}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++;
    printf("  [on_message #%d] handle=%#lx len=%lu\n",NF,(unsigned long)h,(unsigned long)n);
    if(n&&n<100000){
        printf("    REQ: %.*s\n",(int)n,(const char*)d);
        if(g_fp){fprintf(g_fp,"REQ handle=%#lx: %.*s\n",(unsigned long)h,(int)n,(const char*)d);fflush(g_fp);}
        /* 只有第一条做回复实验 */
        if(NF==1){
            char resp[512];
            snprintf(resp,sizeof resp,
              "{\"jsonrpc\":\"2.0\",\"id\":0,\"result\":{\"cloudUrl\":\"https://example.invalid\","
              "\"copilotAppId\":\"probe-app\",\"bootConfigVersion\":1}}");
            int r=send_reply(h,resp);
            if(g_fp){fprintf(g_fp,"SEND_RET=%d resp=%s\n",r,resp);fflush(g_fp);}
        }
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
    printf("  [ASK] \"%s\" -> %#lx\n",nm,(unsigned long)r); fflush(stdout);
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):16;
    setvbuf(stdout,NULL,_IONBF,0);
    g_fp=fopen("/tmp/hst/reply.txt","w");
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
    printf("=== init_ret=%d ===\n",r); fflush(stdout);
    for(int i=0;i<secs*10;i++) usleep(100000);
    printf("=== alive %ds frames=%d ===\n",secs,NF); printf("PROBE_DONE\n"); return 0;
}
