# trae-sandbox / agent-tool-host 函数级执行层发现（2026-11-17）

## 结论速览

- **bwrap 构造**：主函数在 `sandbox::linux::ns::NamespaceSandbox::exec` 的闭包里，参数通过 `SandboxSpec::execute::closure::closure` 顺序 push，命令行顺序实测为 `bwrap --die-with-parent --unshare-all --share-net --ro-bind / --dev --overlay-src <src> --overlay <dst> --tmp-overlay --chdir <dir> -- <cmd> --bind …`；launcher 路径由 `get_launcher_path` 处理 `TRAE_SANDBOX_CLI_PATH`，默认 `/usr/local/bin/bwrap`。
- **profile TOML**：`Profile`/`MountConfig`/`MountMode` 是 serde `Deserialize` 目标（字段 `network/env/mount/source/target/upper/mode`），由 `toml::de::Deserializer::deserialize_struct` 驱动；`SandboxSpec::from_profile` 把 `Profile` 转成 bwrap 规格；网络拒绝在 main 的 3 个 monomorphized 闭包里以 `Not allow tcp/udp network access` 报错。
- **exec 调用链**：`Sandbox::exec` trait shim(0x10360d) → `exec` 闭包(0x1036a5) → `read_profile` → `resolve_sandbox_execution_id` → `get_launcher_path` → `SandboxSpec::from_profile` → `check_unprivilege_user_namespace` → `SandboxSpec::execute` → `utils::run_cmd` → `tokio::process::Command::spawn` → std `Command::do_exec`→`execve`。参数结构体在 shim 里以 0x5d8 字节整体 memcpy 到堆，字段偏移见下。
- **agent-tool-host**：`evaluate_script` 落在浏览器工具闭包 `0x2f00530` / `0x2f30140`（参数串 `evaluate_script` + `script is required`）；`browser_use` 派发在 `0x3112fd0`（dispatch.rs:463，`commandMode/allowList`）与 `0x2effdf0`（mod.rs:258）；`snapshot-bridge` 在 `0x53cd270`（executor/mod.rs:142，enqueue update）与 `0x53dbcc0`（executor/worker.rs:771）。

---

## 一、trae-sandbox：bwrap 命令行构造 + profile TOML 解析

工具：`/tmp/elfenv/bin/python`（pyelftools 0.33 + capstone 5.0.7）；二进制带 symtab（symFUNC 6460），函数名直接用真名。脚本 `elfhelp.py`（符号/字符串）、`disasm.py`（带 rodata 解析的反汇编）。入口 hotspot 来自 `2026-11-17-function-string-map/trae-sandbox-stats.json` + 全量 TSV。

### 三个关键 hotspot 的真实符号（symtab 实证）

| 地址 (func start) | 真名（demangle 前原始符号） | 角色 |
|---|---|---|
| `0x1abd81` | `<trae_sandbox::Commands as clap_builder::derive::Subcommand>::augment_subcommands…` | CLI 子命令定义（63 个字符串引用，hotspot #1） |
| `0x1adfab` / `0x1b1aea` / `0x1b4f69` | `trae_sandbox::main::{closure}…`（3 个不同 hash 的 monomorphization） | exec 主流程闭包；含 `Not allow tcp/udp network access` |
| `0x1036a5` | `<sandbox::linux::ns::NamespaceSandbox as sandbox::domain::Sandbox>::exec::{closure}…` | bwrap 命令行装配核心 |

### 1.1 bwrap 命令行构造（函数级，逐参数）

| 具名函数 | 地址 | 语义 / 证据 |
|---|---|---|
| `NamespaceSandbox::get_launcher_path` | `0x1007c0`（size 0x17e） | 读环境变量 `TRAE_SANDBOX_CLI_PATH`（rodata `0x36df8`），为空则回落默认 `/usr/local/bin/bwrap`（`0x3822a`）；`launcher.dis` 中 `lea rsi,[rip-0xc99ea]`→`0x36df8`，`call [rip+0xd1975]`= `std::env::var_os` 类调用。 |
| `<NamespaceSandbox as Sandbox>::exec::{closure}` | `0x1036a5`（size 0x1d40） | 装配 argv。`disasm` 实证 push 序列（每 push 后 `call 0x10093e`=`SandboxSpec::execute::closure::closure`）：`0x10400b`→`0x36e12` `--die-with-parent`；`0x104026`→`0x36e23` `--unshare-all`；`0x104045`→`0x36e30` `--share-net`；`0x104057`→`0x36e3b` `--ro-bind`；`0x104069/0x10407b`→`0x36e44` `/`；`0x10408d`→`0x36e45` `--dev`；`0x10409f`→`/dev`；`0x1040d2`→`/proc/sys/kernel/osrelease`（内核版本探测）。后段：`0x104a73`→`--overlay-src`、`0x104aec`→`--overlay`、`0x104ad8`→`--tmp-overlay`、`0x104c51`→`--chdir`、`0x104c99`→`--`、`0x104739`→`--bind`、`0x104c12`→`--setenv`、`0x104993`→`bubblewrap`（版本校验）。完整顺序见 `bwrap-arg-orders.tsv`。 |
| `SandboxSpec::execute::{closure}::{closure}` | `0x10093e`（size 0x8c） | argv 单项 push helper；`0x104018` 等所有参数均调用它。 |
| `utils::run_cmd::{closure}` | `0x1009ca`（size 0x8c7） | `0x104877` 调用，把构造好的 argv 交给 tokio 进程；最终经 `std::sys::process::unix::common::Command::do_exec`(0x142230) 执行。 |

