import os,time,sys
sys.path.insert(0,'/tmp/th2')
import grpc
CH=grpc.insecure_channel('127.0.0.1:9000')
CALL=CH.unary_unary('/command.CommandService/Execute',
    request_serializer=lambda b:b, response_deserializer=lambda b:b)
TRIG='/tmp/hst/FWD_TRIG'; FIN='/tmp/hst/FWD_IN'; FOUT='/tmp/hst/FWD_OUT'
for p in (TRIG,FIN,FOUT):
    try: os.unlink(p)
    except: pass
print('fwd ready',flush=True)
n=0
while True:
    if os.path.exists(TRIG):
        try: os.unlink(TRIG)
        except: pass
        raw=open(FIN,'rb').read()
        # 去 5 字节 gRPC 头，取裸 protobuf
        body=raw[5:] if len(raw)>=5 and raw[0]==0 else raw
        n+=1
        print(f'#{n} in={len(raw)} body={len(body)} head={body[:8].hex()}',flush=True)
        try:
            rsp=CALL(body,timeout=10)
            print(f'   -> rsp={len(rsp)} head={rsp[:12].hex()}',flush=True)
        except Exception as e:
            print(f'   -> ERR {e}',flush=True)
            rsp=b''
        open(FOUT,'wb').write(rsp)
    time.sleep(0.01)
