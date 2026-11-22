#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void*BASE; static uint64_t g_srv=0,tbl[32]; static int NF=0; static FILE*g_fp;
static char g_boot[8192], g_dyn[8192];
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout);_exit(139);
}
static void loadfile(char*d,const char*p){FILE*f=fopen(p,"r");if(!f){d[0]=0;return;}
  size_t n=fread(d,1,8000,f);d[n]=0;fclose(f);while(n&&(d[n-1]=='\n'||d[n-1]=='\r'))d[--n]=0;}
static void sendrecv(uint64_t h,const char*req,const char*result){
    int id=-1;const char*p=strstr(req,"\"id\":");if(p)id=atoi(p+5);
    char rsp[9216];snprintf(rsp,sizeof rsp,"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}",id,result);
    int(*sf)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_srv)[0];
    (void)sf; /* SERVER[0] 是 on_connected，client 用 g_cli */
    extern uint64_t g_cli_dummy;
}
static uint64_t g_cli=0;
static void reply(uint64_t h,const char*req,const char*result){
    int id=-1;const char*p=strstr(req,"\"id\":");if(p)id=atoi(p+5);
    char rsp[9216];snprintf(rsp,sizeof rsp,"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}",id,result);
    int(*sf)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_cli)[0];
    int r=sf(h,rsp,strlen(rsp));
    printf("    -> reply id=%d ret=%d\n",id,r);
}
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){printf("  [on_connected] %#lx\n",(unsigned long)a);fflush(stdout);}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++; const unsigned char*b=(const unsigned char*)d;
    printf("\n=== FRAME #%d len=%lu ===\n",NF,(unsigned long)n);
    if(g_fp){fprintf(g_fp,"## FRAME %d len=%lu\n",NF,(unsigned long)n);fflush(g_fp);}
    /* 十六进制全景 */
    printf("HEX: ");
    for(uint64_t i=0;i<n&&i<400;i++){
        printf("%02x",b[i]); if(g_fp)fprintf(g_fp,"%02x",b[i]);
        if((i+1)%32==0){printf(" ");if(g_fp)fputc(' ',g_fp);}
    }
    printf("\n");
    if(g_fp){fputc('\n',g_fp);}
    if(strstr((const char*)d,"jsonrpc")){
        if(strstr((const char*)d,"getBootConfig")) reply(h,(const char*)d,g_boot);
        else if(strstr((const char*)d,"getConfigWhenPullDone")) reply(h,(const char*)d,g_dyn);
        else printf("  (未知 jsonrpc)\n");
    } else {
        printf("  (非 JSON-RPC：HTTP/2 帧，暂不回)\n");
    }
    fflush(stdout);
}
static void h_on_disconnected(uint64_t a,uint64_t b){printf("  [on_disconnected]\n");fflush(stdout);}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    const char*nm=(const char*)a;uint64_t r=0;
    if(!strcmp(nm,"BB_IPC_SERVER;1.0"))r=g_srv;
    else if(!strcmp(nm,"BB_IPC_CLIENT;1.0"))r=(uint64_t)tbl;
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):30;
    setvbuf(stdout,NULL,_IONBF,0);
    g_fp=fopen("/tmp/hst/h2.txt","w");
    loadfile(g_boot,"/tmp/hst/boot.json");loadfile(g_dyn,"/tmp/hst/dyn.json");
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_srv=gi("BP_IPC_SERVER;1.0",17);g_cli=gi("BP_IPC_CLIENT;1.0",17);
    memset(tbl,0,sizeof tbl);
    tbl[0]=(uint64_t)h_on_connected;tbl[1]=(uint64_t)h_on_message;tbl[2]=(uint64_t)h_on_disconnected;
    {uint64_t*p=(uint64_t*)g_srv;for(int i=3;i<24;i++)tbl[i]=p[i];}
    int(*ini)(int32_t,void*)=(int(*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int r=ini(0,(void*)cb);
    printf("=== init_ret=%d ===\n",r);fflush(stdout);
    for(int i=0;i<secs*10;i++)usleep(100000);
    printf("=== alive %ds frames=%d ===\n",secs,NF);return 0;
}
