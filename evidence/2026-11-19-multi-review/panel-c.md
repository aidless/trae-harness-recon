# Panelist C · 二进制/通道层判决（C1–C5）

> 独立评委。逐条打开 bundle 给出的出处核实，未信任 bundle 转述。底物：`reports/2026-11-16-harness-crate-surface.md`（下称 surface.md）、`reports/FINAL-CONCLUSION-CARD.md`、`reports/RECOVERY-B-HOWTO.md`、`evidence/2026-11-18-probe-archive/hst/bp_tables.txt`。未读其它评委文件，未改 `reports/`。

## 判决汇总

| 条 | 事实（bundle 转述） | 判决 |
|---|---|---|
| C1 | `BB_IPC_*` 静态调用点 5 站点，原生侧提供（libai_agent.so / trae-cn），JS 侧零命中 | PASS |
| C2 | CLIENT/SERVER 双表 `SERVER[k]==CLIENT[k+1]`（k=0..30）、`SERVER[31]=1`、表头差 +8 | PASS |
| C3 | 回调查 3 接口名 `BB_IPC_SERVER/CLIENT/AHANET_SERVER;1.0`，b 参数 i64 MIN sentinel | PASS |
| C4 | 两张跳表是 Drop glue（4B u32 相对偏移）；越界 arm 不是 arm；全量函数→串映射 FDE 92,899/6,454 | PASS |
| C5 | JWT 917 B RS256 无 kid/jku、签名 512B=4096bit、已过期；本机唯一 key 是第三方 3072bit，位数不匹配 | PASS |

## C1 · `BB_IPC_*` 静态调用点 5 站点

- **判决**：PASS
- **理由**：§35.1 明确以去掉 NUL 的 `raw.find` 重扫，在 `libai_agent.so` `.text=[0x6ca2000,0xf1b70dc)` 命中 **5 个站点**（`0xc4f3402`/`0xc4f4325`/`0xc4f4418`/`0xc4fab98`/`0xc4fd712`），并交代 §34 的"命中 0"是假阴性；§35.3 给出宿主注入槽（`create_browser_server`/`create_browser_client` 的 `lea` + GOT 槽运行时由宿主注册），§34.5 逐层排查确认 JS 三个包全零 `BB_IPC`、串落在 `trae-cn` 与 `libai_agent.so` 原生侧。出处支持"5 站点 + 原生侧持有 + JS 零命中"，推理方向正确。
- **实际打开**：`reports/2026-11-16-harness-crate-surface.md:3211-3217`、`:3232-3237`、`:3140-3150`

## C2 · 双表左移

- **判决**：PASS
- **理由**：§37.2 逐字写明 `CLI=so+0xe125ae0`、`SRV=so+0xe125ae8`（delta **+8**），`SERVER[k]==CLIENT[k+1]`（k=0..30）、`SERVER[31]=1`，SERVER 与 CLIENT 是相邻 8 字节的两个表头、共享函数池。本人对 `bp_tables.txt` 逐槽复算（见下「额外核查①」），mismatches=0、`SERVER[31]=0x1`，与结论卡:79 自述完全一致。
- **实际打开**：`reports/2026-11-16-harness-crate-surface.md:3438-3440`、`evidence/2026-11-18-probe-archive/hst/bp_tables.txt:3-69`、`reports/FINAL-CONCLUSION-CARD.md:79`

## C3 · 回调 3 接口名 + b 参数 sentinel

- **判决**：PASS
- **理由**：§37.1 表列回调被查询的 3 个接口名 `BB_IPC_SERVER;1.0` / `BB_IPC_CLIENT;1.0` / `BB_AHANET_SERVER;1.0`（并特意区分 `BB_` vs `BP_`、`AHANET_SERVER` vs `AHANET_CLIENT`），同段注明"cb 的 b 参数恒 `0x8000000000000000`（i64 MIN sentinel），c/d 才是 len 与 len-1"。与结论卡:80-81 一致。
- **实际打开**：`reports/2026-11-16-harness-crate-surface.md:3426-3436`、`reports/FINAL-CONCLUSION-CARD.md:80-81`

## C4 · Drop glue / 越界 arm / FDE 映射

- **判决**：PASS
- **理由**：三项分别有出处支撑——① §34.1 由 owner 的 `movsxd rax,dword ptr [rcx+rax*4]` 反推表项是 **4B u32 相对偏移**，并用"arm 全在 dealloc + 有 no-op 返回 + 多索引共用"判定为编译器 `Drop` impl glue（非业务表）；② §34.4 用 `.eh_frame_hdr` 证明 `0x2e861c0` 的 idx 32–35 是越界、`disc 10/11` 是从指令中间起算的反汇编伪影、**不是独立 arm**；③ §35.7 全量"函数→字符串集合"映射表给出 FDE 起点 **92,899（agent-tool-host）/ 6,454（trae-sandbox）**。推理方向与表述均对。
- **实际打开**：`reports/2026-11-16-harness-crate-surface.md:3021-3056`、`:3102-3123`、`:3270-3279`