命令行顺序（rodata `0x36e12` 起连续字面：`--die-with-parent --unshare-all --share-net --ro-bind / --dev --overlay-src --overlay --tmp-overlay --chdir -- --bind --version bubblewrap`），与背景事实一致；注意 `--share-net` 存在，网络策略不在 namespace 层裁剪，而在 profile 层判定（见 1.2）。

### 1.2 profile TOML 解析

| 具名函数 | 地址 | 语义 / 证据 |
|---|---|---|
| `Profile::deserialize::__FieldVisitor::visit_str` | `0x11b815`（size 0x7f） | serde 字段匹配；TSV `@0x11b815` 命中串 `network env mount enum MountMode struct MountConfig source target upper ro rw sandbox-tran…`（target `0x37f52`），即 TOML 的键名集合。 |
| `<Profile as Deserialize>::deserialize::__Visitor::visit_map` | `0x11a977`（size 0x47a） | 解析整个 profile map。 |
| `<MountMode as Deserialize>::deserialize::__Visitor::visit_enum` | `0x11adf1`（size 0xee） | 挂载模式枚举（`ro`/`rw` 等）。 |
| `<MountConfig as Deserialize>::deserialize::__Visitor::visit_map` | `0x11af23`（size 0x8f2） | 挂载项 5 元素结构 `source/target/upper/mode/…`。 |
| `<toml::de::Deserializer as serde::Deserializer>::deserialize_struct` | `0x11603a`（size 0x10d） | TOML → serde struct 入口。 |
| `SandboxSpec::from_profile` | `0x122279`（size 0x33a） | `exec` 闭包在 `0x103ddf` 调用它；TSV 命中 `inherit/usr/local/bin/bwrap`（`0x38222/0x38223`），说明默认 launcher 也从 profile 继承。 |
| `<Profile as Default>::default` | `0x11bf4d`（size 0x49） | 默认 profile。 |

TOML 配置面（CLI 定义来自 `0x1abd81` 的 `augment_subcommands`，TSV 逐项实证）：`storage-path`/`CONFIG_NAME`/`config-name`、`file-perm-inherit-user`、`file-perm-readonly`、`check-and-recovery-env`、`shell-path`、`command-line`、`dry-run`、`sandbox-impl`、`upsert-config`、`install-dependency`、`environment-check`；root 口令环境变量 `PASSWORD`。

### 1.3 错误分支（网络拒绝）

`0x225c5` = `   Not allow tcp network access: `；`0x2300f` = `   Not allow udp network access: `。引用者 func start：`0x1adfab`（site `0x1b014b`/`0x1b01a4`）、`0x1b1aea`（`0x1b3cae`/`0x1b3d07`）、`0x1b4f69`（`0x1b712d`/`0x1b7186`）。同簇错误串（`0x1adfab` 的 TSV）：`TRAE Sandbox Error: hit restricted`（`0x1afe69`）、`tcp://` / `udp://`（`0x1aff44`）、`TRAE_SANDBOX_COMMAND_LINE environment variable`（`0x1aff6d`）、`Sandbox is not supported`、`Kernel is not ready`。即：网络策略在 main 层按 profile 的 `network_allow`/`network_deny` 判定并打印，与 bwrap 的 `--share-net` 分工明确。字段来源 `SandboxConfigPermissionObjectWireRef`: `file_inherit_user/file_read_only/network_allow/network_deny/process_rules/directly_delete_paths`（target `0x37870`–`0x378c1`）。

---

## 二、trae-sandbox：`exec` 调用链 + 字段偏移 + 环境变量传递

### 调用链（反汇编 call 实证，`exec_closure.dis`）

