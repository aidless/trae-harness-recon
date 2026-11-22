# TRAE CN 1.107.1 解包树分析

**分析对象**：`<QUARANTINE>/work/trae/`（隔离区中的 TRAE CN 安装树）
**分析时间**：2026-11-13
**本轮授权**：用户 m00089「全做」中的第 ② 项（TRAE 解包树分析）
**性质**：静态清单与配置面分析。**不含动态流量观测**（那一层需要先在本机跑起来，本轮未做，见 §9 边界）

---

## 0. 目标身份（先钉住是哪个版本）

| 项 | 值 | 复算命令 |
|---|---|---|
| 树根 | `<QUARANTINE>/work/trae/` | — |
| 文件数 / 目录数 | **9,013 / 1,781** | `find . -type f \| wc -l`；`find . -type d \| wc -l` |
| 总字节 | **1,823,575,811 B（1.70 GiB）** | `du -sb .` |
| 产品名 | `Trae CN`（`applicationName=trae-cn`，`urlProtocol=trae-cn`） | `resources/app/product.json` |
| 版本 | **`1.107.1`**，`quality=stable` | 同上 |
| commit | `5d9926ed75dce7fa36dff87dbef5fb53e06b790a` | 同上 |
| 构建日期 | `2026-11-02T15:37:51.333Z` | 同上 |
| `traeVersionCode` | `20250325` | 同上 |
| 遥测开关 | `enableTelemetry: true` | 同上 |
| 主可执行 | `usr/share/trae-cn/trae-cn`，**202,947,800 B**，ELF x86-64 PIE | `ls -l`、`file` |
| 启动脚本 | `usr/share/trae-cn/bin/trae-cn`，2,093 B（包内原始 mtime `Apr 28 2026`） | `ls -l` |

`product.json` 本身 74,877 B / 81 个顶层 key。

---

## 1. 体量分布

| 子树 | 大小 |
|---|---|
| `usr/share/trae-cn/resources` | **1,448 MB**（其中 `resources/app` 1,448 MB） |
| `usr/share/trae-cn/trae-cn`（主二进制） | 194 MB |
| `usr/share/trae-cn/locales` | 44 MB |
| `usr/share/trae-cn/LICENSES.chromium.html` | 15 MB |
| `usr/share/trae-cn/libsscronet.so` | 10 MB |
| `usr/share/trae-cn/icudtl.dat` | 10 MB |
| `resources.pak` / `libGLESv2.so` | 各 7 MB |

判定：**这一棵树的价值不在 JS 层**，`resources/app` 里的原生产物（`modules/` 下五个 `.so` + 两个可执行）占了绝大部分，而 `resources/app/node_modules.asar` 只有 **28 B**（内容 `{"files":{}}`，空壳）。
> 上一轮记录里写过「含 `node_modules.asar` 所以值得拆」，**该判断不成立**，本轮实测它是个空 asar。

---

## 2. 端点矩阵：`product.json` 的 `bootConfig`

`bootConfig` 序列化后 14,473 B，是这个客户端最完整的一份服务地址表。按用途归类：

### 2.1 主 API

| key | 值 |
|---|---|
| `iCube` / `iCubeAgent` / `market.trae` / `cue` / `ckg` / `hub` | `https://api.trae.com.cn` |
| `account.trae` / `ug.trae` | `https://api.trae.cn` |
| `agent.trae` / `remote.trae` / `ckg.trae` / `cue.trae` / `hub.trae` | `https://trae-api-cn.mchost.guru` |
| `ws.trae` | `wss://trae-ws-cn.mchost.guru/custom_model` |
| `frontier` | `wss://frontier.zijieapi.com/ws/v2`（boe：`wss://frontier-boe.bytedance.net/ws/v2`） |
| `starling` | `https://starling.zijieapi.com` |

### 2.2 语音（火山引擎）

| 项 | 值 |
|---|---|
| `appId` | `4089030846` |
| `bigmodelResourceId` | `volc.bigasr.sauc.duration` |
| `bigmodelApiUrl` | `wss://openspeech.bytedance.com/api/v3/sauc/bigmodel` |
| `smallmodelApiUrl` | `wss://openspeech.bytedance.com/api/v2/asr` |

### 2.3 遥测三套并存

| 引擎 | appId / bid | 上报域名 |
|---|---|---|
| `tea` | `{TRAE:711126, SOLO:932204}`；`libraDomain` 走 AB 实验 | `https://mcs.zijieapi.com`、`https://abtestvm.bytedance.com` |
| `slardar` | `bid={TRAE:"trae_cn", SOLO:"solo_pc"}` | `https://mon.zijieapi.com` |
| `slardarPC` | `aid={TRAE:787976, SOLO:931506}` | `https://pc-mon.zijieapi.com` |

三套是**并列上报**，不是主备关系（各自的 appId/aid 都不同，产物落在不同统计口径里）。

#### 2.3.1 主进程侧遥测事件名（`out/main.js` 字符串实测，2026-11-13 补）

按 `name:"<slug>",categories:` 抽出的全部 12 个 slug：

