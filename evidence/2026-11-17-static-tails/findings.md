# 2026-11-17 静态收尾：A1 / A2 / A4

工作区：`<HOME>/rea-work-20261108`
证据目录：`evidence/2026-11-17-static-tails/`
二进制：`<TRAE_APP>/ai-agent/libharness.so`（A1/A2）、`.../libai_agent.so`（A4）
环境：`/tmp/elfenv/bin/python`（pyelftools 0.33、capstone 5.0.7）

## 判决速览（终稿）

| 项 | 判决 |
|---|---|
| A1 | **查到写入点，但只写 0/1/2，未见写 3**。`0xda310d0: xchg byte ptr [rbx+0x10], al` 是已确认的唯一状态字节写点；调用者传入 `rbx=rdi=0xe191600`。状态 3 的运行时写入路径 **查不到**。 |
| A2 | 两个谓词均已完整反汇编；数值语义清楚，**具体 enum 变体名查不到**（二进制无符号名/字符串证据）。 |
| A4 | **查不到可靠函数起点/终点**。10 个 `BB_IPC_`/`BP_IPC_` lea 引用已定位；4/5 指定站点有 padding 候选起点，但 prologue 反证表明候选均为 mid-instruction；终点定界查不到。已交付 `function_starts.tsv` 与可复用脚本。 |

## A1：状态字节写入点

### 关键地址与数值

- GOT `0xe172a70` → data `0xe191600`（文件 off `0xe18e600`）。
- 表项布局：`+0x00` 对象指针，`+0x08` 链指针，`+0x10` 状态字节（文件初值 `0xff`），`+0x11` lazy guard（文件初值 `0x00`），步长 `0x18`。
- 写入函数：`0xda31040`（GOT `0xe15c958` 的 target；caller 传 `rdi=表项基址`）。
- 真正写状态字节：
  - `0xda3104a: mov cl,1`
  - `0xda3104c: xor eax,eax`
  - `0xda3104e: lock cmpxchg byte ptr [rdi+0x11], cl` — guard 0→1 才进入首次初始化；非 0 跳 `0xda31103`。
  - `0xda3109e: mov byte ptr [rsp+7],3` — helper 输出初值 3（未见候选）。
  - `0xda310b0: call 0xda31ca0` — 聚合所有 provider 的返回值到 out。
  - `0xda310bc..0xda310cd`：out 映射 `3→0, 2→2, 1→1, 0→0, other→1`。
  - `0xda310d0: xchg byte ptr [rbx+0x10], al` — **状态字节写点**。
  - `0xda310fd: mov byte ptr [rbx+0x11],2` — guard 置 2（已初始化）。
- 已初始化分支：
  - `0xda31103: cmp al,2; jne 0xda3111c`
  - `0xda31107: movzx eax,byte ptr [rbx+0x10]; cmp al,2; sete cl; inc cl; xor edx,edx; test al,al; cmove ecx,edx`
  - 返回映射：`state 0→0, 1→1, 2→2, 其他(含3)→1`；caller 只测 `al` 非零。
- provider 聚合 `0xda31ca0`：
  - `0xda31dd3: call qword ptr [rax+0x20]` 调每个候选；
  - `0xda31dd6..0xda31dee`：old=初值 3；`old==3` 时 out=ret；否则 ret 相同则保持，不同则降级为 1：`out = (old==3) ? ret : ((old==ret) ? ret : 1)`。
  - 因此：`state=2` 当且仅当所有参与 provider 一致返回 2；`state=1` 当存在分歧或任一返回 1；`state=0` 当无候选（out 仍 3）或全部返回 0/3。

### 3 的判决

全量扫描 `scan_state_writes.py`（20,811,339 条指令）未见对 `0xe191610` 的 rip 直接写；定向扫描 `scan_targets.py` 全 .text 未见 `byte ptr [reg+0x10], 3` 写模式；已确认 writer `0xda31040` 的写值集合只有 `{0,1,2}`。**状态 3 的运行时写入路径查不到**；gate 允许 3 更像兼容 sentinel，而非此 writer 的产物。

### 扫过的模式

1. rip 引用 `0xe191600/0xe191610/0xe172a70`，以及 addend 落在 `0xe191000..0xe191fff` 的 GOT slot；
2. 经 `0xe172a70` GOT 指针加载的寄存器（`r14/r15/rdi`）访问 `+0x10`；
3. `mov/xchg/cmpxchg byte ptr [reg+0x10], imm` 中 imm=3；
4. 直接 `call 0xda31040` 与经 `0xe15c958` 的间接调用；
5. 反汇编 `0xda31040`（writer）、`0xda31ca0`（provider 聚合）、`0xda319b0`（节点构造）、`0x7c6d500..0x7c6eb00`（调用点）。

## A2：两个谓词反汇编结论

### `0xda2fbb0`（短谓词，完整函数 9 字节）

```
0xda2fbb0: push rax
0xda2fbb1: mov qword ptr [rsp], rdi
0xda2fbb5: mov al, 1
0xda2fbb7: cmp sil, 2
0xda2fbbb: je 0xda2fbc5
0xda2fbbd: mov rdi, rsp
0xda2fbc0: call 0xda2e6a0
0xda2fbc5: pop rcx
0xda2fbc6: ret
```

语义：第二参数 `sil` = 状态字节；`==2` 时直接返回 true（al=1），否则把 `rdi` 原对象指针装进单元素数组，交给 `0xda2e6a0` 做 registry/vtable 检查。调用点 `0x7c6def1` 传的是 `rdi=[r14]`, `sil=状态字节`。

`0xda2e6a0` 语义：查全局 registry（`0xe17bf98` 等），按 `[+0x28]` 的 1/2 选策略（1=默认，2=替代），最终跳 `[vtable+0x28]`。全局 mode 2 选择替代策略。

