#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static void*BASE;
static void showi(const char*tag,uint64_t v,int str){
    if(!v){printf("  %s = 0\n",tag);return;}
    uint64_t off=v-(uint64_t)BASE;
    Dl_info di; if(dladdr((void*)v,&di)&&di.dli_fbase)
        printf("  %s = %#lx so_off=%#lx%s\n",tag,(unsigned long)v,(unsigned long)off,
               di.dli_sname?di.dli_sname:"");
    else { printf("  %s = %#lx (非模块内)\n",tag,(unsigned long)v); return; }
    if(str){const unsigned char*p=(const unsigned char*)v;char b[80];int k=0,ok=1;
        for(;k<72;k++){unsigned char c=p[k];if(!c)break;if(c<32||c>126){ok=0;break;}b[k]=c;}
        if(ok&&k>=3){b[k]=0;printf("        str=\"%s\"\n",b);} }
}
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    const char*NM[]={"BP_IPC_SERVER;1.0","BP_IPC_CLIENT;1.0","BP_AHANET_CLIENT;1.0"};
    for(int x=0;x<3;x++){
        uint64_t t=gi(NM[x],strlen(NM[x]));
        printf("\n########## %s -> so_off=%#lx ##########\n",NM[x],t?(unsigned long)(t-(uint64_t)BASE):0UL);
        if(!t)continue;
        uint64_t*p=(uint64_t*)t;
        for(int i=0;i<16;i++){char g[28];snprintf(g,sizeof g,"[%2d]",i);showi(g,p[i],1);}
    }
    printf("\nPROBE_DONE\n");return 0;
}