```
0x10360d  <NamespaceSandbox as Sandbox>::exec      (trait shim, size 0x98)
   └─ 0x1036a5  exec::{closure}                     (size 0x1d40)
        ├─ 0x103720  get_profile_path (0x1007a0)
        ├─ 0x1039xx  tokio::fs::read_to_string       (读 profile 文件)
        ├─ 0x103d32  drop(read_profile::closure) → profile::read_profile
        ├─ 0x103db2  resolve_sandbox_execution_id (0x1129e0)
        ├─ 0x103dc6  get_launcher_path (0x1007c0)
        ├─ 0x103ddf  SandboxSpec::from_profile (0x122279)
        ├─ 0x103feb  check_unprivilege_user_namespace::closure (drop site)
        ├─ 0x104018  SandboxSpec::execute::closure::closure (0x10093e) × N  (push argv)
        ├─ 0x1047a8  SandboxSpec::execute::closure (0x10093e 外层)
        ├─ 0x104877  utils::run_cmd::closure (0x1009ca)
        │     └─ tokio::process::Command::spawn (0x1006b3)
        │           └─ std::sys::process::unix::common::Command::do_exec (0x142230) → execve
        └─ 0x104c12  --setenv（环境变量注入 bwrap）
```

### 字段偏移（SandboxSpec/捕获环境，来自 `rbx` 基址的闭环读写）

- `rbx+0xe8`：命令参数串数组的指针（`0x1047cc` 读到后取 `[rax+8]/[rax+0x10]`=len/ptr）。
- `rbx+0x148`：argv 累积结构末尾指针（`0x104004` `lea r15,[rbx+0x148]`）。
- `rbx+0x150/0x151/0x152`：bool 标志位（`0x1047b2` `cmp byte [rbx+0x151]`、`0x1047bf` `cmp byte [rbx+0x152],1`）。
- `rbx+0x158`：`/proc/sys/kernel/osrelease` 字符串指针（`0x1040d9`）。
- `rbx+0x160/0x168` 与 `rbx+0x170/0x178`：两份相同的 (ptr,len) 命令串副本。
- `rbx+0x180`–`0x1b8`：待传给 `run_cmd` 的 argv slice（`0x10486b` `lea r14,[rbx+0x180]` 交 `run_cmd`）。
- `rbx+0x470`：另一个 bool/init 标志（`0x1047f0` `mov byte [rbx+0x470],0`）。
- `rbx+0x478/0x480`：长度/累加值（`0x10422f/0x104236`）。
- trait shim `0x10360d` 把入参结构体按 **0x5d8 字节** 整体 `rep movsb` 复制到堆闭包（`0x103665 edi=0x5d8`），字段自 `rsp+0x0` 起：`+0x0..0x1f`(xmm0/xmm1, 16+16B)、`+0x20`(rdi self)、`+0x28`(rsi)、`+0x30`(rdx)、`+0x38`(rcx)、`+0x40`(r8)、`+0x48`(r9)、`+0x50`(栈上第 7 参)。

### 环境变量传递方式

1. **launcher 路径**：`TRAE_SANDBOX_CLI_PATH`（`get_launcher_path` 0x1007c0，rodata 0x36df8）覆盖默认 `/usr/local/bin/bwrap`。
2. **命令源**：`TRAE_SANDBOX_COMMAND_LINE`（main 闭包错误串 0x1aff6d/0x1b008e 提示该环境变量缺失）。
3. **口令**：`PASSWORD`（0x27d28）、`inherit`（0x27e00），配合 `--C`（0x27e00 同簇）传入。
4. **注入沙箱进程**：bwrap 参数 `--setenv`（0x104c12 / rodata 0x27de0）+ profile 的 `env` 字段（Profile 键集含 `env`）；最终由 `Command` 环境块继承/覆盖。

---

## 三、agent-tool-host：`evaluate_script` / `snapshot-bridge` 业务面

该二进制 stripped（symfunc=0，FDE 92899），函数起点取全量 TSV 的 func 列（FDE 起点）。demangle 不可用，用定址 + 源码路径串（`#[track_caller]`/`file!()` 编译常量）命名。

### 3.1 evaluate_script（浏览器工具面）

