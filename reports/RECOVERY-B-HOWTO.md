# 翻盘三条件操作说明（B 怎么做）

> 主线 29 轮已结案，剩余项全是「缺底物/环境边界/缺凭据」。要翻盘必须补三样之一。本文给出每样的**获取途径 → 注入方式 → 验证命令 → 预期信号**。按性价比排序：B1 > B3 > B2。

---

## B1 · 可控 LLM 端点 + 用户 turn 注入（性价比最高，可完全本地闭环）

### 为什么需要
假 cloud server（`/tmp/hst/fake_cloud.py`，返回 `{"code":0,"data":{}}`）实测**零请求**——harness 启动只到 67 modules/31 tools + Subscribe 开流，agent loop 从不被触发。原因：`agent loop` 靠**用户 turn** 触发 `api/agent/v3/create_agent_task`（strings 实证该端点存在）。光换 `HARNESS_CLOUD_URL` 没用，缺的是 turn 事件本身。

### 需要什么（两件）
1. **可控 LLM 端点**：一个能回 OpenAI 兼容 SSE 的 HTTP 服务（本机可写假 server，按 `chat/completions` 返回 chunk）。
2. **用户 turn 注入入口**：已定位在 `harness/hub/bridge/src/cli/task/create.rs:269`（`harness_hub_bridge::cli::task::create`），链路 = `[Hub] sync_hub_data` + `initial_message.content/query` + `AgentInboxMessageSource`/`source_event_id`/`source_chat_session_id` + 路由 `chat/internal_turn`/`chat/delivery`/`chat/events`。

### 怎么做
1. **起假 LLM + 假 cloud**（合并到一个 Flask/BaseHTTPRequestHandler）：
   - `POST /api/agent/v3/create_agent_task` → 返回一个合法 task_id + session_id；
   - `POST /chat/completions`（或 harness 实际用的路径）→ 分块返回 SSE `data: {"choices":[{"delta":{"content":"..."}}]}\n\n`，末尾 `data: [DONE]`；
   - 记录所有请求到日志（像 `fake_cloud.py` 那样），这是验证 turn 是否触发的关键。
2. **改配置**：`HARNESS_CLOUD_URL=http://127.0.0.1:<你的端口>`；BootConfig 里 `HARNESS_CLOUD_URL`/`HARNESS_COPILOT_APP_ID` + 21 键 + `/tmp/hst/cmd.json`。
3. **注入 turn**（这是难点，两条路）：
   - **路 A（推荐）**：在自建宿主替身 `probe_full.c` 里，除了应答 IPC，还通过 CLI 调 `harness_hub_bridge::cli::task::create`，构造 `initial_message={content:"列出 /tmp", query:"...", source:"AgentInboxMessageSource", source_event_id, source_chat_session_id}`。字段链从 `libharness.so` strings + `cli/task/create.rs:269` 上下文 dump 得出（用 §手法 2 的 serde FIELDS 定位法找 `CreateAgentTaskRequest` 的字段数组）。
   - **路 B**：走 IPC 路由 `chat/internal_turn` 直接投递消息体到 harness 的 towel server。
4. **验证**：假 cloud 日志出现 `create_agent_task` 请求 + `chat/completions` SSE 流式请求；harness 日志出现工具调用（`tool_call_started`）+ 我们已在 §38 验证过的 `commandExecution.start` 真执行链。

### 预期信号
假 cloud 日志非空 + `tool_call_started`/`tool_call_finished` 事件 + `listFolder`/`commandExecution.start` 被 agent loop（而非我的注入脚本）发起。这是唯一能证明 agent loop 真跑起来的证据。

---

## B3 · JWT RS256 公钥（最容易，也许只需一个文件）

### 为什么需要
`~/.trae-cn/trae-jwt-token`（917 B）是 RS256，payload = `{data:{id,tenant_id,type,user_id},exp,iat,iss:"trae"}`，签名 512 B = 4096-bit RSA。无 scope/scopes（权限在服务端按 user/tenant 查）。**验证签名需要公钥**，本机 trae 安装树里 `find` 无 `*jwks*`/`*public*key*`/`*.pem`（实测）。

### 需要什么
4096-bit RSA 公钥，PEM 或 JWK。三个可能来源：
1. **服务端 JWKS endpoint**：通常是 `https://<trae-domain>/.well-known/jwks.json` 或 `/oauth/jwks`。从 `libharness.so`/`trae-cn` strings 里没直接找到 jwks URL（实测），所以要抓真 Electron 启动时的网络流量（`ss`/`tcpdump` 或代理）看它去哪验签。
2. **登录态缓存**：真 Electron 登录后，`~/.trae-cn`/`~/.config/trae*` 里可能出现公钥或证书链；当前目录只有 token，无公钥。
3. **token 自带**：极少数实现把公钥放在 header 的 `jku`/`x5u` 字段——本 token header 只有 `{"alg":"RS256","typ":"JWT"}`（无 kid/jku），排除。

