#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>

static uint64_t R[7];
/* 用 naked 桩抓 6 个整数寄存器 + 返回地址，然后跳回 C 处理器 */
__attribute__((naked)) static void stub(void){
    __asm__ volatile(
        "mov %%rdi, 0x0(%[b])\n\t"
        "mov %%rsi, 0x8(%[b])\n\t"
        "mov %%rdx, 0x10(%[b])\n\t"
        "mov %%rcx, 0x18(%[b])\n\t"
        "mov %%r8,  0x20(%[b])\n\t"
        "mov %%r9,  0x28(%[b])\n\t"
        "mov (%%rsp), %%rax\n\t"
        "mov %%rax, 0x30(%[b])\n\t"
        "jmp handle\n\t"
        :: [b] "r"(R) : "memory");
}
void handle(void);
void handle(void){
    printf("CALLBACK args:\n");
    printf("  rdi(name?) = %#lx\n",(unsigned long)R[0]);
    printf("  rsi(len?)  = %#lx\n",(unsigned long)R[1]);
    printf("  rdx        = %#lx\n",(unsigned long)R[2]);
    printf("  rcx        = %#lx\n",(unsigned long)R[3]);
    printf("  r8         = %#lx\n",(unsigned long)R[4]);
    printf("  r9         = %#lx\n",(unsigned long)R[5]);
    printf("  retaddr    = %#lx\n",(unsigned long)R[6]);
    if(R[0]>0x1000 && R[0]<0x800000000000){
        const unsigned char*p=(const unsigned char*)R[0];
        int ok=1; char buf[96]; int k=0;
        for(;k<80;k++){unsigned char c=p[k]; if(!c)break; if(c<32||c>126){ok=0;break;} buf[k]=c;}
        if(ok&&k>=2){buf[k]=0;printf("  *rdi as str = \"%s\"\n",buf);}
        else printf("  *rdi 不是可打印串（首字节 %#x）\n",p[0]);
    }
    fflush(stdout);
    /* 返回 0 → 让宿主说「没拿到」 */
    __asm__ volatile("xor %%eax,%%eax\n\tret" ::: "memory");
    __builtin_unreachable();
}
int main(int argc,char**argv){
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    int (*ini)(int32_t,void*)=(int (*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    printf("=== calling BP_Initialize(0, stub) ===\n"); fflush(stdout);
    int r=ini(0,(void*)stub);
    printf("RET=%d\nPROBE_DONE\n",r);
    return 0;
}
