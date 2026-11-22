#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <unistd.h>
#include <ucontext.h>

static void *g_gi=NULL;
static void h(int sig,siginfo_t*si,void*uc){
    ucontext_t*u=uc;
    uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    uint64_t cr2=(uint64_t)u->uc_mcontext.gregs[REG_CR2];
    uint64_t rdi=(uint64_t)u->uc_mcontext.gregs[REG_RDI];
    uint64_t rsi=(uint64_t)u->uc_mcontext.gregs[REG_RSI];
    uint64_t rax=(uint64_t)u->uc_mcontext.gregs[REG_RAX];
    Dl_info di; memset(&di,0,sizeof di);
    dladdr((void*)rip,&di);
    uint64_t base=di.dli_fbase?(uint64_t)di.dli_fbase:0;
    printf("\nFAULT sig=%d\n  RIP=%#lx  so_offset=%#lx\n  CR2(fault addr)=%#lx\n  rdi=%#lx rsi=%#lx rax=%#lx\n",
           sig,(unsigned long)rip, base?((unsigned long)(rip-base)):0,
           (unsigned long)cr2,(unsigned long)rdi,(unsigned long)rsi,(unsigned long)rax);
    fflush(stdout);
    _exit(139);
}
int main(int argc,char**argv){
    if(argc<3)return 2;
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=h; sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL); sigaction(SIGBUS,&sa,NULL);
    int mode=atoi(argv[2]);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    void*gi=dlsym(dh,"BP_GetInterface"); g_gi=gi;
    void*ini=dlsym(dh,"BP_Initialize");
    Dl_info di; memset(&di,0,sizeof di); dladdr(gi,&di);
    printf("gi=%p base=%p\n",gi,di.dli_fbase);
    if(mode==9){ /* 先 init 再 get */
        printf("calling BP_Initialize() ...\n"); fflush(stdout);
        uint64_t r=((uint64_t(*)(void))ini)();
        printf("BP_Initialize -> %#lx\n",(unsigned long)r); fflush(stdout);
        uint64_t r2=((uint64_t(*)(void))gi)();
        printf("BP_GetInterface -> %#lx\n",(unsigned long)r2); fflush(stdout);
        printf("PROBE_DONE mode=9\n"); return 0;
    }
    uint64_t rax=0;
    register uint64_t rdi __asm__("rdi")=0;
    register uint64_t rsi __asm__("rsi")=0;
    printf("-- calling with rdi=0 rsi=0 --\n"); fflush(stdout);
    __asm__ volatile("call *%[f]":"=a"(rax):[f]"r"(gi),"r"(rdi),"r"(rsi)
                     :"rcx","rdx","r8","r9","r10","r11","memory");
    printf("RETVAL=%#lx\n",(unsigned long)rax);
    return 0;
}
