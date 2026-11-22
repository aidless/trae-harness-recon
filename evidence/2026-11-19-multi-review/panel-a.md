# Panelist A 判决（协议结构层 · 无上下文独立评委）

- 评委：Panelist A；范围：A1–A5；判决口径：PASS / FAIL / NOT_ASSESSED（bundle §判决标准）。
- 方法：不信任 bundle 转述，逐条打开出处核实；surface.md 用 grep 定位 § 号后再读局部。
- 底物：`reports/FINAL-CONCLUSION-CARD.md`（结论卡）、`reports/2026-11-16-harness-crate-surface.md`（surface）、`evidence/2026-11-18-probe-archive/hst/boot_ok.json`。

## 逐条判决

### A1 — `CommandResponse` 六字段（1 result / 2 binary / 3 code varint / 4 error_message / 5 mime_type / 6 binary_size varint）
**PASS**。§22.6 的 16 字节实测 hex `0a04226f6b221200180022002a003000` 逐字段对上六字段（含 field3=`code`=0 varint、field6=`binary_size`=0 varint），§34.2 又用 `readBinaryFile` 正面样例钉死 binary/mime_type/binary_size 的字段号，与结论卡六字段一致。
实际打开：
- `reports/2026-11-16-harness-crate-surface.md:1538-1542`（§22.6，16B 实测逐字段对上六字段）
- `reports/2026-11-16-harness-crate-surface.md:3062-3074`（§34.2，keys 1–6：`binary`/`mime_type`/`binary_size`）
- `reports/2026-11-16-harness-crate-surface.md:1293-1302`（§21.1 wire-type 表，见瑕疵）
- `reports/FINAL-CONCLUSION-CARD.md:32`（CommandResponse 六字段行）

### A2 — `ExecuteCommandRequest` 四字段（field1 命令名 / field2 参数JSON / field3 / field4）
**PASS**。§22.5 明确四字段（1=命令名全名匹配、2=参数 JSON 字符串、3=空、4=session owner），§19.3 的 health 调用逐字节读出同样的 field1–4，结论卡同一结构的四字段成立。
实际打开：
- `reports/2026-11-16-harness-crate-surface.md:1524-1531`（§22.5 四字段表，含 field4=session owner）
- `reports/2026-11-16-harness-crate-surface.md:1083`（§19.3 health 调用 `field1..field4` 逐字节）
- `reports/FINAL-CONCLUSION-CARD.md:31`（CommandRequest 四字段行）

### A3 — `SandboxTraceEvent` 七字段（1 session_id/2 request_id/3 execution_id/4 sandbox_impl_type/5 event_name/6 categories map<string,string>/7 metrics map<string,double>）
**PASS**。§23.4 给出七字段号与类型的定稿表，§26.4 用四组对照把 f6 定为 `map<string,string>`、f7 定为 `map<string,double>`（value=fixed64），与结论卡逐字段一致。
实际打开：
- `reports/2026-11-16-harness-crate-surface.md:1728-1740`（§23.4 七字段定稿表）
- `reports/2026-11-16-harness-crate-surface.md:2005-2024`（§26.4 map 类型正面证据）
- `reports/FINAL-CONCLUSION-CARD.md:33-36`（SandboxTraceEvent 七字段 + map entry 说明）

### A4 — BootConfig 顶层 21 键 + BootUserInfo 7 + BootUserAccount 4 + BootSaasConfig 1，被接受样例 1,844 B
**PASS**。实测 `boot_ok.json` 正好 1844 B、顶层 21 键；§30.2/§30.4/§30.5 分别把 BootUserInfo 7 项、BootUserAccount 4 项、BootSaasConfig 1 项全解，§30.6 完整 userInfo 被 `applied=1` 接受，与结论卡一致。
实际打开：
- `evidence/2026-11-18-probe-archive/hst/boot_ok.json`（`wc -c`=1844；`python json` 顶层键数=21）
- `reports/2026-11-16-harness-crate-surface.md:2530-2546`（§30.2 BootUserInfo 7/7）
- `reports/2026-11-16-harness-crate-surface.md:2564-2584`（§30.4 BootUserAccount 4/4、§30.5 BootSaasConfig 1/1）
- `reports/2026-11-16-harness-crate-surface.md:2592-2601`（§30.6 完整 userInfo 被接受）
- `reports/FINAL-CONCLUSION-CARD.md:40-43`

### A5 — serde FIELDS 在 `.data.rel.ro` 16B 步长、字段名 `.rodata` 无 NUL
**PASS**。§30.1 明写「§29.2 断言 32 字节步长。实际是 16 字节，`[+0]=ptr`、`[+8]=len`」并给出相邻 8 字节窗口自证；§29.2 明写字段名在 `.rodata` 连续拼接、无 NUL 分隔、必须按 len 切片。A5 两半均有出处支持。
实际打开：
- `reports/2026-11-16-harness-crate-surface.md:2515-2528`（§30 标题 + §30.1，32B→16B 推翻并自证）
- `reports/2026-11-16-harness-crate-surface.md:2380-2385`（§29.2，16B 步长 + 无 NUL + 按 len 切片）
- `reports/2026-11-16-harness-crate-surface.md:2494`（§29 边界，无 NUL）
- `reports/FINAL-CONCLUSION-CARD.md:41`

## 额外查：A5「曾误判 32B 后推翻」记录
**PASS**。surface §30 明确记录了这次推翻：
- 标题 `reports/2026-11-16-harness-crate-surface.md:2515`：「§29 的『32 字节步长』是错的」；
- `reports/2026-11-16-harness-crate-surface.md:2517-2519`（§30.1）：「§29.2 断言『32 字节步长』。实际是 16 字节……按 32 字节读会把每个数组隔项跳过」；
- `reports/2026-11-16-harness-crate-surface.md:2380`（§29.2 内也留了删除线标注「原记『32 字节步长』是错的，见 §30.1」）。
记录存在且表述清楚，判决 PASS。

## 瑕疵（不影响上述判决）
- **A1**：bundle 标「结论卡:29-31」，但 CommandResponse 六字段实际在 `FINAL-CONCLUSION-CARD.md:32`（29–31 是章节标题/CommandRequest 行）。另 bundle 只引 surface §21，而 §21.1 的 wire-type 错法当时把字段 3/6 误判为「不存在」（`:1300`）；六字段是靠 §22.6 正面实测 + §34.2 才最终坐实的，单看 §21 会得出相反结论。事实正确，出处引用需补 §22.6/§34.2。
- **A2**：bundle 标「结论卡:28」指向章节标题行（「## 3. 三张关键 protobuf 结构」），四字段内容实际在 `:31`。surface 引用写「§19.3」，但 §19.3 标题是「HPACK 解码」，字段表实质在 §22.5（§19.3 只有 health 那一次的四字段逐字节读出）；「ExecuteCommandRequest」与结论卡「CommandRequest」为同一结构的两种命名。
- **A3**：bundle 引 surface §23，而 §23.6 当时把 f6/f7 判为「packed repeated 且无正面对照」，map 类型是 §26.4 才用正面证据修正的；单看 §23 会看到旧结论。结论卡的 map 表述正确。
- **A5**：bundle 引「§30/§31」，但「无 NUL」的表述主要在 §29.2（`:2384`/`:2494`），§30 只覆盖 16B 步长的推翻；§31 与 serde FIELDS 无直接关系。属引用分节偏差，事实正确。
