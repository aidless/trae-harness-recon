#!/usr/bin/env python3
"""FWD_OUT 归档版转发器：在写 FWD_OUT 给探针消费之前，先把原始响应字节另存一份。

与 fwd.py 的唯一差别：line 28 后多一次 open(ARCHIVE,'wb').write(rsp)。
不改 probe_full.c（它在 probe_full.c:70-71 读走 FWD_OUT 后 unlink，故归档必须在这一侧做）。
"""
import os, time, sys
sys.path.insert(0, '/tmp/th2')          # grpcio 环境（见 reproduce.sh 步骤 0）
import grpc
CH = grpc.insecure_channel('127.0.0.1:9000')
CALL = CH.unary_unary('/command.CommandService/Execute',
    request_serializer=lambda b: b, response_deserializer=lambda b: b)
TRIG = '/tmp/hst/FWD_TRIG'; FIN = '/tmp/hst/FWD_IN'; FOUT = '/tmp/hst/FWD_OUT'
ARCHIVE = os.environ.get('FWD_ARCHIVE', '/tmp/hst-repro/FWD_OUT.raw')
for p in (TRIG, FIN, FOUT):
    try: os.unlink(p)
    except OSError: pass
os.makedirs(os.path.dirname(ARCHIVE), exist_ok=True)
print('fwd-archive ready', flush=True)
n = 0
while True:
    if os.path.exists(TRIG):
        try: os.unlink(TRIG)
        except OSError: pass
        raw = open(FIN, 'rb').read()
        body = raw[5:] if len(raw) >= 5 and raw[0] == 0 else raw
        n += 1
        print(f'#{n} in={len(raw)} body={len(body)} head={body[:8].hex()}', flush=True)
        try:
            rsp = CALL(body, timeout=10)
            print(f'   -> rsp={len(rsp)} head={rsp[:12].hex()}', flush=True)
        except Exception as e:
            print(f'   -> ERR {e}', flush=True)
            rsp = b''
        open(FOUT, 'wb').write(rsp)       # 给探针消费（它读后会 unlink）
        open(ARCHIVE, 'wb').write(rsp)    # 归档原始字节（不补造，真响应）
        print(f'   -> archived {len(rsp)} B to {ARCHIVE}', flush=True)
    time.sleep(0.01)
