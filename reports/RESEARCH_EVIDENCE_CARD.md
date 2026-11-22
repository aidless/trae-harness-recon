# 证据卡：Freebuff MCP 授权链（可进 agent-reliability 台账）

来源：REA 6.4.0 `analyze-javascript-application` + `inspect_analysis_view`，对象 `/opt/Freebuff/resources/app.asar`（SHA256 `4a7b97630f13c33cb276749b1cdfa52cdaf70346773b1b4528816bb1fb779f46`）。

父证据：`ev_d46fe4e72bd67240261c51b7ac75d102c4a2afb93521460ee3c01abb59c8faf8`，见 `work/electron/Freebuff.evidence.json`。

| 模块 | 视图证据 ID | 内容 SHA256 | 行数 | AST 节点 | require 字面量 | 静态判定 |
|---|---|---|---|---|---|---|
| `electron/mcp-consent-bridge.cjs` | `ev_92c6bece12cd4f96e742adea42fae27702949d43897750902d6399991915173d` | `46efa1bd272cdc7f995b26104b89e5935d733a4a67509419d58e3df26d57c1d1` | 593 | 1847 | `node:http`(47), `node:crypto`(48) | 完整解析，0 错误；REA 未在该模块内投影出 IPC/bridge |
| `electron/consent-window.cjs` | `ev_cb5018452d840f090826933eb7ce63cd13d26137e2d57b1c719ee62e34b32749` | `b9031aa4ec1ef3f97119309f517a53cacabab267336e7a914016f5b6a62762e6` | 228 | 709 | `node:path`(25) | 完整解析，0 错误 |
| `electron/mcp-secret-store.cjs` | `ev_3453b22d2c9750abda8b59bfc6ed471e0a9ef3c1723b7b88b277c5629cb4a10d` | `03eb88b9e876e5fae01db61d637651e72380a4b395bdd779d2a81ef74b8e1181` | 188 | 556 | `node:fs`(18), `node:path`(19) | 完整解析，0 错误 |

认证轨迹：`trace_application_feature` 以模块 `electron/mcp-consent-bridge.cjs` 为种子命中 1 个节点，展开 1388 节点 / 1478 边 / 571 终端路径，观测事实 2227、推断 398、不可用 565（`/tmp/wf_freebuff_consentmod.json` 为临时输入，轨迹结论以父证据与视图证据为准）。

## 能写进研究里的结论

- 该客户端把「MCP 授权桥」「授权窗」「MCP 凭据存储」拆成三个独立模块，且分别依赖 `http/crypto`、`path`、`fs/path`；这是**静态模块边界与依赖面**的可引用证据。
- 三个模块均有 REA 内容哈希、精确行范围和解析状态，可用于复现审计或版本比对。
- Freebuff 父证据整体有 157 次 IPC 操作、41 个 main handler、5 处 sender 校验；但 REA 模块视图在这三个文件里未投影出 IPC/bridge，说明「整体有 IPC」与「某模块内直接出现 IPC」不是同一结论。

## 不能写的结论

- 不能说凭据被加密存储：`node:crypto` 只是 require 字面量，未读函数体、未验证调用。
- 不能说授权窗一定弹出或策略一定强制：静态分析不执行应用。
- 不能把 `mcp-secret-store.cjs` 的 `node:fs` 直接解释为「明文落盘」；需要后续源码级/运行时证据。

## 复现命令

```bash
npx -y rea-agents@6.4.0 analyze-javascript-application /opt/Freebuff/resources/app.asar --format json > Freebuff.evidence.json
# 用 inspect-analysis-view 的 page(modules) 找到 node_id，再 item(modules, selector.node_id)
```

## 源码级复核（2026-11-09 补做）

三个模块已按 ASAR header 提取到 `work/freebuff-src/`，内容 SHA256 与本节表格逐字节一致；复现脚本 `work/freebuff-src/extract_asar_files.py`。源码复核推翻了两条此前「不能写」的保守判断，并新增实现细节：

- `crypto.randomUUID()` 生成每次启动 bearer，授权头是普通字符串等值比较；`node:crypto` **不用于凭据加密**。
- 凭据加密在 `mcp-secret-store.cjs`：`safeStorage.encryptStringAsync`，Linux 拒 `v10` 硬编码 key，文件 `0o600` + 原子 rename。
- `/confirm` 有 `asking` 重入保护、409 busy、abort 即拒绝；`/secret` 仅允许两个 key 正则。
- 授权窗 `freebuff:mcp-consent` 通道只接受本窗口 `webContents`，失败一律 `finish(0)`。

已写成独立报告：`~/work/agent-reliability/reports/2026-11-09-freebuff-mcp-consent-source-audit.md`，27 个行号引用逐行校验通过。**仍需保留**：未运行客户端、未验证 keychain/弹窗真实行为、未读真实凭据；报告性质是 shipped-artifact 源码证据，不是运行时 external tool_calls。
