# Panelist B · 工具链执行层复核（2026-11-19）

> 无上下文独立评委。范围：bundle B 块 B1–B6。逐条打开出处，不信任 bundle 转述。
> 被审报告：`reports/FINAL-CONCLUSION-CARD.md`；主证据：`reports/2026-11-16-harness-crate-surface.md`；探针证据包：`evidence/2026-11-18-probe-archive/`。

## 判决表

| 条 | 事实（bundle 摘要） | 判决 | 一句理由 |
|---|---|---|---|
| B1 | toolhost 命令链 host 目标真执行 `TOOLCALL_OK\n1000\n/tmp/th4`，exitCode=0 | **PASS** | §38.1 记录 start 补齐全参后 `output="TOOLCALL_OK\n1000\n/tmp/th4\n"`、`exitCode=0`，与结论卡完全一致。 |
| B2 | owner=session_id(field4) 字符串前缀 + 进程内 registry；跨 owner poll/stop → TOOL_EXECUTION_FAILED | **PASS** | §32.1 逼出 field4=session_id，§32.3 实测跨 owner `poll`/`stop` 均 `TOOL_EXECUTION_FAILED`，结论卡口径正确。 |
| B3 | 四端口 9000 gRPC / 9001 HTTP JSON configure / 9003 MCP JSON-RPC / 19400 volo Thrift TTHeader；三个 sub-schema 查不到 | **PASS** | §36.1 四端口实测成立，§38.2–38.4 逐一记录 9003 extensionId+params、9001 body、19400 方法名三处查不到。 |
| B4 | ecs-hz 真执行 `SANDBOX_OK\n0\n<iZbp…>` exitCode=0、sandboxImplType=ns、outcome=completed；根因=CLI 指错 | **PASS** | §41.2 修正后输出与退出码逐项吻合，§41.1 用 strace 证明 `exec` 子命令属 trae-sandbox 而原 CLI 指了裸 bwrap。 |
| B5 | 文件真隔离（readOnlyPaths 拦）/ 网络假隔离（--share-net 不拦） | **PASS** | §42.2 实测一真一假：`/tmp` 写被 `Read-only file system` 真拦，`networkDefault:"deny"` 下 curl 仍 HTTP=200。 |
| B6 | 宿主替身 Execute 转发闭环、完整启动链全绿 | **PASS** | §37.3/37.4 转发与启动链成立，证据日志 fwd.log/fwd2.log/full1.log 逐行命中。 |

## 逐条证据（实际打开的 path:line）

### B1 · PASS
- 出处：`reports/2026-11-16-harness-crate-surface.md:3496`（§38.1 表格，`output="TOOLCALL_OK\n1000\n/tmp/th4\n"`、`exitCode=0`）、`:3499-3502`（请求脚本 `echo TOOLCALL_OK; id -u; pwd`，target `host`）。
- 复核：`reports/2026-11-16-harness-crate-surface.md:3600`（§38 第二处复述，同值）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:55`。
- 结论卡自述边界（经 §38.1 fwd 通道等价注入、非 agent loop 自发）与证据一致，无夸大。

### B2 · PASS
- 出处：`reports/2026-11-16-harness-crate-surface.md:2806-2818`（§32.1，wire-type 错法逼出 field4=`session_id`）、`:2842-2850`（§32.3 隔离实测表，跨 owner `poll`/`stop` 均 `TOOL_EXECUTION_FAILED`，`listOwned` 空）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:52`。
- 推理方向正确：隔离机制确为「字符串前缀 + 进程内 registry」，非 token/句柄。

### B3 · PASS
- 四端口：`reports/2026-11-16-harness-crate-surface.md:3310-3314`（§36.1 实测表：9000 gRPC / 9001 HTTP/1 JSON / 9003 JSON-RPC MCP / 19400 volo Thrift TTHeader）。
- 三个查不到：`:3507-3527`（§38.2 9003 extensionId+params 两轮实验用尽）、`:3529-3538`（§38.3 9001 body schema 统一吞错）、`:3540-3560`（§38.4 19400 volo 方法名未恢复）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:61-67`。
- 三处「查不到」与证据自述边界一致，无以未查充已查。

### B4 · PASS
- 真执行：`reports/2026-11-16-harness-crate-surface.md:3782-3785`（§41.2，`output="SANDBOX_OK\n0\niZbp16eyelqh1v49ak0kgcZ\n"`、`exitCode=0`、`sandboxImplType:"ns"`、`outcome:"completed"`、`sandbox_impl.json={"impl":"ns"}`）。
- CLI 指错根因：`reports/2026-11-16-harness-crate-surface.md:3768-3776`（§41.1，strace 摘录 + 根因判定），`:3793-3796`（§41.4 明确推翻 §40.3「缺 helper」改为「CLI 指错对象」）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:72-75`（含 `:75`「CLI 指错对象，非缺 helper」）。
- 推理方向正确：§40.3 的旧结论被 §41 用 A/B（改指 trae-sandbox 后真跑通）推翻，修正链完整。

