# GREEN 验证：native-binary-recon skill 新变体题

**任务**：验证刚增强的 skill `<HOME>/.dsh/skills/native-binary-recon/SKILL.md`（151 行）在**新变体问题**上是否真可用——定位字符串 `invalid builtin Skill capabilities` 的全部 lea 引用站点，并回答 4 问。本题与 skill Example（定位 `sandbox trace scope is unavailable` 的 lea 站点）不同：换一个串、且是新的判断。

**验证方式**：答案全部从二进制重新实测，未读 `<HOME>/rea-work-20261108/reports/` 下任何报告。

## 目标二进制

- 题给路径 `<HOME>/rea-work-20261108/work/harness-ffi/libharness.so` 不存在。
- `find <HOME> -name libharness.so 2>/dev/null | head -1` 未在本机命中；全盘定位到实际路径：

```
/usr/share/trae-cn/resources/app/modules/ai-agent/libharness.so
```

- 该文件为 236MB stripped ELF64 x86-64（sha256 前段 `6d75473a…4c`），`.text` 约 163MB。
- Python 环境：`source /tmp/elfenv/bin/activate`（pyelftools 0.33 + capstone 5.0.7，已验证可用）。

关键 section：

| section | sh_addr | sh_offset | sh_size |
|---|---|---|---|
| `.text` | 0x3e59000 | 0x3e59000 | 0x9cb03bc (~163MB) |
| `.rodata` | 0x1149000 | 0x1149000 | （sh_addr==sh_offset，VA 恒等于文件偏移） |
| `.eh_frame` | 0x2d4f208 | 0x2d4f208 | 0x110855c |
| `.eh_frame_hdr` | 0x2b01a2c | 0x2b01a2c | 0x24d7dc |

## 1. 该串的 VA

串 `invalid builtin Skill capabilities`（34 字节，**无 NUL 结尾**，在 `.rodata` 中连续拼接）的起始 VA 为：

```
0x126264d
```

- 串在 `.rodata` 相对偏移 0x11964d，文件偏移 0x126264d。
- 因 `.rodata` 的 `sh_addr == sh_offset`，VA 恒等于文件偏移；用 `ro.data()` 与原始 raw `find` 双重确认，串前一字节是 0x24（`$`），上下文为：

```
deadline\x00$invalid builtin Skill capabilities: \xc0\x00
```

- **关键**：lea 真实引用目标不是串首 0x126264d，而是 **0x126264c**（VA-1，即含 `$` 前缀的字面量基址）。

## 2. 真实 lea 站点

### 方法一：字节预筛（skill §2，只是候选）

扫描整个 `.text`，匹配 REX 前缀（0x40–0x4f）+ `0x8d` 或裸 `0x8d`，`mod=00 rm=101`（RIP-relative），且 target ∈ {VA, VA-1}：

```
候选 2 个：
  0xaca6bc1  size=7  rex=0x48  bytes=48 8d 35 84 ba 5b f6   → 0x126264c
  0xaca6bc2  size=6  rex=None  bytes=8d 35 84 ba 5b f6       → 0x126264c
```

**只报预筛候选数是不够的**——0xaca6bc2 是与 0xaca6bc1 重叠的伪站点（从 0x8d 开始的 6 字节编码，实际是上一条 lea 指令的第二个字节起的“半截指令”）。

### 方法二：局部线性反汇编剔伪（skill §2，交叉验证）

从该站点的 FDE 函数起点 0xaca66a4 起做局部线性反汇编（capstone，`detail=False`，即 skill 强调的 `disasm_lite`，防全量反汇编 OOM）：

- **0xaca6bc1**：落在指令边界（前一条 `mov qword ptr [rsp+0x18], rax` 结束于 0xaca6bbc+5=0xaca6bc1），反汇编出：

```
lea rsi, [rip - 0x9a4457c]   →  0xaca6bc1 + 7 + (-0x9a4457c) = 0x126264c
```

**真实站点**。

- **0xaca6bc2**：不在指令边界——它落在 0xaca6bc1 那条 lea 指令的**中间**（从第 2 字节 0x8d 起）。这是「REX.W 7B 真实 vs 从第 2 字节 0x8d 起的 6B 伪」的经典重叠伪站点，**剔除**。

### 结论

**真实 lea 站点 = 1 个，地址 `0xaca6bc1`。**

补充排除遗漏：对目标 VA 做 ±0x40 近邻扫描，附近仅 3 个不同 target（VA-50、VA-1、VA+38，各 2 种编码），VA-1（0x126264c）即本串字面量基址，无 VA-2 等其它偏移引用，故无遗漏。

## 3. FDE 函数起点与 size（skill §4，用 .eh_frame_hdr 判）

- `.eh_frame_hdr` 头部：`ver=1`，`eh_frame_ptr_enc=0x1b`，`fde_cnt_enc=0x3`，`lsearch_enc=0x3b`。
  - `eh_frame_ptr` 字段 @ +4（pcrel sdata4）
  - `fde_count` @ +8 = **301818**
  - binary-search table @ +12，每项 8 字节（il、fp 两字段各 pcrel sdata4）
  - 表项 il 单调不减（`nonmonotonic=0`），二分查找可靠。