```
disk_cleanup_do_delete              exthost_process_cleanup
render_cpu_auto_profile_collect_strategy
trae_observability                  trae_remote_client_connection
trae_remote_client_disconnected     trae_resource_diagnosis_cooldown
trae_resource_diagnosis_finish      trae_resource_diagnosis_trigger
trae_resource_pressure_detected     trae_resource_pressure_top_processes
trae_rgfd_process_abnormal          utilityprocesscrash
```

全部是**进程健康 / 资源诊断 / 远程连接**这一类。`trae_observability` 是唯一带业务上下文的一个，其 payload 字段实测为：

- `FileReadTooLarge` → `categories:{type, from}, metrics:{size}`
- `SearchTooSlow` → `categories:{type, subType, queryType}, metrics:{cost}`
- `RpcCommandTrace` / `RpcSlow` → `categories:{type, action, reason, rpcMethod, commandId?, side, direction}, metrics:{payloadSize}`

⇒ **形状是「大小 + 方法名 + 方向」，没有内容本体**。`payloadSize` 是字节数，不是 payload。

同文件内 `sendEvent({name:…})` 只出现 3 次（`exthost_process_cleanup`），其余走 `.event({...})` 或 `report()`。

**边界（必须写清）**：这是在**主进程** `main.js` 里按字面量抽取的，只能说明「主进程这一层的 slardar 事件不带内容字段」。`sessionId`(224)、`userId`(176)、`deviceId`(51)、`machineId`(39)、`filePath`(31)、`prompt`(33)、`workspacePath`(17) 这些标识符**确实出现在同一份文件里**，但「标识符存在」≠「进入遥测 payload」——要对上必须逐条追调用点，本轮没做。渲染进程与各扩展的 `dist/` 也未扫。

#### 2.3.2 每个事件都带的公共参数（`commonParams`，调用点对账）

`out/main.js` 里 `jfe = class z5e extends le` 是上报服务的真实现（`Fb = new cY` 那个是 no-op 基类，`collectTeaEvent(t,e){}` 全空）。它的 setter：

```js
set commonParams(e){
  this.h = e,
  this.streamlinedCommonParams = {
    ...Afe(this.h, Bfe),                              // 白名单里的键 → 平铺字段
    extra: JSON.stringify(aXe(this.commonParams, Ufe)) // 其余全部 → 一个 JSON 字符串
  }
}
```

两张名单：

- `Bfe`（21 项，平铺上报）：`is_special_uuid`、`build_time`、`user_id`、`icube_uid`、`cpu_brand`、`cpu_family`、`cpu_model`、`cpu_speed`、`cpu_stepping`、`cpu_vendor`、`device_manufacturer`、`device_model`、`platform`、`memory`、`os_build`、`os_release`、`icube_main_uid`、`window_id`、`window_type`、`workspace_id`、`language`
- `Ufe`（7 项，从 `extra` 里剔除）：`cpu_brand`、`cpu_family`、`cpu_speed`、`device_manufacturer`、`device_model`、`memory`、`language`

**关键机制**：`extra` 是「commonParams 减去这 7 个」后的**全量 JSON**。也就是说不在 `Ufe` 里的任何字段都会进 `extra`——白名单只管「哪些额外平铺一份」，不管「哪些不许出去」。

`commonParams` 的实际构造（同一处赋值语句，完整键清单）：

```
icube_uid / user_id / biz_user_id / user_is_login / user_unique_id /
device_id / local_device_id / is_special_uuid / machine_id /
arch / system / scope / tenant_id / tenant_name / organization /
build_version / vscode_version / tenant / region / aiRegion / quality / build_time /
icube_main_uid / window_id / window_type / workspace_id / app_version /
os_name / os_version / os_release / platform("electron") / device_model / device_manufacturer
```

其中 `user_id` 与 `icube_uid` 同值（`T = userInfo?.userId || "0"`）；`is_special_uuid = (user_unique_id === local_device_id)`；`scope = Ffe(userInfo)` 是把 `account.loginScope` 归一化（`trae` → `marscode`，缺省 `unknown`）。

**结论（可引用）**：每个上报事件自动携带 **30 个左右的身份/设备/租户/窗口标识**，含 `user_id`、`device_id`、`machine_id`、`icube_uid`、`tenant_id`、`organization`、`workspace_id`。**`commonParams` 里没有文件路径、没有提示词、没有代码内容**——这与我上一节对 `trae_observability` 事件体的观察一致（那里只有 `size`/`payloadSize`/`rpcMethod`）。

**`workspace_id` 是什么**：不是路径。`trae.workspaceId` 是写进工作区 `.code-workspace` 文件的本地标识（代码里有 `trae.workspaceIdMigration.version`），由 `jm(path, id)` 生成。它本身不含路径信息，但**是「同一工作区」的稳定关联键**——跨会话、跨窗口可以把遥测归并到同一个工作区实体。这是「匿名但可链接」的典型形态：不知道你打开了哪个目录，但知道你这两天的所有事件来自同一个工作区。

### 2.4 CDN 与连通性探测

