#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
static void segv(int s){printf("  !!SIGNAL %d\n",s);fflush(stdout);_exit(139);}
static int g_panicked=0;
int main(int argc,char**argv){
    if(argc<2)return 2;
    signal(SIGSEGV,segv); signal(SIGBUS,segv); signal(SIGABRT,segv);
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(h,"BP_Initialize");
    printf("BP_Initialize=%p\n\n",(void*)ini);
    /* 参数矩阵：level 若干取值 × ptr 若干形态 */
    struct { const char*tag; int32_t lv; void*p; } C[]={
      {"(0, NULL)",0,NULL},
      {"(1, NULL)",1,NULL},
      {"(2, NULL)",2,NULL},
      {"(3, NULL)",3,NULL},
      {"(4, NULL)",4,NULL},
      {"(5, NULL)",5,NULL},
      {"(6, NULL)",6,NULL},
      {"(0, &empty)",0,(void*)""},
      {"(1, &empty)",1,(void*)""},
      {"(2, &empty)",2,(void*)""},
      {"(0, &path)",0,(void*)"/tmp/icube_probe"},
      {"(1, &path)",1,(void*)"/tmp/icube_probe"},
      {"(2, &path)",2,(void*)"/tmp/icube_probe"},
      {"(0, -1)",0,(void*)(intptr_t)-1},
    };
    int n=sizeof C/sizeof*C;
    for(int i=0;i<n;i++){
        printf("### TRY[%d] %s\n",i,C[i].tag); fflush(stdout);
        int r=ini(C[i].lv,C[i].p);
        printf("### RET[%d] = %d (%#x)\n\n",i,r,r); fflush(stdout);
    }
    /* 成功后查表 */
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    uint64_t t=gi("BP_IPC_SERVER;1.0",17);
    printf("post-init BP_GetInterface -> %#lx\n",(unsigned long)t);
    printf("PROBE_DONE\n"); return 0;
}
