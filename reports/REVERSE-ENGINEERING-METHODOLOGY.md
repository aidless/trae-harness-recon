# 从 stripped 二进制恢复私有协议：30 轮逆向的六条可复用手法

> 案例：Trae-CN 桌面版的 `libharness.so`（236 MB，release 构建）、`agent-tool-host`（98 MB，stripped）、`trae-sandbox`（24 MB，带 debug_info）。全部结论来自本地实测，证据可复算。本文只谈**方法**，不依赖读者熟悉这个具体产品。

---

## 引子：没有符号、没有文档、没有 reflection，怎么开始？

目标是搞清楚一个闭源桌面 agent 的内部协议：主进程与工具进程之间怎么通信、protobuf 字段分别叫什么、配置结构有哪些必填项、沙箱到底隔离了什么。手里只有几个 stripped 的 `.so`/可执行文件，没有源码、没有调试符号、gRPC 服务还关了 reflection。

30 轮之后，协议层 16 项全部闭合。回头看，真正起作用的不是更高级的反编译器，而是六个朴素手法，以及贯穿始终的一条纪律：**把「看起来成功」和「真成功」分开**。

---

## 手法一：strings 是首选工具，不是最后的手段

第一反应往往是上 Ghidra/Hopper 全量反编译。但 `libharness.so` 是 **release 构建却保留了完整 Rust `file!()` 调试路径**——`.rodata` 里直接存着 `harness/server/src/modules/lite/super_completion_query.rs:257` 这样的常量。两条 `strings` 命令就拿到了：

- 全部 protobuf 结构声明（`struct CommandRequest with 4 elements`）；
- 150+ 个 gRPC 命令名（`icube.common.commands.*`）；
- 所有 schema 字段名（`session_id`/`execution_id`/`outputLimitBytes`…）；
- 所有环境变量开关（`TOOLHOST_*` 34 个、`PREVIEW_PROXY_*`）。

原本估计要 16 GB RAM、`-Xmx12g`、2–6 小时的 Ghidra 全量反编译，被 2 分钟的 `strings` 取代。**教训：先问二进制里有没有现成的字符串证据，再决定要不要上重型工具。** release 构建保留调试路径这件事比想象中常见。

⚠️ 一个必须避开的坑：`.rodata` 里的字段名是**连续拼接、无 NUL 分隔**的（`accountrefreshTokenexpiredAt…` 连成一串）。如果扫描脚本用 `s.encode()+b'\x00'` 当 key 去找，会得到「0 命中」的假阴性——我们据此误判过一次「某符号不存在」，后来去掉 NUL 要求才发现 5 个命中站点。**连续拼接串必须按长度切片，不能靠 NUL 结尾。**

---

## 手法二：wire-type 错法——让 parser 自己吐出字段名

protobuf 里一个字段只有编号，没有名字。传统做法是猜：把字符串塞进 field 3，看服务端报什么错，再对照候选名。慢且不可靠。

更快的办法是**故意给错误的 wire type**。给一个本应是 `string`（wire type 2）的字段喂 varint（wire type 0），prost（Rust 的 protobuf 库）会报：

```
CommandRequest.session_id: invalid wire type: Varint (expected LengthDelimited)
```

报错里直接写出了**字段名**。逐号试一遍，整张表就出来了：

| 字段号 | 报错 | 真名 |
|---|---|---|
| 1 | `command_id: invalid wire type…` | command_id |
| 4 | `session_id: invalid wire type…` | session_id(owner) |
| 5/6/7 | `tool  not found` | 不存在 |

反向也成立：给 varint 字段（`code`、`binary_size`）喂 LengthDelimited，报 `expected Varint`，把这两个数字字段也钉死了。

这个方法对 **serde（JSON）同样有效**：给 bool 字段喂 `true`、给 string 字段喂 bool，报错会写 `invalid type: boolean true, expected struct BootUserAccount`，既暴露字段名又暴露类型。BootConfig 的 21 个顶层键 + 三张嵌套结构就是这么一个个逼出来的。

---

## 手法三：serde FIELDS 数组定位——从 `.data.rel.ro` 切出真字段名表

strings 能拿到字段名，但拿不到「哪些字段属于哪个 struct、按什么顺序」。Rust serde 派生实现会在 `.data.rel.ro` 里放一张 FIELDS 静态数组，每项是一个 `(ptr, len)`。找到它就能拿到精确字段名表。

三个必须踩对的细节：

1. **步长是 16 字节**（`[+0]=ptr` 的 RELATIVE 重定位 addend、`[+8]=len`），不是 32——我们按 32 扫过一轮，把相邻两项错位配对，解出的「结构」完全错乱，还据此写了错误结论（后来在报告里加了删除线）。
2. **按 len 切片**，不靠 NUL（同手法一）。
3. **和代码侧对表**：找到 `lea r8,[rip+disp]` 指向数组基址、紧邻 `mov r9d,7`（元素个数）的指令，才能确认「这张 7 项数组属于 BootUserInfo」。