| 项 | 值 |
|---|---|
| CN CDN | `https://lf-cdn.trae.com.cn/obj/trae-com-cn` |
| SG / US CDN | `https://lf-cdn.trae.ai/obj/trae-ai-sg`、`…/trae-ai-us` |
| USTTP | `https://lf-static.traecdn.us/obj/trae-ai-tx` |
| 私有 | `https://cdn-tos.bytedance.net` |
| `internalCheckList` | `https://icube-api.bytedance.net/trae/ping`、`https://icube-api-sg.tiktok-row.net/trae/ping` |
| `cdnCheckList` | `grow-normal.trae.ai`、`api.trae.com.cn` |

### 2.5 企业覆盖层（`__iCube_app_tenant_overrides.bytedance.hubConfig`）

`appId={TRAE:1030603, SOLO:1017094}`、`fpId={TRAE:1458, SOLO:1458}`、`serviceId=33555715`、
`appKey={TRAE:"aa5ac4bc58edd98b3da74c30e040d3b1", SOLO:"2eb730eefff567bc66454d914f83b9dc"}`。

> 这两把 appKey 是**明文写在安装包里的客户端标识**，按厂商设计属公开标识而非用户凭据；引用时不要说成「泄露的密钥」。

### 2.6 域名豁免与链接保护

`account.bypassHosts`：`byted.org`、`bytedance.net`、`bytedance.com`、`tiktok-row.org`、`bytednsdoc.com`、`byteimg.com`、`.trae.com.cn`、`.trae.cn`。
`linkProtectionTrustedDomains`：`*.twitter.com`、`*.larkoffice.com`、`*.juejin.cn`、`*.trae.ai`、`*.trae.com.cn`、`*.trae.cn`、`*.byted.org`、`*.bytedance.net`、`*.bytedance.com`、`*.tiktok-row.org`、`*.bytednsdoc.com`、`*.byteimg.com`、`*.marscode.cn`、`*.marscode.com`、`*.vercel.com`、`*.supabase.com`、`*.mcdemo.show`。

`mcpConfig` 为 **null**（没有内置 MCP 配置；实际 MCP 由云端按会话下发，见 §6.3）。

---

## 3. 原生产物：五个 `.so` + 两个可执行

路径基准 `usr/share/trae-cn/resources/app/modules/`：

| 文件 | 字节 | 读法 |
|---|---|---|
| `ai-agent/libai_agent.so` | **262,358,696** | agent 主体（Rust） |
| `ai-agent/libharness.so` | **236,737,856** | harness：LLM 协议适配 + MCP 客户端 |
| `ai-agent/libtoolhost.so` | **96,054,848** | 工具宿主 |
| `ai-agent/bin/agent-tool-host` | **98,546,296** | 工具宿主可执行 |
| `ckg/binary/libckg.so` | 47,330,760 | 代码知识图谱服务 |
| `ai-agent/libsscronet.so` | 10,468,520 | 网络栈（cronet 变体） |
| `sandbox/trae-sandbox` | 24,463,640 | 沙箱执行器 |
| `sandbox/sbox_sdk.so` | 3,434,720 | 沙箱 SDK |
| `ai-agent/bin/ctx-cli` | 2,989,008 | 上下文 CLI |
| `sandbox/crashpad_handler` | 2,944,040 | 崩溃上报 |
| `sandbox/sbox.so` | 946,552 | 沙箱运行库 |
| `sandbox/bwrap` | 179,400 | **bubblewrap 0.11.0** |

### 3.1 `libharness.so` 确实含 MCP 与 LLM 协议层（字符串实测）

| 探针 | 命中数 |
|---|---|
| `tools/call` | 1 |
| `jsonrpc` | 14 |
| `mcp__` | 2 |
| `tool_use` | 33 |
| `function_call` | 20 |
| `anthropic` | 3 |
| `openai` | 4 |
| `tools/list` | 0 |
| `streamable` | 0 |

上下文片段（多字段名被 `serde` 平铺在一起，是 Rust 序列化代码的特征）：

- `…mcp__is_locked force_locked[?]event harness/types/core/src/products/path_ext…` ⇒ 有「MCP 锁定 / 强制锁定」这样的产品位。
- `…defaultresources/read tools/call parameters script_path plugin_source_path plugin_marketplace_name enabled_folders…` ⇒ MCP 资源读取与工具调用同层，且带插件市场来源字段。
- `…struct Notification with 4 elements jsonrpc struct ContextUsage with 3 elements…` ⇒ `struct X with N elements` 是 serde 反序列化错误文案，可用来反推结构规模。
- `…finish_reason stats SseErrorData error JsonRpcMessage jsonrpc id SseDeltaParams seq event…` ⇒ 流式（SSE）增量与错误结构齐全。
- `…request completed browser bridge response timed out jsonrpc method params SupportVersion2.0 preview.issue Preview…` ⇒ 存在 **browser bridge**（浏览器桥）通道，且有超时语义。

### 3.2 两个 `.so` 里嵌的是同一张 endpoint 表（实测计数完全一致）

