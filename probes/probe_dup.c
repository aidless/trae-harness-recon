#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void*BASE; static uint64_t g_srv=0,g_cli=0,tbl[24]; static int NF=0;
static char RESULT[65536];
static void segv(int s,siginfo_t*si,void*uc){ucontext_t*u=uc;uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
 printf("  !!FAULT so_off=%#lx CR2=%#lx\n",(unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);fflush(stdout);_exit(139);}
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++; { const unsigned char*P=(const unsigned char*)d; printf("  [on_message #%d] len=%lu TEXT: ",NF,(unsigned long)n); for(uint64_t i=0;i<n;i++){unsigned char c=P[i]; if(c>=32&&c<127)putchar(c); else printf("\\x%02x",c);} printf("\n"); FILE*F=fopen("/tmp/hst/frames2.txt","a"); if(F){for(uint64_t i=0;i<n;i++)fputc(P[i],F); fputc(10,F); fclose(F);} }
    if(n&&n<100000){
        char*resp=malloc(strlen(RESULT)+128);
        sprintf(resp,"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}",NF-1,RESULT);
        int (*sf)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_cli)[0];
        int r=sf(h,resp,strlen(resp));
        printf("  -> send_ret=%d len=%zu\n",r,strlen(resp)); free(resp);
    }
    fflush(stdout);
}
static void h_on_disconnected(uint64_t a,uint64_t b){}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    const char*nm=(const char*)a;
    if(!strcmp(nm,"BB_IPC_SERVER;1.0")) return g_srv;
    if(!strcmp(nm,"BB_IPC_CLIENT;1.0")) return (uint64_t)tbl;
    return 0;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):10; setvbuf(stdout,NULL,_IONBF,0);
    FILE*f=fopen("/tmp/hst/resp.json","r"); if(!f){printf("NO_RESP\n");return 4;}
    size_t k=fread(RESULT,1,sizeof(RESULT)-1,f); RESULT[k]=0; fclose(f);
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
    printf("=== init_ret=%d ===\n",ini(0,(void*)cb)); fflush(stdout);
    for(int i=0;i<secs*10;i++) usleep(100000);
    printf("=== frames=%d ===\n",NF); printf("PROBE_DONE\n"); return 0;
}
