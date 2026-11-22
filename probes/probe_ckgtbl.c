#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    if(!gi){printf("no BP_GetInterface\n");return 4;}
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);uint64_t BASE=(uint64_t)di.dli_fbase;
    const char*NM[]={"BP_IPC_SERVER;1.0","BP_IPC_CLIENT;1.0","BP_AHANET_CLIENT;1.0",
                     "BP_IPC_SERVER_INTERFACE;1.0","BP_IPC_CLIENT_INTERFACE;1.0",0};
    for(int x=0;NM[x];x++){
        uint64_t t=gi(NM[x],strlen(NM[x]));
        printf("\n### %s -> %#lx",NM[x],(unsigned long)t);
        if(t)printf(" so_off=%#lx",(unsigned long)(t-BASE));
        printf("\n");
        if(!t)continue;
        uint64_t*p=(uint64_t*)t;
        for(int i=0;i<10;i++){
            Dl_info d2;memset(&d2,0,sizeof d2);
            const char*sn="";
            if(p[i]&&dladdr((void*)p[i],&d2)&&d2.dli_sname) sn=d2.dli_sname;
            printf("   [%2d] = %#lx  off=%#lx %s\n",i,(unsigned long)p[i],
                   p[i]?(unsigned long)(p[i]-BASE):0UL,sn);
        }
    }
    printf("\nPROBE_DONE\n");return 0;
}
