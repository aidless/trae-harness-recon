#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
int main(int argc,char**argv){
  void*dh=dlopen(argv[1],RTLD_NOW|RTLD_GLOBAL);
  if(!dh){printf("dlopen: %s\n",dlerror());return 1;}
  uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
  printf("BP_GetInterface=%p\n",(void*)gi);
  const char*names[]={"BP_IPC_CLIENT;1.0","BP_IPC_SERVER;1.0","BP_AHANET_CLIENT;1.0"};
  for(int k=0;k<3;k++){
    uint64_t t=gi(names[k],strlen(names[k]));
    printf("\n=== %s -> %#lx ===\n",names[k],(unsigned long)t);
    if(!t)continue;
    for(int i=0;i<32;i++){
      uint64_t p=((uint64_t*)t)[i];
      if(!p)continue;
      Dl_info di; int ok=dladdr((void*)p,&di);
      const char*base=ok?di.dli_fname:"?";
      const char*fn=ok?di.dli_sname:"?";
      unsigned long off=ok?(unsigned long)((char*)p-(char*)di.dli_fbase):0;
      unsigned long symoff=ok&&di.dli_saddr?(unsigned long)((char*)p-(char*)di.dli_saddr):0;
      printf("  [%2d] %#018lx  %s+%#lx  sym=%s+%#lx\n",i,(unsigned long)p,base,off,fn?fn:"?",symoff);
    }
  }
  return 0;
}
