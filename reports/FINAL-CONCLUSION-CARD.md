# Trae-CN / harness 逆向终版结论卡（2026-11-18）

> 30 轮实测的可一页速查版。完整证据见 `2026-11-16-harness-crate-surface.md`（§1–§43）、`OWNER_STATUS.md`（§1–§44）、研究卡 §5.8.1–§5.8.30。探针证据包见 `evidence/2026-11-18-probe-archive/`。

## 配套交付物（2026-11-19 补）

- **单文件 HTML 交互报告**：`trae-harness-final-report.html`（20 KB，12 节、零外部依赖，浏览器直接打开）——本文的可视化版，含折叠复现命令与四档总账。
- **可分享方法论文章**：`REVERSE-ENGINEERING-METHODOLOGY.md`（9 KB）——从本项目抽象出的六条可复用手法（strings/wire-type/FIELDS 数组/strace/双表/A-B 底物校验），不依赖读者熟悉本产品。
- **翻盘操作说明**：`RECOVERY-B-HOWTO.md`——三翻盘条件的获取→注入→验证步骤；文末「当前状态」节已标注三条件全部实测结案、勿重复劳动。

## 1. 二进制与体量

| 文件 | 大小 | 符号状态 | 关键事实 |
|---|---|---|---|
| `libharness.so` | 236 MB | release + 完整 Rust `file!()` 路径 | `.text=[0x3e59000,0xdb093bc)`；FDE 起点 301,818；所有 schema 用 `strings` 2 分钟拿到 |
| `agent-tool-host` | 98,546,296 B | stripped | FDE 92,899；4 端口服务；glibc 最高 2.28 |
| `trae-sandbox` | 24,463,640 B | with debug_info | symFUNC 6,460；bwrap 命名空间沙箱 |
| `bwrap`（trae 自带） | 179,400 B | — | **0.11.0 / GLIBC_2.28**（非旧记 0.9.0/2.38），ecs-hz 可跑 |
| `libai_agent.so` | 262 MB | — | `BB_IPC_*` 表的**请求/调用方**（`get_browser_iface` 去要）；填表方是 Electron 主进程 `trae-cn` 经 FFI 暴露（见 §34.5）。`.text=[0x6ca2000,0xf1b70dc)` |

## 2. IPC 协议链（进程内，不监听 TCP）

- harness **不监听 8080**；`listen_addr` 只是配置意图，入口走 towel/Aha 进程内 IPC + ZMQ。
- JSON-RPC 只有两个方法：`BootService.getBootConfig`、`DynamicConfigService.getConfigWhenPullDone`。
- 其余是 **gRPC over HTTP/2**：`/command.CommandService/{Execute,SubscribeExecutionEvents}`。
- Execute 一元；Subscribe 是服务端流（开空流即可，推事件非必需）。

## 3. 三张关键 protobuf 结构

```
CommandRequest:   1=command_id  2=args  3=binary  4=session_id(owner!)  [5/6/7 不存在]
CommandResponse:  1=result  2=binary  3=code(varint)  4=error_message  5=mime_type  6=binary_size(varint)
SandboxTraceEvent:1=session_id  2=request_id  3=execution_id  4=sandbox_impl_type  5=event_name  6=categories(map<string,string>)  7=metrics(map<string,double>)
```
- **定位手法**：给字段喂错误 wire type，prost 把字段名写进报错（如 `CommandRequest.session_id: invalid wire type: Varint (expected LengthDelimited)`）。
- `categories`/`metrics` 必须是 **map entry**（field + wire type 2，子消息 `{1:key, 2:value}`），喂裸 fixed64 → `invalid tag value: 0` → 解码失败 → harness 发 RST_STREAM。`recvFail == RST` 逐例相等。

## 4. BootConfig 全字段（21 顶层 + 嵌套）

