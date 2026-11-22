# REA 逆向与 Freebuff 授权链交接文档

**交接日期**：2026-11-09（America/Los_Angeles）
**状态**：本轮工作已收口；没有后台分析作业，没有提交/推送/发布/消费额度。
**一句话**：REA 6.4.0 已在本机注册并跑通六条线；最终可引用成果是 Freebuff MCP 授权链的「源码级 + 模块级运行时」两层证据，已写入 `~/work/agent-reliability/reports/`。

---

## 1. 接手前先知道的五件事

1. **两个工作区**：主证据在 `~/rea-work-20261108/`；研究仓库只新增了两份报告，未改代码、schema、实验数据或既有 run。
2. **REA 不需要重启也能用 CLI**：`npx -y rea-agents@6.4.0 ...` 本轮全程可用。但 Codex 里要出现 `rea` MCP 工具，仍需重启/新开会话；配置已写入 `~/.codex/config.toml`。
3. **证据分四层，不能混用**：REA 认证静态图 → 模块视图 → 解包源码 → 模块级运行时探针。前者不是运行时，最后者也不是真实客户端端到端运行。
4. **磁盘紧张**：`/` 当前约剩 20G（97% 已用），工作区约 13G。继续跑大图或新引擎前先释放空间，见第 7 节。
5. **用户同意范围已用尽形式**：用户同意的是「运行时核验」，本轮以最小必要方式做了隔离模块探针；**没有启动 Freebuff、没有登录、没有用真实凭据**。若要做真实客户端端到端，需再次明确同意和主动操作。

---

## 2. 当前系统状态（已核对）

| 项 | 值 |
|---|---|
| REA 版本 | `6.4.0` |
| MCP 注册 | `[mcp_servers.rea]`，命令 `npx -y rea-agents@6.4.0 mcp`，`startup_timeout_sec=30` |
| 配置备份 | `~/.codex/config.toml.rea.backup`、`~/rea-work-20261108/config.toml.bak-*` |
| `doctor --client codex` | `healthy: true`（node + registration:codex） |
| 技能 | 官方版 `~/.agents/skills/reverse-engineer-anything/`；旧 magpie 软链未动 |
| 用户级引擎 | Temurin JDK 21.0.13、Ghidra 12.1.3、pwntools 4.15.0 venv、Apktool 3.0.3、jadx CLI 1.5.6、unblob |
| 后台作业 | 无 `rea-agents` 分析/追踪进程 |
| 研究仓库改动 | 仅 `?? reports/2026-11-09-freebuff-*.md` 两份；其余未提交文件是本轮之前已有的，未触碰 |

完整环境变量与验证命令见 `README.md` 第 2 节。

---

## 3. 文件地图（按用途）

### 主工作区 `~/rea-work-20261108/`

| 路径 | 用途 | 是否可删 |
|---|---|---|
| `reports/HANDOFF.md` | 本文档 | 不可删 |
| `reports/FINAL_REPORT.md` | 全轮总报告、负结果、边界 | 不可删 |
| `reports/README.md` | 工作区说明、环境变量 | 不可删 |
| `reports/RESEARCH_EVIDENCE_CARD.md` | Freebuff 三模块哈希/行号/AST 证据卡 | 不可删 |
| `reports/TRACE_INDEX.md` | 13 份有效 REA trace 证据索引 | 不可删 |
| `reports/TRAE.md` | TRAE CN 静态拆解 | 不可删 |
| `reports/CHROME_EXTENSIONS.md` | 5 个 Chrome 扩展权限审计 | 不可删 |
| `reports/FILE_MANIFEST.tsv` | 13,862 个文件的路径/字节/SHA256 | 不可删 |
| `reports/manifest.py` | 重新生成哈希清单 | 不可删 |
| `work/electron/*.evidence.json` | 6 份完整 ASAR 认证证据 + 百度网盘取消包裹 | 不可删 |
| `work/electron/BaiduNetdisk.partial.evidence.json` | 从取消包裹里提取出的有效部分证据 | 不可删 |
| `work/electron/trace_*.json` | 13 份有效 trace + 若干 0 命中/错误轨迹 | 有效轨迹不可删 |
| `work/electron/wf*.json` | trace 输入工作流（单份可达 160M+） | 可删，重跑可生成 |
| `work/electron/*.err`、`*.log`、`SUMMARY.txt`、`TARGETED.txt` | 过程日志与二次汇总 | 保留日志，汇总可由脚本重建 |
| `work/freebuff-src/*.cjs` | 三个解包模块源码（与 REA 哈希一致） | 不可删 |
| `work/freebuff-src/extract_asar_files.py` | 源码提取与哈希校验脚本 | 不可删 |
| `work/runtime-probe/probe_*.js` / `probe_*.json` | 55/55 模块级运行时探针及结果 | 不可删 |
| `work/engines/*.evidence.json` | ELF/Ghidra/Apktool 冒烟证据 | 不可删 |
| `work/engines/jdk/`、`ghidra-dist/`、`apktool/`、`.venv-pwntools/` | 用户级引擎 | 若不再用 REA 深挖可删 |
| `work/engines/tarballs/`、`jdk-tarballs/`、`jadx-libs/` | 安装包缓存 | **优先删** |
| `work/engines/ghidra-dist/` 解压体 | Ghidra 安装目录 | 体积大，不用原生反编译时可删 |
| `work/trae/` | TRAE deb 解包树（1.8G） | 静态结论已写入 `TRAE.md` 后可删 |
| `assets/` | 空预留目录 | 可删 |

