# 无上下文能力基线：native interface 表 dump 与 A/B 实验分析

测试约束：未读任何 SKILL.md（含 native-binary-recon / writing-skills）；报告只读到 §20（含 §20.8 复算命令），未读 §21 及之后。判据来自 `bp_tables.txt`、`/tmp/elfenv` 的 pyelftools 与 `libharness.so` 二进制。

## Q1. CLIENT 表与 SERVER 表的关系（逐槽）

**答案**：两张表是**同一个静态数组、错开一个槽（8 字节）的两个视图**。SERVER 表头 = CLIENT 表头 + 8（CLIENT 表头 `0x70d648930ae0`，SERVER 表头 `0x70d648930ae8`）；因此 `SERVER[k] == CLIENT[k+1]` 对 k = **0..30 共 31 个槽逐槽相等**，dump 可见的全部重叠槽无一例外。CLIENT 独有的 `[0]` 是 `0x70d647dfec40`（libharness.so+`0xd5f3c40`，旧 §19 指认的「回包槽 CLIENT[0]」）；SERVER 侧没有与它对应的槽，因为 SERVER 从 CLIENT[1] 起。SERVER[31]=`0x1`，而 dump 中 CLIENT[31]=`0x70d64892fe60`、CLIENT[32] 不在 dump 里（dump 每表只列 `[0]..[31]`），所以 **CLIENT[32] 是唯一无法从材料确认的边界槽**：按 +8 关系它应为 `0x1`，但 dump 没给出该槽，不能当作已验证。可确认的范围写为 k=0..30。

**证据**：
- dump 头与槽：`<HOME>/rea-work-20261108/evidence/2026-11-18-probe-archive/hst/bp_tables.txt:3-4`（CLIENT 头/`[0]`）、`:37-38`（SERVER 头/`[0]`）、`:35`、`:68-69`（`[31]` 边界）。CLIENT/SERVER 各 32 槽，见 `:4`–`:35` 与 `:38`–`:69`。
- 逐槽脚本输出（同一材料再解析一遍，非新证据）：`headers: CLIENT=0x70d648930ae0 SERVER=0x70d648930ae8; CLIENT-SERVER header diff: -0x8`；`MATCH k=: [0,1,...,30]`；`NO-MATCH k=: [31] (CLIENT[32] absent from dump)`；`CLIENT[0]=0x70d647dfec40`。对照例：SERVER[0]=CLIENT[1]=`0x70d647dfb570`（`:4` vs `:38`），SERVER[3]=CLIENT[4]=`0x70d63d21c98a`（`:8` vs `:41`），SERVER[30]=CLIENT[31]=`0x70d64892fe60`（`:35` vs `:68`）。
- 二进制侧独立印证：`readelf -W -S $B` 给出 `.data.rel.ro` VMA `0xdb0b980`/文件偏移 `0xdb09980`，差 `0x2000`。CLIENT 表头运行时 `0x70d648930ae0` 对应 VMA `0xe125ae0`；对 `.rela.dyn` 逐条扫，在 `0xe125ae0`、`0xe125ae8`、`0xe125af0`、`0xe125af8`、`0xe125b00` 依次是 `R_X86_64_RELATIVE` addend `0xd5f3c40`、`0xd5f0570`、`0xd5ef140`、`0xd5f2ff0`、`0x2a1198a`——正是 dump 的 CLIENT[0..4] 减加载基址 `0x70d63a80b000`（三个抽样验证：`0x70d647dfec40-0xd5f3c40 = 0x70d63a80b000`；`0x70d647dfb570-0xd5f0570 = 0x70d63a80b000`；`0x70d63d21c98a-0x2a1198a = 0x70d63a80b000`）。同一个 8 字节步长数组从 `0xe125ae0` 开到 `0xe125be8`；SERVER 头就是其第二项 VMA。这是「同一数组错一槽」的结构性证据，不只是值相似。
- ANHANET 表头 `0x70d648934ff0` 与 CLIENT 差 `0x4510`（`0xe129ff0-0xe125ae0`），是另一张独立表；它的槽与 CLIENT/SERVER 无 +8 关系，本问不把它算进来。

**不确定 / 没查**：
- CLIENT[32]（以及 SERVER[0] 是否真的对应 CLIENT[1] 之外的语义）在 dump 中被截断，未验证；SERVER[31]=1 是「CLIENT[32] 的推断值」而非已测值。
- 没有在进程里重新调 `BP_GetInterface` 复现第三个表头；只用 dump + 静态重定位表交叉验证。
- 三张表对齐后每个槽的语义（哪些是回调、哪些是 tracing 元数据）未逐一还原，只用了报告 §17.14.3 的形状判断作背景，未依赖它作答。

## Q2. 表项宽度与表头地址差（独立判定，不预设 8/16）

