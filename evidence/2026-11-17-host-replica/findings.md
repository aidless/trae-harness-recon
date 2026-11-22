# 真宿主复刻（2026-11-17）

## 1. BP IPC 两张表的真实结构（决定性）

`BP_GetInterface` 返回的两张表**是同一个 32 槽结构、相差 8 字节的视图**：
`BP_IPC_CLIENT;1.0` → `t`；`BP_IPC_SERVER;1.0` → `t+8`。
实测地址（一次运行）：client=`0x…930ae0`、server=`0x…930ae8`。
逐槽比对：`CLIENT[i] == SERVER[i-1]`（i≥1），全部 31 项一致。

槽位内容（libharness.so 内偏移，dladdr 解析）：
| 槽 | 值 | 归属 | 语义 |
|---|---|---|---|
| CLIENT[0] | `.text+0xd5f3c40` | 仅 client | 3 参数 `(handle,data,len)` = **send**，探针已用它发 HTTP/2 帧 |
| CLIENT[1]/SERVER[0] | `.text+0xd5f0570` | 共享 | 2 参数 |
| CLIENT[2]/SERVER[1] | `.text+0xd5ef140` | 共享 | 4 参数 |
| CLIENT[3]/SERVER[2] | `.text+0xd5f2ff0` | 共享 | 2 参数 |
| CLIENT[4]/[5] | `0x2a1198a` + `6` | 共享 | `&str "handle"` |
| CLIENT[6]/[7] | `0x11602bc` + `4` | 共享 | `&str "data"` |
| CLIENT[8]/[9] | `0x11655f0` + `8` | 共享 | `&str "data_len"` |
| CLIENT[12]/[13] | `0x2a11fad` + `0x14` | 共享 | `&str "bp_client_on_message"` |
| CLIENT[14]/[15] | `0x2a117e1` + `0x12` | 共享 | `&str "byted_aha_ffi::ffi"` |
| CLIENT[22]/[23] | `0x2a117fa` + `0x53` | 共享 | aha-rpc 源码路径 |
| 其余 | `.data`/`.data.rel.ro` 指针与小整数 | 共享 | 状态与容器字段，非纯 vtable |

⇒ `probe_grpc15` 的做法（自有 `tbl[0..2]` 放 3 个 host 回调，`tbl[3..23]` 从 `g_srv` 拷共享字段）
**正好复刻了这张结构**；`CLIENT[0]` 是发送槽只在「harness 提供的 client 视图」成立，
host 提供的 `BB_IPC_CLIENT` 表 [0] 是 `on_connected`。两种视图不要混为一谈。

## 2. 端到端工具调用未能触发（有界负结果）

- 起了本地假云端 `http://127.0.0.1:18777`，把 `HARNESS_CLOUD_URL` 指过去，
  用 `probe_grpc15`（4 s）跑 1 轮：假云端收到 **0 个请求**（`cloud_req.log` 未创建）。
- 判读：agent loop 没有被任何输入驱动；仅 BootConfig/DynamicConfig/Catalog sync 是被动启动的。
  要触发真实工具调用，需先经 Aha IPC JSON-RPC 注入一条会话/对话请求，
  让 harness 调模型 → 产出 tool_call → 才轮到 gRPC Execute。
- 未做：JSON-RPC 注入层的报文格式（`towel` 的 `IpcRequest`/`PacketType{request,request_stream}`）。
