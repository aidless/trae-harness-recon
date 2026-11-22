# 系统性假阴性普查：串首 VA ≠ lea 目标 VA 是否污染旧结论

GREEN 订正暴露了「只匹配串首 VA 会漏掉 VA−1 前缀偏移的 lea 引用」。为确认这不是孤例，
用 `{VA, VA−1, VA−2}` 目标集合对 libharness.so 的 6 个关键串重扫（脚本 rescan_vaoffset.py）。

底物：`/usr/share/trae-cn/resources/app/modules/ai-agent/libharness.so`
sha256 `6d75473a…`（与 /data4 副本同哈希）。`.text=0x9cb03bc B`，索引 233,828 个 lea 目标。

| 串 | 串首 VA | 后继字节 | VA+0 候选 | VA−1 候选 | VA−2 候选 | 判决 |
|---|---|---|---|---|---|---|
| sandbox trace scope is unavailable | 0x16bd71e | `p` | 4（2真2伪） | 0 | 0 | 旧结论正确（真站点 0x7c6df06/0x7c6e5fb）|
| invalid builtin Skill capabilities | 0x126264d | `:` | 0 | **2**（1真1伪） | 0 | 本次订正对象，VA−1=0x126264c |
| icube.common.commands.health | 0x2581ebf | `i` | 0 | 0 | 0 | 无直接 lea（注册表/格式化间接引用）|
| SuperCompletionQueryRequest | 0x13824ec | `i` | 0 | 0 | 0 | 同上 |
| BP_GetInterface | 0x1302950 | `B` | 2（1真1伪） | 0 | 0 | 本二进制有 lea（0x52139bb）；libai_agent.so 调用点另计 |
| no common builtin Skill protocol | 0x12ba3e6 | ` ` | 0 | 0 | 0 | 格式化串，无直接 lea |

**结论**：6 个关键串中只有 `invalid builtin Skill capabilities` 命中 VA−1 偏移，正是 GREEN 订正的那个。
其余 5 个要么 VA+0 命中（sandbox trace / BP_GetInterface），要么全 0（间接引用），
**没有任何旧结论被同类假阴性污染**。先前靠精确串 VA + lea xref 定位的结果稳健。

复算：`/tmp/elfenv/bin/python evidence/2026-11-19-vaoffset-rescan/rescan_vaoffset.py <libharness.so> <串...>`