### B5 · PASS
- 出处：`reports/2026-11-16-harness-crate-surface.md:3817-3824`（§42.2 权限边界表：`readOnlyPaths:["/tmp"]` → `Read-only file system` 真拦；`networkDefault:"deny"` → curl `HTTP=200` 未拦，并与 §35 bwrap `--share-net` 互证）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:74`。
- 结论卡「文件真隔离/网络假隔离」的定性与实测一致。

### B6 · PASS
- 出处：`reports/2026-11-16-harness-crate-surface.md:3442-3467`（§37.3 转发机制、§37.4 完整启动链，`tool_count=31`）。
- 证据日志（逐行打开）：`evidence/2026-11-18-probe-archive/hst/fwd.log:2-5`（`rsp=16` `0a04226f6b…`、`rsp=136`）、`hst/fwd2.log:154-156`（`[FWD] Execute fn=16 first=0a04`、`SENT[unary] 83 bytes ret=0`、`Toolhost process is ready response="ok"`）、`hst/full1.log:140`（7+16 skills）、`:182`（67 modules/31 tools）、`:187`（towel IPC started）。
- 被审自述：`reports/FINAL-CONCLUSION-CARD.md:82`。
- 结论卡「完整启动链全绿」与三份日志的读数一致。

## 额外查证

### ① tool_count 口径漂移（结论卡 31 / 旧日志 30）
- 独立复算：`grep -rn "tool_count=" evidence/2026-11-18-probe-archive/hst/`
  - `tool_count=31` 仅 5 处，全部来自 2026-11-18 的 FWD/full 运行：`hst/full1.log:182`、`hst/fwd1.log:175`、`hst/fwd2.log:181`、`hst/cloudtest.log:182`、`hst/traceif2.log:199`。
  - `tool_count=30` 出现在 23 个文件，绝大多数是 2026-11-17 的 `c1_p*`/`c2_p*`/`ev_*` 旧日志（如 `hst/c1_p20.log:170`、`hst/c2_p2.log:166`）。
- 结论卡 `:82` 所引底物正是 `full1.log:182`（31），写 31 与其所引运行逐字一致。
- **判定：口径差异，不构成伪证。** `tool_count` 是随运行配置漂移的读数（11-17 运行为 30，11-18 FWD/full 运行为 31），不是恒值；结论卡并未把它当全证据集恒值引用，跨日志引用时才需注明口径。

### ② B4「CLI 指错根因」的 strace 原始证据
- `reports/2026-11-16-harness-crate-surface.md:3768-3774`（§41.1）内联了 strace 摘录：`execve("/usr/bin/bwrap", ["bwrap","exec","--storage-path",…,"--sandbox-impl","ns",…])` 及 bwrap 逐路径 `ENOENT`，足以支撑「`exec` 是 trae-sandbox 子命令、原 CLI 指错」的根因判定。
- 但证据包 `evidence/2026-11-18-probe-archive/ecs_hz/all_scripts_concat.txt` 内**没有** strace 原始输出：全文件 161 行，`grep -r strace` 在证据包内 0 命中；`:57` 仅为修正后的启动脚本 `TRAE_SANDBOX_CLI_PATH=/tmp/thr/app/modules/trae-sandbox`，`:67` 仅为 `SANDBOX_OK` 请求脚本。
- **判定：根因有支撑，但形式是报告 §41.1 的内联摘录，未以独立 raw strace 日志落盘归档。** 仍由 §41.2 的 A/B（改指 trae-sandbox 后 SANDBOX_OK exitCode=0）交叉印证，判决不变。

## 瑕疵（结论对，表述/口径瑕疵，不改判决）

1. **bundle/委派标签错位**：tool_count 漂移事实实际归属 **B6**（`结论卡:82` 的「67 modules/31 tools」），bundle B 块并未单列该事实；委派把它写作「B3 的 tool_count」属标签误标。
2. **B4 出处引用不精确**：bundle 给 `evidence/ecs_hz/all_scripts_concat.txt:57,67` 作为 B4 出处，这两行只支撑「修正后的运行脚本」，不支撑「strace 根因」；strace 证据仅存于 `surface.md §41.1` 内联文本，归档内无 raw 日志。
3. **B4 结论卡截断**：`结论卡:73` 写 `SANDBOX_OK\n0\n<iZbp…>` 为截断式，原文是 `SANDBOX_OK\n0\niZbp16eyelqh1v49ak0kgcZ\n`；省略号不影响事实。

## 复算命令

```bash
grep -n "TOOLCALL_OK" reports/2026-11-16-harness-crate-surface.md
grep -rn "tool_count=" evidence/2026-11-18-probe-archive/hst/ | sort
grep -rn "strace" evidence/2026-11-18-probe-archive/ ; # 期望：0 命中
```