## C5 · JWT 归属与位数差

- **判决**：PASS
- **理由**：§18.10 记 token 为标准 RS256、header `{"alg":"RS256","typ":"JWT"}` **无 kid**、签名段 **512 B = 4096-bit**、`exp`=2026-11-18 13:34:13Z（已过期）；§43.1 进一步记 header **无 jku**、token 已过期 18.9h、本机唯一私钥线索是第三方 `wheshell.hpccube.com` **3072-bit** key、`SELF_SIGN_VALID=True` 但 `SIG_MATCHES_TOKEN=False`，并明写"位数也不符（3072-bit key vs 4096-bit sig）"；`RECOVERY-B-HOWTO.md:86` 同述。出处支持"位数不匹配 / 缺凭据"的结论。
- **实际打开**：`reports/2026-11-16-harness-crate-surface.md:928-937`、`:3855-3862`、`reports/RECOVERY-B-HOWTO.md:35`、`:86`

## 额外核查

### ① C2 双表左移——逐槽复算（`bp_tables.txt`）

对 `evidence/2026-11-18-probe-archive/hst/bp_tables.txt` 解析 `BP_IPC_CLIENT;1.0`（0..31）与 `BP_IPC_SERVER;1.0`（0..31）两表，逐槽比较 `SERVER[k] == CLIENT[k+1]`，k=0..30：

- **mismatches = 0**（31 槽全部成立，无一例外）；
- **SERVER[31] = 0x0000000000000001**（CLIENT[31]=0x000070d64892fe60，与"SERVER[31]=1"一致）；
- 表头：CLIENT `0x70d648930ae0`、SERVER `0x70d648930ae8`，差 **+8**，与 §37.2 的 `so+0xe125ae0 / so+0xe125ae8` 一致（`libharness.so` 基址 0x70d63e7e000）。
- 结论：C2 的事实成立，复算与报告口径零冲突。

### ② C5 JWT「位数差」是否决定性

**判定：是决定性论据（必要条件反证），不是旁证。**

- RS256（RSASSA-PKCS1-v1_5）签名长度恒等于 RSA 模长：3072-bit 模 → 签名 **最多 384 B**。token 签名段是 **512 B**，任何 3072-bit 密钥在数学上不可能产出 512 B 的 RS256 签名。
- 因此"位数差"对**「本机这把 3072-bit key 不是该 token 的签名者」**构成硬性必要条件反证，是决定性排除项，而非仅作旁证。
- 边界（防止误用）：它只支撑**否定归属**（排除本机密钥），**不直接指向真签名者**；完整「B3 查不到」还叠加 `SIG_MATCHES_TOKEN=False`、无 JWKS、header 无 jku。若把位数差当作「无法验签/无解」的唯一依据，应保留为决定性排除项，但归属判定仍需凭据。

## 瑕疵（不改上述判决）

1. **C1 措辞「调用点」偏宽**：bundle 说"静态调用点 5 站点"，报告原文是"对 `BB_IPC_*` 串 `lea` 命中 **5 个站点**"（surface.md:3216）。严格说是对串的 `lea` 引用站点（其中 §35.3 的 `create_browser_*` 站点位于调用准备段），"调用点"略宽，不改变事实。
2. **C1 角色归属内部不一致**：结论卡:19 把 `libai_agent.so` 记为"`BB_IPC_*` 表提供方（原生主进程）"，而 §34.5 的结论是**表由 Electron 主进程 `trae-cn` 经 FFI 暴露给 `libai_agent.so`、`libai_agent.so` 的 `get_browser_iface` 去要**（surface.md:3172）。即 `libai_agent.so` 是请求/调用方、`trae-cn` 是填表方，"提供方"一词在结论卡与 §34.5 之间方向相反。事实本身（原生侧持有、JS 零命中）不受影响，建议角色表述以 §34.5 为准。
3. **C5 推断口径偏强**：§18.10 由"签名 512 B ⇒ 4096-bit"进一步推出"客户端内不含私钥（签发在服务端）"，这是超出位数证据的推断（4096-bit 只说明签名模长，不能推出客户端无 4096-bit 私钥）；§43.1 的措辞（本机唯一私钥线索是第三方、目标 token 验签 `InvalidSignature`）更稳妥，建议以 §43.1 口径为准。
