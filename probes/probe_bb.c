#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static const char* N[]={
 "BB_IPC_SERVER;1.0","BB_IPC_CLIENT;1.0","BB_IPC_SERVER","BP_IPC_CLIENT;1.0",
 "BP_IPC_SERVER;1.0","BB_IPC_SERVER;1.1","AH_IPC_SERVER;1.0","BB_SERVER;1.0",
 "BB_INTERFACE;1.0","BB_IPC;1.0","BB;1.0","BROWSER;1.0",0};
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
