#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void*BASE; static uint64_t g_srv=0,g_cli=0,g_ahn=0,tbl[32]; static int NF=0,NSENT=0; static FILE*g_fp;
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
static uint64_t g_conn=0; static int g_fld=1; static int g_pmode=0;
/* ---------- 转发 Execute 到真 toolhost（文件握手，grpcio 侧由 fwd.py 完成） ---------- */
static int forward_exec(const unsigned char*gmsg,size_t gn, char*out,size_t outcap){
    /* gmsg = 5 字节 gRPC 头 + protobuf 体；写出 FWD_IN，轮询 FWD_OUT */
    const char*fin=getenv("FWD_IN"); const char*fout=getenv("FWD_OUT");
    if(!fin||!fout) return 0;
    FILE*f=fopen(fin,"wb"); if(!f)return 0; fwrite(gmsg,1,gn,f); fclose(f);
    /* 触发标记 */
    FILE*t=fopen("/tmp/hst/FWD_TRIG","w"); if(t){fputc('1',t);fclose(t);}
    for(int k=0;k<200;k++){ /* 最多 2 s */
        usleep(10000);
        FILE*g=fopen(fout,"rb"); if(g){size_t n=fread(out,1,outcap-1,g);fclose(g);out[n]=0;
            unlink(fout); return (int)n;}
    }
    return 0;
}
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
/* HPACK huffman codes (RFC 7541 App B) —— 由 python hpack 包生成 */
static const unsigned long HF_CODE[257]={0x1ff8,0x7fffd8,0xfffffe2,0xfffffe3,0xfffffe4,0xfffffe5,0xfffffe6,0xfffffe7,0xfffffe8,0xffffea,0x3ffffffc,0xfffffe9,0xfffffea,0x3ffffffd,0xfffffeb,0xfffffec,0xfffffed,0xfffffee,0xfffffef,0xffffff0,0xffffff1,0xffffff2,0x3ffffffe,0xffffff3,0xffffff4,0xffffff5,0xffffff6,0xffffff7,0xffffff8,0xffffff9,0xffffffa,0xffffffb,0x14,0x3f8,0x3f9,0xffa,0x1ff9,0x15,0xf8,0x7fa,0x3fa,0x3fb,0xf9,0x7fb,0xfa,0x16,0x17,0x18,0x0,0x1,0x2,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,0x5c,0xfb,0x7ffc,0x20,0xffb,0x3fc,0x1ffa,0x21,0x5d,0x5e,0x5f,0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x6b,0x6c,0x6d,0x6e,0x6f,0x70,0x71,0x72,0xfc,0x73,0xfd,0x1ffb,0x7fff0,0x1ffc,0x3ffc,0x22,0x7ffd,0x3,0x23,0x4,0x24,0x5,0x25,0x26,0x27,0x6,0x74,0x75,0x28,0x29,0x2a,0x7,0x2b,0x76,0x2c,0x8,0x9,0x2d,0x77,0x78,0x79,0x7a,0x7b,0x7ffe,0x7fc,0x3ffd,0x1ffd,0xffffffc,0xfffe6,0x3fffd2,0xfffe7,0xfffe8,0x3fffd3,0x3fffd4,0x3fffd5,0x7fffd9,0x3fffd6,0x7fffda,0x7fffdb,0x7fffdc,0x7fffdd,0x7fffde,0xffffeb,0x7fffdf,0xffffec,0xffffed,0x3fffd7,0x7fffe0,0xffffee,0x7fffe1,0x7fffe2,0x7fffe3,0x7fffe4,0x1fffdc,0x3fffd8,0x7fffe5,0x3fffd9,0x7fffe6,0x7fffe7,0xffffef,0x3fffda,0x1fffdd,0xfffe9,0x3fffdb,0x3fffdc,0x7fffe8,0x7fffe9,0x1fffde,0x7fffea,0x3fffdd,0x3fffde,0xfffff0,0x1fffdf,0x3fffdf,0x7fffeb,0x7fffec,0x1fffe0,0x1fffe1,0x3fffe0,0x1fffe2,0x7fffed,0x3fffe1,0x7fffee,0x7fffef,0xfffea,0x3fffe2,0x3fffe3,0x3fffe4,0x7ffff0,0x3fffe5,0x3fffe6,0x7ffff1,0x3ffffe0,0x3ffffe1,0xfffeb,0x7fff1,0x3fffe7,0x7ffff2,0x3fffe8,0x1ffffec,0x3ffffe2,0x3ffffe3,0x3ffffe4,0x7ffffde,0x7ffffdf,0x3ffffe5,0xfffff1,0x1ffffed,0x7fff2,0x1fffe3,0x3ffffe6,0x7ffffe0,0x7ffffe1,0x3ffffe7,0x7ffffe2,0xfffff2,0x1fffe4,0x1fffe5,0x3ffffe8,0x3ffffe9,0xffffffd,0x7ffffe3,0x7ffffe4,0x7ffffe5,0xfffec,0xfffff3,0xfffed,0x1fffe6,0x3fffe9,0x1fffe7,0x1fffe8,0x7ffff3,0x3fffea,0x3fffeb,0x1ffffee,0x1ffffef,0xfffff4,0xfffff5,0x3ffffea,0x7ffff4,0x3ffffeb,0x7ffffe6,0x3ffffec,0x3ffffed,0x7ffffe7,0x7ffffe8,0x7ffffe9,0x7ffffea,0x7ffffeb,0xffffffe,0x7ffffec,0x7ffffed,0x7ffffee,0x7ffffef,0x7fffff0,0x3ffffee,0x3fffffff};
static const unsigned char HF_BITS[257]={13,23,28,28,28,28,28,28,28,24,30,28,28,30,28,28,28,28,28,28,28,28,30,28,28,28,28,28,28,28,28,28,6,10,10,12,13,6,8,11,10,10,8,11,8,6,6,6,5,5,5,6,6,6,6,6,6,6,7,8,15,6,12,10,13,6,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,8,7,8,13,19,13,14,6,15,5,6,5,6,5,6,6,6,5,7,7,6,6,6,5,6,7,6,5,5,6,7,7,7,7,7,15,11,14,13,28,20,22,20,20,22,22,22,23,22,23,23,23,23,23,24,23,24,24,22,23,24,23,23,23,23,21,22,23,22,23,23,24,22,21,20,22,22,23,23,21,23,22,22,24,21,22,23,23,21,21,22,21,23,22,23,23,20,22,22,22,23,22,22,23,26,26,20,19,22,23,22,25,26,26,26,27,27,26,24,25,19,21,26,27,27,26,27,24,21,21,26,26,28,27,27,27,20,24,20,21,22,21,21,23,22,22,25,25,24,24,26,23,26,27,26,26,27,27,27,27,27,28,27,27,27,27,27,26,30};

