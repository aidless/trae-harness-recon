#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);uint64_t BASE=(uint64_t)di.dli_fbase;
    uint64_t t=gi("BP_IPC_CLIENT;1.0",17);
    printf("CLIENT table %#lx off=%#lx\n",(unsigned long)t,(unsigned long)(t-BASE));
    uint64_t*p=(uint64_t*)t;
    for(int i=0;i<64;i++){
        uint64_t v=p[i];
        const char*note="";
        if(v==0){printf("  [%2d] 0\n",i);continue;}
        Dl_info d2;memset(&d2,0,sizeof d2);
        if(dladdr((void*)v,&d2)&&d2.dli_sname) note="FUNC";
        else if(v>BASE && v<BASE+300000000ULL){ /* 模块内非函数 */
            const unsigned char*q=(const unsigned char*)v; char b[60]; int k=0,ok=1;
            for(;k<50;k++){unsigned char ch=q[k]; if(!ch)break; if(ch<32||ch>126){ok=0;break;} b[k]=ch;}
            if(ok&&k>=2){b[k]=0; note=b;}
        }
        printf("  [%2d] %#lx off=%#lx %s\n",i,(unsigned long)v,(unsigned long)(v-BASE),note);
    }
    printf("PROBE_DONE\n");return 0;
}
