# 独立复核发现（2026-11-19）

复核对象：`reports/FINAL-CONCLUSION-CARD.md` 的 5 条关键结论。
判决三态：`PASS`（证据充分）/ `FAIL`（证据不支持或有反证）/ `NOT_ASSESSED`（证据不足）。
说明：本文所有 `path:line` 均为实际打开过的证据，路径相对 run 根；`~/.trae-cn/...` 为报告沿用的家目录记法，临时验签脚本按文件名标注（未归档于 run 根）。

---

## 结论 1 · Execute 转发闭环 —— PASS

**实际打开的证据**：`work/harness-ffi/probe_full.c:61-74`、`:288-299`；`evidence/2026-11-18-probe-archive/hst/fwd.py:4-5,17-28`；`evidence/2026-11-18-probe-archive/hst/fwd.log:2-5`；`evidence/2026-11-18-probe-archive/hst/fwd2.log:151-156`；`evidence/2026-11-18-probe-archive/hst/full1.log:140,182,187`。

**理由**：源码写出 `FWD_IN`+触发 `FWD_TRIG` 并在收到 `/Execute` 时改用转发响应（`probe_full.c:288-289`），转发器以 grpcio 真连 toolhost:9000，两端日志有跨进程往返的真字节（`fwd.log:3` rsp=16=`0a04226f6b…`、`fwd2.log:154` `fn=16`、`fwd2.log:156` Toolhost ready）与启动全绿（`full1.log:140` 7+16 skills、`:182` 67 modules/31 tools、`:187` IPC started），闭环成立。

## 结论 2 · BootConfig 全字段被接受 —— PASS

**实际打开的证据**：`evidence/2026-11-18-probe-archive/hst/boot_ok.json`（python 复算=1844 B、恰好 21 顶层键）；`evidence/2026-11-18-probe-archive/hst/full1.log:10,21`；`reports/2026-11-16-harness-crate-surface.md:1947-1971,865`。

**理由**：被接受样例实测 21 顶层键、harness 报 `boot-config update applied version=1`（`full1.log:21`）且 IPC server bound（`full1.log:10`），两事实均真；边界在于 serde 无 `deny_unknown_fields`，`ERR:None`+`applied` 只证"配置未报错并被应用"，字段名合法性靠逐键类型探针定性（报告 `surface.md:975` 已自述此边界），未见把 fatal 当成功。

## 结论 3 · sandbox CLI 指错根因 —— PASS

**实际打开的证据**：`reports/2026-11-16-harness-crate-surface.md:3761-3804`；`reports/FINAL-CONCLUSION-CARD.md:69-75`；`evidence/2026-11-18-probe-archive/ecs_hz/all_scripts_concat.txt:57,67`；并在 ecs-hz 主机现读原始 strace.log 与 execution.json（远端路径不在本文列）。

**理由**：ecs-hz 原始 strace 显示 `execve` 的 argv0 是裸 `/usr/bin/bwrap`（`TRAE_SANDBOX_CLI_PATH=/usr/bin/bwrap`），bwrap 不认 `exec` 子命令、把 `exec` 当程序在 PATH 里逐个寻找全 ENOENT，直接解释 `bwrap: execvp exec: No such file`；修正脚本指向 trae-sandbox（`:57`）后 execution.json 为 `exitCode=0 / sandboxImplType=ns / outcome=completed`，根因判定（指错对象，非缺 helper）与"修正后真执行成功"均被独立复核坐实。

## 结论 4 · 双表左移关系 —— PASS

**实际打开的证据**：`evidence/2026-11-18-probe-archive/hst/bp_tables.txt:3-69`；`reports/FINAL-CONCLUSION-CARD.md:79-82`。

**理由**：对 32 槽逐槽机械复算：`SERVER[k]==CLIENT[k+1]`（k=0..30）mismatches=[]、`SERVER[31]=0x1`、CLI/SRV 表头仅差 +8，左移关系精确成立（AHANET 表 `:85` 跳号与本结论无关）。

## 结论 5 · JWT 验签归属 —— PASS

**实际打开的证据**：`reports/2026-11-16-harness-crate-surface.md:3855-3886`；`reports/FINAL-CONCLUSION-CARD.md:89`；家目录 `~/.trae-cn/trae-jwt-token`（本次解码）；`~/.trae-cn/attachments/..._wheshell.hpccube.com_RsaKeyExpireTime_....txt`（本次打开）；临时脚本 `verify_jwt2.py:1-27`、`selfcheck_jwt.py:1-12`（源码本次阅读）。

**理由**：token 实测 917 B、`{"alg":"RS256","typ":"JWT"}`、签名段 683 base64=512 B=4096-bit、`exp=1795008853`（2026-11-18 已过期），本机唯一私钥线索是第三方 wheshell.hpccube.com 附件（内容为运行时替换的占位符，盘上无真 PEM、无其他私钥）；验签脚本逻辑正确，归属结论的决定性独立依据是位数差——3072-bit key 最多产 384 B 签名，不可能匹配 512 B 的 token 签名，`SIG_MATCHES_TOKEN=False` 无误（但原始 stdout 未归档，见新问题）。

---

## 复核员发现的新问题

1. **因果倒置表述（对应结论 2）**：报告 `reports/2026-11-16-harness-crate-surface.md:865` 称"一旦宿主回了真 SERVER 表并接受 BootConfig，towel IPC 服务真的绑上了"，把"接受 BootConfig"当成 IPC bound 的前因；但 `full1.log:10` 的 `[towel] IPC server bound`（02:35:35.198）早于 `:21` 的 `boot-config update applied`（02:35:35.249）约 51 ms。两事实都真、结论 2 的并列陈述无误，但报告暗示的"先接受 BootConfig 才绑上"因果方向不成立。

2. **tool_count 口径随运行漂移（对应结论 1）**：grep 全部 `hst/*.log`，`tool_count=30` 出现 23 处（多为 11-17 的 `c1_p*`/`c2_p*`/`ev_*` 旧日志，如 `c1_p19.log:170`），`tool_count=31` 仅 5 处（`full1.log:182`、`fwd1.log:175`、`fwd2.log:181`、`cloudtest.log:182`、`traceif2.log:199`，即结论 1 引用的 FWD/full 运行）。结论卡写 31 与其所引运行一致、非伪证，但"67 modules/31 tools"不是整个证据集的恒值，跨日志引用时需注明口径。

3. **两份关键原始产物未归档，归档内不可独立复算（对应结论 1、5）**：FWD_OUT 被探针消费后 unlink（逻辑见 `probe_full.c:61-74`），证据包只留 `fwd.log:2-5` 的响应头 hex、无完整 CommandResponse 体；JWT 验签的 `SIG_MATCHES_TOKEN=False`/`SELF_SIGN_VALID=True` 原始 stdout 无落盘日志，仅报告转述（`surface.md:3860`），本会话 PRIV 未设、`~/.trae-cn/attachments` 盘上只有占位符而无法复跑。两者目前分别靠"fwd.log 真 hex+跨进程日志"和"位数差决定性论据"补证，结论仍成立，但建议归档原始响应体与验签 stdout 以便后续无脚本复算。