对 `libai_agent.so` 与 `libtoolhost.so` 各抽 `https?://…` 再按 byted/trae/zijie 过滤，**前 8 名的计数逐项相同**：

| host | libai_agent.so | libtoolhost.so |
|---|---|---|
| `api-bytedoc-bdsgdt.byted.org` | 16 | 16 |
| `api-bytedoc-sg.tiktok-row.net` | 15 | 15 |
| `bnpm.byted.org` | 11 | 11 |
| `docs.trae.cn` | 9 | 9 |
| `code.byted.org` | 8 | 8 |
| `bits.bytedance.net` | 7 | 7 |
| `api-bytedoc-ova-bdo.tiktok-us.org` | 7 | 7 |
| `api-bytedoc-useast2a.tiktok-eu.net` | 6 | 6 |

⇒ 两个 `.so` **各自静态链接了同一张 endpoint crate**（不是主进程/工具宿主的功能分层，而是同一个基础 crate 被各链一份）。这也是它们各自近 100–260 MB 的原因之一。

这张表的内容是**多区域内测端点矩阵**：`api-bytedoc-{cn-east, cn-north6, zg, ie, ie2, id1a, id2a, my4a, sg, no1a, eu, de, useast2a, useast11a, useast14a, ova-bdo, ova2-bdo, maliva, pinnacle, bdsgdt}` 加上 `cloud.bytedance.net` / `cloud.tiktok-row.net` / `cloud-tos-cn.bytedance.net` / `cloud-boe.bytedance.net` 等。

### 3.3 沙箱走 bubblewrap，不是自研 seccomp

`sandbox/trae-sandbox` 里 `bwrap` 出现 **15** 次、`unshare` 1 次，而 `seccomp` / `landlock` / `no-new-privs` / `ptrace` / `clone3` **均 0 次**；同目录直接带了一个 `bwrap` 可执行（`--version` → `bubblewrap 0.11.0`）。
⇒ 判定：沙箱是 **bubblewrap 进程级隔离**，不是自研 syscall 过滤器。这条会影响「沙箱能挡住什么」的表述口径——bwrap 挡的是挂载/命名空间可见性，不是系统调用白名单。

### 3.4 导出符号面：三个模块共用同一套插件 ABI（`readelf --dyn-syms` 实测）

不做函数级反汇编也能拿到的一层判据——**动态符号表的导出面**：

| 模块 | 导出符号（去掉 `v8__*` / `rusty_v8*` / `_*` 之后） |
|---|---|
| `libharness.so` | `ai_agent_ipc_{init,connect,disconnect,recv}`、`BP_{Initialize,GetInterface,Shutdown}`、`bz_internal_error` |
| `libai_agent.so` | 同上 8 个 + `crc_fast_*`（7 个校验和函数） |
| `libtoolhost.so` | **只有** `BP_{Initialize,GetInterface,Shutdown}`、`bz_internal_error` |
| `libckg.so` | `BP_*` 三件套 + 大量 C 风格符号：`array_*`、`bitmap_*`、`aes_desc`、**`authorizerTrampoline`** |

三条结论：

1. **同一套插件 ABI**：所有模块都只导出 `BP_Initialize` / `BP_GetInterface` / `BP_Shutdown`。外部拿不到任何内部函数，只能通过 `GetInterface` 返回的接口表调用。这解释了为什么 `libtoolhost.so` 有 96 MB 却**只导出 4 个符号**——逻辑全在内部。
2. **`libharness.so` 内嵌 V8 + inspector**：`readelf -D --dyn-syms` 里有成排的 `v8__ValueSerialize` / `v8__ValueDeserialize` / `v8_inspector__V8*`，以及 `rusty_v8_RustObj*`。配合 `ai_agent_ipc_*` 四个函数 ⇒ 它是「**V8 运行时 + IPC 服务端**」，即为 agent 执行 JS 工具的那一层。这也解释了 236 MB 的体积。
3. **`libckg.so` 内嵌 SQLite**：字符串面 `sqlite3_prepare`×8、`sqlite3_exec`×2、`PRAGMA`×57、`CREATE TABLE`×35、`authorizer`×6，符号面有 `authorizerTrampoline`（SQLite 的 authorizer 回调）与 `aes_desc`。⇒ 代码知识图谱落在**本地 SQLite 库**里（与 §7.1 的 `DB_PATH=$HOME/.icube/ai-chat/database.db` 吻合），且带 AES 表与授权回调。

**边界**：这是符号表与字符串层，**没有**函数级反汇编——拿不到「`BP_GetInterface` 返回的接口表有哪些方法」这一层，也拿不到 IPC 消息格式。要往下走必须上 Ghidra（`work/engines/ghidra-dist/ghidra_12.1.3_PUBLIC` 已配好）跑 `libharness.so`（236 MB，单次分析以小时计），本机不适合，需按纪律上云。

---

## 4. 108 个内嵌扩展：publisher 分布与 byted 系命令面

`resources/app/extensions` 下 **109 个目录、108 个 `package.json`**（1 个无 manifest）。

publisher 分布：

