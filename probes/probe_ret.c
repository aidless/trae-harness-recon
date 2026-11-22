#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
static uint64_t RET=0;
static int CNT=0;
/* 用宏生成不同返回值的桩 */
#define CB(nm,r) static uint64_t nm(uint64_t a,uint64_t b,uint64_t c,uint64_t d){ \
  CNT++; if(CNT<4) printf("  [%s] arg0=%#lx arg3=%#lx -> ret %#lx\n",#nm,(unsigned long)a,(unsigned long)d,(unsigned long)r); \
  return (r); }
CB(cb0,0)
CB(cb1,1)
CB(cbdead,0xdeadbeefULL)
CB(cbbig,0x1ffffffffffffULL)
CB(cbself,(uint64_t)&cbself)
static int LV=0;
int main(int argc,char**argv){
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    LV=argc>2?atoi(argv[2]):0;
    void*F[]={(void*)cb0,(void*)cb1,(void*)cbdead,(void*)cbbig,(void*)cbself};
    const char*N[]={"ret0","ret1","ret0xdeadbeef","ret0x1ffffffffffff","ret_self_ptr"};
    for(int i=0;i<5;i++){
        CNT=0;
        printf("=== %s (level=%d) ===\n",N[i],LV); fflush(stdout);
        int r=ini((int32_t)LV,F[i]);
        printf("  init_ret=%d  cb_calls=%d\n",r,CNT); fflush(stdout);
    }
    printf("PROBE_DONE\n"); return 0;
}
