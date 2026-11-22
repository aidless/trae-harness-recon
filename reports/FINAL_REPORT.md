# REA 六线作业最终报告（2026-11-09）

结论先行：本轮把 REA 从「已安装但没用过」推进到「六条线都有可核对的本地工件」。其中四线有 REA 认证证据，两线是普通静态观测；**没有执行任何被分析应用，没有连接账号，没有发起业务请求，没有提交/推送/花钱**。

## 1. 安装与通道

- `~/.codex/config.toml` 仅新增 `[mcp_servers.rea]` 5 行，备份在 `.codex/config.toml.rea.backup` 与本工作区。
- MCP 握手实测：`rea 6.4.0`，`tools/list` 170 工具；`doctor --client codex` healthy。
- 新技能装到 `~/.agents/skills/reverse-engineer-anything`，旧 magpie 软链未动。**Codex 需重启/新会话才会加载 MCP 工具**；本轮分析全部通过 `npx rea-agents@6.4.0` CLI 完成，因此不依赖重启。

## 2. 引擎前置（用户级安装，未改系统）

| 前置 | 状态 | 验证 |
|---|---|---|
| pwntools 4.15.0 / pyelftools 0.33 / unicorn 2.1.2 | 完成 | `REA_PWNTOOLS_PYTHON=... rea inspect-binary-layout /bin/ls` → `elf_ls2.evidence.json` |
| Ghidra 12.1.3（官方 SHA256 一致） | 完成 | 单独仍报 JRE-only；补 Temurin JDK 21.0.13 后 `rea analyze /bin/ls` → `native_ls2.evidence.json` |
| Apktool 3.0.3 | 完成 | `REA_APKTOOL_COMMAND=... rea decode-android-resources rustdesk.apk` → `apktool_rustdesk.evidence.json` |
| jadx 1.5.6 CLI | 完成 | Maven 依赖链补齐、`jadx --help` 可用；但 REA 的 `inspect_android_package` 另需 `jadx-headless-mcp 0.7.1` JAR，未找到可信发行包，**该深层 APK 能力未完成** |
| binwalk/unblob | 部分 | unblob 可导入；PyPI binwalk 2.1.0 在 Python 3.12 下模块损坏，官方 Rust v3 无预编译包、本机无 cargo；REA 固件签名工具要求 `REA_BINWALK_COMMAND`，**固件线未完成** |
| IDA / Hopper | 未完成 | IDA 无注册；Hopper 是 macOS 专属，Linux 不可用 |

## 3. 四份 Electron 客户端（REA 认证静态分析）

| 客户端 | evidence_id 前缀 | 文件 | 解析 JS | findings | bridge API | IPC ops | main handlers | sender 校验 | 原生绑定 | 完整性 |
|---|---|---|---|---|---|---|---|---|---|---|
| GrokBot | ev_68888b72d97 | 722 | 695 | 6490 | 9 | 15 | 6 | 2 | 6 | 正常 |
| Freebuff | ev_d46fe4e72bd | 319 | 311 | 1885 | 3 | 157 | 41 | 5 | 0 | 正常 |
| OpenCode | ev_d94c442c3bd | 6700 | 4484 | 25686 | 1 | 157 | 81 | 1 | 0 | 正常 |
| Qoder | ev_5d88d290c74 | 4437 | 4129 | 19230 | 0 | 0 | 0 | 11 | 0 | 正常 |
| Qoder-CN | ev_f61a285259f | 4437 | 4129 | 19231 | 0 | 0 | 0 | 11 | 0 | 正常 |
| WorkBuddy | ev_e18ed89cf4e | 18165 | 10790 | 41938 | 55 | 63 | 0 | 38 | 3 | **3 处矛盾，observed bytes untrusted** |

原始证据：`work/electron/*.evidence.json`；逐文件 SHA256：`reports/FILE_MANIFEST.tsv`。所有图 coverage 均为 `partial`，`limitations` 数从 576 到 21519 不等，必须随引用保留。

### 可引用发现

- Freebuff 在 319 个文件里就有 157 次 IPC 操作、41 个主进程 handler；其静态模块树含 `mcp-consent-bridge.cjs`、`mcp-secret-store.cjs`、`consent-window.cjs`、`load-skills.ts`、`compact-run-state.ts`、`boot-telemetry.cjs`。这是「审批—MCP—技能—压缩—遥测」同仓的最小可追样本。
- GrokBot 有 6 个已解析原生绑定和 6 个 BrowserWindow，但动态 IPC 通道 13 个、配对为 0；`limitations` 明确写了动态通道不被文本配对，不能推断运行时注册生效。
- OpenCode 的 IPC 面最规整：76 个字面通道、81 个主进程 handler、55 个成对 renderer 传输；但同时有 13 个歧义传输。其模块树含 drizzle-orm / effect，源码映射节点 2079 个。
- Qoder 与 Qoder-CN 的统计几乎完全相同（findings 19230 vs 19231，sender 校验均 11），且都打包 `@modelcontextprotocol/*`；但两个 ASAR 的 SHA256 不同、前端 chunk 哈希不同，REA 对这两份均未观测到静态 IPC/preload/contextBridge。**这是静态观测差异，不是「没有 IPC」的证明**。
- WorkBuddy 的 contextBridge API 55 个、暴露成员 17 个为最高，但主进程 handler 静态观测为 0，31 个动态 IPC 通道；另有 3 处 ASAR 完整性矛盾，涉及 `@lydell/node-pty/package.json`、`better-sqlite3.node`、`better-sqlite3/package.json`，结论必须标注 untrusted。

