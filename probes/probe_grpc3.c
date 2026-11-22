#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void*BASE; static uint64_t g_srv=0,g_cli=0,tbl[32]; static int NF=0,NSENT=0; static FILE*g_fp;
static char g_boot[8192], g_dyn[8192], g_cmd[8192];
static void segv(int s,siginfo_t*si,void*uc){
    ucontext_t*u=uc; uint64_t rip=(uint64_t)u->uc_mcontext.gregs[REG_RIP];
    printf("  !!FAULT sig=%d so_off=%#lx CR2=%#lx\n",s,
      (unsigned long)(rip-(uint64_t)BASE),(unsigned long)u->uc_mcontext.gregs[REG_CR2]);
    fflush(stdout);_exit(139);
}
static void loadf(char*d,const char*p){FILE*f=fopen(p,"r");if(!f){d[0]=0;return;}
  size_t n=fread(d,1,8000,f);d[n]=0;fclose(f);while(n&&(d[n-1]=='\n'||d[n-1]=='\r'))d[--n]=0;}
/* ---------- 发送：把若干 u8 拼起来，一次性写 ---------- */
static unsigned char SB[65536]; static size_t SN=0;
static void putn(const void*p,size_t n){ if(SN+n<sizeof SB){memcpy(SB+SN,p,n);SN+=n;} }
static void put1(unsigned v){unsigned char c=v;putn(&c,1);}
static void frame(unsigned type,unsigned flags,unsigned sid,const void*body,size_t bl){
    unsigned char h[9];
    h[0]=bl>>16;h[1]=bl>>8;h[2]=bl;h[3]=type;h[4]=flags;
    h[5]=sid>>24;h[6]=sid>>16;h[7]=sid>>8;h[8]=sid;
    putn(h,9); if(bl) putn(body,bl);
}
static void hpack_str(const char*s){unsigned char c=strlen(s);put1(c);putn(s,c);}
/* literal without indexing, new name */
static void hdr_new(const char*n,const char*v){put1(0x00);hpack_str(n);hpack_str(v);}
/* literal without indexing, indexed name (idx<=14 直接用，15.. 用 continuation) */
static void hdr_idx(unsigned idx,const char*v){
    if(idx<15){put1(0x00|idx);} else {put1(0x0f);put1(idx-15);}
    hpack_str(v);
}
static void flush(uint64_t h,const char*tag){
    if(SN==0)return;
    int(*sf)(uint64_t,const char*,size_t)=(int(*)(uint64_t,const char*,size_t))((uint64_t*)g_cli)[0];
    int r=sf(h,(const char*)SB,SN);
    NSENT++;
    printf("  -> SENT[%s] %zu bytes ret=%d\n",tag,SN,r);fflush(stdout);
    if(g_fp){fprintf(g_fp,"SENT[%s] %zu bytes ret=%d\nHEX: ",tag,SN,r);
        for(size_t i=0;i<SN;i++)fprintf(g_fp,"%02x",SB[i]);fprintf(g_fp,"\n");fflush(g_fp);}
    SN=0;
}
/* grpc 消息封装：0x00 + 4 字节长度 + payload */
static void grpc_msg(const char*payload,size_t n){
    unsigned char h[5]={0,0,0,0,0};
    h[1]=n>>16;h[2]=n>>8;h[3]=n;
    putn(h,5);putn(payload,n);
}
/* ---------- 状态 ---------- */
static int h2_ready=0; static uint32_t cur_stream=0; static unsigned char bodybuf[8192]; static size_t bodyN=0;
static char cur_path[256]; static int cur_streams_open=0;
/* 服务端流：记录被挂起的 sid（不早发 trailers） */
static uint32_t open_sid[16]; static int nopen=0; static int g_mode=0; static int g_pushed=0;
static void reply_unary(uint64_t h,uint32_t sid,const char*payload,size_t plen){
    SN=0;
    /* HEADERS: :status 200  + content-type: application/grpc */
    unsigned char hb[64]; size_t hn=0;
    hb[hn++]=0x88;                       /* :status: 200 (static index 8) */
    hb[hn++]=0x0f; hb[hn++]=0x10;        /* literal no-index, name idx 31 = content-type */
    hb[hn++]=16; memcpy(hb+hn,"application/grpc",16); hn+=16;
    frame(1,0x04,sid,hb,hn);             /* END_HEADERS */
    SN_MSG: ;
    /* DATA: grpc message；END_STREAM 放在 trailers 里 */
    unsigned char db[1024]; size_t dn=0;
    db[dn++]=0; db[dn++]=0; db[dn++]=plen>>16; db[dn++]=plen>>8; db[dn++]=plen;
    memcpy(db+dn,payload,plen); dn+=plen;
    frame(0,0x00,sid,db,dn);
    /* trailers: grpc-status: 0 , END_STREAM|END_HEADERS */
    unsigned char tb[64]; size_t tn=0;
    tb[tn++]=0x00; tb[tn++]=11; memcpy(tb+tn,"grpc-status",11); tn+=11;
    tb[tn++]=1;  tb[tn++]='0';
    frame(1,0x05,sid,tb,tn);
    flush(h,"unary");
}
/* 应答一个服务端流：只发 HEADERS(200 + grpc)，不发 DATA、不发 trailers、不带 END_STREAM */
static void reply_stream_open(uint64_t h,uint32_t sid){
    SN=0;
    unsigned char hb[64]; size_t hn=0;
    hb[hn++]=0x88;                       /* :status 200 */
    hb[hn++]=0x0f; hb[hn++]=0x10;        /* content-type: application/grpc */
    hb[hn++]=16; memcpy(hb+hn,"application/grpc",16); hn+=16;
    frame(1,0x04,sid,hb,hn);             /* END_HEADERS，但没有 END_STREAM */
    flush(h,"stream-open");
    if(nopen<16) open_sid[nopen++]=sid;
}
/* 往一条打开的流推一条 gRPC 消息（flags=0，不结束） */
static void push_stream(uint64_t h,uint32_t sid,const char*payload,size_t plen){
    SN=0;
    unsigned char db[1024]; size_t dn=0;
    db[dn++]=0; db[dn++]=0; db[dn++]=plen>>16; db[dn++]=plen>>8; db[dn++]=plen;
    memcpy(db+dn,payload,plen); dn+=plen;
    frame(0,0x00,sid,db,dn);
    flush(h,"stream-data"); g_pushed++;
}
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){printf("  [on_connected]\n");fflush(stdout);}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++; const unsigned char*b=(const unsigned char*)d;
    if(g_fp){fprintf(g_fp,"## FRAME %d len=%lu\n",NF,(unsigned long)n);
        for(uint64_t i=0;i<n;i++)fprintf(g_fp,"%02x",b[i]);fputc('\n',g_fp);fflush(g_fp);}
    /* JSON-RPC */
    if(n>=1&&b[0]=='{'){
        const char*req=(const char*)b; int id=-1;
        const char*p=strstr(req,"\"id\":"); if(p)id=atoi(p+5);
        char rsp[9216]; const char*res=NULL;
        if(strstr(req,"getBootConfig")) res=g_boot;
        else if(strstr(req,"getConfigWhenPullDone")) res=g_dyn;
        if(res){ snprintf(rsp,sizeof rsp,"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}",id,res);
            SN=0; putn(rsp,strlen(rsp)); flush(h,"jsonrpc"); }
        else printf("  (未知 jsonrpc id=%d)\n",id);
        fflush(stdout); return;
    }
    /* HTTP/2 preface */
    if(n>=3&&b[0]=='P'&&b[1]=='R'&&b[2]=='I'){
        printf("  [h2] PREFACE -> 回 SETTINGS\n");fflush(stdout);
        SN=0; frame(4,0x00,0,NULL,0); flush(h,"settings");
        h2_ready=1; return;
    }
    /* 逐帧解析 */
    size_t off=0;
    while(off+9<=n){
        unsigned len=(b[off]<<16)|(b[off+1]<<8)|b[off+2];
        unsigned type=b[off+3], flags=b[off+4];
        uint32_t sid=((uint32_t)b[off+5]<<24)|((uint32_t)b[off+6]<<16)|((uint32_t)b[off+7]<<8)|b[off+8];
        const unsigned char*body=b+off+9;
        if(off+9+len>n){printf("  [h2] 帧被截断 len=%u\n",len);break;}
        switch(type){
        case 4: /* SETTINGS */
            printf("  [h2] SETTINGS len=%u flags=%#x -> ACK\n",len,flags);fflush(stdout);
            if(!(flags&1)){SN=0;frame(4,0x01,0,NULL,0);flush(h,"settings-ack");}
            break;
        case 1: { /* HEADERS: 只取 path 大致 */
            printf("  [h2] HEADERS sid=%u len=%u flags=%#x\n",sid,len,flags);fflush(stdout);
            cur_stream=sid; bodyN=0; cur_path[0]=0;
            /* 极简 HPACK 扫：找以 '/command' 开头的可打印串（不分大小写） */
            for(unsigned i=0;i+8<len;i++){ if(body[i]=='/'&&!memcmp(body+i,"/command",8)){
                unsigned j=i; while(j<len&&body[j]>=0x20&&body[j]<0x7f&&j-i<200)j++;
                snprintf(cur_path,sizeof cur_path,"%.*s",(int)(j-i),body+i); break; } }
            printf("  [h2]   path≈%s\n",cur_path);fflush(stdout);
            if(flags&1){SN=0;frame(4,0x01,0,NULL,0);flush(h,"settings-ack?");}
            break; }
        case 0: /* DATA */
            memcpy(bodybuf+bodyN,body,len<sizeof(bodybuf)-bodyN?len:sizeof(bodybuf)-bodyN);
            bodyN+=len;
            printf("  [h2] DATA sid=%u len=%u flags=%#x bodyN=%zu\n",sid,len,flags,bodyN);fflush(stdout);
            if(flags&1){ /* END_STREAM */
                if(strstr(cur_path,"SubscribeExecutionEvents")){
                    printf("  [h2] END_STREAM sid=%u path=%s 开服务端流（不早发 trailers）\n",sid,cur_path);fflush(stdout);
                    reply_stream_open(h,sid);
                } else {
                    printf("  [h2] END_STREAM sid=%u path=%s 应答 unary\n",sid,cur_path);fflush(stdout);
                    reply_unary(h,sid,g_cmd,strlen(g_cmd));
                }
            }
            break;
        case 8: printf("  [h2] WINDOW_UPDATE sid=%u inc=%u\n",sid,(unsigned)(body[0]<<24|body[1]<<16|body[2]<<8|body[3]));break;
        case 6: printf("  [h2] PING -> ACK\n");SN=0;frame(6,0x01,0,body,len);flush(h,"ping-ack");break;
        case 3: printf("  [h2] RST_STREAM sid=%u\n",sid);break;
        case 7: printf("  [h2] GOAWAY\n");break;
        default: printf("  [h2] type=%u sid=%u len=%u\n",type,sid,len);
        }
        off+=9+len;
    }
    fflush(stdout);
}
static void h_on_disconnected(uint64_t a,uint64_t b){printf("  [on_disconnected]\n");fflush(stdout);}
static uint64_t cb(uint64_t a,uint64_t b,uint64_t c,uint64_t d){
    const char*nm=(const char*)a;uint64_t r=0;
    if(!strcmp(nm,"BB_IPC_SERVER;1.0"))r=g_srv;
    else if(!strcmp(nm,"BB_IPC_CLIENT;1.0"))r=(uint64_t)tbl;
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):30;
    g_mode=argc>3?atoi(argv[3]):0;
    setvbuf(stdout,NULL,_IONBF,0);
    g_fp=fopen("/tmp/hst/grpc.txt","w");
    loadf(g_boot,"/tmp/hst/boot.json");loadf(g_dyn,"/tmp/hst/dyn.json");loadf(g_cmd,"/tmp/hst/cmd.json");
    struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_sigaction=segv;sa.sa_flags=SA_SIGINFO;
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGBUS,&sa,NULL);
    void*dh=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!dh){printf("DLOPEN_FAIL %s\n",dlerror());return 3;}
    uint64_t(*gi)(const char*,uint64_t)=(uint64_t(*)(const char*,uint64_t))dlsym(dh,"BP_GetInterface");
    Dl_info di;memset(&di,0,sizeof di);dladdr((void*)gi,&di);BASE=di.dli_fbase;
    g_srv=gi("BP_IPC_SERVER;1.0",17);g_cli=gi("BP_IPC_CLIENT;1.0",17);
    memset(tbl,0,sizeof tbl);
    tbl[0]=(uint64_t)h_on_connected;tbl[1]=(uint64_t)h_on_message;tbl[2]=(uint64_t)h_on_disconnected;
    {uint64_t*p=(uint64_t*)g_srv;for(int i=3;i<24;i++)tbl[i]=p[i];}
    int(*ini)(int32_t,void*)=(int(*)(int32_t,void*))dlsym(dh,"BP_Initialize");
    int r=ini(0,(void*)cb);
    printf("=== init_ret=%d ===\nCMD=%s\n",r,g_cmd);fflush(stdout);
    int next_push=0;
    for(int i=0;i<secs*10;i++){
        usleep(100000);
        if(g_mode>=1 && nopen>0 && (i%10)==0 && i>=20){
            char ev[256]; int n=snprintf(ev,sizeof ev,
              "{\"eventName\":\"sandbox_process\",\"categories\":[],\"metrics\":{},\"seq\":%d}",next_push++);
            push_stream(g_cli,open_sid[0],ev,(size_t)n);
        }
    }
    printf("=== alive %ds frames=%d sent=%d open_streams=%d pushed=%d ===\n",
        secs,NF,NSENT,nopen,g_pushed);return 0;
}