- 顶层 21 键已全填、`ERR:None`；`BootUserInfo` 7 = account/token/refreshToken/expiredAt/refreshExpiredAt/userId/tokenReleaseAt；`BootUserAccount` 4 = saasBootConfig/scope/tenantId/tenant_id；`BootSaasConfig` 1 = apiHost。
- serde FIELDS 数组在 `.data.rel.ro`，**16 字节步长**（`[+0]=ptr` RELATIVE addend、`[+8]=len`）；字段名在 `.rodata` 连续拼接**无 NUL**，必须按 len 切片。
- 反直觉：`slardar.aid` 要数字 u32，`agent.appId` 要字符串；`tea*.appId`=u32 vs `ttnet.appId`=String；`ws` 必须单元素数组。
- 被接受样例：`evidence/.../hst/boot_ok.json`（1,844 B）。

## 5. 工具调用链（host 目标真执行）

```
icube.common.commands.health
icube.common.commands.tooling.{listFolder,readFile,readBinaryFile,fileSearch,contextfsGrep,
  commandExecution.{getSandboxAvailability,getEnvironment,start,poll,stop,writeStdin,listOwned}}
```
- owner = `session_id`（field4），**字符串前缀 + 进程内 registry** 隔离，不是 token/句柄。跨 owner poll/stop → `TOOL_EXECUTION_FAILED`。
- `start` required 链：requestId → command(type shell/argv) → target(type host/sandbox) → waitTimeoutMs → outputLimitBytes。
- `poll` required 四字段：executionId → maxOutputBytes → outputOffset → waitTimeoutMs。
- 真执行证据：shell `echo TOOLCALL_OK; id -u; pwd` → `TOOLCALL_OK\n1000\n/tmp/th4`，exitCode=0。
- `readBinaryFile`（参数 `filePath`）走 `binary`(field2 裸字节)/`mime_type`(field5)/`binary_size`(field6)，`result` 空；mime 恒 `application/octet-stream` 零嗅探；gRPC 上限 4 MiB，大文件需 `maxBytes` 分片。
- CommandResponse.code≠0 即失败；tool 未解析报 `TOOL_UNRESOLVED`。

## 6. 四端口协议面（agent-tool-host）

| 端口 | 协议 | 备注 |
|---|---|---|
| 9000 | gRPC `command.CommandService` | 主命令面；无 reflection |
| 9001 | HTTP/1 JSON configure | **非 gRPC**；`struct ConfigureRequest with 2`，body schema 统一吞错查不到；端口冲突用 `SPK_CONFIGURE_PORT=19001` |
| 9003 | MCP JSON-RPC | extensionId 注入位置查不到（8 头名/4 协议版本/5 params 变体全 -32602） |
| 19400 | volo Thrift TTHeader | **非 h2**；合法方法名 strings 只有技能资源噪声，查不到 |
| preview | — | env 真名 `PREVIEW_PROXY_PORT`/`PREVIEW_PROXY_PUBLIC_PORT`；日志 AalG 压缩无解码器 |

## 7. sandbox 执行（ecs-hz 端到端真跑通）