| publisher | 数量 |
|---|---|
| `vscode` | 90 |
| `byted-icube` | 7 |
| `cloudide` | 4 |
| `ms-vscode` | 3 |
| `trae` / `byted-solo` / `git-ai` / `icube` | 各 1 |

byted / cloudide 系 13 个：

| 扩展 | 版本 | 激活事件 | 命令数 | main |
|---|---|---|---|---|
| `byted-icube.integrations-extended` | 0.0.4 | **0** | **17** | `./dist/extension.js` |
| `byted-icube.python-enhance` | 0.5.10 | 11 | 1 | `./out/client/extension` |
| `byted-icube.node-helper` | 0.2.17 | 16 | 2 | `./dist/main.js` |
| `byted-icube.java-helper` | 0.4.21 | 4 | 1 | `./dist/main.js` |
| `byted-icube.go-enhance` | 0.4.26 | 4 | 7 | `./dist/goMain.js` |
| `byted-icube.icube-go-coding-experience-helper` | 0.1.8 | 1 | 3 | `./dist/extension.js` |
| `byted-icube.trae-tob-git-ai-vscode` | 0.0.1 | 3 | 5 | `./out/extension.js` |
| `byted-solo.builtin-mcp` | 0.0.1 | 9 | 18 | `./dist/extension.js` |
| `cloudide.icube-im-bridge` | 0.0.1 | 1 | **35** | `./dist/extension.js` |
| `cloudide.icube-remote-ssh` | 0.0.16 | 33 | 30 | `./out/extension.js` |
| `cloudide.icube-devtool-ports` | 0.0.124 | 1 | 2 | `./dist/extension.js` |
| `cloudide.dsl-agent-logs` | 0.0.1 | 1 | 12 | `./dist/extension.js` |
| `theme-icube` | 1.0.0 | 0 | 0 | — |

### 4.1 `integrations-extended`：agent 能直接操作云数据库与支付服务

`activationEvents = []`（不随启动激活），但贡献 17 条命令，全部是**外部服务操作面**：

- Supabase：`listProjects`、`getProject`、`pauseProject`、`restoreProject`、**`applyMigration`**、`listMigrations`、**`listTables`**
- LLM 配置：`getConfig`、`setConfig`、`checkConfig`、`deleteConfig`
- Stripe：`checkConfig`、`getAllPrices`
- Figma：`icube.figma.transform`
- Lark CLI：`install`、`checkUpdate`、`getCliStatus`

> 这组命令意味着：一旦 agent 被授权调用这些命令，它就能对**用户自己的 Supabase 项目执行迁移、读表结构**，并读取 Stripe 价格表。属于「能力面」而非「漏洞」，但在威胁建模时这是必须写进去的一条（能力边界 ≠ 权限边界）。

**2026-11-13 补：`dist/extension.js`（9,153,196 B）的实现级复核**

`applyMigration` 的真实调用链（`extension.js` 内字符串实测）：

```js
// 1) 取凭据：不是从扩展自己的配置读，而是问宿主要
async getPlatform(){ let H = await TEf.commands.executeCommand(SAe);
                     if(!H) throw new Bg("accessToken is required", 400001);
                     return bWH({accessToken:H, logger:this.logger}) }
// 2) 直接打 Management API，body.query 原样透传
async applyMigration(L,n){ let {name:u, query:E} = Hyf.parse(n),
  I = await t.POST("/v1/projects/{ref}/database/migrations",
                   {params:{path:{ref:L}}, body:{name:u, query:E}}); ... }
```

⇒ **工具参数里的 `query` 原样进 `POST /v1/projects/{ref}/database/migrations`**。Supabase 这条端点执行的是任意 SQL，所以「agent 调一次 `applyMigration`」= 「对用户 Supabase 项目执行一条任意 SQL」，可读全表、可 DDL。

**accessToken 不在扩展里**：`executeCommand(SAe)` 从宿主取（TRAE 主进程/登录态托管）。扩展自己不落盘凭据，这条是正面读数——但同时也说明**凭据的可见范围由宿主决定，扩展只借用**。

**顺带排掉一个误判**：`child_process` 出现 13 次看起来像「执行任意命令」，逐条看下来是（a）bundler 的 builtin 模块版本表（`"node:child_process":[">= 14.18 && < 15", ...]`）与（b）`require("child_process").execSync("ldd --version")` —— **用来判断 libc 是 glibc 还是 musl**，好决定加载 `skia.linux-x64-gnu.node` 还是 `skia.linux-x64-musl.node`。**不是命令执行通道**。

`dist/bundled/` 里只有一个 30 MB 的 `node-v24.14.0-linux-x64.tar.xz` —— 扩展自带一个 Node 24.14.0 运行时（应为 Lark CLI / Supabase CLI 之类准备），会在用户机器上落一份独立 node。

### 4.2 `cloudide.icube-im-bridge`：agent 可被 IM 驱动

35 条命令，双 IM 并置：