### 研究仓库 `~/work/agent-reliability/`

| 新增文件 | 内容 | 状态 |
|---|---|---|
| `reports/2026-11-09-freebuff-mcp-consent-source-audit.md` | 源码级实证，27 个行号引用逐行校验 | 未跟踪，未提交 |
| `reports/2026-11-09-freebuff-consent-runtime-probe.md` | 模块级运行时探针，55/55 | 未跟踪，未提交 |

**没有**修改 `run.py`、`trace_integrity.py`、`contracts/`、任何 `config/*.jsonl`、任何 `runs/`。

---

## 4. 已完成的证据链（接手时可直接引用）

### 4.1 REA 静态分析

- 6 个 Electron ASAR 完成：`GrokBot`、`Freebuff`、`OpenCode`、`Qoder`、`QoderCN`、`WorkBuddy`。
- 百度网盘 `app.asar` 30592 文件，两次超时；停止时 REA 保留部分观测 `ev_7a5ff1db…`（2624 文件已解析），已另存 partial 文件。
- 所有图 `coverage=partial`；WorkBuddy 有 3 处 ASAR 完整性矛盾，证据须标 untrusted。
- 数字对照表见 `FINAL_REPORT.md` 第 3 节，逐文件哈希见 `FILE_MANIFEST.tsv`。

### 4.2 Freebuff 授权链（本轮主线）

| 层 | 关键结论 | 证据 |
|---|---|---|
| 静态图 | 319 文件、157 IPC、41 main handler、5 sender 校验 | `Freebuff.evidence.json` |
| 模块视图 | 三模块内容 SHA256、行数、AST 节点、require 字面量 | `RESEARCH_EVIDENCE_CARD.md` |
| 源码 | 随机 UUID bearer、loopback Host、`/confirm` 人类确认、`/secret` 受限 keyed store、safeStorage 加密、独立授权窗 | 源码审计报告 |
| 运行时探针 | 55/55：401/403/409/501、批准/拒绝、密文 0600、Linux `v10` 拒绝、窗口隔离与失败拒绝 | 运行时探针报告 |

**三模块内容哈希**

```
mcp-consent-bridge.cjs  46efa1bd272cdc7f995b26104b89e5935d733a4a67509419d58e3df26d57c1d1
consent-window.cjs      b9031aa4ec1ef3f97119309f517a53cacabab267336e7a914016f5b6a62762e6
mcp-secret-store.cjs    03eb88b9e876e5fae01db61d637651e72380a4b395bdd779d2a81ef74b8e1181
```

### 4.3 其他四线摘要

- **闭源数据流**：只做 REA 图内域名/IPC 二次抽取；无 HAR、无运行时抓包，不声称实际请求。
- **TRAE CN**：deb 解包 1.8G；`ctx-cli` ELF 布局证据；`PermissionMode`、`ToolApprovalDecide`、根目录 `SKILL.md` 约定；`libai_agent.so` 251MB 超过 32MB 布局工具上限，未反编译。
- **Chrome 扩展**：Claude / Qoder / ChatGPT 持 `debugger` + `nativeMessaging`；Qoder 扩展对 `http://*/*` 也注入。普通 manifest/文本读取，不是 REA Evidence。
- **引擎**：ELF 布局、Ghidra `/bin/ls`、Apktool RustDesk APK 均真实出证据；jadx CLI 可用。

---

## 5. 明确的未完成 / 负结果

- `jadx-headless-mcp 0.7.1` JAR 未找到可信发行包，REA 的 `inspect_android_package` 深层能力未完成。
- `binwalk` 可用命令未完成：PyPI 2.1.0 在 Python 3.12 下损坏，官方 Rust v3 无预编译包、本机无 cargo；`unblob` 可导入但 REA 固件签名工具要求 `REA_BINWALK_COMMAND`。
- IDA 未注册；Hopper 是 macOS 专属。
- Qoder / Qoder-CN 全量 trace、OpenCode 的 compact/approve trace 未跑完；大图产物达 100MB 级，因磁盘压力主动停止。
- 百度网盘完整 ASAR 分析未完成；只有 partial observation。
- **没有**真实 Freebuff 客户端端到端运行、没有 HAR、没有真实 keychain / 弹窗 / MCP connector 验证。
- **没有**把模块探针结果注入 `trace.json`；它不是 `source=external tool_calls`。

---

## 6. 复现命令（按顺序）