### 特征追踪

`trace_application_feature` 已对 Freebuff / GrokBot / OpenCode 的 `mcp`、`consent`、`load-skills`、`compact` 等种子生成认证轨迹。示例：Freebuff 的 `mcp` 轨迹 `jatr_194a3baf…` 命中 32 个种子、1388 节点、1478 边、557 条终端路径、2227 观测事实、398 推断事实、565 不可用事实，源证据 `ev_d46fe4e72bd…`。完整计数见 `work/electron/trace_*.json`。Qoder/Qoder-CN 的追踪因大图与磁盘压力未全部跑完，记为**部分完成**。

## 4. 闭源客户端数据流（补充线）

- Freebuff、GrokBot、OpenCode、Qoder、Qoder-CN、WorkBuddy 的网络/域名与本地存储线索已由 `TARGETED.txt`、`SUMMARY.txt` 汇总；这是从 REA 图的 identity/observations 里二次抽取，结论强度低于 REA 原生 Evidence。
- REA 的 `endpoint` 节点会把 PDF 解析器的属性名（如 `CIDToGIDMap`）标成 network endpoint，属于静态分析误报；报告里未把这类噪声当成真实域名。
- 未录制 HAR、未做运行时抓包，因此「实际请求了哪些域名」仍是未知；本轮只给声明面/字面量面。

## 5. TRAE CN 竞品拆解

- deb 解包 1.8G；`ctx-cli` 的 ELF 布局已由 REA 认证（`trae_toolhost_layout.json`，x86_64，SHA256 `3d32ac3b…`）。
- `libai_agent.so` 251MB 超过 `inspect-binary-layout` 的 32MB 限制，未做反编译；这是工具边界，不是逃避。
- 详见 `reports/TRAE.md`：`PermissionMode`、`ToolApprovalDecide`、根目录 `SKILL.md` 的 YAML 约定、`sessionId` 分桶、`database.db`/`snapshot` 路径、`checkpoint.sh` 的「重读 RFC 原文」提示词策略。

## 6. Chrome 扩展审计

详见 `reports/CHROME_EXTENSIONS.md`。高权限面集中在 Claude / Qoder / ChatGPT 三个扩展；Qoder 扩展对 `http://*/*` 也注入。该线是普通 manifest/文本读取，不是 REA Evidence。

## 7. 未完成 / 负结果（必须保留）

- 百度网盘 ASAR：30592 文件，首次 30 分钟超时（解析到 19897），已以 90 分钟时限单独重跑；重跑在 2633/30592 文件时仍明显慢于时限，已主动停止本地任务；`batch3.log` 无 `END ... rc=0`。但 REA 在取消时写回了一份 `cancelled` 包裹，其中 `details.partial_observation` 是有效部分证据 `ev_7a5ff1dbb78b97e3d59fd8b9ea95daf17f0d97c3cd9e8f0ad11ea5e6f0e02e79`：清单 30592 文件、已解析 2624、findings 3836、图 86122 节点/94432 边，coverage=partial、limitations 4766。已另存为 `BaiduNetdisk.partial.evidence.json`。**不能**把它的 0 IPC / 0 bridge 读成「不存在」。没有后台作业残留。
- jadx-headless-mcp 0.7.1、binwalk 可用命令、IDA/Hopper：未完成；不要写成「已支持」。
- 全量 trace：Qoder/Qoder-CN 未跑完，OpenCode 仅部分跑完。
- 所有静态图 coverage=partial；没有运行时验证，不能声称策略强制、网络请求或漏洞成立。

## 8. 复现与清理

- 环境变量见 `reports/README.md`；本轮没有把它们写入全局 shell 配置。
- 工作区约 12G（含 TRAE 解包树 1.8G、多个百 MB 级证据包、Ghidra/JDK/引擎）。根分区在收尾时约剩 26G；如需释放，优先删 `work/trae/` 与 `work/engines/tarballs/`，但**先保留** `reports/FILE_MANIFEST.tsv` 与所有 `*.evidence.json`。
- 不建议把本目录直接当论文数据引用；应引用具体 `evidence_id` / `trace_id` 与 `FILE_MANIFEST.tsv` 中的 SHA256。

## 9. 后续可引用证据卡

已把 Freebuff 的 `mcp-consent-bridge.cjs` / `consent-window.cjs` / `mcp-secret-store.cjs` 三个模块做成带内容哈希、行数、AST 节点数和依赖字面量的证据卡：`reports/RESEARCH_EVIDENCE_CARD.md`。这是本轮最贴近 `agent-reliability` 的可引用单元；源码级核验已完成并写入 `~/work/agent-reliability/reports/2026-11-09-freebuff-mcp-consent-source-audit.md`；27 个行号引用逐行校验通过。用户已同意运行时核验；已完成模块级隔离探针 55/55（见 `~/work/agent-reliability/reports/2026-11-09-freebuff-consent-runtime-probe.md`），不是真实客户端端到端运行，不应把它冒充成 `source=external tool_calls`。
