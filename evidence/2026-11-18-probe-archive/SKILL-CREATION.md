# native-binary-recon skill 创建记录（2026-11-18）

## 产物
`<HOME>/.dsh/skills/native-binary-recon/SKILL.md`（用户级 skill，自动发现）。

## TDD 流程（RED → GREEN → REFACTOR）
- **RED（基线，无 skill）**：独立子代理 re-baseline 定位 `sandbox trace scope is unavailable` 的 lea 站点。结果：串在 .rodata VA=0x16bd71e、**非 NUL 结尾**（后跟 pending_overflow，NUL 匹配 0 命中）；字节预筛给 4 候选，其中 2 个是重叠伪站点；`detail=True` 全量反汇编被 OOM kill(rc=137)，改 disasm_lite 完成；最终爬出 2 个真站点 0x7c6df06/0x7c6e5fb。**独立踩中全部三坑**。
- **GREEN（带 skill）**：独立子代理 re-green 先读 SKILL.md 再做同任务。结果：主动按三坑防护（裸字节/线性反汇编剔伪/disasm_lite），预判 NUL 0 命中、4→2 候选、无 OOM，直接得 2 个真站点。**与 skill 预期值一致**。
- **REFACTOR**：补充「disasm_lite 全量扫 51MB 仍吃 4–5GB RSS（实测 5.25GB），内存紧张时优先局部反汇编」一条。

## 结论
skill 有效：无 skill 的 agent 会自然踩三坑再爬出，有 skill 的 agent 提前预判直接命中。已纳入 6 类手法（字符串定位/lea xref/schema 恢复/跳表定界/存在≠生效五组/判决纪律）+ 一个完整可运行示例。
