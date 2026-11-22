# 2026-11-17 agent-tool-host 四端口协议面实测

结论先行：9003 是 HTTP/1 `POST /` 上的 JSON-RPC 2.0（MCP），但已知方法均被参数/路由校验挡住，未拿到成功 result；9001 是 HTTP/1 JSON configure server（路由 `POST /v1/spk/configure`），**不是** gRPC；19400 是 volo Thrift TTHeader IPC（0x80 首字节被拒，非 HTTP/2）；preview_proxy 用 `PREVIEW_PROXY_PORT`/`PREVIEW_PROXY_PUBLIC_PORT` 改到 18080/18081 后成功监听，18080 返回 401、18081 返回 400 HTML「Service not running」。9000 按背景事实已打通，本轮未重做。

## 结果表

| 端口 | 协议族 / 路由 | 方法名 / 前导字节 | 实测调用与返回 | 是否打通 | 证据 |
|---|---|---|---|---|---|
| 9000 | gRPC CommandService | `icube.common.commands.health`、`tooling.listFolder`、`readBinaryFile`、`commandExecution.{start,poll,stop,listOwned,getEnvironment,getSandboxAvailability}`（背景已验证） | 背景已验证成功 | 是（未重做） | `raw/strings-evidence.txt`（旁证） |
| 9003 | HTTP/1.1，`POST /`，body 为 JSON-RPC 2.0；GET `/` → 405 `allow: POST`；`POST /mcp` → 404 | strings 方法名：`initialize`、`ping`、`tools/list`、`tools/call`、`resources/list`、`resources/templates/list`、`resources/read`、`prompts/list`、`prompts/get`、`completion/complete`、`notifications/cancelled`、`notifications/initialized`、`notifications/progress`、`elicitation/create` | `tools/list`、`ping`、4 种 `initialize` → HTTP 400 `{"jsonrpc":"2.0","id":N,"error":{"code":-32602,"message":"invalid MCP parameters"}}`；`prompts/list`、`bogus` → HTTP 200 `-32601 unknown MCP method` | 部分：协议栈与错误响应打通，无成功 result | `raw/probe-protocol.txt` L1–55，`raw/9003-route-probe.txt`，`raw/9003-http-first.txt` |
| 9001 | HTTP/1.1 JSON configure server（dual-stack），非 gRPC | 唯一实测路由 `POST /v1/spk/configure`（strings 中截断为 `/v1/spk/configur`）；字段：`session_id`、`sandbox_name`、`manager_host`、`manager_url`、`https`、`result`、`async_env_setup`；尝试的 gRPC 方法名 `/v1/spk/configure`、`/spk.configure.Service/Configure`、`/spk.ConfigureService/Configure`、`/spk.v1.Configure/Configure`、`/command.CommandService/Health`、`/icube.common.commands.CommandService/Health` 全部 UNAVAILABLE | `GET /`、`GET /v1/spk/configure` → 404 `not found`；`POST /v1/spk/configure` 空 `{}` 与带 4 字段 → 400 `{"error":"invalid configuration request"}`；HTTP/2 preface 后 recv 空；grpcio 6 方法全部 `StatusCode.UNAVAILABLE`，`details="failed to connect to all addresses; last error: UNAVAILABLE: ipv4:127.0.0.1:9001: Socket closed"` | 部分：HTTP 路由打通，成功配置未拿到；gRPC 假设被否证 | `raw/probe-protocol.txt` L56–102，`raw/strings-evidence.txt` |
| 19400 | volo Thrift TTHeader IPC（非 HTTP/2、非 gRPC） | 发 HTTP/2 preface `505249202a20485454502f322e300d0a0d0a534d0d0a0d0a` 被当 Thrift 解析；首字节 `0x80` 被拒 | 回帧 hex `8001000300000000000000000b000100000038696e76616c6964207468726966742076657273696f6e3a20756e6b6f776e2070726f746f636f6c2c20666972737420627974653a2038300800020000000700`，ASCII 含 `invalid thrift version: unknown protocol, first byte: 80`；connect-only / 4 字节垃圾 / `PING\n` 均 3s 超时无数据 | 是（协议族判定与拒绝原文拿到） | `raw/probe-protocol.txt` L103–112，`raw/strings-evidence.txt` |
| preview_proxy（默认 `[::]:80`） | HTTP/1 代理/控制面 | env：`PREVIEW_PROXY_PORT`、`PREVIEW_PROXY_PUBLIC_PORT`、`PREVIEW_PROXY_ENABLED`、`PREVIEW_PROXY_RESERVED_PORTS`、`PREVIEW_PROXY_ALLOWED_PORTS`、`PREVIEW_PROXY_PORT_CACHE_TTL_SEC`；日志串 `[preview-proxy] Registering port`、`Proxying`、`Proxy auth rejected`、`No valid port found for request`、`Invalid port : must be >= 1024` | 设 `PREVIEW_PROXY_PORT=18080 PREVIEW_PROXY_PUBLIC_PORT=18081` 后两端口均监听；`GET http://127.0.0.1:18080/` → 401 `{"error":"Unauthorized"}`；`GET http://127.0.0.1:18081/` → 400 HTML，标题 `Service Unavailable`，可见文本 `Service not running` / `The service has stopped or hasn't been started yet.` | 是（改端口+真实请求打通，代理后端未注册） | `raw/preview-restart.txt`、`raw/preview-http.txt`、`raw/preview-18081-full.txt`、`raw/log-after-preview.strings.txt` |

## 关键原始证据摘录（截断至 2000 字节内）

9003 `POST /` 请求/响应原文（2026-11-18 07:19:00 GMT，节选）：