- 飞书（14 条）：`login`、`stop`、`reply`、`push`、`unbind`、`streamStart`、`streamUpdate`、`streamEnd`、`uploadFile`、`checkBound`、`pause`、`resume`、`interaction`、`getEvents`
- 微信（10 条）：`login`、`stop`、`reply`、`push`、`unbind`、`pause`、`resume`、`checkBound`、`interaction`、`getEvents`
- 会话绑定（6 条）：`feishu.sessionBind.{login,confirm,cancel,unbind}`、`getSessionBotBinding`、`listSessionBotBindings`、`resolveSessionByAppId`、`getWorkspaceBot`
- 开关：`setEnabled`、`getEnabled`

⇒ 存在「IM 消息 ⇄ agent 会话」的双向通道（含 `streamStart/Update/End` 流式回写与 `uploadFile` 文件上传）。

### 4.3 `trae-tob-git-ai-vscode`：ToB 版的 checkpoint 入口

`tob-git-ai.setRuntimeEnabled`、**`executeTraeCheckpoint`**、`tob-git-ai.checkpointCueInlineCompletion`、`showDaemonLog`、`showDaemonLogDebug`。

配合 `modules/ai-agent/checkpoint.sh`（302 B）里那段自问自答提示词：

> `echo "自问自答：当前我的上下文里还有没有 RFC 全文（完整原版，而不是压缩摘要、截断等）？如果没有，请重新阅读原 RFC。并且下次调用任意工具（如 Grep、LS、Write 等）之前，都需要重新执行这个脚本 ./checkpoint.sh。"`

⇒ checkpoint 在产品里是**上下文保真闸**的设计位（防止 agent 拿摘要冒充全文），不是版本控制快照。

---

## 5. `byted-solo.builtin-mcp`（v0.0.1）：computer use 能力面

依赖 `node_modules/@byted-solo/computer-use-mcp` **v0.81.3**。`dist/` 主要件：`chunk-QBDFQCII.js` 2,394,550 B、`chunk-OFAO6PAG.js` 116,126 B、`record-replay-runtime.js` 74,694 B、`windows-Z6VVYNOG.js` 41,727 B、`mac-UX2R2XBG.js` 26,648 B、`linux-RQC5TI5Z.js` 10,706 B。

### 5.1 22 个 MCP 工具

`batch`、`check_permissions`、`click`、`clipboard`、`drag`、`get_app_state`、`get_value`、`grounding`、`launch_app`、`list_apps`、`menu`、`open_app`、`perform_action`、`press_key`、`request_permissions_gui`、`resolve_recorded_step`、`screenshot`、`scroll`、`select_text`、`set_value`、`type_text`、`verify_recorded_step`

亮点：`grounding`（元素定位）、`resolve_recorded_step` / `verify_recorded_step`（录像回放逐步核验）、`request_permissions_gui`（弹系统权限窗）。

### 5.2 四条 deny 策略（`ComputerUseSafetyPolicy`）

| ruleId | 语义 |
|---|---|
| `windows_untargeted_clipboard_paste` | "Computer Use is not allowed to paste into the Windows foreground app because the target application cannot be verified." |
| `windows_terminal_identity` | label "terminal application"，`matchWindowsRule` |
| `windows_system_key` | "…not allowed to send the Windows system key because it can open global command entry points."（`forbiddenWindowsKeyViolation`） |
| `macos_locked_use_protected_path` | label "Locked Use security component"；按 `appId` 查 `macos_password_manager_bundle_id` / `macos_terminal_bundle_id` / `macos_system_security_bundle_id`，受保护路径含 `/library/security/securityagentplugins/` |

终端 exe 名单：`powershell`、`cmd.exe`、`wt.exe`、`WindowsTerminal`、`conhost`、`mintty`、`bash.exe`、`wsl.exe`。

> 口径提醒：这四条是**产品自带策略**（在 Windows/macOS 上限制自身），**不是安全边界**。它们只约束「computer use 这一个工具」，其他工具（如 `integrations-extended` 的 Supabase 命令）完全不受它管。

### 5.3 Linux 后端靠外部命令

`linux-RQC5TI5Z.js` 调用的外部程序：`xdotool`、`xclip`、`scrot`、`wmctrl`、`import`（ImageMagick）、`xrandr`、`tesseract`。
动作名：`getactivewindow`、`getwindowfocus`、`getwindowgeometry`、`getwindowname`、`getwindowpid`、`windowactivate`、`windowclose`、`windowminimize`、`windowmove`、`windowsize`、`mousedown`、`mouseup`、`mousemove`、`clipboard`、`exec`、`kill`、`type`、`sleep`。

⇒ Linux 上它是 **X11 命令拼装器**，能力上限等于这些工具的能力上限；`exec` / `kill` 两个动作名说明它不限于 UI 操作。

---

## 6. 本地落地：`~/.trae-cn`（1.6 GB）