/* 用 HPACK 静态表把 HEADERS 还原成 (name,value)；只依赖 huffman 表 */
/* HPACK 静态表 name 部分：index 1..61（0 不用）。1=:authority 2=:method 3=:method
   4=:path 5=:path 6=:scheme 7=:scheme 8..14=:status 15..=其余 */
static const char*STATIC_NAME[]={
 "","" ":authority",":method",":method",":path",":path",":scheme",":scheme",
 ":status",":status",":status",":status",":status",":status",":status",
 "accept-charset","accept-encoding","accept-language","accept-ranges",
 "accept","access-control-allow-origin","age","allow","authorization",
 "cache-control","content-disposition","content-encoding","content-language",
 "content-length","content-location","content-range","content-type",
 "cookie","date","etag","expect","expires","from","host","if-match",
 "if-modified-since","if-none-match","if-range","if-unmodified-since",
 "last-modified","link","location","max-forwards","proxy-authenticate",
 "proxy-authorization","range","referer","refresh","retry-after","server",
 "set-cookie","strict-transport-security","transfer-encoding","user-agent",
 "vary","via","www-authenticate"};
static int huff_dec(const unsigned char*s,int n,char*out,int omax){
    unsigned long cur=0; int bits=0,on=0;
    for(int i=0;i<n;i++){
        for(int b=7;b>=0;b--){
            cur=(cur<<1)|((s[i]>>b)&1); bits++;
            /* 每读一位都试匹配（HPACK 最短码 5 位，最长 30 位） */
            {
                int hit=0;
                for(int sym=0;sym<257;sym++){
                    if(HF_BITS[sym]==bits && HF_CODE[sym]==cur){
                        if(sym==256){ if(on<omax)out[on]=0; return on; } /* EOS */
                        if(on<omax-1)out[on++]=(char)sym;
                        cur=0;bits=0;hit=1;break;
                    }
                }
                (void)hit;
            }
        }
    }
    return on;
}
/* 解析一段 HPACK，只取 ':path'；返回 0 表示成功 */
static int hpack_path(const unsigned char*b,unsigned len,char*out,int omax){
    unsigned i=0; out[0]=0;
    while(i<len){
        unsigned c=b[i];
        if(c&0x80){ /* indexed */
            unsigned idx=c&0x7f; i++;
            if(idx<61){ const char*nm=STATIC_NAME[idx];
                if(nm[0]==':'){ /* 静态表里的 path 没有值，跳过 */ }
            }
            continue;
        }
        if((c&0xc0)==0x40){ /* literal incremental */
            unsigned idx=c&0x3f; i++;
            const char*nm=NULL; char nmbuf[64]="";
            if(idx){ if(idx<61)nm=STATIC_NAME[idx];
            } else { /* 新名字：1 位 huff + 7 位长度 */
                unsigned h=(b[i]&0x80)?1:0; unsigned l=b[i]&0x7f; i++;
                if(h) huff_dec(b+i,l,nmbuf,64); else { memcpy(nmbuf,b+i,l); nmbuf[l]=0; }
                i+=l; nm=nmbuf;
            }
            unsigned h2=(b[i]&0x80)?1:0; unsigned l2=b[i]&0x7f; i++;
            char vb[256]="";
            if(h2) huff_dec(b+i,l2,vb,256); else { memcpy(vb,b+i,l2); vb[l2]=0; }
            i+=l2;
            if(nm&&!strcmp(nm,":path")) { snprintf(out,omax,"%s",vb); return 0; }
            continue;
        }
        if((c&0xe0)==0x20){ /* dynamic table size update */
            i++; i++; continue;
        }
        { /* literal without indexing */
            unsigned idx=c&0x0f; i++;
            const char*nm=NULL; char nmbuf[64]="";
            if(idx){ if(idx<61)nm=STATIC_NAME[idx];
            } else {
                unsigned h=(b[i]&0x80)?1:0; unsigned l=b[i]&0x7f; i++;
                if(h) huff_dec(b+i,l,nmbuf,64); else { memcpy(nmbuf,b+i,l); nmbuf[l]=0; }
                i+=l; nm=nmbuf;
            }
            unsigned h2=(b[i]&0x80)?1:0; unsigned l2=b[i]&0x7f; i++;
            char vb[256]="";
            if(h2) huff_dec(b+i,l2,vb,256); else { memcpy(vb,b+i,l2); vb[l2]=0; }
            i+=l2;
            if(nm&&!strcmp(nm,":path")) { snprintf(out,omax,"%s",vb); return 0; }
        }
    }
    return 1;
}

