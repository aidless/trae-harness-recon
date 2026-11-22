# REA 特征追踪证据索引

命令形态：`npx rea-agents@6.4.0 trace-application-feature <workflow.json> --format json --full-output`。workflow 的 `application` 字段是完整 Evidence 对象（CLI 不能包 `kind/evidence` 一层），seed 用 `{"kind":"string","value":"...","match":"contains"}`，direction 为 both。

`matched_seeds=0` 表示 REA 在认证图里没匹配到该字符串；**这是有效的负结果**，不是失败。所有轨迹的 `coverage.status` 必须回原文件查看。

| 目标 | 种子 | trace 证据 ID | 种子命中 | 节点 | 边 | 观测 | 推断 | 不可用 | 文件 |
|---|---|---|---|---|---|---|---|---|---|
| Freebuff | mcp | ev_1412a6194eaa… | 32 | 1388 | 1478 | 2227 | 398 | 565 | `work/electron/trace_Freebuff_mcp.json` |
| Freebuff | consent | ev_8f1860ff4fa2… | 27 | 1388 | 1478 | 2227 | 398 | 565 | `work/electron/trace_Freebuff_consent.json` |
| Freebuff | load-skills | ev_0e4e13c31e6f… | 10 | 1388 | 1478 | 2227 | 398 | 565 | `work/electron/trace_Freebuff_skills.json` |
| Freebuff | compact | ev_1eb09456fc13… | 14 | 1388 | 1478 | 2227 | 398 | 565 | `work/electron/trace_Freebuff_compact.json` |
| Freebuff | approve | ev_fc7c75a11d7f… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_Freebuff_approve.json` |
| GrokBot | mcp | ev_3f88ba09030c… | 14 | 3341 | 3697 | 5504 | 1180 | 1271 | `work/electron/trace_GrokBot_mcp.json` |
| GrokBot | compact | ev_2777905b0906… | 6 | 3341 | 3697 | 5504 | 1180 | 1271 | `work/electron/trace_GrokBot_compact.json` |
| GrokBot | consent / load-skills / approve | 0 命中轨迹 | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_GrokBot_{consent,skills,approve}.json` |
| OpenCode | mcp | ev_545ae5b16c02… | 41 | 24439 | 24633 | 44642 | 148 | 8926 | `work/electron/trace_OpenCode_mcp.json` |
| OpenCode | consent | ev_1d221fa8a995… | 1 | 24439 | 24633 | 44642 | 148 | 8926 | `work/electron/trace_OpenCode_consent.json` |
| OpenCode | load-skills | ev_0ca00906f6af… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_OpenCode_skills.json` |
| OpenCode | compact | ev_2a39ac91144d… | 2 | 24439 | 24633 | 44642 | 148 | 8926 | `work/electron/trace_OpenCode_compact.json` |
| OpenCode | approve | ev_f2cc3c95407a… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_OpenCode_approve.json` |
| Qoder | mcp | ev_52f8436ffde8… | 80 | 16945 | 18089 | 31124 | 922 | 0 | `work/electron/trace_Qoder_mcp.json` |
| Qoder | consent | ev_232585055621… | 1 | 16945 | 18089 | 31124 | 922 | 0 | `work/electron/trace_Qoder_consent.json` |
| Qoder | compact | ev_253691e3a591… | 38 | 16945 | 18089 | 31124 | 922 | 0 | `work/electron/trace_Qoder_compact.json` |
| Qoder | approve | ev_22600e2afeee… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_Qoder_approve.json` |
| Qoder | load-skills | ev_5dbb9e89978e… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_Qoder_skills.json` |
| Qoder-CN | mcp | ev_c7b29a6122f6… | 80 | 16944 | 18088 | 31122 | 923 | 0 | `work/electron/trace_QoderCN_mcp.json` |
| Qoder-CN | consent | ev_4804f6445f60… | 1 | 16944 | 18088 | 31122 | 923 | 0 | `work/electron/trace_QoderCN_consent.json` |
| Qoder-CN | compact | ev_db68f57cacde… | 38 | 16944 | 18088 | 31122 | 923 | 0 | `work/electron/trace_QoderCN_compact.json` |
| Qoder-CN | approve | ev_08b3ca367e08… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_QoderCN_approve.json` |
| Qoder-CN | load-skills | ev_df7e9674355d… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_QoderCN_skills.json` |
| WorkBuddy | mcp | ev_33c65ffe6943… | **385** | 57536 | 67284 | 123040 | 700 | 21531 | `work/electron/trace_WorkBuddy_mcp.json` |
| WorkBuddy | consent | ev_6def96a8aae8… | 8 | 57536 | 67284 | 123040 | 700 | 21531 | `work/electron/trace_WorkBuddy_consent.json` |
| WorkBuddy | compact | ev_2ac826af36e3… | 65 | 57536 | 67284 | 123040 | 700 | 21531 | `work/electron/trace_WorkBuddy_compact.json` |
| WorkBuddy | approve | ev_d6546ade8380… | 64 | 57536 | 67284 | 123040 | 700 | 21531 | `work/electron/trace_WorkBuddy_approve.json` |
| WorkBuddy | load-skills | ev_17bc7bf373fa… | **422** | 57536 | 67284 | 123040 | 700 | 21531 | `work/electron/trace_WorkBuddy_skills.json` |
| BaiduNetdisk | mcp | ev_43e293024239… | 2 | 113438 | 121884 | 213499 | 1136 | 57982 | `work/electron/trace_BaiduNetdisk_mcp.json` |
| BaiduNetdisk | consent | ev_a6ba6f6b2cef… | 1 | 113438 | 121884 | 213499 | 1136 | 57982 | `work/electron/trace_BaiduNetdisk_consent.json` |
| BaiduNetdisk | compact | ev_88b834b1582d… | 124 | 113438 | 121884 | 213499 | 1136 | 57982 | `work/electron/trace_BaiduNetdisk_compact.json` |
| BaiduNetdisk | approve | ev_9e0900d36e6e… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_BaiduNetdisk_approve.json` |
| BaiduNetdisk | load-skills | ev_44ff3437675… | 0 | 0 | 0 | 0 | 0 | 0 | `work/electron/trace_BaiduNetdisk_skills.json` |

**BaiduNetdisk 五种子于 2026-11-13 全部落地**（`/tmp/run_baidu_one.py`，日志 `work/electron/baidu_one.log`，汇总 `work/electron/baidu_seed_runlog.json`）。这条目标特殊：其 evidence 是 1,115,993,105 B，需要 `NODE_OPTIONS=--max-old-space-size=12288` 才不被 `resource_constraint` 拒（默认 4.49 GB 堆下 `projected_value_bytes=2,854,531,458` vs `available_heap_bytes=2,854,466,024`，差 65 KB；抬到 6.64 GB 仍差 1.5 MB——**`projected` 会随可用堆一起放大**）。耗时：mcp 约 4 分钟、consent 902 s、compact 902 s；approve 与 skills 各约 200 s 且 `matched_seeds=0` ⇒ `coverage.status="no-match"`，**是有效负结果**（BaiduNetdisk 图里没有这两个子串节点），不是失败。两条 partial 轨迹各约 631 MB / 622 MB，图规模 113438 节点 / 121884 边 / `native_handoffs=7`。
**⚠️ 2026-11-13 追加的判据修正：`matched_seeds` 是「图属性里的字符串」，不是「文件内容里的字符串」。**

两组对照实验：

1. `desktopUpload`（BaiduNetdisk 自己的 UI 路由名，`index.html#/desktopUpload`）→ **matched_seeds=0 / 2,137 B / 220 s**。原因不是种子选错：`grep -c desktopUpload BaiduNetdisk.evidence.json` = **0**，而 `index.html` 作为节点存在。⇒ HTML 内联文本不进图，界面文案/路由名这类种子天然零命中。
2. `compact` 的 124 条命中逐条查 label：**19/19 全在 `node_modules/`** —— `lodash/compact.js`、`underscore/compact.js`、`ant-design-vue/space/Compact.js`… 零个与「上下文压缩」相关。`consent` 的 1 条是 `json_top_level_keys[110]`；`mcp` 的 2 条是一个 json key + 一个 `source_map_urls[0].declared_url`。WorkBuddy 的 385/422 命中的是 `src/server/mcp.ts`、`src/experimental/tasks/mcp-server.ts`、`src/resources/skills/versions.ts` —— **打包进去的 MCP SDK 源码与示例**。