| 子目录 | 体量 | 文件数 | 内容判定 |
|---|---|---|---|
| `assistant` | **1.4 GB** | **54,283** | 会话与快照主体 |
| `skills` | 71 MB | 826 | 77 个市场技能落地 |
| `mcps` | 3.3 MB | 748 | 按会话下发的 MCP 工具定义 |
| `memory` | 2.3 MB | 267 | 192 个 `.jsonl` + 74 个 `.md` |
| `builtin_skills` | 984 KB | 24 | 5 项：`_shared`、`TRAE-code-review`、`TRAE-debugger`、`TRAE-generate-mini-app`、`TRAE-security-review` |
| `permission` | 8 KB | 1 | 权限决策记录 |
| `toolhost` / `plugin-data` | 8 KB / 16 KB | 0 / 0 | 空 |
| `trae-jwt-token` | **917 B** | — | 登录令牌（明文文件） |
| `skill-config.json` | 9,216 B | — | `disabledSkills`（空）、`managedSkills`（77 项**全部** `marketplace`）、`deletedSkills` 等 |
| `installed-plugins.json` | 11,862 B | — | 3 个 marketplace，`trae-remote-official` 首页 5 个插件 |
| `argv.json` / `plugin-config.json` | 312 / 96 B | — | 启动参数与插件开关 |

### 6.1 `trae-jwt-token` 是明文文件

917 B 的裸文件，无加密包装。**任何以该用户身份运行的同机进程都能读**。这条要写进报告：不是漏洞（同用户本来就是同一信任域），但「凭据落在无保护文件」这件事在做多用户/共享机器评估时是硬事实。

### 6.2 `skills` 77 项的内容分布

按功能分四组（全部来自 marketplace，非内置）：

- **云服务与支付**：`alipay-payment-integration`、`douyinpay-payment-integration`、`byted-bp-cdn-pagesdeploy`、`byted-mediakit-shared`、`redis-development`、`notion-cli`
- **本地能力探针**：`local-computer-use`、`local-ocr-npu`、`local-vram`、`local-asr`、`local-tts`、`local-txt2img`、`local-img2img`、`local-mineru`、`local-screenshot-qa`、`local-realtime-translator`、`free-compute-probe`
- **内容生产**：`douyin-interact-creation`、`douyin-interactive-content-publish`、`hyperframes*`（10 个）、`slides`、`report-generator-skill`、`chart-visualization`、`canvas-design`、`doc-page`、`ppt-page`
- **工程与评审**：`frontend-skill`、`react-best-practices`、`react-native-skills`、`webapp-testing`、`web-artifacts-builder`、`security-best-practices`、`tmlr-red-team-review`、`spec-to-implementation`、`git-commit`、`hook-analyzer-skill`、`mcp-builder`、`electron`、`figma`
- 另有一个中文名技能：`天眼一下`

### 6.3 MCP 是按会话下发，不是本地配置

`~/.trae-cn/mcps/<session_id>/<profile>/mcp_plugin_<name>_<name>/` 结构，profile 见过 `browser_use`、`solo_agent`、`solo_coder`、`search`；server 见过 `chrome-devtools`（9 个会话）、`github`（9 个会话）。每个工具一个 json（`type_text.json`、`take_snapshot.json`、`upload_file.json`、`update_pull_request.json` 等），每目录一个 `SERVER_METADATA.json`（内容只有 `server_name`）。

⇒ 与 `product.json` 的 `mcpConfig: null` 互相印证：**MCP 定义来自云端控制面，按会话×场景下发**，本地没有静态 MCP 配置可查。

---

## 7. `ckg` 与 `sandbox` 两个模块的配置面

### 7.1 `ckg`（代码知识图谱）

`meta.json`：

```json
{"name":"ckg","version":"1.0.0","entry":"start.sh","entry_windows":"start.bat",
 "connections":[{"socket":{"port":50000}}],"env":{"LD_LIBRARY_PATH":"./binary"}}
```

`binary/` 内：`libckg.so`（47,330,760 B）+ `libzmq.so.5` + `libsodium.so.18` + `libpgm-5.2.so.0` + `libgcc_s.so.1` + `libstdc++.so.6`，另有 `libckg.so.asc`（GPG 签名）。

`start.sh` 暴露的运行环境变量：`AI_NATIVE_ENV=desktop`、`CLOUDIDE_TENANT_NAME=cn`、`ICUBE_MODULAR_DATA_DIR=$HOME/.icube`、`DB_PATH=$ICUBE_MODULAR_DATA_DIR/ai-chat/database.db`、`FILE_BASE_DIR=$ICUBE_MODULAR_DATA_DIR/ai-chat/snapshot`、`CKG_APP_ID=6eefa01c-1036-4c7e-9ca5-d891f63bfcd8`。

⇒ 代码索引走**本地 ZMQ（端口 50000）+ 本地 SQLite**，数据落在 `~/.icube/ai-chat/`。
**实测本机 `~/.icube` 不存在**（`ls: cannot access '<HOME>/.icube'`）⇒ 该用户从未触发过 ckg 索引构建，或它在别的路径（本轮未定位到）。

### 7.2 `sandbox`

`sbox.so`（946,552 B）、`sbox_sdk.so`（3,434,720 B）、`trae-sandbox`（24,463,640 B）、`crashpad_handler`、`bwrap`（bubblewrap 0.11.0）。`sbox.so` 与 `sbox_sdk.so` 各带一个 `.asc` 签名。

---

## 8. 与既有结论的关系