### `0xda733c0`（工厂/回退选择器，完整函数 8 字节）

```
0xda733c0: mov rax, [0xe1f47a0]
0xda733c7: cmp rax, 2
0xda733cb: lea rdx, [0xe157700]        ; 默认 vtable（no-op: +0x18=0xda73410 xor eax,eax;ret, +0x20/+0x28=ret）
0xda733d2: cmove rdx, [0xe1c7108]      ; mode==2 时取安装的 vtable
0xda733da: lea rax, [0x2ae9ffa]        ; 默认对象：.rodata panic 串 "RwLock reader count overflow..."（占位/哑对象）
0xda733e1: cmove rax, [0xe1c7100]      ; mode==2 时取安装的对象指针
0xda733e9: ret
```

调用点 `0x7c6dfdc: call [0xe15c938]` 后用返回的 `(rax, rdx)` 作为 `(this, vtable)`，调 `[rdx+0x18]`/`[rdx+0x18]` 后续方法。

### enum 名判决

- `0xda2fbb0` 的 `cmp sil,2`：状态字节枚举值 2。二进制中无对应枚举符号名；**具体变体名查不到**。
- `0xda733c0` 的 `cmp rax,2`：全局 `0xe1f47a0` 为 2 时启用已安装后端；默认分支是 no-op vtable + `.rodata` 的 Rust panic 串 `0x2ae9ffa`。**具体变体名查不到**，静态只能确定为“启用替代后端/禁用 no-op 回退”的数值状态。

## A4：无 FDE 区的函数起点/终点扩展（终稿）

### 字符串引用定位（已闭合）

`find_ipc_refs.py` 用 RIP-relative LEA/MOV 原始模式 `[\x48-\x4f][\x8d\x8b][\x05\x0d\x15\x1d\x25\x2d\x35\x3d]` 扫描 `.text`，目标地址命中 `.rodata` 中的 `BB_IPC_`/`BP_IPC_` 出现位置。共 19 个字符串出现点、10 个代码引用：

| 引用地址 | 串地址 | 前缀 |
|---|---|---|
| 0xc4f3402 | 0x2b147f6 | BB_IPC_ |
| 0xc4f4325 | 0x2b14a49 | BP_IPC_ |
| 0xc4f433e | 0x2b14a5a | BP_IPC_ |
| 0xc4f4357 | 0x2b14a75 | BP_IPC_ |
| 0xc4f4418 | 0x2b14a90 | BP_IPC_ |
| 0xc4f4431 | 0x2b14aa1 | BP_IPC_ |
| 0xc4f444a | 0x2b14abc | BP_IPC_ |
| 0xc4f5e3b | 0x2b14e36 | BP_IPC_ |
| 0xc4fab98 | 0x2b147f6 | BB_IPC_ |
| 0xc4fd712 | 0x2b15123 | BB_IPC_ |

注意：Rust 字符串常量在 `.rodata` 连续拼接、无 NUL 分隔；引用地址对应的是 `lea` 指令地址（如 `0xc4f3402`）而非字符串起始地址 `0x2b147e6`。

### 5 个指定 lea 站点的边界判决

- `0xc4f3402`：padding 候选起点 `0xc4f2be1`（前最近 call target `0xc4f1a34`）；候选首条 `je`，是 mid-instruction，拒绝。
- `0xc4f4325`/`0xc4f4418`：padding 候选起点 `0xc4f385c`（前最近 call target `0xc4f3d10`）；候选首条 `add r13d,ecx`，是 mid-instruction，拒绝。
- `0xc4fab98`：0x8000 窗口内无 candidate；前最近 call target `0xc4fa3dc` 首条为真实 prologue（`push rbp/r15/r14/r13/r12/rbx; sub rsp,0x108`），但线性反汇编未落到站点，不能确认归属。
- `0xc4fd712`：padding 候选起点 `0xc4fd369`（前最近 call target `0xc4fd3d2`）；候选首条 `add r9d,...`，是 mid-instruction，拒绝。
- 终点：所有“起点”线性反汇编到下一处 `0xcc` 时都落到 `0xc5570c2`（长度约 400 KB），明显跨函数失步；**终点定界查不到**。

### 扫过的方法/模式

1. 从站点向前找 `0xcc` padding run，capstone 线性反汇编校验落到站点；
2. 从站点向前找 direct call target（raw `E8 rel32`，238,854 个），检查首条是否 prologue；
3. 向前 0x20000 内扫描 7 种 6–10 字节 prologue 签名（`55 41 57 41 56 41 55 41 54 53` 等），测试能否线性落到站点；
4. 站点后找最近 `0xcc` padding + 近邻 `ret/jmp` 作终点；
5. 对 `call qword ptr [rip+disp32]` 按 capstone 实测 6 字节处理（不是 7），避免 RIP 目标与边界偏移错一位。

### 产物

- `function_starts.tsv`：10 个引用的 `ref_addr/string_target/string_prefix/call_target_before/padding_start_candidate/prologue_verified_start/end/verdict`。`—` 表示查不到。
- `find_ipc_refs.py`：字符串引用定位脚本（可复用）。
- `func_bounds.py`：padding + 线性反汇编校验 + 终点定界脚本（可复用；当前版本会把假起点当候选，需按 TSV verdict 过滤）。
- `ipc-refs.json`/`ipc-refs.txt`、`five-sites-bounds.json`/`five-sites-bounds.txt`：原始扫描输出（中间态，终点列不可信）。

### 终止原因

按收敛纪律，同一问题已做 2 个实验（padding 线性校验、call target/prologue 校验），未得到可信起点/终点，故交付“查不到 + 已扫模式”而非继续开第三条新方法。