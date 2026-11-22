#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
static void segv(int s){printf("\nPROBE_SIGNAL %d\n",s);fflush(stdout);_exit(139);}
static void show(const char*tag,uint64_t v,void*base,int try_str){
    Dl_info di; if(!v){printf("%s = 0\n",tag);return;}
    memset(&di,0,sizeof di);
    if(dladdr((void*)v,&di)&&di.dli_fbase){
        printf("%s = %#lx  so_off=%#lx  near=%s",tag,(unsigned long)v,
               (unsigned long)(v-(uint64_t)di.dli_fbase),di.dli_sname?di.dli_sname:"(none)");
        if(try_str){
            const unsigned char*p=(const unsigned char*)v;
            int ok=1; char buf[72]; int k=0;
            for(;k<64;k++){ unsigned char c=p[k]; if(c==0)break; if(c<32||c>126){ok=0;break;} buf[k]=c; }
            if(ok&&k>=4){buf[k]=0;printf("  str=\"%s\"",buf);}
        }
        printf("\n");
    } else printf("%s = %#lx  (不在模块内)\n",tag,(unsigned long)v);
}
int main(int argc,char**argv){
    if(argc<2)return 2;
    signal(SIGSEGV,segv); signal(SIGBUS,segv);
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(h,"BP_GetInterface");
    Dl_info di; memset(&di,0,sizeof di); dladdr((void*)gi,&di); void*base=di.dli_fbase;
    const char*N="BP_IPC_SERVER;1.0";
    uint64_t t=gi(N,strlen(N));
    printf("name='%s' -> table=%#lx  (so_off=%#lx)\n",N,(unsigned long)t,
           t?(unsigned long)(t-(uint64_t)base):0UL);
    if(!t){printf("NULL_TABLE\n");return 0;}
    printf("\n=== 前 40 个 qword ===\n");
    uint64_t*p=(uint64_t*)t;
    for(int i=0;i<40;i++){char tg[24];snprintf(tg,sizeof tg,"[%2d]",i);show(tg,p[i],base,1);fflush(stdout);}
    /* 再次调用，看是否同一指针（单例） */
    uint64_t t2=gi(N,strlen(N));
    printf("\nsecond_call=%#lx  same=%s\n",(unsigned long)t2, t2==t?"YES":"NO");
    /* 试版本变体 */
    const char*V[]={"BP_IPC_SERVER;1.1","BP_IPC_SERVER;2.0","BP_IPC_SERVER;0.9","BP_IPC_SERVER;1","BP_IPC_SERVER;","BP_IPC_SERVER;1.0.0",0};
    printf("\n=== 版本变体 ===\n");
    for(int i=0;V[i];i++){uint64_t r=gi(V[i],strlen(V[i]));printf("  '%s' -> %#lx\n",V[i],(unsigned long)r);}
    printf("PROBE_DONE\n"); return 0;
}