### 怎么做
1. 拿到公钥 `public.pem` 后：
   ```bash
   python3 -c "
   import jwt
   tok=open('<TRAECN_HOME>/trae-jwt-token').read().strip()
   print(jwt.decode(tok, open('public.pem').read(), algorithms=['RS256']))
   "
   ```
2. 验证成功 → payload 字段可信 → 可进一步分析 tenant/user 权限如何映射到工具调用边界。

### 预期信号
`jwt.decode` 不抛异常且返回完整 payload。若签名不匹配，说明 token 被篡改或公钥来源不对。

---

## B2 · 真 Electron 登录态（环境边界，成本最高）

### 为什么需要
FFI 填表链（`BB_IPC_CLIENT;1.0`/`BP_GetInterface`/17 个导出函数）已静态全解（§34–§38），但**动态验证**需要真 Electron 主进程 + 已登录会话来实际填表、发 turn。本机具备：`/usr/bin/trae-cn`、`DISPLAY=:0` X server（X11 v11.0）、`~/.trae-cn`/`~/.trae-local` 登录目录。**缺的是真人登录态**（扫码/账号密码）。

### 怎么做
1. 在图形会话里启动真 trae-cn：`DISPLAY=:0 /usr/bin/trae-cn`（可能需要 `--no-sandbox` 等 Electron flag）。
2. 完成一次真人登录（这是无法自动化的部分）。
3. 登录后，用 gdb/LD_PRELOAD 挂 `libharness.so` 的 `BP_GetInterface`，或用 strace 观察 FFI 调用，验证 §34 的填表链；用 `~/.trae-cn/trae-jwt-token` 的新 token 做 B3。
4. 此时可在真 Electron 环境里触发 turn（打字发消息），观察 agent loop 全链路——比 B1 的自建宿主更接近真实。

### 预期信号
真主进程里 `get_browser_iface` 被调用、`BB_IPC_*` 表被真实填充、turn 经 `chat/internal_turn` 流转。

---

## 三条件的共同验证终点
无论走哪条，翻盘成功的判据都是同一条：**harness 日志出现 `tool_call_started`/`tool_call_finished`，且工具调用由 agent loop（而非注入脚本）发起**——这证明 agent loop 真跑通了，是本项目从「能起」到「能自主干活」的最后一公里。

---

## 当前状态（2026-11-19）：三条件已全部实测，勿重复劳动

本文前面的「怎么做」是**获取前的操作说明**。2026-11-19 已按此逐条实测，结果全部结案（详见 surface §43 / OWNER §44 / 研究卡 §5.8.30）：

| 条件 | 实测判决 | 关键新证据（推翻/补强上面的推测） |
|---|---|---|
| B3 JWT 公钥 | ~~查不到（缺凭据）~~ → **结构性死底物**（2026-11-20，surface §48） | 客户端既不下载也不内置验签公钥（无 trae JWKS 端点/无公钥文件/无专属验签实现，原生 RSA 符号全属 node crypto 运行时），token 是纯 bearer、验签在服务端；补任何公钥都无验签入口可用 |
| B1 可控 LLM+turn | ~~缺底物~~ → **手动触发已闭合**（2026-11-21，surface §50） | libharness.so 只导出 31 符号，无 turn/inject 入口（静态仍真）；但 XTest 注入真 trae-cn GUI 消息真驱动 agent loop 并调用工具 ⇒ turn 底物可用，推翻旧判决。剩「程序化构造」与「create_agent_task schema」两项 |
| B2 真 Electron | ~~环境边界（死边界）~~ → **已闭合**（2026-11-20，surface §47） | 真 trae-cn 已登录（token VALID）+ XTest 桌面输入，agent loop 真跑通；旧判「死边界」是漏查桌面工具通道 |

**给新会话的指令（2026-11-21 更新，对齐 surface §50 / OWNER §51）**：B2 已闭合（真 Electron GUI 登录 + XTest 输入，agent loop 真跑通）；B1 的「用户 turn 注入底物」也已坐实可用——XTest 注入 GUI 消息真触发完整 agent loop 并调用工具（`command-execution/<eid>/execution.json` + snapshot `before/after-chat-turn-*` 双证据）。上表第 87–88 行的判决写于 2026-11-19，其中 B1「缺底物」/ B2「死边界」已被推翻，以 surface §50 为准。

仍**未拿到**的只剩三件，且都不是「等外部输入」能解的：
1. `create_agent_task` 明文请求/响应 schema：两次抓取失败（NODE_OPTIONS preload 进不了 ai-server 子进程 / 覆盖磁盘 dispatcher 没被加载——进程用 bundle 内联副本），需 MITM 或改 bundle，环境边界。
2. B1 的**程序化**消息体构造：手动 GUI+XTest 已可触发，但不经 GUI 的 `initial_message`+source_* 字段链构造成本高（`cli/task/create.rs:269`），非「不可达」而是「性价比低」。
3. B3 JWT 验签：结构性死底物（客户端无验签入口），补任何公钥都无效。

前三节「怎么做」保留作背景；底物探查已用尽收敛纪律（同一问题 ≤2 实验）。主线维持封存是完整结论，不是未完成。