```
REQ: {"jsonrpc": "2.0", "id": 1, "method": "tools/list", "params": {}}
RES: 400
{"jsonrpc":"2.0","id":1,"error":{"code":-32602,"message":"invalid MCP parameters"}}

REQ: {"jsonrpc": "2.0", "id": 10, "method": "no/such/method", "params": {}}
RES: 200
{"jsonrpc":"2.0","id":10,"error":{"code":-32601,"message":"unknown MCP method"}}
```

9001：

```
GET http://127.0.0.1:9001/                -> 404, body: not found
POST http://127.0.0.1:9001/v1/spk/configure
  body {}                                 -> 400, body: {"error":"invalid configuration request"}
  body {"session_id":"portprobe", ...}    -> 400, body: {"error":"invalid configuration request"}
grpcio unary_unary('/spk.configure.Service/Configure', request_serializer=lambda b:b,
                   response_deserializer=lambda b:b)
  -> StatusCode.UNAVAILABLE
     details="failed to connect to all addresses; last error: UNAVAILABLE: ipv4:127.0.0.1:9001: Socket closed"
```

19400：

```
payload = 505249202a20485454502f322e300d0a0d0a534d0d0a0d0a   # "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"
recv    = 8001000300000000000000000b000100000038696e76616c6964207468726966742076657273696f6e3a20756e6b6f776e2070726f746f636f6c2c20666972737420627974653a2038300800020000000700
ascii   = b'\x80\x01\x00\x03\x00\x00\x00\x00\x00\x00\x00\x00\x0b\x00\x01\x00\x00\x008invalid thrift version: unknown protocol, first byte: 80\x08\x00\x02\x00\x00\x00\x07\x00'
```

preview_proxy（2026-11-18 07:22:34 GMT）：

```
ss: *:18080 fd16, *:18081 fd18, *:9001 fd15, 0.0.0.0:9003 fd17,
    127.0.0.1:9000 fd19, 127.0.0.1:19400 fd20  (pid=1785324)
GET http://127.0.0.1:18080/ -> 401
  {"content-type":"application/json","content-length":"24"} {"error":"Unauthorized"}
GET http://127.0.0.1:18081/ -> 400 text/html; content-length=4914
  <title>Service Unavailable</title> ... "Service not running" /
  "The service has stopped or hasn't been started yet."
```

运行日志 `/tmp/thD/log/toolhost-0-2026-11-18.alaudalog` 是 `AalG/Atab/AALG` 二进制压缩格式（5459 字节，`strings` 49 行），未出现明文 `[preview-proxy]` 串；上表日志串来自二进制 strings，不是运行时日志回放。

## 可复算命令

```bash
B=<TRAE_APP>/ai-agent
strings -a -n 4 "$B/bin/agent-tool-host" > /tmp/th-probe-strings.txt
wc -l -c /tmp/th-probe-strings.txt          # 1143377 / 25241702

# 启动（非特权 preview 端口那一次）
mkdir -p /tmp/thD/mod/jobs /tmp/thD/user /tmp/thD/log
setsid nohup env TOOLHOST_TRANSPORT=grpc TOOLHOST_PORT=19400 \
  TOOLHOST_BIND_HOST=127.0.0.1 TOOLHOST_LOG_DIR=/tmp/thD/log \
  TOOLHOST_JOB_LOG_DIR=/tmp/thD/mod/jobs \
  ICUBE_APP_ROOT=<TRAE_ROOT> \
  ICUBE_USER_DATA_DIR=/tmp/thD/user ICUBE_MODULAR_DATA_DIR=/tmp/thD/mod \
  TOOLHOST_RUNTIME_MODE=local PREVIEW_PROXY_PORT=18080 \
  PREVIEW_PROXY_PUBLIC_PORT=18081 \
  "$B/bin/agent-tool-host" > /tmp/thD/run.log 2>&1 < /dev/null &
ss -lntp | grep -E ':(9000|9001|9003|19400|18080|18081)\b'

# 协议探测（脚本均落盘在 raw/）
/tmp/elfenv/bin/python raw/probe_protocol.py        # -> raw/probe-protocol.txt
/tmp/elfenv/bin/python raw/probe_9003_route.py      # -> raw/9003-route-probe.txt
/tmp/elfenv/bin/python raw/probe_preview.py         # -> raw/preview-http.txt
curl -sS -i --max-time 8 http://127.0.0.1:18081/ > raw/preview-18081-full.txt
```

## 未解项

1. 9003：strings 显示 `canonical extensionId is required` / `route rejected: missing canonical extensionId`，但 `trae/extensionId`、`extensionId`、`X-Trae-Extension-Id`、`x-extension-id` 四种头名均未使 `tools/list`/`initialize` 通过（前三种值试了 `user::builtin::` 等）；成功 result 的参数 schema 未拿到。
2. 9001：`/v1/spk/configure` 的完整必填字段未知，空对象与 4 字段请求均 400；gRPC 方法名清单在 strings 中未找到，6 个候选全被运行时否证。
3. 19400：TTHeader 握手后的合法 volo Thrift 方法名/服务名未从 strings 恢复；本轮只做到协议族判定与拒绝原因。
4. preview_proxy：二进制日志压缩格式未解，未能回放运行时 `[preview-proxy]` 行；401 所需 token 来源未测。

## 清理

本子代理启动的进程 PID 1778277（首轮）与 1785324（preview 轮）均已由本子代理 kill；收尾 `ss -lntp` 复核四端口与两个 preview 端口释放情况见会话最终消息。未 kill 任何非本子代理启动的进程；未写 `reports/`；未执行 git add/commit/push。
