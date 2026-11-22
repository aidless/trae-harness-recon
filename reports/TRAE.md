# TRAE CN 1.0.0-alpha agent 模块静态拆解

对象：`~/Downloads/TRAE_CN-linux-x64.deb`，`dpkg-deb -x` 解包到 `work/trae/`（1.8G）。以下是普通文件读取与字符串上下文观测；**不是 REA Evidence**，且未执行 `ai-agent` 二进制。

## 已确认的结构

- Electron/VSCodium 式前端：`resources/app/out/vs/workbench/workbench.desktop.main.js` 16MB，另有 `solo-lite` / `solo-lite-slim` 变体。
- 独立原生 agent 模块：`resources/app/modules/ai-agent/`，含 `libai_agent.so`、`libharness.so`、`libtoolhost.so`、`libsscronet.so`，以及 `bin/agent-tool-host`、`bin/ctx-cli`。
- `meta.json`：`name=ai-agent`，`version=1.0.0-alpha.0`，`activationEvents=["*"]`，声明 socket 端口 `40005`，入口 `start.sh`。

## 可引用的实现线索

- `start.sh`：默认 `AI_NATIVE_ENV=desktop`；SSH/远程时切到 `desktop_ssh` / `plugin_remote`；数据目录 `ICUBE_MODULAR_DATA_DIR=$HOME/.icube`，`DB_PATH=.../ai-agent/database.db`，`FILE_BASE_DIR=.../ai-agent/snapshot`。
- `ctx-cli --help` 实测返回 `ContextFS CLI - AI Agent Context Management`，子命令 `ls/cat/write/grep/glob/mkdir/rm`；说明上下文读写被包成独立 CLI。
- `checkpoint.sh` 内容是要求 agent 自问上下文里是否还有 RFC 全文，没有就重读，并在下次工具调用前重跑该脚本；这是**提示词级**的上下文保持策略，不是自动压缩算法。
- `solo-lite/dist/745.*.mjs` 出现 `PermissionMode` 端口、`reportToolApprovalDecision`、`IcubeToolApprovalShown/Decide`、`canConfirmTools`；说明审批有独立模式端口与埋点，但静态证据不能证明审批策略的强制执行点。
- `webcomponents/dist/index.js` 明确写明技能包是根目录含 `SKILL.md` 的 zip 或 `.skill`，`SKILL.md` 用 YAML 写技能名和描述；另有技能市场上传校验文案。
- 前端 bundle 有 `onInstallMcpServer` / `onDidUpdateMcpServers` / `onUninstallMcpServer` 事件与 MCP 视图容器；会话上下文按 `sessionId` 分桶（`contextBySessionId`）。

## 与用户研究的对应关系

- 工具审批：TRAE 有 `PermissionMode` + `ToolApprovalDecide` 埋点，可和 `~/work/agent-reliability` 的 trace 层做「声明面 vs 执行面」对照。
- 上下文压缩：`checkpoint.sh` 与 `ctx-cli` 支持「重读原文」而非单纯摘要；这是可写进论文 related work 的真实实现样例，但需注明来自静态字符串/帮助输出。
- 技能格式：与本机 Codex 的 `SKILL.md` YAML frontmatter 约定一致，可作为跨客户端技能格式互操作的证据。
- 会话落盘：`database.db` + `snapshot/` 的路径是启动脚本里的字符串观测，未打开数据库、未验证实际写入内容。

## 未完成

- 未对 `libai_agent.so` 做 Ghidra 反编译；本轮 Ghidra 只用于 `/bin/ls` 冒烟。
- 未运行 `rea analyze-javascript-application` 分析整个 TRAE app 目录（体量过大，且不是 ASAR）；如需可对其中的 `solo-lite` 单目录做一次目标化分析。