1. **对「客户端外传」这一类判断的价值**：`product.json` 给出的是**设计上的地址全集**（三套遥测 + 语音 + CDN + 多区域内测矩阵），但「设计上有」≠「运行时发了」。百度网盘那五轮已经证明这两件事必须分开（`jnmq` 端点根本不在安装包里，是上游 SDK 拼的）。**TRAE 还没做运行时观测，所以本报告不产出任何「外传了什么」的结论。**
2. **对能力面评估的价值**：`integrations-extended`（Supabase/Stripe/LLM 配置）+ `icube-im-bridge`（飞书/微信双向）+ `computer-use-mcp`（22 工具含 `exec`/`kill`）三者合起来，是这台客户端「agent 能做什么」的完整清单。做 agent 权限审计时应当以这份清单为底物，而不是以产品宣传页为底物。
3. **对沙箱口径的价值**：bwrap 决定了「沙箱里看得见什么」，「沙箱里能调什么 syscall」不在 bwrap 的管辖内。任何「TRAE 沙箱能挡住 X」的表述都要先回到这一条。

---

## 9. 边界（本轮没做、也不能由本轮证据推出的）

1. **没有运行时流量证据**。§2 的地址表是**静态配置**；实际哪些域名被访问、频率、载荷，本轮没有观测。
2. ~~**没有符号级逆向**~~ **2026-11-13 已补动态符号表层，见 §3.4**：`readelf --dyn-syms` 拿到三个模块的导出面（同用 `BP_{Initialize,GetInterface,Shutdown}` 插件 ABI；`libharness.so` 内嵌 V8+inspector；`libckg.so` 内嵌 SQLite）。**仍没有**函数级反汇编：`BP_GetInterface` 返回的接口表内容、IPC 消息格式、`ai_agent_ipc_recv` 的数据结构都未还原。Ghidra 12.1.3 已配好但 236 MB 的 `.so` 单次分析以小时计，本机不宜，需上云。
3. **`agent-tool-host`（98 MB）与 `trae-sandbox`（24 MB）的内部机制未拆**，只确认了后者用 bwrap。
4. **108 个扩展只扫了 manifest**，没有读 `dist/` 里的实现（除 `builtin-mcp` 之外）。
5. ~~**遥测事件名未抽取**~~ **2026-11-13 已补主进程侧，见 §2.3.1 + §2.3.2**：12 个 slug 全是进程/资源/远程连接类；`trae_observability` 的 payload 只有 `size`/`payloadSize`/`rpcMethod`/`side`/`direction`/`commandId`；`commonParams` 有 30 个左右身份/设备/租户/窗口标识（含 `user_id`/`device_id`/`machine_id`/`tenant_id`/`workspace_id`），**但没有文件路径、没有提示词、没有代码内容**，且 `extra` 是「减 7 项后的全量 JSON」而非白名单。仍缺：渲染进程与各扩展 `dist/` 的埋点；`filePath`(31)/`prompt`(33) 这些标识符虽在 main.js 里出现，但与 payload 的**逐条调用点对账**还没做完（只有「出现过」，没有「传进去了」）。
6. **`~/.icube` 不存在**，`ckg` 的实际数据位置未定位；如果后续要用「本地知识库被上传」这类判断，必须先解决这一条。
7. **`trae-jwt-token` 未解码**（只记录存在与大小），未判断其 scope 与有效期。

---

## 10. 复算命令（全部只读）

```bash
R=<QUARANTINE>/work/trae
find $R -type f | wc -l                                  # 9013
find $R -type d | wc -l                                  # 1781
du -sb $R                                                # 1823575811
du -sm $R/usr/share/trae-cn/resources/*                  # app 1448
python3 -c "import json;d=json.load(open('$R/usr/share/trae-cn/resources/app/product.json'));print(d['version'],d['commit'])"
ls -l $R/usr/share/trae-cn/resources/app/modules/ai-agent/*.so
ls -l $R/usr/share/trae-cn/resources/app/modules/sandbox/
$R/usr/share/trae-cn/resources/app/modules/sandbox/bwrap --version   # bubblewrap 0.11.0
grep -ac 'tools/call' $R/usr/share/trae-cn/resources/app/modules/ai-agent/libharness.so   # 1
grep -aoE '.{70}mcp__.{70}' $R/usr/share/trae-cn/resources/app/modules/ai-agent/libharness.so | head -1
grep -aoE 'https?://[a-zA-Z0-9._-]+\.(com|cn|net|org|guru)' \
  $R/usr/share/trae-cn/resources/app/modules/ai-agent/libtoolhost.so \
  | sed -E 's#https?://##' | grep -Ei 'byted|trae|zijie' | sort | uniq -c | sort -rn | head
cat $R/usr/share/trae-cn/resources/app/modules/ckg/meta.json
du -sh ~/.trae-cn/*; cat ~/.trae-cn/skill-config.json | head -c 300
find ~/.trae-cn/mcps -maxdepth 3 -type d -name 'mcp_plugin_*' | head
ls ~/.trae-cn/skills | wc -l                             # 77
```