| 函数起点 | 参数线索 / 证据 |
|---|---|
| `0x2f00530` | site `0x2f01445`→串 `0x40bbf0`：`evaluate_script` + `script is required` + `Target.attachedToTarget` + `/v1/browser/start` + `Page.captureScreenshot/Page.enable/Page.setAutoAttach`（CDP 工具处理闭包）。 |
| `0x2f30140` | site `0x2f53fb8`→串 `0x40bc08`：`evaluate_script` + `script is required` + `Starting browser services via browser-ctrl`；同 func 还有 `browser_use::types::{SearchArgs,LockArgs,ResizeArgs,NavigationArgs,ElementCheckArgs,UploadFileArgs,GetBoundingBoxArgs,HoverArgs,UnlockArgs}`（target `0x41e5c7/0x41e633`）与大量 `(function(){…})` JS 注入片段（CDP `Runtime.evaluate` 模板）。参数为 `(script, …)`，`script is required` 是必填校验错误串。 |

### 3.2 browser_use 派发面

| 函数起点 | 参数线索 / 证据 |
|---|---|
| `0x3112fd0` | `commandMode` / `allowList`（target `0x42ada2/0x42adad`），源码锚 `toolhost/src/icube/browser/browser_use/dispatch.rs:463`（dispatch 入口，参数 = 命令模式 + 白名单）。 |
| `0x2effdf0` | `bytesCopied` + `toolhost/src/icube/browser/browser_use/mod.rs:258`（工具调用返回字节统计）。 |
| `0x34cd350` | `BROWSERUSE_OUTPUT_DIR` / `BROWSERUSE_SIZE_THRESHOLD` / `browser_use::tools` / `toolhost/browser/browser-use/src/tools/mod.rs:163,326,333`（工具集与输出阈值环境变量）。 |

### 3.3 snapshot-bridge 业务面

| 函数起点 | 参数线索 / 证据 |
|---|---|
| `0x53cd270` | `toolcall_id is required` + `toolhost/snapshot-bridge/src/executor/mod.rs:142`（target `0x1e5af06`）；同 func 运行日志串 `[SnapshotBridge] enqueue update: session_id=`（`0x3937ba`）、`enqueue update skipped: session_id=`（`0x36ded0`）。参数 = `toolcall_id` / `session_id`。 |
| `0x53dbcc0` | `toolhost/snapshot-bridge/src/executor/worker.rs:771`（target `0x1e5bda7..ab`）×5，串含 `snapshot_bridge::execu…`（worker 执行器，闭包/panic 边界）。 |
| `0x53be8e0` / `0x53bf090` | `toolhost/snapshot-bridge/src/ops/lazy_baseline.rs:5`（惰性基线 ops）。 |
| `0x53ee1f0` | `channel closed` + `toolhost/snapshot-bridge/src/ops/query.rs:23`（查询 ops，通道关闭错误）。 |
| `0x53dd400` | `worker.rs:712` + `...`。 |

snapshot-bridge 全部源码锚（去重）：`executor/mod.rs:142`、`executor/worker.rs:712,771`、`ops/lazy_baseline.rs:5`、`ops/query.rs:23`。辅助串族：`snapshot_chain`、`snapshot_create_version`、`snapshot_rollback_version`、`snapshot_revert`、`snapshot_wait_timeout`、`snapshot_id`（来自 config/version 管理面）。

---

## 证据可复算命令

```bash
PY=/tmp/elfenv/bin/python
D=<HOME>/rea-work-20261108/evidence/2026-11-17-sandbox-funcs
SB=<TRAE_ROOT>/resources/app/modules/sandbox/trae-sandbox
ATH=<TRAE_APP>/ai-agent/bin/agent-tool-host
$PY $D/elfhelp.py $SB sym 0x1abd81 0x1adfab 0x1036a5 0x1007c0 0x11b815 0x122279
$PY $D/elfhelp.py $SB str 0x36df8 0x3822a 0x225c5 0x2300f 0x37f52
$PY $D/disasm.py $SB 0x1036a5 0x1d40 | grep -E 'call|rip'
$PY $D/disasm.py $SB 0x1007c0 0x17e   # get_launcher_path
grep -iE 'evaluate_script|browser_use|snapshot-bridge' \
  2026-11-17-function-string-map/agent-tool-host-function-strings.tsv
```

## 查不到 / 边界

- `agent-tool-host` stripped，无 symtab，拿不到 demangle 后的 Rust 真名；函数以 FDE 起点定址 + `file!()` 源码路径命名，这是该二进制能达到的最细粒度。
- bwrap 各参数**运行时的具体路径值**（`<src>/<dst>/<dir>`）来自 profile 与环境变量，静态只确定参数名顺序与默认 launcher，具体值需运行时读 profile 文件（`get_profile_path` 指向的配置），本次未做运行时抓取（按单步 5 分钟交付约束）。
- `--version`/`bubblewrap` 版本比较的具体阈值串在 rodata `0x36e86` 连续区，静态可读到字面但版本判定分支的逻辑值未在本次展开。