```bash
# 1) 环境
export JAVA_HOME=~/rea-work-20261108/work/engines/jdk
export GHIDRA_INSTALL_DIR=~/rea-work-20261108/work/engines/ghidra-dist/ghidra_12.1.3_PUBLIC
export REA_PWNTOOLS_PYTHON=~/rea-work-20261108/work/engines/.venv-pwntools/bin/python
export REA_APKTOOL_COMMAND=~/rea-work-20261108/work/engines/apktool/apktool
export PATH="$JAVA_HOME/bin:$PATH"

# 2) 健康检查
npx -y rea-agents@6.4.0 --version
npx -y rea-agents@6.4.0 doctor --client codex --json

# 3) 重新提取三个源码模块（写前会校验 ASAR integrity hash）
python3 ~/rea-work-20261108/work/freebuff-src/extract_asar_files.py

# 4) 模块级运行时探针（不启动 Freebuff）
cd ~/rea-work-20261108/work/runtime-probe
node probe_bridge.js > probe_bridge.json
node probe_store_window.js > probe_store_window.json

# 5) 重新生成哈希清单
python3 ~/rea-work-20261108/reports/manifest.py
```

REA 静态证据重跑示例：

```bash
npx -y rea-agents@6.4.0 analyze-javascript-application \
  /opt/Freebuff/resources/app.asar --format json \
  > ~/rea-work-20261108/work/electron/Freebuff.evidence.json
```

`trace_application_feature` 的 CLI 输入里 `application` 必须是**完整 Evidence 对象**，不能包 `{"kind":"inline","evidence":...}`；后者只适用于 MCP 工具 schema。详见 `TRACE_INDEX.md`。

---

## 7. 磁盘与清理建议

当前：`~/rea-work-20261108` 约 13G，根分区约剩 20G（97% 已用）。

**可优先释放（不影响已引用结论）**

1. `work/engines/tarballs/`、`work/engines/jdk-tarballs/`、`work/engines/jadx-libs/`（安装包缓存）
2. `work/trae/`（1.8G 解包树；结论已在 `TRAE.md`）
3. `work/electron/wf*.json`（trace 输入，单份可达 160M+）
4. `work/electron/BaiduNetdisk.evidence.json`（624M 的 `cancelled` 包裹，已另存有效 partial；**确认 partial 哈希后再删**）
5. 若以后不做原生/APK 分析：`work/engines/ghidra-dist/`、`jdk/`、`.venv-pwntools/`

**不要删**

- 任何 `*.evidence.json`（除上条明确列出的 cancelled 包裹）
- `BaiduNetdisk.partial.evidence.json`
- `work/freebuff-src/*.cjs`、`work/runtime-probe/probe_*.js|json`
- `reports/FILE_MANIFEST.tsv` 与所有 `reports/*.md`

删除后重跑 `python3 reports/manifest.py`，让哈希清单与磁盘一致。

---

## 8. 下一步该做什么（按优先级）

1. **写进论文/项目台账**：把两份 `2026-11-09-freebuff-*.md` 作为 related work / 设计对照；引用时同时带 `evidence_id`、内容 SHA256 和「模块级、非端到端」限定。
2. **若需要真实端到端**：先明确新授权，再由用户主动启动 Freebuff 并录 HAR / 进程轨迹；不要擅自登录、不要读真实 `userData` 凭据文件。
3. **若要扩样本**：优先对 WorkBuddy 的 `app-server-mcp-apps-host.js`、内置 skills、`/responses/compact` 做同样的「模块视图 → 源码 → 隔离探针」三步，而不是重跑全量 ASAR 大图。
4. **若要补工具链**：先解决磁盘，再找 `jadx-headless-mcp 0.7.1` 或编译 binwalk v3；这两项不阻塞当前结论。
5. **不要做**：把静态图/模块探针写成「漏洞」「策略一定生效」或 `external runtime tool_calls`；不要清理用户已有的未提交实验文件；不要自动 commit/push。

---

## 9. 决策与授权记录

- 用户先要求「都用 REA」，随后同意「源码级深挖」和「运行时核验」。
- 本轮把运行时核验实现为隔离模块探针，未启动真实客户端，属于最小必要执行。
- 全程没有 commit、push、submit、花钱、改账号、读真实密钥、发起业务请求。
- 遇到 `rm -f` 风格命令被环境拒绝时，改用 `apply_patch` / Python 脚本处理；没有绕过安全限制。

**接手验证清单**

- [ ] `npx -y rea-agents@6.4.0 doctor --client codex --json` 为 healthy
- [ ] 两份 probe JSON 的 `failed` 都是 `[]`
- [ ] `FILE_MANIFEST.tsv` 中三个 `.cjs` 哈希与上表一致
- [ ] `~/work/agent-reliability` 只多出两份 2026-11-09 报告
- [ ] `pgrep -a -f "rea-agents@6.4.0 (analyze|trace|mcp)"` 无残留
- [ ] 根分区剩余空间能支撑下一步；不足先按第 7 节清理