⇒ **种子只在 REA 抽取出的图属性（`identity.key`/`identity.path`/`observations[0].label`/`static_analysis.references[].specifier`/`json_top_level_keys`）里匹配。** 所以：`matched_seeds` 只能读成「图里有这个名字的节点」，不能读成「产品有这个功能」；产品功能词（尤其是通用英文词）在 Electron 打包树里产出的多半是第三方库巧合命中。另外 `native_evidence_ids: []` 时 native 节点不在图里，`.node`/`.so` 里的字符串也搜不到。

Qoder / Qoder-CN 全量种子已于 2026-11-09 补跑完成（`reports/run_qoder_traces.py`，运行日志 `work/electron/qoder_trace_runlog.json`，汇总 `work/electron/qoder_trace_stats.json`）。Qoder 与 Qoder-CN 图规模几乎一致（16945/16944 节点，差 1），但种子命中分布不同：mcp 80 vs 80、consent 仅 1、compact 38、approve/load-skills 全 0（有效负结果）。此前 trace_Qoder_skills.json 曾是 ENOENT 错误 stub（676B），已用有效 no-match 轨迹覆盖。terminal_paths 与 native_handoffs：Qoder 系全部 partial 轨迹为 8451–8474 条终路径、13 条 native_handoffs。

OpenCode compact/approve 已于 2026-11-10 补跑完成（`reports/run_opencode_stubs.py`，运行日志 `work/electron/opencode_trace_runlog.json`）。此前这两份是 684 B 的 ENOENT 错误 stub（`{"ok":true,"data":{"code":"invalid_request",…"reason":"invalid_value","message":"The JSON input file could not be read (ENOENT): …/wf2_OpenCode_compact.json"}}`），**不是有效负结果**，本轮已用真轨迹覆盖：compact 命中 2、109,851,405 B、coverage=partial；approve 命中 0、2,124 B、coverage=no-match（与 GrokBot 的 consent/skills/approve 同形，2,124 B 是 no-match 轨迹的典型体量）。

截至本表更新，五个 Electron 目标的种子矩阵已无「未跑」项：Freebuff 5 种子、GrokBot 5、OpenCode 5、Qoder 5、Qoder-CN 5 = 25 条轨迹，全部有 coverage 状态。

统计口径注意：Qoder 表中的「观测/推断/不可用」列 = `summary.observed_facts/inferred_facts/unknown_facts`；trace 证据 ID = trace JSON 顶层 `data.evidence_id`；`normalized_result.trace_id` 为 `jatr_` 前缀的轨迹 id，两者不同层。OpenCode 的「不可用」列取 `summary.unavailable_facts`（该案例 unknown=0 而 unavailable=8926，两者不同键，勿混）。

注意：每个非空轨迹的 `source_evidence_id` 指向对应 ASAR 的 `*.evidence.json`；引用时同时核对 `reports/FILE_MANIFEST.tsv` 的 SHA256。
