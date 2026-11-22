/* probe_out.c — 假设 rdi 是输出缓冲区（sret），验证
 * mode 5: rdi=&buf(4096 零填), rsi=4096
 * mode 6: rdi=&buf, rsi=0
 * mode 7: rdi=&buf, rsi=65536（越界大值，看是否被当容量用）
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <unistd.h>

static void segv(int sig){ char m[96]; int n=snprintf(m,sizeof m,"\nPROBE_SIGNAL sig=%d\n",sig); write(2,m,n); _exit(139); }

static void dump(const char*tag,uint64_t v,void*base){
    Dl_info di; if(!v){printf("%s=0\n",tag);return;}
    memset(&di,0,sizeof di);
    if(dladdr((void*)v,&di)&&di.dli_fbase)
        printf("%s=%#lx off_in_so=%#lx near=%s\n",tag,(unsigned long)v,
               (unsigned long)(v-(uint64_t)di.dli_fbase),di.dli_sname?di.dli_sname:"(none)");
    else printf("%s=%#lx (非模块内)\n",tag,(unsigned long)v);
}
int main(int argc,char**argv){
    if(argc<3){fprintf(stderr,"usage: %s <so> <mode 5..7>\n",argv[0]);return 2;}
    signal(SIGSEGV,segv); signal(SIGBUS,segv);
    int mode=atoi(argv[2]);
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    void*gi=dlsym(h,"BP_GetInterface");
    Dl_info di; memset(&di,0,sizeof di); dladdr(gi,&di); void*base=di.dli_fbase;
    printf("gi=%p base=%p off=%#lx\n",gi,base,(unsigned long)((uint64_t)gi-(uint64_t)base));
    static unsigned char buf[65536] __attribute__((aligned(16)));
    memset(buf,0,sizeof buf);
    uint64_t cap = (mode==5)?4096:(mode==6)?0:65536;
    uint64_t rax=0;
    printf("-- mode=%d rdi=%p rsi=%lu --\n",mode,buf,(unsigned long)cap); fflush(stdout);
    {
        register uint64_t rdi __asm__("rdi")=(uint64_t)buf;
        register uint64_t rsi __asm__("rsi")=cap;
        __asm__ volatile("call *%[f]":"=a"(rax):[f]"r"(gi),"r"(rdi),"r"(rsi)
                         :"rcx","rdx","r8","r9","r10","r11","memory");
    }
    printf("RETVAL=%#lx (%ld)\n",(unsigned long)rax,(long)rax); fflush(stdout);
    printf("\n-- buf 前 16 个 qword --\n");
    uint64_t*p=(uint64_t*)buf;
    for(int i=0;i<16;i++){char t[24];snprintf(t,sizeof t,"  [%2d]",i);dump(t,p[i],base);fflush(stdout);}
    /* 找第一个非零字节的位置 */
    size_t nz=0; while(nz<sizeof buf && buf[nz]==0) nz++;
    printf("first_nonzero_byte_off=%zu\n",nz);
    printf("PROBE_DONE mode=%d\n",mode); fflush(stdout);
    return 0;
}