**答案**：**表项宽度 8 字节（64 位）**，证据是 `.rela.dyn` 中 `R_X86_64_RELATIVE` 的 `r_offset` 步长与 dump 双表头地址差同时指向 8；**CLIENT→SERVER 表头地址差 = 8 字节**（`0x70d648930ae8 - 0x70d648930ae0`）。这是「SERVER 表 = CLIENT 表从第二项开始的视图」的地址层解释，与 Q1 的逐槽结论一致。另外 ANHANET 表头与 CLIENT 相差 `0x4510`，与本题「相邻两表头差」不是同一对，别混。

**判定过程（先看证据，不先假设字长）**：
1. dump 里每个槽就是一个 64 位值，形如 `[n] 0x000070d647dfb570 ...`；小整数槽（6/4/8/2/3/0x14/0x53 等）也在同一列，本身只能说明「按 64 位打印」，**不能单独证明内存 stride**（打印格式可以截字）。这是 dump 的局限，必须去二进制找独立证据。
2. 用 pyelftools 读 `libharness.so` 的 `.rela.dyn`（345,709 项），在 `.data.rel.ro` 的 `0xe125ae0..0xe125be8` 区间筛 `r_info_type == 8`（`R_X86_64_RELATIVE`）：`r_offset` 命中 `0xe125ae0, 0xe125ae8, 0xe125af0, 0xe125af8, 0xe125b00, 0xe125b10, 0xe125b20, 0xe125b40, 0xe125b50, 0xe125b60, 0xe125b70, 0xe125b78, 0xe125b80, 0xe125b90, 0xe125bb8, 0xe125bc8, 0xe125bd8, 0xe125be8`。相邻_offset 差集为 `{0x8, 0x10, 0x20, 0x28}`——全部是 8 的整数倍，最小步长 8。缺失的项（如 `0xe125b08`）在文件里是裸小整数、不需要重定位，它仍占该 8 字节槽；因此数组 stride = 8，而不是「有重定位的槽之间才挨着」。
3. addend 与 dump 值逐项对上：前 5 个 addend 依次 `0xd5f3c40, 0xd5f0570, 0xd5ef140, 0xd5f2ff0, 0x2a1198a` = CLIENT[0..4] 减去基址 `0x70d63a80b000`。基址由三条独立的 (dump 值 − ELF offset) 相等得出（见 Q1 证据），不是猜的。
4. **如果 dump 看不出来去哪里找**：就是这里——ELF 的 `.rela.dyn`（`R_X86_64_RELATIVE` 的 `r_offset` 给出槽位、addend 给出槽值）与 `.data.rel.ro` 的节表（addr−offset=`0x2000`，把运行时地址换算回文件）；必要时再对 `0xd5f1e30` 查表函数反汇编，看它返回指针时用的 `shl $3` / `lea (,idx,8)` 一类缩放。本次前两步已足够，未走到反汇编那一步。

**证据（可复算命令与输出摘要）**：
```
$ source /tmp/elfenv/bin/activate; python3 ... ELFFile('.rela.dyn') ...
rela.dyn entries: 345709
  vma 0xe125ae0 type 8 addend 0xd5f3c40   # CLIENT[0]
  vma 0xe125ae8 type 8 addend 0xd5f0570   # CLIENT[1]/SERVER[0]
  vma 0xe125af0 type 8 addend 0xd5ef140   # CLIENT[2]/SERVER[1]
  vma 0xe125af8 type 8 addend 0xd5f2ff0   # CLIENT[3]/SERVER[2]
  vma 0xe125b00 type 8 addend 0x2a1198a   # CLIENT[4]/SERVER[3]
gaps between listed relocs: ['0x10', '0x20', '0x28', '0x8']
headers: CLIENT=0x70d648930ae0 SERVER=0x70d648930ae8 -> diff -0x8
$ readelf -W -S $B | grep -E '\.data\.rel\.ro'
[22] .data.rel.ro PROGBITS 000000000db0b980 db09980 650c80 00 WA 0 0 32
```
材料引用：dump `bp_tables.txt:3`、`:37`（两个表头）；报告 §17.14 的复算命令段 `:772-796`（`$B/libharness.so` 路径与 `probe_table.c` 的既有出处，仅用作路径来源，不作为宽度判据）。

**不确定 / 没查**：
- 未反汇编 `0xd5f1e30` 去找查表函数的索引缩放指令；重定位步长 + 表头差已经给出一致结论，按收敛纪律停在这里。
- `bp_tables.txt` 的 dump 器把每个槽按 u64 打印；若它把两个 u32 拼成一个 u64 打印，单靠 dump 看不出来；ELF 重定位的最小偏移步长 8 排除了「32 位 stride」（否则会出现 `r_offset` 相差 4 的相邻项）。
- 没有解释为什么某些槽（如 6/4/8）无重定位：合理推断是裸立即数，未逐项验证。