- 本机 apparmor 硬限（`apparmor_restrict_unprivileged_userns=1`，bwrap `uid map Permission denied`），到不了 sandbox 层。
- ecs-hz（root、无 apparmor、glibc 2.35）：传 `modules/sandbox/{trae-sandbox,bwrap,sbox.so,sbox_sdk.so}` + **`TRAE_SANDBOX_CLI_PATH=<trae-sandbox>`**（关键：不是裸 bwrap）→ 真执行。
- 证据：shell `echo SANDBOX_OK; id -u; hostname` → `SANDBOX_OK\n0\n<iZbp…>`、exitCode=0、`sandboxImplType=ns`、`outcome=completed`、`sandbox_impl.json={"impl":"ns"}`。
- 权限边界：**文件真隔离**（`readOnlyPaths:["/tmp"]` → `Read-only file system` 真拦）/**网络假隔离**（`networkDefault:"deny"` → curl HTTP=200，因 bwrap `--share-net`）。
- `execvp exec: No such file` 根因 = CLI 指错对象（该调 trae-sandbox 却调了 bwrap），非缺 helper。

## 8. 双表与宿主替身

- `BP_IPC_CLIENT;1.0`/`BP_IPC_SERVER;1.0` 经 `get_browser_iface` 注入；**SERVER 表 = CLIENT 表 `[1..31]` 左移一位**（`SERVER[k]==CLIENT[k+1]`），`SERVER[31]=1`。
- 回调查询 3 接口名：`BB_IPC_SERVER;1.0`/`BB_IPC_CLIENT;1.0`/`BB_AHANET_SERVER;1.0`（注意 `BB_` vs `BP_`、`AHANET_SERVER` vs `AHANET_CLIENT` 不同名）。
- `BP_Initialize` 把回调经 GOT 传入；回调 b 参数是 `i64 MIN` sentinel（长度在 c/d，别解引用）。
- 宿主替身 `probe_full.c`：Execute 收到后写 FWD_IN/TRIG，grpcio 转发器发 toolhost:9000，写真 CommandResponse 回 FWD_OUT → 完整启动链全绿（Catalog 7+16 skills、67 modules/31 tools、GoalLoop enabled）。

## 9. 判决边界（四档总账）

- **已闭合 16 项**：字段结构、双表、命令全链、四端口协议面、宿主替身、sandbox 真执行、文件权限真隔离等。
- **缺底物 6 项**：用户 turn 注入、agent loop 主动调用、9003 extensionId、19400 volo 方法名、AalG 明文、无 FDE 区起点。
- **环境边界 3 项**：真 Electron 登录态（死边界）、JWT 缺公钥（按缺凭据）、sandbox（已迁移解除）。
- **缺凭据 1 项**：JWT RS256 公钥。
- 主线无「还没查但能查」项；翻盘只在新底物出现时有意义。

**2026-11-21 口径更新（对齐 surface §47–§50 / OWNER §44–§51）**：上面四档数字是封存时点（16/6/3/1）的快照，之后有四处改判——① B2 真 Electron 登录态：已闭合（真 trae-cn 已登录 + XTest 桌面输入）；② 用户 turn 注入：手动 GUI+XTest 触发已坐实可用（agent loop 真跑通，`command-execution/*/execution.json` + `before/after-chat-turn-*` 双证据），仅「程序化消息体构造」仍属性价比低；③ JWT：从「缺凭据」改判「结构性死底物」（客户端无验签入口，补公钥无效）；④ 新增 create_agent_task schema 未抓到（Node 侧 ZMQ+TLS，两次抓取失败，环境边界）。最新总账见 OWNER_STATUS §44 / surface §50，以那两处为准。

## 10. 复现命令索引

| 用途 | 入口 |
|---|---|
| 21 键 BootConfig | `evidence/.../hst/boot_ok.json` + `probe_run.sh` |
| HPACK path 解码 | `probe_grpc{4,5}.c` 内嵌 Huffman 表 + `/tmp/hufftab.h` |
| wire-type 字段定位 | `probe_grpc11.c`（g_fld/g_pmode） |
| sandbox 真执行 | evidence 包 `ecs_hz/all_scripts_concat.txt` 中 run_ath2.sh + sbtest3/poll_sb |
| 权限边界 | 同上 sb_perm2.py |
| 宿主替身 | `work/harness-ffi/probe_full.c` + `hst/fwd.py` |
| 完整证据 | surface §1–§42 / OWNER §1–§43 / 研究卡 §5.8.1–§5.8.29 |

## 11. 核心方法论（可复用）

1. **wire-type 错法**：给 protobuf 字段喂错误 wire type，让报错吐出字段名。
2. **serde FIELDS 定位**：`.data.rel.ro` 按 16B 步长找 `[ptr,len]`，rodata 按 len 切片（无 NUL）。
3. **strace 判 ENOENT**：看谁用 argv 调了谁，区分「缺件」与「指错对象」。
4. **双表槽位**：dump interface 表逐槽判 section，发现表间左移关系。
5. **A/B 底物校验**：报差异前先验两组共用输入的大小/哈希，防坏底物伪迹。
6. **缺件 vs 指错对象 / 配置 accept vs 生效 / 读端 vs 写端** 三组区分是本项目反复踩坑的元教训。
