#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static const char* N[]={
 "BP_IPC_SERVER_INTERFACE;1.0","BP_IPC_CLIENT_INTERFACE;1.0",
 "BP_AHANET_CLIENT_INTERFACE;1.0","BP_AHANET_SERVER_INTERFACE;1.0",
 "BB_IPC_SERVER_INTERFACE;1.0","BB_IPC_CLIENT_INTERFACE;1.0",
 0};
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);void*BASE=di.dli_fbase;
    for(int i=0;N[i];i++){
        uint64_t r=gi(N[i],strlen(N[i]));
        printf("%-32s -> %#lx",N[i],(unsigned long)r);
        if(r) printf("  so_off=%#lx",(unsigned long)(r-(uint64_t)BASE));
        printf("\n");
    }
    printf("PROBE_DONE\n");return 0;
}
