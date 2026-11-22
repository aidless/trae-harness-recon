# WorkBuddy Evidence Card — 模块视图 → 源码 → 隔离探针（2026-11-09）

> 贴进论文/台账时连限定语整块贴。所有数字可由列出的命令复算。

```
WorkBuddy shipped-artifact audit — module view → source extraction → isolated runtime probes (2026-11-09)
ASAR SHA256       5d32abcd796e887d8e79a5671d87d28ab5161690ab32855059f3219fdd669603
                  (/opt/WorkBuddy/resources/app.asar, 317,399,989 B；证据父图 WorkBuddy.evidence.json 484,359,447 B)
抽取落盘          work/workbuddy-src/ 14 文件（11 声明哈希全 OK + 3 依赖基线），
                  逐文件清单与声明/实测哈希见 work/workbuddy-src/EXTRACT_MANIFEST.json
semantic 复扫     normalized_result.semantic_graph.nodes.item 流式扫描：
                  total 23,171 节点，命中 5,608 行 → work/workbuddy-src/semantic_nodes.jsonl
                  （命令 reports/scan_workbuddy_semantic.py，ijson 3.6.0）
隔离探针          53/53, failed=[]（三份探针均带 --selftest RED 演示）：
                  probe_wb_skills.js    27/27  work/runtime-probe/probe_wb_skills.json
                  probe_wb_apps_host.js 12/12  work/runtime-probe/probe_wb_apps_host.json
                  probe_wb_compact.js   14/14  work/runtime-probe/probe_wb_compact.json
目标模块          main/app-server-mcp-apps-host.js（152,769 B / 3,900 行 / SHA 8c86687e…fd426）
                  skills 5 个自包含脚本（ocr.js / aipage_pack.js / miniprogram-diagnostics.js /
                  fetch-operation-styles.mjs / fetch-operation-design.mjs）
                  /responses/compact 4 模块（335.e887e639.mjs + openai responses ×3）
限定              源码级 + 隔离模块级运行时；非真实客户端端到端；静态图 coverage=partial；
                  WorkBuddy.evidence.json 自带 3 条 integrity contradictions（node-pty/
                  better-sqlite3 声明哈希≠实测）——凡引用这些文件必须带 untrusted 标记；
                  未观测真实 keychain / 弹窗 / 登录态 / 网络请求；不构成任何漏洞断言。
```

## 探针实测到的行为事实（非静态推断）

1. **`miniprogram-diagnostics.js` 日志脱敏行为验证**（真实调用，非读代码）：
   - 401 响应携带 `?token=TOPSECRET-QUERY` 与 body `{password: …}` → 日志 JSON 仅含 `appid=wx123`，
     secret 与 query 均不落日志（URL 先剥 `?#` 再剥 `user:pass@`）。
   - 2xx 响应零日志；`request:fail abort` 零日志；其它 fail 记 `stage:network`。
   - 这验证了源码注释「只记录失败摘要，避免凭据……进入手机日志」的行为真实性。
2. **`ocr.js` CLI 校验链**：无参数→用法 exit 1；未知操作/文件不存在/空文件/不支持格式/超过 10MB
   五类输入全部在 MCP 调用前拦截 exit 1（全离线可复现，命令见探针）。
3. **`aipage_pack.js` 参数互斥**：`--html` 与 `--dir` 同给 → exit 1 报「二选一」。
4. **加固事实（对抽取真字节断言）**：`fetch-operation-design.mjs` 强制 `https:` + 域名钉定
   `static.d.gtimg.com` + 1MB 上限；`fetch-operation-styles.mjs` 用 `redirect:'error'` + 15s 超时。
5. **`/responses/compact` 端点字面量**在 4 个模块的真实字节中全部存在（335 bundle 13 行 minified、
   openai responses.js 105 行 / .mjs 100 行 / .ts 7,465 行，行数同口径复算一致）。
6. **`app-server-mcp-apps-host.js`**：SHA/字节数/行数/`route "console"` 字面量/三个 require 依赖
   （rolldown-runtime / handlers / server-side-access-token）全部与声明一致；
   semantic_nodes.jsonl 交叉命中该路径。

## 复算命令

```bash
cd ~/rea-work-20261108
python3 reports/extract_workbuddy_step5.py          # 抽取 + 逐文件哈希（OK=11 BASELINE=3 FAILED=0）
python3 reports/scan_workbuddy_semantic.py          # 23,171 / 5,608
node work/runtime-probe/probe_wb_skills.js --selftest    # RED 演示
node work/runtime-probe/probe_wb_skills.js               # 27/27
node work/runtime-probe/probe_wb_apps_host.js --selftest
node work/runtime-probe/probe_wb_apps_host.js            # 12/12
node work/runtime-probe/probe_wb_compact.js --selftest
node work/runtime-probe/probe_wb_compact.js              # 14/14
```

## 与 Freebuff 卡的对位

| 维度 | Freebuff（源码审计 + 模块探针） | WorkBuddy（本次） |
|---|---|---|
| 抽取 | `work/freebuff-src/` 3 模块 | `work/workbuddy-src/` 14 文件 |
| 探针 | 55/55（bridge 29 + window/store 26） | 53/53（skills 27 + apps-host 12 + compact 14） |
| 主题 | MCP consent chain（bridge/window/secret-store） | 日志脱敏 / CLI 校验链 / URL 钉定 / endpoint 字面量 |
| 完整性矛盾 | 无 | 3 条（node-pty / better-sqlite3，untrusted） |