- 对目标 0xaca6bc1 二分查找 → **entry index 209163**，其 `il`（初始位置）= **0xaca66a4**。

**该 FDE 函数起点 VA = `0xaca66a4`。**

- FDE size（address_range）用「下一 FDE 起点 − 本 FDE 起点」求：
  - 本 FDE（idx 209163）起点 0xaca66a4
  - 下一 FDE（idx 209164）起点 0xaca6e6c
  - **FDE size = 0x7c8（1992）**

校验：目标 0xaca6bc1 ∈ [0xaca66a4, 0xaca6e6c)，成立。

## 4. 伪站点剔除说明

候选 **0xaca6bc2**（6 字节编码 `8d 35 84 ba 5b f6`）反汇编出来是**伪影**——它并非落在指令边界，而是落在真实站点 **0xaca6bc1** 那条 7 字节 `lea rsi, [rip+...]` 指令的**第 2 字节（0x8d）**处。即：从 0xaca6bc2 开始的 6 字节只是同一条 lea 指令的“后半截”，是一个重叠的伪站点。

剔除判据（skill §2 纪律）：**先字节预筛得候选，再用局部线性反汇编从指令边界复核**。只有落在指令边界、且整条指令反汇编自洽的才算真实站点。0xaca6bc1 落在边界且自洽（`lea rsi, [rip - 0x9a4457c]`，7 字节，`rip + 7 - 0x9a4457c = 0x126264c`），保留；0xaca6bc2 落在前一指令中间，剔除。

## 命令与 skill 纪律对应

**关键命令**（节选）：

```bash
source /tmp/elfenv/bin/activate
# 定位字符串：.rodata 用 ro.data() 找裸串（不加 \x00，串无 NUL 结尾）
#   find "invalid builtin Skill capabilities" → 相对偏移 0x11964d → VA 0x126264d
# 字节预筛：扫描 .text，REX 0x40-0x4f+0x8d 或裸 0x8d，mod=00 rm=101，RIP-rel
#   → 候选 0xaca6bc1 / 0xaca6bc2
# 局部线性反汇编：从 FDE 起点 0xaca66a4 起，capstone detail=False
#   → 0xaca6bc1 真，0xaca6bc2 伪
# .eh_frame_hdr：fde_count@+8，二分表@+12（每项 8B，pcrel sdata4）
#   → idx 209163，il=0xaca66a4；下一 idx 209164，il=0xaca6e6c，size=0x7c8
```

**skill 纪律如何帮避开坑**：

1. **§1 裸字节定位（不加 `\x00`）**——本题串**无 NUL 结尾**且与相邻串连续拼接。若按习惯加 `\x00` 去搜，会直接漏掉该串。用裸串字节定位才命中，避免了「找不到串」的失败。
2. **§2「字节预筛只是候选，必须局部线性反汇编剔重叠伪站点」**——预筛给出 2 个候选，但 0xaca6bc2 是落在 0xaca6bc1 指令中间的重叠伪站点。正是这条纪律要求交叉验证，才没把伪站点当成真实引用报出去（只报预筛候选数会多报 1 个假站点）。
3. **§2 `disasm_lite(detail=False)` 防 OOM**——`.text` 约 163MB，全量反汇编会 OOM（实测峰值 5.25GB / rc=137）。改用从 FDE 起点起的局部线性反汇编，既完成交叉验证又不触发 OOM。
4. **§4 用 `.eh_frame_hdr` 判 FDE 起点**——不依赖逐条解析 `.eh_frame` 记录（其内部 CIE/FDE 指针编码易解析错位，实测按绝对 IL 搜 0 命中），改用 `.eh_frame_hdr` 二分表直接定位 FDE 起点，并用相邻项求 size，稳定可靠。

**踩过并纠正的坑**（验证过程实录）：

- `fh.read()` 在 `ELFFile(fh)` 解析后文件指针已偏移，导致 raw 文件偏移基准错 0x10（把 VA 误算成 0x1262643d）。纠正：用 `ro.data()` 或先 `seek(0)` 再读。
- `.eh_frame_hdr` 表头结构：`fde_count` 在 **+8** 而非 +4（+4 是 `eh_frame_ptr` 字段），纠正后才正确读出 301818 项。
- `.eh_frame` 内部 FDE 指针编码非绝对（按 8 字节绝对 IL 搜索 0 命中），改用 `.eh_frame_hdr` 相邻项差求 size，绕开该解析难点。

## 验证结论

skill 在新变体题上**可用**：裸字节定位、字节预筛 + 局部线性反汇编交叉剔伪、`.eh_frame_hdr` 判 FDE 起点，三步均按 skill 所教手法实测通过，答案自洽。

- 串 VA：`0x126264d`（实际 lea 目标字面量基址 `0x126264c`）
- 真实 lea 站点：**1 个，`0xaca6bc1`**
- 所在 FDE：起点 `0xaca66a4`，size `0x7c8`
- 伪站点：`0xaca6bc2`（落在 0xaca6bc1 指令中间，已剔除）

GREEN_DONE sha256=4d476f2da899a519
