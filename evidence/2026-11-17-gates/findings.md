# 三关阈值：静态判定 + 已有活体 A/B（2026-11-17）

## 静态（libharness.so，全量反汇编确认）

**谓词 1 = `0xda2fbb0`（7 条指令）**：
```
push rax; mov [rsp],rdi; mov al,1
cmp sil,2; je +skip
mov rdi,rsp; call 0xda2e6a0     ; 非 2 走断言/日志辅助
skip: pop rcx; ret
```
⇒ 只有 `sil == 2` 时干净返回 true；其余值进入 `0xda2e6a0`。
调用点 `0x7c6dexx`：`sil = [r14+0x10]`（state byte），与 gate② `∈{1,2,3}` 取交集后 ⇒ **state byte 必须恰好为 2**。

**谓词 2 = `0xda733c0`（7 条指令）= 分派器不是谓词**：
```
mov rax,[0xe1f47a0]; cmp rax,2
lea rdx,[default]; cmove rdx,[0xe1c7108]
lea rax,[default]; cmove rax,[0xe1c7100]
ret
```
返回 (rax,rdx) vtable 对；调用方 `call [rdx+0x18]` 才是「是否 warn」的最终判定。
⇒ gate③ 的体现是「全局 backend==2 时换一套 vtable 实现」，不是固定布尔。

**gate① 计数**：站点 1 `cmp rax,3; ja skip`；站点 2 `cmp rax,1; jbe skip`。

## 活体 A/B（已有，来自上一轮 push 数实验）

`probe_grpc15 g_mode=1 g_pmode=19`，每 1 s push 一次：
| pushes | warn 条数 | count= 序列 |
|---|---|---|
| 2 | 2 | 1,2 |
| 6 | 3 | 1,2,4 |
| 12 | 4 | 1,2,4,8 |

⇒ 计数门是**指数节流**（只在 1/2/4/8… 点打印）；旧记「每轮固定 4 条」是 12 pushes 的采样假象。

## 三关总判据

`scope is unavailable` 打印 ⟺
1. 本流累计事件计数是 2 的幂且过 `cmp rax,3`/`cmp rax,1` 上界（站点 1/2 阈值不同）；且
2. `[0xe191600+0x10]` 状态字节 == 2（gate② 的 {1,2,3} 与 gate③ 的 `cmp sil,2` 交集）；且
3. backend 全局 `0xe1f47a0` 对应 vtable 的 `+0x18` 方法返回 true。

静态证据：`/tmp/a3.py` 反汇编原文。活体证据：上一轮 `/tmp/hst/*` 三档 push 日志。

## 追加：state byte 写点已由另一路静态扫描闭合（23:37）

- `0xda310d0: xchg byte ptr [rbx+0x10],al`，调用者 `rbx=rdi=0xe191600`（经 GOT `0xe172a70`）。
- writer `0xda31040`：`lock cmpxchg [rdi+0x11],1` 首个初始化；`mov [rbx+0x11],2` 完成标志。
- helper `0xda31ca0` 聚合 provider：`call [rax+0x20]`，out 初值 3；
  映射 `3→state0`、`2→state2`、`1→state1`、`0→state0`。
- ⇒ state=2 ⇔ 所有 provider 一致返回 2；state=1 ⇔ 有分歧；state=0 ⇔ 无 provider 或全 0/3。
- 状态 3 未见运行时写入（`out=3` 只是内部初值，写回前映射为 0）。
- 具体 enum 变体名查不到（无符号/字符串证据），只能记为数值 0/1/2。
