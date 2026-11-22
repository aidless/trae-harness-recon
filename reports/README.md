# REA 全目标逆向工作区（2026-11-09）

本目录是本机 REA 6.4.0 的一次真实静态逆向作业，**只读取本地已安装或已下载的工件，不执行被分析的应用、不连接账号、不发起业务请求**。

## 结论速览

- REA MCP 已注册到 Codex，服务端 `rea 6.4.0`，170 工具；`doctor --client codex` 为 healthy。
- 六份 Electron ASAR 已完成认证静态分析（含 WorkBuddy 的 3 处完整性矛盾）；百度网盘超大 ASAR 两次超时后主动停止；停止时 REA 保留了部分观测证据，见 `BaiduNetdisk.partial.evidence.json`；完整证据见 `work/electron/*.evidence.json`。
- 关键特征追踪已用 CLI 认证工作流生成证据：`trace_*.json` 内含 `trace_id`、观测/推断/未知计数、source_evidence_id。
- 原生/ELF、APK 两条引擎链已真实跑通；Ghidra、apktool、完整 JDK、pwntools 精确版本均为用户级安装。
- binwalk 通道：官方 Rust v3 没有可用预编译包，PyPI 的 binwalk 2.1.0 与 Python 3.12 不兼容；`unblob` 已装但 REA 固件签名工具当前要求 `REA_BINWALK_COMMAND`，记为**未完成**。
- 每条数值结论必须回查 `reports/FILE_MANIFEST.tsv` 中对应文件哈希；不得用本 README 代替原始证据。
- 用户已同意运行时核验；模块级隔离探针结果在 `work/runtime-probe/`，55/55 通过，边界见 `~/work/agent-reliability/reports/2026-11-09-freebuff-consent-runtime-probe.md`。

## 已验证的工具链

| 能力 | 路径/版本 | 验证命令 | 证据 |
|---|---|---|---|
| REA MCP | npx rea-agents@6.4.0 | MCP initialize + tools/list | `work/electron/mcp_smoke.py` 输出（见对话记录） |
| ELF 布局 | venv pwntools 4.15.0 / pyelftools 0.33 / unicorn 2.1.2 | `REA_PWNTOOLS_PYTHON=... rea inspect-binary-layout /bin/ls` | `work/engines/elf_ls2.evidence.json` |
| 原生反编译 | Ghidra 12.1.3 + Temurin JDK 21.0.13 | `GHIDRA_INSTALL_DIR=... JAVA_HOME=... rea analyze /bin/ls` | `work/engines/native_ls2.evidence.json` |
| APK 资源 | Apktool 3.0.3 | `REA_APKTOOL_COMMAND=... rea decode-android-resources rustdesk.apk` | `work/engines/apktool_rustdesk.evidence.json` |
| jadx CLI | 1.5.6 Maven 依赖链 | `work/engines/jadx --help` | 见对话记录；REA 的 `inspect_android_package` 另需 `jadx-headless-mcp 0.7.1` JAR |
| unblob | 用户级 venv | `import unblob` | 见对话记录 |

## 关键边界

- `analyze-javascript-application` 是**静态**语法与图重建；不证明代码运行、注册生效、策略强制或网络实际发出。
- 所有 ASAR 图的 coverage 均为 `partial`，`limitations` 必须随结论引用；「未观测到」不等于「不存在」。
- WorkBuddy ASAR 的 `@lydell/node-pty/package.json` 声明哈希与解包文件不一致，使用 `--integrity-policy record-and-continue` 后该证据只能作为 untrusted 观察。
- Qoder 与 Qoder-CN 是两个不同 SHA256 的包，前端 chunk 哈希不同；但 MCP 依赖链（`@modelcontextprotocol/*`）与统计结构近似，不能据此断定行为完全相同。

## 目录说明

- `work/electron/`：ASAR 分析、特征追踪、脚本与汇总（`SUMMARY.txt`、`TARGETED.txt`）。
- `work/engines/`：引擎、JDK、ELF/APK 证据。
- `work/trae/`：TRAE CN deb 解包树（1.8G）。
- `reports/`：本说明、文件哈希清单、最终报告。
- `assets/`：预留。

## 复现所需环境变量（用户级，不写入全局配置）

```bash
export JAVA_HOME=~/rea-work-20261108/work/engines/jdk
export GHIDRA_INSTALL_DIR=~/rea-work-20261108/work/engines/ghidra-dist/ghidra_12.1.3_PUBLIC
export REA_PWNTOOLS_PYTHON=~/rea-work-20261108/work/engines/.venv-pwntools/bin/python
export REA_APKTOOL_COMMAND=~/rea-work-20261108/work/engines/apktool/apktool
export PATH="$JAVA_HOME/bin:$PATH"
```
