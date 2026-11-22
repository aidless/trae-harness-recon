#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static const char* N[]={
 "BP_IPC_SERVER;1.0","BP_IPC_CLIENT;1.0",
 "BB_IPC_SERVER;1.0","BB_IPC_CLIENT;1.0","BB_AHANET_SERVER;1.0",
 "BP_AHANET_SERVER;1.0","BP_AHANET_CLIENT;1.0","BP_AHA_NET_TABLE",
 "BP_IPC_SERVER_TABLE","BP_IPC_CLIENT_TABLE","BP_IPC_SERVER_INC","BP_IPC_CLIENT_INC",
 0};
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    for(int i=0;N[i];i++){
        uint64_t r=gi(N[i],strlen(N[i]));
        printf("%-22s len=%2zu -> %#lx\n",N[i],strlen(N[i]),(unsigned long)r);
    }
    printf("PROBE_DONE\n");return 0;
}