/* 开一条空的服务端流：HEADERS(200) + 立刻 trailers(grpc-status 0) —— 合法 gRPC 的「零事件流」 */
static void reply_stream_empty(uint64_t h,uint32_t sid){
    SN=0;
    unsigned char hb[64]; size_t hn=0;
    hb[hn++]=0x88;
    hb[hn++]=0x0f; hb[hn++]=0x10;
    hb[hn++]=16; memcpy(hb+hn,"application/grpc",16); hn+=16;
    frame(1,0x04,sid,hb,hn);
    unsigned char tb[64]; size_t tn=0;
    tb[tn++]=0x00; tb[tn++]=11; memcpy(tb+tn,"grpc-status",11); tn+=11;
    tb[tn++]=1;  tb[tn++]='0';
    frame(1,0x05,sid,tb,tn);
    flush(h,"stream-empty");
}
static void h_on_connected(uint64_t a,uint64_t b,uint64_t c){printf("  [on_connected]\n");fflush(stdout);}
static void h_on_message(uint64_t h,uint64_t d,uint64_t n){
    NF++; g_conn=h; const unsigned char*b=(const unsigned char*)d;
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
            hpack_path(body,len,cur_path,sizeof cur_path);
            printf("  [h2]   path≈%s\n",cur_path);fflush(stdout);
            if(flags&1){SN=0;frame(4,0x01,0,NULL,0);flush(h,"settings-ack?");}
            break; }
        case 0: /* DATA */
            memcpy(bodybuf+bodyN,body,len<sizeof(bodybuf)-bodyN?len:sizeof(bodybuf)-bodyN);
            bodyN+=len;
            printf("  [h2] DATA sid=%u len=%u flags=%#x bodyN=%zu\n",sid,len,flags,bodyN);fflush(stdout);
            if(getenv("DUMP_BODY")){
                size_t off=bodyN>len?bodyN-len:0;
                printf("    BODY[%zu]= ",len);
                for(size_t i=off;i<off+len;i++) printf("%02x",bodybuf[i]);
                printf("\n");fflush(stdout);
            }
            if(flags&1){ /* END_STREAM */
                if(strstr(cur_path,"SubscribeExecutionEvents") && g_mode==3){
                    /* 对照：按旧行为当 unary 回，不回服务端流 */
                    printf("  [h2] END_STREAM sid=%u path=%s 对照：unary 回\n",sid,cur_path);fflush(stdout);
                    reply_unary(h,sid,g_cmd,strlen(g_cmd));
                } else if(strstr(cur_path,"SubscribeExecutionEvents") && g_mode==2){
                    printf("  [h2] END_STREAM sid=%u path=%s 开空流（立刻 trailers）\n",sid,cur_path);fflush(stdout);
                    reply_stream_empty(h,sid);
                } else if(strstr(cur_path,"SubscribeExecutionEvents")){
                    printf("  [h2] END_STREAM sid=%u path=%s 开服务端流（不早发 trailers）\n",sid,cur_path);fflush(stdout);
                    reply_stream_open(h,sid);
                } else {
                    printf("  [h2] END_STREAM sid=%u path=%s 应答 unary\n",sid,cur_path);fflush(stdout);
                    char fwd[16384]; int fn=0;
                    if(strstr(cur_path,"/Execute") && getenv("FWD_IN")){
                        fn=forward_exec(bodybuf,bodyN,fwd,sizeof fwd);
                        printf("  [FWD] Execute fn=%d first=%02x%02x\n",fn,
                          fn>0?(unsigned char)fwd[0]:0,fn>1?(unsigned char)fwd[1]:0);fflush(stdout);
                    }
                    if(fn>0){
                        /* fwd 是完整 CommandResponse protobuf（含 5 字节 gRPC 头由 reply 层加），
                           这里直接作为 payload 交给 reply_unary */
                        reply_unary(h,sid,fwd,fn);
                    } else {
                        reply_unary(h,sid,g_cmd,strlen(g_cmd));
                    }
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
    else if(!strcmp(nm,"BB_AHANET_SERVER;1.0"))r=g_ahn;
    return r;
}
int main(int argc,char**argv){
    int secs=argc>2?atoi(argv[2]):30;
    g_mode=argc>3?atoi(argv[3]):0;
    g_fld=argc>4?atoi(argv[4]):1;
    g_pmode=argc>5?atoi(argv[5]):0;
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
    g_ahn=gi("BP_AHANET_CLIENT;1.0",20);
    printf("IFACES srv=%#lx cli=%#lx ahn=%#lx\n",(unsigned long)g_srv,(unsigned long)g_cli,(unsigned long)g_ahn);fflush(stdout);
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
            /* g_mode>=5：把固定串放进第 (g_mode-4) 坑，看 harness 把它读成什么 */
            static const char*EVN="sandbox_process";
            static const char*TAG="EXEC-TEST";
            char ev[1024]; int n=0;
            if(g_mode>=5){
                int fld=g_fld; unsigned tag;
                if(g_pmode==3){
                    static const int FS[]={1,2,3,5};
                    for(unsigned k=0;k<sizeof(FS)/sizeof(int);k++){
                        unsigned t=((unsigned)FS[k]<<3)|2;
                        ev[n++]=(char)t; ev[n++]=(char)strlen(TAG);
                        memcpy(ev+n,TAG,strlen(TAG)); n+=strlen(TAG);
                    }
                } else if(g_pmode==4){
                    static const int FS[]={1,2,3,5};
                    char val[64]; snprintf(val,sizeof val,"EXEC-%d",next_push);
                    for(unsigned k=0;k<sizeof(FS)/sizeof(int);k++){
                        unsigned t=((unsigned)FS[k]<<3)|2;
                        ev[n++]=(char)t; ev[n++]=(char)strlen(val);
                        memcpy(ev+n,val,strlen(val)); n+=strlen(val);
                    }
                } else if(g_pmode==6){
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=2; memcpy(ev+n,"S1",2); n+=2;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"R1",2); n+=2;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=2; memcpy(ev+n,"E1",2); n+=2;
                    { const char* v=getenv("IMPL_V"); int vl=(int)strlen(v?v:"bogus");
                      ev[n++]=(char)((4u<<3)|2); ev[n++]=(char)vl; memcpy(ev+n,v?v:"bogus",vl); n+=vl; }
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=15; memcpy(ev+n,"sandbox_process",15); n+=15;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=6;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"code",4); n+=4;
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=0;
                } else if(g_pmode==20){
                    /* 完整事件，event_name 由 EVN 环境变量给定（探字面量枚举校验） */
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=5; memcpy(ev+n,"sess1",5); n+=5;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=5; memcpy(ev+n,"req01",5); n+=5;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=5; memcpy(ev+n,"exec1",5); n+=5;
                    ev[n++]=(char)((4u<<3)|2); ev[n++]=9; memcpy(ev+n,"legacy_cli",9); n+=9;
                    { const char* e2=getenv("EVN2"); int el=(int)strlen(e2?e2:"sandbox_exec");
                      ev[n++]=(char)((5u<<3)|2); ev[n++]=(char)el; memcpy(ev+n,e2?e2:"sandbox_exec",el); n+=el; }
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)10;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"impl",4); n+=4;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"ns",2); n+=2;
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=(char)19;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=3; memcpy(ev+n,"dur",3); n+=3;
                    ev[n++]=(char)((2u<<3)|1); { uint64_t u=0; double d=125.5; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=3; memcpy(ev+n,"pid",3); n+=3;
                } else if(g_pmode==18){
                    /* field7 = map entry {1:"impl"(string), 2: fixed64(double 1.5)} —— 若 metrics 是 map<string,double> 则零报错 */
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=(char)15;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"impl",4); n+=4;
                    ev[n++]=(char)((2u<<3)|1); { uint64_t u=0; double d=1.5; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=2; memcpy(ev+n,"S1",2); n+=2;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=11; memcpy(ev+n,"sandbox_exec",11); n+=11;
                } else if(g_pmode==19){
                    /* 全量 8 字段：1/2/3/4/5 + categories map + metrics map（真·完整事件） */
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=5; memcpy(ev+n,"sess1",5); n+=5;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=5; memcpy(ev+n,"req01",5); n+=5;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=5; memcpy(ev+n,"exec1",5); n+=5;
                    ev[n++]=(char)((4u<<3)|2); ev[n++]=11; memcpy(ev+n,"unified_sdk",11); n+=11;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=11; memcpy(ev+n,"sandbox_exec",11); n+=11;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=10;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"impl",4); n+=4;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"ns",2); n+=2;
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=(char)19;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=3; memcpy(ev+n,"dur",3); n+=3;
                    ev[n++]=(char)((2u<<3)|1); { uint64_t u=0; double d=125.5; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((3u<<3)|2); ev[n++]=3; memcpy(ev+n,"pid",3); n+=3;
                } else if(g_pmode==16){
                    /* 只 field7 fixed64(1.5) + field5，隔离 metrics */
                    ev[n++]=(char)((7u<<3)|1); { uint64_t u=0; double d=1.5; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=11; memcpy(ev+n,"sandbox_exe",11); n+=11;
                } else if(g_pmode==17){
                    /* 只 field7 fixed64(42.0) + field5 */
                    ev[n++]=(char)((7u<<3)|1); { uint64_t u=0; double d=42.0; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==14){
                    /* E: field6 单个 map entry {1:"impl",2:"ns"} + field7 单个 fixed64(1.5) */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)10;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"impl",4); n+=4;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"ns",2); n+=2;
                    ev[n++]=(char)((7u<<3)|1); { uint64_t u=0; double d=1.5; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=11; memcpy(ev+n,"sandbox_exec",11); n+=11;
                } else if(g_pmode==15){
                    /* F: field6 两个 entry + field7 两个 fixed64（repeated 正面对照） */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)10;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"impl",4); n+=4;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"ns",2); n+=2;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)10;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=3; memcpy(ev+n,"net",3); n+=3;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=3; memcpy(ev+n,"tcp",3); n+=3;
                    ev[n++]=(char)((7u<<3)|1); { uint64_t u=0; double d=2.0; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((7u<<3)|1); { uint64_t u=0; double d=125.0; memcpy(&u,&d,8); memcpy(ev+n,&u,8); } n+=8;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=11; memcpy(ev+n,"sandbox_exec",11); n+=11;
                } else if(g_pmode==12){
                    /* 合法 map entry：field6 = {1:"kk", 2:"vv"}，len=8 */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)8;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=2; memcpy(ev+n,"kk",2); n+=2;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"vv",2); n+=2;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==13){
                    /* field6 两个 map entry + field7 一个 map entry（repeated-map 正面对照） */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)8;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=2; memcpy(ev+n,"kk",2); n+=2;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"vv",2); n+=2;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)8;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=2; memcpy(ev+n,"k2",2); n+=2;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=2; memcpy(ev+n,"v2",2); n+=2;
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=(char)8;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=3; memcpy(ev+n,"cnt",3); n+=3;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=1; memcpy(ev+n,"7",1); n+=1;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==8){
                    /* A: field6 载荷放裸串 "code"（非合法 protobuf 体）→ 区分 repeated string vs map-entry */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)4; memcpy(ev+n,"code",4); n+=4;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==9){
                    /* B: field6 出现两次（repeated 正面对照） */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)4; memcpy(ev+n,"code",4); n+=4;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)5; memcpy(ev+n,"level",5); n+=5;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==10){
                    /* C: field7 载荷放裸串 "n" → metrics 同判 */
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=(char)1; memcpy(ev+n,"n",1); n+=1;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==11){
                    /* D: field6 用合法 map-entry 体（field1="k", field2="v"）→ 若被当 repeated string 报错 */
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=(char)7;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=2; memcpy(ev+n,"kk",2); n+=2;
                    ev[n++]=(char)((2u<<3)|2); ev[n++]=3; memcpy(ev+n,"vvv",3); n+=3;
                    ev[n++]=(char)((5u<<3)|2); ev[n++]=1; memcpy(ev+n,"E",1); n+=1;
                } else if(g_pmode==7){
                    /* 只填 4/6/7（跳过 1/2/3/5）以隔离 map 字段 */
                    ev[n++]=(char)((4u<<3)|0); ev[n++]=0;
                    ev[n++]=(char)((6u<<3)|2); ev[n++]=6;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=4; memcpy(ev+n,"code",4); n+=4;
                    ev[n++]=(char)((7u<<3)|2); ev[n++]=0;
                } else if(g_pmode==5){
                    /* enum 用 varint 形态：field5 = varint 0 */
                    ev[n++]=(char)((5u<<3)|0); ev[n++]=0;
                    ev[n++]=(char)((1u<<3)|2); ev[n++]=5; memcpy(ev+n,"EV-01",5); n+=5;
                } else if(g_pmode==2){ tag=((unsigned)fld<<3)|0; ev[n++]=(char)tag; ev[n++]=1; }
                else if(g_pmode==1){ tag=((unsigned)fld<<3)|2; ev[n++]=(char)tag; ev[n++]=(char)strlen(TAG);
                    memcpy(ev+n,TAG,strlen(TAG)); n+=strlen(TAG); }
                else { tag=((unsigned)fld<<3)|2; ev[n++]=(char)tag; ev[n++]=0; }
            } else {
                ev[n++]=0x0a; ev[n++]=(char)strlen(EVN); memcpy(ev+n,EVN,strlen(EVN)); n+=strlen(EVN);
            }
            next_push++;
            if(getenv("DUMP_EV")){ printf("EV[%d]=",n); for(int q=0;q<n;q++) printf("%02x",(unsigned char)ev[q]); printf("\n"); }
            push_stream(g_conn,open_sid[0],ev,(size_t)n);
        }
    }
    printf("=== alive %ds frames=%d sent=%d open_streams=%d pushed=%d ===\n",
        secs,NF,NSENT,nopen,g_pushed);return 0;
}