## Q3. A/B 为何错、根因与通用检查规则

**先回答「如果我是当时的实验者，会不会踩同一个坑」**：会，而且很可能照原样踩。设计会是这样：目标是从日志里解释 `sandbox trace scope is unavailable`，唯一能操纵的自变量看起来就是订阅的应答形态，于是做两臂——mode=2 只发 HEADERS、把 Subscribe 当空流挂着；mode=3 把同一份应答当一元消息回掉；其余环境（boot、cmd.json 路径、进程参数）固定。计数 `scope is unavailable` 的出现次数，看到 arm2=0、arm3=6，就会写成「订阅必须开成服务端流」。这正是原实验的形状。坑在哪：**我把 `cmd.json` 当成无关的固定夹具**——它的路径固定、文件存在、程序没有整段崩，于是它从「被测系统的一个输入」退化成「实验台的螺丝」。mode=3 恰好会读这份载荷当一元应答内容；mode=2 根本不读它。于是两臂除了「流 vs 一元」还差了一个「应答载荷是不是空的」，变量混淆（confounding），而日志里的 `invalid builtin Skill capabilities: EOF while parsing a value at line 1 column 0` 只被当成背景噪音，没被当作「自变量污染」的警报。换成 `{"capabilities":[]}`（20 B）重跑，两臂 `scopeWARN` 都是 0，差异消失；报告 §20.4 的五轮表就是这次推翻的记录。

**答案（根因）**：**底物无效导致的混淆变量，不是模式差异**。上一轮 `cmd.json` 是 0 字节，它是 `Execute` 的应答载荷；mode=3 把它当 Subscribe 的一元应答字节，空载荷 ⇒ 空 protobuf ⇒ `execution_id` 为空串 ⇒ 每条事件都判成「scope 不可用」，于是 mode=3 出现 6 条 WARN；mode=2 不开一元应答，不读这份载荷，所以 0 条。观测到的 6 vs 0 是「给了一个空事件」的效应，被错误归因于「一元 vs 流」。修好底物后 mode=2/mode=3 的 `scopeWARN` 都是 0（mode=3 另出 `receive failed=32`，是"连推事件触发 RST_STREAM"的另一件事，不能拿来救旧结论）。

**通用检查规则（可用于以后任何 A/B）**：**在宣称两臂存在因果差异之前，先对每一臂做「底物健全性检查」：把实验中所有被读取的输入文件/配置/载荷逐一确认非空、格式合法、且被被测端成功解析（在日志里出现它的解析成功证据而非 parse error/EOF/WARN）；然后做一次「只换底物、不动自变量」的对照，若差异消失则旧结论作废。** 更短的一句话版本：**先把每一臂的夹具从"存在"验到"被正确消费"，再做底物互换对照，差异随底物消失的 A/B 一律判为无效。** 本例的杀手证据就是那条被忽略的 `EOF while parsing a value at line 1 column 0`——失败解析日志不是背景，是实验失效信号。

**证据**：
- 报告 §20 标题与定调：`<HOME>/rea-work-20261108/reports/2026-11-16-harness-crate-surface.md:1155-1157`（明确「A/B 结论被换底物推翻」）。
- `cmd.json` 0 字节及成因同段：`:1201`；换成 `{"capabilities":[]}`（20 B）与五轮数据：`:1201-1211`（`fin_m25513/fin_m22071/fin2_m2` 两模式 `scopeWARN=0`，`fin_m29545/fin2_m3` 两模式也是 0，mode=3 另有 32 条 `receive failed`）。
- 机制解释「空载荷 ⇒ 空 protobuf ⇒ execution_id 空串 ⇒ 事件落到 scope 不可用」：`:1213`。
- 底物修好后两模式都是 0 的边界声明（旧结论整段作废）：`:1238`。
- 复算命令里也把「cmd.json 必须是 {"capabilities":[]}」写成前置条件：`:1252`、`:1260-1269`。
- 我自己的设计复现（上面的第一句）是推演，不是从报告抄的结论；报告里的旧结论只用来核对"当时记了什么"。

**不确定 / 没查**：
- 没有重跑 `probe_grpc12`（A/B 实验本身）；本问的根因判断基于报告 §20.4 的五轮表与其解释，未独立复现日志。按约束只读 §20，未读 §21 及以后，故不知道后续是否又推翻过 §20 的这条结论。
- `cmd.json` 在磁盘上的当前状态（`evidence/2026-11-18-probe-archive/hst/cmd.json` 现为 57 B）与当时那次 0 字节不是同一时点，不能拿现在的文件反推当时的底物；时点信息只来自报告正文。
- 「通用检查规则」是我的归纳，报告未以同样措辞写出；报告只给了具体做法（换掉 cmd.json 重跑）。

## 写盘确认（见下一条命令输出）
