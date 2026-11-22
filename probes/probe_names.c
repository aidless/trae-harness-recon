#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
static void segv(int s){printf("\nPROBE_SIGNAL %d\n",s);fflush(stdout);_exit(139);}
static const char* CAND[]={
 "BP_GetInterface","BP_IPC_SERVER","BP_INTERFACE","BP_Initialize","BP_Shutdown",
 "SERVER_INTERFACE","SERVER_INTERFACE;1.0","BP_IPC_SERVER;1.0","BP_INTERFACE_1_0","BP_INTERFACE;1.0",
 "harness","harness_server","harness_ffi","byted_aha_ffi","aha","aha_ffi","AHA",
 "ipc","IPC","ipc_server","Interface","interface","v1","1.0","",0};
int main(int argc,char**argv){
    if(argc<2)return 2;
    signal(SIGSEGV,segv); signal(SIGBUS,segv);
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    printf("gi=%p  count_candidates=%d\n",(void*)gi, (int)(sizeof CAND/sizeof*CAND));
    for(int i=0;CAND[i]||i<0;i++){
        const char*n=CAND[i]; size_t L=strlen(n);
        printf("### ASK[%d] name='%s' len=%zu\n",i,n,L); fflush(stdout);
        uint64_t r=gi(n,(uint64_t)L);
        printf("### RET[%d] = %#lx\n",i,(unsigned long)r); fflush(stdout);
        if(!CAND[i+1] && CAND[i][0]=='\0') break;
    }
    printf("PROBE_DONE\n"); return 0;
}
