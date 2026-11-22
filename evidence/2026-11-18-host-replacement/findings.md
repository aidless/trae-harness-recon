# 完整宿主替身 + Execute 真转发闭环（2026-11-18）

## 目标
用已解出的 IPC 双表槽位，把 `probe_grpc15` 升级成完整宿主替身，让 harness
从 BootConfig → Catalog sync → Execute → 真 toolhost 转发全链路跑通。

## 1. cb 查询的接口名（trace 版实测，probe_traceif.c）
`BP_Initialize` 的宿主回调 `(0, cb)` 一共被查询 **3 个接口名**：

| # | cb 参数 a（接口名串） | 长度 c/d | 原 probe 应答 | 正确应答 |
|---|---|---|---|---|
| 1 | `BB_IPC_SERVER;1.0` | 0x12/0x11 | g_srv | g_srv ✓ |
| 2 | `BB_IPC_CLIENT;1.0` | 0x12/0x11 | tbl（自建） | tbl ✓ |
| 3 | `BB_AHANET_SERVER;1.0` | 0x15/0x14 | **错误回落 g_srv** | **g_ahn = `BP_GetInterface("BP_AHANET_CLIENT;1.0",20)`** |

**命名差异（关键坑）**：cb 用 `BB_` 前缀 + AHANET_**SERVER**，
而 `BP_GetInterface` 查的是 `BP_` 前缀 + AHANET_**CLIENT**。
两者不是同一个字符串，必须分开处理。
另注：cb 的 b 参数恒 `0x8000000000000000`（i64 MIN，sentinel），c/d 是 len 与 len-1，
不是指针——早期版本解引用 b 导致 `sig=11` segfault。

## 2. 双表结构（BP_GetInterface 实测）
```
CLI = so+0xe125ae0  SRV = so+0xe125ae8  (delta = +8)
AHN = so+0xe129ff0  (独立分配)
SERVER[k] == CLIENT[k+1]，k=0..30；SERVER[31]=1
```
⇒ SERVER 与 CLIENT 是相邻 8 字节的两个表头，共享函数池，只差一个槽位偏移。

## 3. Execute 真转发（probe_full.c + fwd.py）
probe 收到 `/command.CommandService/Execute` 时，把 5 字节 gRPC 头 + protobuf 体
写入 `FWD_IN` + 触发标记；grpcio 转发器读裸 protobuf，经
`ch.unary_unary('/command.CommandService/Execute')` 发给真 toolhost:9000，
把真 `CommandResponse` 写回 `FWD_OUT`。

两轮实测（fwd2.log）：
```
#1 in=45 body=40 head=0a1c69637562652e    -> rsp=16 head=0a04226f6b22120018002200
   = icube.common.commands.health -> CommandResponse{result="\"ok\"",code=0}
#2 in=69 body=64 head=0a3669637562652e    -> rsp=136 head=0a7c7b22636f6465223a302c
   = icube.common.commands.tooling.builtinSkillCapabilities -> {"code":0,...} 136B
```
harness 侧：`INFO ... toolhost_sync: desktop Toolhost process is ready response="ok"`。

## 4. 完整启动链（full1.log / fwd2.log）
```
runtime boot-config update applied version=1
boot-config initialized ... has_agent=true has_tea=true has_slardar=true
desktop dynamic config: authoritative remote config is ready
[GoalLoop] startup module gate resolved enabled=true
Catalog loaded ... global_skill_count=7 product_skill_count=16
sending negotiated Catalog sync schema_version=2 storage_scope="baseline"  (full1, cmd.json=capabilities)
[towel] IPC server bound service=ai-agent / accept loop started
server modules registered module_count=67 api_route_count=284 hook_count=11 tool_count=31
```

## 边界
1. health/builtinSkillCapabilities 是 harness **启动时自发的**两条 Execute；
   任意工具调用（listFolder/runCommand）需 harness 上层主动发起，本轮未触发，
   但转发机制对任意 Execute 命令通用（按命令名不区分）。
2. `sandbox trace stream receive failed` 在 GOAWAY 后仍出现 1 条 = 收尾伪影（已定论）。
3. cmd.json 必须是合法 `CommandResponse` protobuf（`0a <len> <inner-json>`），
   0 字节会导致 `buffer underflow`（已定论）。

## 复算
```bash
# toolhost
B=<TRAE_APP>/ai-agent
cd /tmp/th4 && setsid nohup env TOOLHOST_TRANSPORT=grpc TOOLHOST_PORT=19400 \
 TOOLHOST_BIND_HOST=127.0.0.1 TOOLHOST_LOG_DIR=/tmp/th4/log \
 ICUBE_APP_ROOT=<TRAE_ROOT> \
 ICUBE_USER_DATA_DIR=/tmp/th4/user ICUBE_MODULAR_DATA_DIR=/tmp/th4/mod \
 TOOLHOST_RUNTIME_MODE=local $B/bin/agent-tool-host > run.log 2>&1 &
# fwd
python3 /tmp/hst/fwd.py &
# probe
cd /tmp/hst && ./run_fwd.sh 20 fwd2
```
