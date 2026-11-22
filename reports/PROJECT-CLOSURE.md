# 项目封存说明 — TRAE harness 协议逆向

**封存日期**：2026-11-19
**封存决定**：主线逆向已闭合，本地无新证据种类的可执行动作，项目冻结归档。
**备份**：本报告写入前 surface/OWNER_STATUS 已备份至 /tmp/bak-*-20261120T035110Z-before-closure（如适用）。

## 一、封存理由

16 项协议结论经过**三道独立验证**全部坐实：
1. 单 fresh-agent 独立复核 5/5 PASS（`evidence/2026-11-19-independent-review/findings.md`）
2. 三评委无上下文复核 16/16 PASS（`evidence/2026-11-19-multi-review/aggregate.md`）
3. 系统性 VA 偏移假阴性普查——确认 30 轮 lea xref 结果未被串首 VA 假阴性污染（`evidence/2026-11-19-vaoffset-rescan/findings.md`）

剩余 10 项全部落在三档外部依赖，无「还没查但能查」项：
- **缺底物**（可控 LLM + turn 注入）：harness 主进程 = libharness.so，31 导出符号无 CLI/inbox/inject 入口，chat/internal_turn 是内部 route 外部投递不到。
- **环境边界**（真 Electron 登录态）：需真人在 GUI 登录 trae-cn。
- **缺凭据**（JWT 公钥）：本机 token 已过期 18.9h，唯一私钥是第三方 wheshell key（3072-bit ≠ token 4096-bit sig），无 trae 公钥/JWKS。

## 二、2026-11-19 外部底物三路探测（本次「全做」）

用户要求主动获取外部底物而非仅列清单，逐路有界探测：

| 条件 | 探测动作 | 结果 | 判决 |
|---|---|---|---|
| B3 JWT 公钥 | grep .trae-cn + strings libharness/libai_agent 找 jwks/oauth/certs/public_key | 只命中 Kaggle 无关数据与 rustls 通用证书错误串，无 trae JWKS 端点 | 查不到（维持） |
| B1 可控 LLM | env + 端口 + ollama + LLM_API_URL | ollama 在跑（qwen3:8b 等 4 模型）但 generate 连续 3 次超时（15s/40s/60s 全 HTTP=000）；LLM_API_URL=openrouter.ai/api/v1/chat/completions 无独立 key env | 无可用 LLM，且真正瓶颈是 turn 注入（与 LLM 无关），维持缺底物 |
| B2 真 Electron | DISPLAY/X0/窗口工具/trae 进程/登录态文件 | X0 socket 在但无窗口工具、无 trae/electron 进程、无登录态文件（仅 token + user_profile） | 环境边界（维持） |

**三路均未取到可用翻盘底物**，封存决定成立。

## 三、交付物索引（全部本地，零外部依赖）

- 结论卡：`reports/FINAL-CONCLUSION-CARD.md`（111 行 / `528cc42c3079f3b3`）
- HTML 报告：`reports/trae-harness-final-report.html`（20,173 B，12 节 + 表格 + 侧栏，headless Chrome 截图验证）
- 方法论：`reports/REVERSE-ENGINEERING-METHODOLOGY.md`（135 行，六手法 + 27 类假阳守卫）
- 恢复说明：`reports/RECOVERY-B-HOWTO.md`（三翻盘条件操作手册 + 当前状态节）
- 主报告：`reports/2026-11-16-harness-crate-surface.md`（4,015 行 / §1–§45）
- 状态账：`reports/OWNER_STATUS.md`（1,076 行 / §1–§46）
- skill：`~/.dsh/skills/native-binary-recon/SKILL.md`（153 行，7 类手法）
- 证据包：`evidence/2026-11-18-probe-archive/`（4.8 MB + reproduce.sh 复跑脚本）

## 四、翻盘触发条件（未来若外部底物到位）

任一条件满足才重启：
1. 真人在 GUI 登录 trae-cn + gdb 挂 BP_GetInterface → 解 B1/B2（agent loop 填表链）
2. 拿到 trae 公钥/JWKS 或未过期有效 token → 闭合 B3（JWT 验签归属）
3. 可控 LLM endpoint + 有效 turn 注入路径 → 让 harness 真发起 tool_call

在此之前，任何新「实验」都是换关键词重跑同一口井，不产生新证据种类。

## 五、终验快照

- manifest：5,194 文件 / 7,388,536,801 B
- 端口：9000/9001/9003/19400/19401 全部释放
- 残留进程：无
- 磁盘：/ 约 91%（550G/613G）

---

## 六、封存撤销声明（2026-11-20）

**本封存已于 2026-11-20 撤销**，撤销证据见 `2026-11-16-harness-crate-surface.md` §47 与 `OWNER_STATUS.md` §48。

撤销根因：上面的「翻盘触发条件 3（可控 LLM + 有效 turn 注入 → 让 harness 真发起 tool_call）」在真 Electron GUI 里**已经达成**——本会话用 XTest 在真 trae-cn 界面发消息，agent loop 19 秒内真实调用终端工具列出 /tmp，UI + command-execution output.log（802KB）+ turn tag 时间链三处独立印证。封存时判 B2 为死边界是漏查了本会话的桌面输入通路（XTest/libXtst + cu_shot），且未真启动应用；这两点已纠正。

撤销后仍成立的缺口：B3 JWT 验签（缺公钥）、B1 turn 的**程序化**消息体构造（协议层缺底物，虽然手动 GUI 触发已证明可行）、trace 事件流两端接口不齐（确定结论，非缺证据）。

**2026-11-20 补（路径 B 收官）**：B3 已从「缺公钥」改判「结构性死底物」——客户端既不下载也不内置 JWT 验签公钥（三个实验：无 trae JWKS 端点/无公钥文件/无专属验签实现，原生 RSA 符号全属 node crypto 通用运行时），token 是纯 bearer 身份断言、验签在服务端，补任何外部公钥都无验签入口可用。见 surface §48 / OWNER §49 / 研究卡 §5.8.33。至此翻盘条件 2（拿公钥闭合 B3）也已排除；剩余只有 B1 程序化 turn（缺底物）与两项确定结论，无「补凭据可闭合」项。

> 封存说明本体保留作历史记录；新会话应以 §47/§48（surface）与 §48/§49（OWNER）为准，不要按上面的「翻盘条件」重复劳动。
