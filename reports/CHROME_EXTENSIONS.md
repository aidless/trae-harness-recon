# Chrome 扩展权限与注入面审计（静态，2026-11-09）

对象：`~/.config/google-chrome/Default/Extensions/` 下 5 个已安装扩展。方法：直接读取 `manifest.json` 与扩展目录内 JS/JSON/HTML 文本；这是普通文件系统观测，**不是 REA Evidence**，仅作为 REA 主线的补充。

| 扩展 | 版本 | 权限重点 | 注入范围 | 外部域名样本 | 判定 |
|---|---|---|---|---|---|
| WebRTC Leak Prevent | 2.0.0 | storage, privacy | 无 content script | github.com, clients2.google.com | 权限最小，未见 debugger/nativeMessaging/clipboard 调用 |
| Claude | 1.0.105 | debugger, nativeMessaging, tabs, history 相关, unlimitedStorage, identity, downloads | `<all_urls>` 的 accessibility-tree（document_start、all_frames=true）；另有 cursor-motion / agent-visual-indicator | claude.ai, api.anthropic.com, meet.google.com, *.claude.ai | 浏览器自动化能力面最大：全站无障碍树采集 + debugger + 原生消息 |
| Qoder 扩展（`__MSG_extName__`） | 1.7.7 | debugger, history, clipboardRead/Write, downloads, nativeMessaging | `http://*/*` 与 `https://*/*` 全量注入 3 个脚本 | qoder.com, qoder.cn, test.qoder.ai, test.qoder.com.cn | 与 Claude 同属高权限，且注入覆盖 HTTP 明文站点 |
| ChatGPT | 1.26.1102.11740 | debugger, nativeMessaging, history, sessions, topSites, bookmarks, downloads, offscreen | 仅 chatgpt.com（含 all_frames=true 的 codex-work-preload） | chatgpt.com, auth.openai.com, api.openai.com, sentry ingest, statsig | 注入面比 Claude/Qoder 窄，但后台权限仍高，且出现 Sentry/Statsig 域名 |
| Google 支付类（`__MSG_APP_NAME__`） | 1.0.0.6 | identity, webview, Google 支付/API 白名单 | 无 content script | googleapis.com, payments.google.com, sandbox.google.com | 作用域限定在 Google 域名；MV2 清单，未见上述浏览器自动化权限 |

## 可引用发现

- 高权限组合：`debugger` + `nativeMessaging` + `<all_urls>` + 全帧注入，同时出现在 Claude 与 Qoder 扩展；ChatGPT 扩展也持有 debugger/nativeMessaging，但注入限定在 `chatgpt.com`。
- Qoder 扩展的内容脚本匹配 `http://*/*` 和 `https://*/*`，且清单 `host_permissions` 含 `<all_urls>` 与 localhost；这是**声明的权限面**，不等于实际读取了所有站点数据。
- 文本扫描中出现的 `eval`/`new Function`、WebSocket、cookies、clipboard、downloads 等命中仅证明代码里存在相关字面量/调用，**未做运行时验证**，不能推断数据外发。
- `WebRTC Leak Prevent` 与 Google 支付扩展未见上述高权限组合，但前者 MV3、后者 MV2，风险面不可直接相减。

## 建议的后续核验

1. 对 Claude / Qoder / ChatGPT 扩展分别录一条完全离线的 HAR，观察是否只有用户主动触发时才访问声明域名。
2. 用 REA 对单个扩展目录跑 `analyze-javascript-application`，把 manifest 声明与静态模块图对齐；本轮未做，因为扩展不是 ASAR。
3. 若用于 `agent-reliability` 研究，优先把「全帧注入 + debugger + nativeMessaging」作为工具调用边界的实证案例，而不是把字符串命中当漏洞。
