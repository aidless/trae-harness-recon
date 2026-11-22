#!/bin/bash
# ============================================================================
# 复跑脚本：重出独立复核指出的两份「未归档原始产物」
#   1) FWD_OUT：Execute 转发的完整 CommandResponse 原始字节
#      （原 probe_full.c:70-71 读后 unlink，证据包只剩 fwd.log 的 hex 摘要）
#   2) JWT 验签 stdout：SIG_MATCHES_TOKEN / SELF_SIGN_VALID 原始输出
#      （原只报告转述，stdout 未落盘）
#
# 纪律：本脚本**不补造产物**——只在底物到位时从真实 toolhost / 真 token 重出。
#       底物缺失时明确报缺并退出，不生成占位文件。
# 运行：`cd evidence/2026-11-18-probe-archive && bash reproduce.sh`
# ============================================================================
set -u
RUN=<HOME>/rea-work-20261108
ARC=$RUN/evidence/2026-11-18-probe-archive
OUT=/tmp/hst-repro
B=<TRAE_APP>/ai-agent
PY=/tmp/elfenv/bin/python
mkdir -p "$OUT"

# ---------- 底物检查（缺则明确报缺，不补造） ----------
echo "=== 底物检查 ==="
MISS=0
[ -x "$B/bin/agent-tool-host" ] || { echo "MISS toolhost: $B/bin/agent-tool-host"; MISS=1; }
[ -f "$B/libharness.so" ] || { echo "MISS libharness: $B/libharness.so"; MISS=1; }
[ -x "$PY" ] || { echo "MISS python env: $PY（需 pyelftools+capstone+grpcio+cryptography）"; MISS=1; }
[ -x "$RUN/work/harness-ffi/probe_full" ] || { echo "MISS probe_full 二进制（从 probe_full.c 重编）"; MISS=1; }

echo "=== 产物 1/2: FWD_OUT 原始字节 ==="
if [ "$MISS" -eq 0 ]; then
  # 0. grpcio 环境（转发器 import grpc）
  $PY -c 'import grpc' 2>/dev/null || $PY -m pip install -q grpcio

  # 1. 起 toolhost（9000 命令面）
  cd /tmp && rm -rf /tmp/th-repro && mkdir -p /tmp/th-repro/{mod,user,log}
  setsid nohup env \
    TOOLHOST_TRANSPORT=grpc TOOLHOST_PORT=19400 TOOLHOST_BIND_HOST=127.0.0.1 \
    TOOLHOST_LOG_DIR=/tmp/th-repro/log ICUBE_APP_ROOT="$(dirname $(dirname $B))" \
    ICUBE_USER_DATA_DIR=/tmp/th-repro/user ICUBE_MODULAR_DATA_DIR=/tmp/th-repro/mod \
    TOOLHOST_RUNTIME_MODE=local "$B/bin/agent-tool-host" \
    > /tmp/th-repro/run.log 2>&1 < /dev/null &
  echo "toolhost pid=$!"; sleep 2

  # 2. 起归档版转发器（写 FWD_OUT 给探针 + 另存 FWD_OUT.raw）
  cd /tmp/hst && rm -f FWD_TRIG FWD_IN FWD_OUT "$OUT/FWD_OUT.raw"
  setsid nohup env FWD_ARCHIVE="$OUT/FWD_OUT.raw" \
    $PY "$ARC/fwd_archive.py" > "$OUT/fwd.log" 2>&1 < /dev/null &
  echo "fwd pid=$!"; sleep 1

  # 3. 起探针（读 boot/dyn/cmd json，收 Execute 时走 FWD 转发）
  cd /tmp/hst && rm -rf mod user ckpt && printf '{}' > dyn.json
  timeout 18 env \
    FWD_IN=/tmp/hst/FWD_IN FWD_OUT=/tmp/hst/FWD_OUT \
    FWD_ARCHIVE="$OUT/FWD_OUT.raw" \
    HARNESS_CLOUD_URL=https://example.invalid HARNESS_COPILOT_APP_ID=probe-app \
    ICUBE_MODULAR_DATA_DIR=/tmp/hst/mod ICUBE_USER_DATA_DIR=/tmp/hst/user \
    HARNESS_CHECKPOINT_DIR=/tmp/hst/ckpt \
    "$RUN/work/harness-ffi/probe_full" "$B/libharness.so" 12 0 1 0 \
    > "$OUT/full.log" 2>&1
  sleep 1

  # 4. 归档原始产物 + 复算摘要
  cp "$OUT/full.log" "$OUT/full.log.done" 2>/dev/null
  pkill -x agent-tool-host 2>/dev/null
  pkill -f fwd_archive.py 2>/dev/null
  if [ -s "$OUT/FWD_OUT.raw" ]; then
    echo "FWD_OUT OK: $(wc -c < "$OUT/FWD_OUT.raw") B sha=$(sha256sum "$OUT/FWD_OUT.raw" | cut -c1-16)"
    xxd "$OUT/FWD_OUT.raw" | head -6
    echo "对照基准: fwd.log:3 rsp=16 head=0a04226f6b（health）"
  else
    echo "FWD_OUT 未产出（检查 $OUT/fwd.log 与 full.log）；不补造"
  fi
else
  echo "SKIP FWD_OUT：底物不齐，未生成产物（不补造）"
fi

echo "=== 产物 2/2: JWT 验签 stdout ==="
# 私钥是运行时替换的占位符，盘上无真 PEM；必须由人以 PRIV 环境变量传真实私钥
if [ -z "${PRIV:-}" ]; then
  echo "NOT_ASSESSED：PRIV 未设置。本机 ~/.trae-cn/attachments 里是 {{PRIVATE_KEY_*}} 占位符，"
  echo "  无真 PEM；且 token 已过期。JWT 归属结论靠『3072-bit key 产不出 512B 签名』位数差决定，"
  echo "  不依赖重跑。要出 stdout 须由人提供真 PRIV：PRIV='<真实PEM>' $0"
else
  $PY "$ARC/verify_jwt2.py" 2>&1 | tee "$OUT/jwt_verify.stdout"
  echo "JWT stdout 已归档: $OUT/jwt_verify.stdout sha=$(sha256sum "$OUT/jwt_verify.stdout" | cut -c1-16)"
fi

echo "=== 复算完成 ==="
ls -la "$OUT" | grep -v '^total'