这套方法最终闭合了 `BootUserInfo`（7/7）、`BootUserAccount`（4/4，其中 `tenantId` 和 `tenant_id` 是两个不同字段）、`BootSaasConfig`（1/1）。

---

## 手法四：strace 判 ENOENT——区分「缺件」和「指错对象」

沙箱执行报 `bwrap: execvp exec: No such file or directory`。直觉结论是「缺一个叫 exec 的辅助程序」，于是花时间去找/补这个 helper。

`strace -f -e trace=execve -s 512` 一眼推翻：实际 argv 是

```
execve("/usr/bin/bwrap", ["bwrap","exec","--storage-path",...,"--config-name",...,
  "--shell-path","/bin/bash","--sandbox-impl","ns","--command-line",...])
```

`exec --storage-path --config-name --shell-path --sandbox-impl --command-line` 这五个参数的子命令**属于 trae-sandbox，不属于裸 bwrap**。根因是环境变量 `TRAE_SANDBOX_CLI_PATH` 指错了对象——本该指向 `trae-sandbox` 二进制，却指向了 `bwrap`。改成正确路径后 shell 立刻真执行成功。

同时纠正了一个旧结论：trae 自带的 bwrap 是 **0.11.0 / GLIBC_2.28**（不是先前记的 0.9.0 / 2.38 不兼容），在目标机上完全能跑。

**教训：「file not found」先看完整 argv 再下结论。** 缺件和指错对象的修法完全相反，而 strace 是唯一能当场分辨的工具。

---

## 手法五：双表槽位——从 interface 表结构还原隐藏关系

原生侧的 `BB_IPC_CLIENT;1.0`/`BB_IPC_SERVER;1.0` 是两张 interface 表，通过 `BP_GetInterface` 注入。dump 出来逐槽判 section 后发现：

```
SERVER[k] == CLIENT[k+1]   (k=0..30)
SERVER[31] = 1
```

即 SERVER 表就是 CLIENT 表**左移一位**，共享同一批函数和名字池，只差一个槽位偏移。这解释了此前一个诡异现象：同一个 handle 用 `[0]` 在 CLIENT 表里能发包，在 SERVER 表里语义完全错位。

还有两个坑值得记：

- 回调查询的接口名和 `BP_GetInterface` 查的**不是同一串**：回调查 `BB_AHANET_SERVER;1.0`，而 `BP_GetInterface` 查 `BP_AHANET_CLIENT;1.0`（`BB_` vs `BP_`、`SERVER` vs `CLIENT` 都不同）。
- `BP_Initialize` 传入的回调 b 参数是 `i64 MIN` sentinel，长度在 c/d——当成指针解引用会 segfault（`so_off` 是垃圾值、CR2=0）。

**教训：interface 表不是黑盒，dump 出来逐槽看 section，常有结构性惊喜。**

---

## 手法六：A/B 之前先验底物——最贵的假阳来自坏输入

整个项目最贵的一次翻车，是把「一元应答 vs 服务端流」的差异测成了确定结论，两轮复现一致。后来发现两轮共用同一个**空文件**作为应答载荷——测的不是协议差异，而是「给的是一个空事件」。换上非空载荷后，两模式的差异完全消失。

由此定下一条纪律：**任何要记进「已验证」的 A/B，必须同时记下两组共用输入的大小和哈希。** 同一份坏底物测两轮，两轮一致，只是把同一个错误确认了两遍。

类似的「看起来成功」伪迹在这个项目里攒了 27 类，挑几个典型的：

| 伪迹 | 为什么骗人 | 防线 |
|---|---|---|
| `return 0` | 四个槽位三个返回 0，两个是未初始化的洞 | 找只在成功路径出现的串 |
| HTTP 200 | 只是 `unknown method`，参数根本没被接受 | 看 method 是否命中 |
| 工具链自洽 | 私钥自签自验通过，但与目标 token 签名不匹配 | 必须拿目标产物交叉验 |
| 配置项存在 | `trace:true` 收下了，但下游 profile 没有 trace 字段 | 看写端是否真写 |
| 无失败日志 | 静默可能是根本没走到那一步 | 找一个正向信号 |

共同失效模式是**取错底物**：把测量工具的行为、协议的表面接受、或复用的坏输入，当成了被测系统本身的行为。

---

## 结语：什么时候停

30 轮之后，剩余 10 项全部落在三类外部依赖上：缺底物 6 / 环境边界 3 / 缺凭据 1。没有一项是「还没查但能查」的。此时继续找新实验，只会是换关键词重跑同一口井。

**知道什么时候停，也是逆向工作的一部分。** 判据很简单：下一个实验如果不带来新的证据种类（新的观测通道、新的输入维度、新的对照），只是在已有证据上重复采样，那就是停手的时候——把结论写清楚，把缺什么写清楚，等新底物出现再继续。

---

*本文所有手法均可复现。完整证据链：surface §1–§43 / OWNER §1–§44 / 研究卡 §5.8.1–§5.8.30；探针证据包 `evidence/2026-11-18-probe-archive/`。*
