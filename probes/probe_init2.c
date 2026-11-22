#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
static void *gbase=NULL;
static void h(int sig,siginfo_t*si,void*uc){
    ucontext_t*u=uc;
    uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    uint64_t cr2=(uint64_t)u->uc_mcontext.gregs[REG_CR2];
    printf("FAULT sig=%d so_off=%#lx CR2=%#lx\n",
        sig,(unsigned long)(rip-(uint64_t)gbase),(unsigned long)cr2);
    fflush(stdout); _exit(139);
}
int main(int argc,char**argv){
    if(argc<4){fprintf(stderr,"usage: %s <so> <level> <mode>\n",argv[0]);return 2;}
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=h; sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL); sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    Dl_info di; memset(&di,0,sizeof di);
    void*ini=dlsym(dh,"BP_Initialize"); dladdr(ini,&di); gbase=di.dli_fbase;
    int lv=atoi(argv[2]); int mode=atoi(argv[3]);
    static unsigned char buf[4096];
    memset(buf,0,sizeof buf);
    void*p=NULL;
    if(mode==0) p=NULL;
    else if(mode==1) p=(void*)"";
    else if(mode==2) p=(void*)buf;              /* 全零 4096 B 结构（不含函数指针） */
    else if(mode==3) p=(void*)"/tmp/icube_probe";
    printf("BASE=%p ini=%p lv=%d mode=%d ptr=%p\n",gbase,ini,lv,mode,p); fflush(stdout);
    int r=((int(*)(int32_t,void*))ini)((int32_t)lv,p);
    printf("RET=%d\nPROBE_DONE\n",r); return 0;
}
