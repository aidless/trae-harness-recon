#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
typedef void* T;
int main(int argc,char**argv){
    void*h=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!h){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    printf("dlopen OK\n");
    const char* F[]={"ffi_get_bp_ipc_server_table","ffi_get_bp_ipc_client_table",
        "ffi_get_bp_ahanet_client_table","ffi_set_bb_get_interface",
        "ffi_set_bp_ipc_server_callbacks","ffi_set_bp_ipc_client_callback",
        "ffi_set_ahanet_client_callbacks","ffi_ipc_server_serve","ffi_ipc_server_send",
        "ffi_ipc_server_shutdown","ffi_ipc_client_connect","ffi_ipc_client_send",
        "ffi_ipc_client_disconnect","ffi_ahanet_fetch","ffi_get_bb_interface",0};
    for(int i=0;F[i];i++){
        void*p=dlsym(h,F[i]);
        printf("  %-32s %p\n",F[i],p);
    }
    printf("\n--- 直接取三张表（不 init）---\n");
    T(*gs)(void)=(T(*)(void))dlsym(h,"ffi_get_bp_ipc_server_table");
    T(*gc)(void)=(T(*)(void))dlsym(h,"ffi_get_bp_ipc_client_table");
    T(*ga)(void)=(T(*)(void))dlsym(h,"ffi_get_bp_ahanet_client_table");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gs,&di);
    void*BASE=di.dli_fbase;
    T s=gs?gs():0, c=gc?gc():0, a=ga?ga():0;
    printf("  SERVER  table = %p",s); if(s)printf("  so_off=%#lx",(unsigned long)((uint64_t)s-(uint64_t)BASE)); printf("\n");
    printf("  CLIENT  table = %p",c); if(c)printf("  so_off=%#lx",(unsigned long)((uint64_t)c-(uint64_t)BASE)); printf("\n");
    printf("  AHANET  table = %p",a); if(a)printf("  so_off=%#lx",(unsigned long)((uint64_t)a-(uint64_t)BASE)); printf("\n");
    if(c){
        printf("  --- CLIENT 前 8 项 ---\n");
        uint64_t*p=(uint64_t*)c;
        for(int i=0;i<8;i++){
            Dl_info d2;memset(&d2,0,sizeof d2);
            if(p[i]&&dladdr((void*)p[i],&d2)&&d2.dli_sname)
                printf("   [%d] %#lx -> %s\n",i,(unsigned long)p[i],d2.dli_sname);
            else printf("   [%d] %#lx\n",i,(unsigned long)p[i]);
        }
    }
    printf("PROBE_DONE\n");return 0;
}
