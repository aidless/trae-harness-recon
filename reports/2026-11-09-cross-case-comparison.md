# 跨案例对照报告 — REA shipped-artifact 分析五案例（2026-11-09）

> 所有数字来自落盘 trace JSON / probe JSON / evidence JSON，逐条可复算；复算命令在各节末尾。

## 1. 案例清单与证据等级

| 案例 | 证据父图 | 完整性 | 本次新增证据 |
|---|---|---|---|
| Freebuff | `work/electron/Freebuff.evidence.json`（ev_d46fe4e72bd6…） | 干净 | binwalk 签名扫描、jadx 真机冒烟（工具链实战） |
| WorkBuddy | `work/electron/WorkBuddy.evidence.json`（484,359,447 B） | 3 条 integrity contradictions（node-pty/better-sqlite3，untrusted） | 源码抽取 14 文件 + 语义复扫 + 隔离探针 53/53 |
| Qoder | `work/electron/Qoder.evidence.json`（ev_5d88d290c744…） | 干净 | 全量 trace 补跑 5 种子 |
| Qoder-CN | `work/electron/QoderCN.evidence.json` | 干净 | 全量 trace 补跑 5 种子 |
| BaiduNetdisk | **`work/electron/BaiduNetdisk.evidence.json`（ev_4b2124d5681b…，1,115,993,105 B，rc=0 全量）**；旧 `BaiduNetdisk.partial.evidence.json`（ev_7a5ff1dbb78b…，682,470,796 B cancelled 包裹）保留作对照 | **干净（全量完成，2026-11-10）** | 全量 JS 分析 + 17 个原生 ELF 的提取与反编译（`reports/2026-11-11-native-binary-analysis.md`） |

## 2. 五案例种子命中对照（trace-application-feature，direction=both）

种子命中数（matched_seeds）与覆盖状态：

| 目标 | 图节点 | mcp | consent | load-skills | compact | approve | coverage |
|---|---|---|---|---|---|---|---|
| Freebuff | 1,388 | 32 | 27 | 10 | 14 | 0 | partial ×4 / no-match |
| GrokBot | 3,341 | 14 | 0 | 0 | 6 | 0 | partial ×2 / no-match ×3 |
| OpenCode | 24,439 | 41 | 1 | 0 | 2 | 0 | partial ×3 / no-match ×2 |
| Qoder | 16,945 | 80 | 1 | 0 | 38 | 0 | partial ×3 / no-match ×2 |
| Qoder-CN | 16,944 | 80 | 1 | 0 | 38 | 0 | partial ×3 / no-match ×2 |

（GrokBot 数字为 TRACE_INDEX.md 原有行；Qoder 系与 OpenCode compact/approve 为本轮新跑，`work/electron/{qoder,opencode}_trace_runlog.json` 汇总。）

### 横向读数（全部可从上表复算）

1. **`mcp` 是五案例共同词汇**：所有已跑案例均命中（14–80），无一处 0。
2. **`consent` 命中高度 Freebuff 特异**：Freebuff 27 vs 其它案例 0–1。Qoder/OpenCode 各仅 1 次
   （字符串级 contains 命中，非语义链）——"consent chain"作为代码词汇是 Freebuff 代码库特征。
3. **`approve` 五案例全 0**：包括 Freebuff 自身。作为种子词在 shipped artifact 认证图中无对应——
   追踪层的有效负结果，与 Freebuff 探针层"审批按钮存在但词形不同"互补。
4. **Qoder 与 Qoder-CN 是近似孪生分布**：图规模差 1 个节点（16,945/16,944）、观测差 2（31,124/31,122）、
   推断差 1（922/923），而五个种子命中分布**逐位相同**（80/1/0/38/0）。
   一致支持「CN 版为同源重建/换皮」的判断；两份 trace 均为 partial coverage。
5. **图密度与命中数无正相关**：OpenCode 图最大（24,439）命中 41；Qoder 图居中（16,945）命中最多（80）。
   命中数由词汇在代码中的真实出现密度决定，不是图规模。
6. **终端路径与 native_handoffs（Qoder 系）**：partial 轨迹全部 ~8,451–8,474 条终路径、13 条 native_handoffs，
   与节点数（16,945）同数量级稳定性——同一底图重跑差异仅 ±23 条终路径。

## 3. WorkBuddy 对照位（源码/探针层，非 trace 层）

WorkBuddy 本轮未跑 trace（其 evidence 的 semantic 图为 23,171 节点，命中行 5,608 —— 见
`work/workbuddy-src/semantic_nodes.jsonl`），对照位用源码+探针证据：

- 探针 53/53（skills 27 + apps-host 12 + compact 14），全部 RED 演示在先。
- 与 Freebuff 的主题对位：Freebuff=consent chain 三模块；WorkBuddy=日志脱敏/CLI 校验链/URL 钉定
  /`/responses/compact` 端点字面量（`reports/2026-11-09-workbuddy-evidence-card.md` §探针实测）。
- 两个案例都验证了「源码级结论可被隔离运行时探针复验」这一方法学闭环（55/55 + 53/53，failed=[]）。

## 4. BaiduNetdisk：从 partial 中断边界到全量完成

### 4.1 旧 partial 包裹的中断边界（682,470,796 B，历史记录，保留不动）

父证据：`ev_7a5ff1dbb78b97e3d59fd8b9ea95daf17f0d97c3cd9e8f0ad11ea5e6f0e02e79`，
subject `app.asar` SHA256 `87a6e39fb1082e458cd183cbee7ed9527bfc4a13edee2f51b7bded54df91330e`
（`/opt/baidunetdisk/resources/app.asar`），integrity_policy=fail，authority=shipped-artifact，
confidence=derived。

已跑到的阶段（`normalized_result.statistics`，ijson 流式读取）：

| 阶段指标 | partial 值 | 读数 |
|---|---|---|
| relevant_files | 30,592 | 文件枚举完成 |
| text_bytes_read | 191,572,290 | 文本层读取完成 |
| parsed_javascript_files | 2,624 | JS 解析**中断于此** |
| parse_failures | 0 | 解析零失败 |
| visited_ast_nodes | 389,723 | AST 遍历中断 |
| findings | 3,836 | 规则发现中断 |
| modules | 0 | 模块归组阶段**未达** |
| graph.nodes / graph.edges | 86,122 / 94,432 | 主图部分建成 |
| semantic_graph.nodes / relations | 41,624 / 11,948 | 语义图层部分建成 |
| summary.ipc.* 全部 | 0 | IPC 分析阶段**完全未开始** |

**该 partial 的成因**：`work/electron/batch2.log` 记录 `START BaiduNetdisk 2026-11-09T08:14:16Z` →
`END BaiduNetdisk rc=124 2026-11-09T08:44:16Z bytes=0`——`timeout 1800` 到点被杀，2633/30592 处截断。

### 4.2 全量重跑（2026-11-10，rc=0）

`work/electron/batch_baidu.sh 7200 1800000 4096`（`timeout 7200` s / `--analysis-timeout-ms 1800000` / `--max-heap-mb 4096`），
脚本设计是「先写 `.new`，rc=0 且非空才 mv 提升」——日志 `work/electron/baidu_rerun.log`：

```
START BaiduNetdisk-rerun 2026-11-11T04:54:49Z timeout=7200s analysis-timeout-ms=1800000 heap=4096MB
END BaiduNetdisk-rerun rc=0 2026-11-11T05:43:01Z bytes=1115993105
PROMOTED to BaiduNetdisk.evidence.json
```

耗时 **48 分 12 秒**（04:54:49Z → 05:43:01Z），产出 `work/electron/BaiduNetdisk.evidence.json`
**1,115,993,105 B**，evidence_id `ev_4b2124d5681bc5ddc457b42987c046fad805395a11b7f39c1a9e63a6414f0008`。

同一 artifact 的两个阶段逐项对照（**同一个 app.asar SHA256 `87a6e39f…`**）：

| 阶段指标 | partial（1800 s 被杀） | 全量（7200 s，rc=0） | 倍数 |
|---|---|---|---|
| parsed_javascript_files | 2,624 | **29,886** | 11.4× |
| visited_ast_nodes | 389,723 | **23,623,733** | 60.6× |
| findings | 3,836 | **111,895** | 29.2× |
| modules | 0（未达） | **265** | — |
| parse_failures | 0 | **36** | — |
| graph.nodes / edges | 86,122 / 94,432 | **113,438 / 121,884** | 1.3× |
| semantic_graph.nodes / relations / unknowns | 41,624 / 11,948 / — | **56,452 / 25,403 / 350,104** | 1.4× |
| summary.ipc.operations | 0（未开始） | **66** | — |
| sender_validation_observations | 0（未开始） | **352** | — |

### 4.3 全量结果的 IPC 与原生面（此前完全为空的两行）

| 指标 | 值 | 读数 |
|---|---|---|
| `ipc.operations` | 66 | IPC 操作总数 |
| `ipc.literal_channels` | 4 | 字面量通道（可静态配对） |
| `ipc.dynamic_channel_operations` | **62** | 动态通道 → 无法静态配对（`limitations` 明写「Dynamic IPC channel expressions remain unresolved and are never paired by textual similarity」） |
| `ipc.renderer_transmissions` / `listeners` | 52 / 1 | 渲染侧发送 52、监听 1 |
| `ipc.main_handlers` | 13 | 主进程 handler 13 |
| `ipc.paired_renderer_transmissions` | **0** | 一条都没配上（因 62/66 是动态通道） |
| `ipc.unpaired_literal_renderer_transmissions` | 4 | 4 条字面量发送未配对 |
| `sender_validation_observations` | **352** | sender 校验观测点 |
| `context_bridge_apis` | 4 | contextBridge API 4 个 |
| `native_addon_bindings` / `resolved` | 1 / 1 | 原生插件绑定已解析 |
| `preload_entrypoints` / `browser_windows` | 0 / 0 | 静态不可见（`limitations` 明写 inert syntax） |

**读数纪律**：`paired=0` 不等于「没有 IPC」——是「66 条里 62 条用动态通道表达式，静态不可配对」。
把它写成「百度网盘无 IPC」就是编造。这一条与 §7 的边界声明一致。

`graph.coverage.status = partial`、`semantic_graph.coverage.truncated = true`（`omitted_nodes`/`omitted_relations`
为 null，即未量化截断量），limits 记录里两个 `javascript_analysis_semantic_result_budget_bytes`
（值 0 与 1249）说明语义结果预算被压到了极小值——**全量 ≠ 完整**，仍是 partial。

### 4.4 原生模块（partial 阶段完全没有的维度）

全量 JS 图把 `uiohook` 记成 `native-addon` 节点（`native_addon_bindings: 1`），但不展开符号级调用。
原生面由独立路径取得：`app.asar` 242,015,293 B / 37,271 文件里 **11 个 ELF**，`app.asar.unpacked/` 另 **6 个**
（3 个唯一哈希的跨平台桩）；`core.asar`（483 文件）与 `video_player.asar`（91 文件）**各 0 个**。
其中 `uiohook-napi@1.5.4` 是根 `package.json` 的**顶层直接依赖**，钩子把全局键鼠事件（4 修饰键 + keycode +
button/clicks/amount/direction/rotation）经 `napi_define_properties` 暴露给 JS。
完整清单、反编译细节与复现命令见 **`reports/2026-11-11-native-binary-analysis.md`**。

**运行时面（2026-11-10 补，2026-11-11 更正第三段）**：静态之外已做动态观测，见 **`reports/2026-11-11-uiohook-dynamic-observation.md`** 与 **`reports/2026-11-11-open-desktop-upload-loop.md`**。可引用读数：① XTEST 注入与捕获 **1:1**（11 条），事件类型 `10` 计数 **0**、拖动全报 `9` ⇒ `dispatch_proc` 的「10→9 就地改写」运行时成立；② `keyTap` 经 `XSendEvent` 向焦点窗口投递 `send_event=1` 的合成键事件（复刻 `simulateCopy()` 的 Ctrl+C：keycode 37/54/54/37、`state=4`），**但同一时刻 uiohook 自身钩子看不到这些事件**——此前「keyTap 无能力」的结论错在仪器，已撤回；③ **模块加载与钩子启动必须分开说**：`uiohook_napi.node`（62,664 B，`77ea9366…b7145`）在客户端**冷启动时即已 dlopen**（A/B 两组 `map_files` 字节哈希均命中，解包路径是随机名临时文件 `/data2/tmp/.org.chromium.Chromium.PlVgmi`），而**钩子线程只在渲染层发 `openDesktop`（= `OPEN_DESKTOP_UPLOAD` 的真实字符串）之后才启动**（判据：`hook_thread_proc … Could not set thread priority 49` 仅 trigger 组出现，control 组 0 行）。此前「冷启动窗口内未加载」的表述建立在按路径名搜 `uiohook` 的错误判据上，已撤回。JS 侧调用链（含 `clipboard.clear() → simulateCopy() → 500ms 后读剪贴板`）在 `core.asar` 内定位完毕；④ **`longPress → He() → 面板` 全链已闭环（2026-11-12 补）**：闸门是 `Se.on("longPress")` 首行的 `i&&i.isFocused()||`（`core.asar` off `79741862`）——**主窗口持焦时整条链被静默跳过**，第三方窗口持焦时才执行。判据用面板可见文案「剪贴板中的 N 个文件」：主窗口持焦 3/3 **未命中**；自建焦点持有者 + `Ctrl+1` 时 `He()` 第一步 `clipboard.clear()` 生效（标记文本 → 空）；协作式第三方窗口持焦点且持剪贴板时 **5/5 命中**「剪贴板中的2个文件 / a.txt 等2个文件」，`app8.log` 留 6 条 `longPressCallback → He → We → readFiles` 调用栈。详见 **`reports/2026-11-12-longpress-clipboard-loop.md`**。
**网络面（2026-11-11 补，2026-11-12 升级第二档）**：`tcpdump`/`strace -p` 在本机均被权限拒绝（缺 CAP_NET_RAW / ptrace_scope）。三档递进可引用：

1. **档 1（`ss -tnp` A/B 差分，2026-11-11）**：trigger 组窗口内新增 6 个远端端点、control 组 3 个，且 control 那 3 个也出现在 trigger 组里 ⇒ 属周期性心跳而非钩子引起。
2. **档 2（CONNECT 隧道代理，2026-11-12）**：`work/net-probe/tunnel.py`（`:18081`）+ `--proxy-server=` ⇒ **明文 Host 可见**。20 s 窗口 39 条 CONNECT，12 个端点去重：`pan.baidu.com` 11 / `passport.baidu.com` 9 / `xlab.baidu.com`、`wappass.baidu.com`、`nsclick.baidu.com`、`nd-static.bdstatic.com` 各 3 / `staticsns.cdn.bcebos.com` 2 / `staticiot.cdn.bcebos.com`、`ppui-static-pc.cdn.bcebos.com`、`mbd.baidu.com`、`hercules.cdn.bcebos.com`、`b.bdstatic.com` 各 1 —— **全部百度自有域名，无第三方**。
3. **档 3（现场签发叶证书的 MITM，2026-11-12）**：`work/net-probe/mitm2.py`（`:18082`）⇒ **请求行 + 头 + POST body**。11 条解密里 8 条 `pan.baidu.com` / 2 条 `passport.baidu.com`；明文含 `POST /api/log/report/contentFe`（`cl=949` = `bodyn=949`，body 为 web-vitals `LCP`/`FPS_JANK_PAGE_VIEW` 性能遥测 + UA/`cuid`/`tid`/`networkType`）、`GET /api/analytics`、`GET /rest/2.0/membership/user`、`GET /v2/api/qrcode`、`GET /ztbox?action=zpblog`。**这批载荷里未见剪贴板内容或文件路径**。CA 未被 app 信任（`app4.log` 21 次 `CertVerifyProcBuiltin … No matching issuer found`，覆盖 12 个 host），故只 3 个 host 解密成功。

4. **档 3 上限已解除（SPKI pin，2026-11-12）**：不改 CA、不碰证书库，改用 `--ignore-certificate-errors-spki-list` + **所有叶证书共用一把固定密钥**（`/tmp/mitm/leaf.key`）⇒ `app.log` 里 `CertVerifyProcBuiltin` **0 次**（旧路线 21 次），**13 个 host 全解密**。关键洞察：pin 钉的是**叶**证书 SPKI，原版每 host 现签一把新密钥所以无从 pin。**语义边界**：`curl --pinnedpubkey` 不带 `-k` 仍 rc=60 ⇒ pin 只管公钥匹配、不替代信任链；Chromium 能放行是因为它**同时跳过链校验**。

**剪贴板内容外传的干净 A/B（2026-11-12）**：剪贴板放 `/tmp/probe_dtu/m1.txt\r\n/tmp/probe_dtu/m2.txt`，先经 CDP 发 `openDesktop` 把 `Se.on("longPress")` 监听器注册上（否则 `je()` 未执行、注入 `Ctrl+1` 得 `SUMMARY copied=False served=1`），再各 30 s 对比：**control 新增 REQ = 0 / trigger（面板确认命中「剪贴板中的2个文件」）新增 REQ = 0**，needle 全文扫描（raw/urlquote/quote_plus 三形态）累计命中仍为 3（全部是跑 A/B 之前那次 curl 自检）。`POST /jnmq`（`xlab`）是**周期节律**（60 s 内 5 次，`cl=660/14870/14894/678/918`），触发时刻只撞上其中一次，不能当因果证据。

**`jnmq` 明文已被打开（2026-11-12 追加）**：`jnmq` 与 `xlab` 在 `core.asar` 各 1 处（@39474843 / @38061421），都落在同一片 8,286,432 B 纯 base64 run `[33400599, 41687031)` 里——那是**一个内嵌 PNG 的 data-URI**（run 前 `xlink:href="data:image/png;base64,`、run 后 `"/></defs></svg>`）；随机 4-gram 对照实测（20 个随机串均值 0.3、理论期望 0.494）⇒ **两处命中是巧合，不是端点定义**。真正的发起方是上游 `hercules.cdn.bcebos.com/pass/bundle.js` 的 `la()`，用 `navigator.sendBeacon` 发 `new Blob(['q='+lQ])`，`url` 取自上下文对象 `lV` 的 `url` 字段（`"https://xlab.baidu.com/jnmq"`），`lz` 外层 `setTimeout(...,0x7530)` 就是那个 30 s 周期节律。CDP 断点在加密前取到明文：`q=` 463 B（`at/gt/href/referrer/n/ec` + `icc` 行为计数器 + `dks/dms/dos`）、`p=` 126 B（`{v,d,c}` 信封）。按键段 `kl` 从 `{"kc":0,"sk":0,"iv":[]}` 变为 **`{"kc":5,"sk":0,"iv":[18133,4,3,1,1]}`** ⇒ **只记击键次数与间隔毫秒，不记键值**（静态印证 `bundle.js:235546` 的 `'kc':…['cr'],'sk':…['ur'],'iv':…['dr']`，`ur` 对 `keyCode ∉ {0x10,0x11,0x12,0x5b,0x08}` 计数）。剪贴板标记 `UNIQUE_MARKER_7788123456` 在 18 条 HIT 里 **`markerHits = 0`**。

**表述上限（第三版）**：仍然只能写「**未观测到外传**」，但理由现在是**«明文可见面零命中 + 唯一黑箱已按明文判定»**——13 host 全解密、扫描器自检过靶、A/B 双窗口 0 新增，且 `jnmq` 的加密前明文已捕获、两条路径都不含剪贴板标记。剩下的口子只有三条窄的：(i) 密文本身未离线解（key 由种子数组现算、IV 走 `WA('WqAs',-0x33)`）；(ii) 只测了无修饰键击，`sk` 恒 0；(iii) 变体未穷举。

## 5. 工具链实战（Step② 产物， Freebuff 载体）

> **2026-11-10 更正**：本节原先写「REA `FirmwareReports.js` 期望 `--report` 参数，binwalk 3.1.0
> 实际只有 `-l/--log`」——**该说法有误**。实读 REA 6.4.0 源码 `dist/firmware/FirmwareProvider.js`：
> `--report` 只出现在 **unblob** 路径（`extract-firmware`，第 233 行）；**binwalk 路径
> （`inspect_firmware_regions`，第 193–201 行）实参是 `--quiet --search-all --threads 1 --log <reportPath>`**，
> 与 binwalk 3.1.0 的 `--log` 完全对齐，**不存在契约落差、不需要 shim**。
> 错误根因：把两个引擎的实参列表混为一谈（STEP4_TOOLCHAIN.md 同源错误，见 §5.1 更正记录）。
> 更正后本节结论改为「两条 REA 固件路径均已实测跑通」。

- **binwalk 3.1.0 裸跑**（`work/engines/binwalk/binwalk`）：对 21,374,479 B ASAR 签名扫描 11 hits
  （copyright 8 / elf 2 / svg 1）→ `work/firmware/freebuff_asar_binwalk_report.json`（4,299 B，
  list[{"Analysis":{file_path,file_map}}] 格式）。ELF 命中提示 ASAR 内嵌 ripgrep 类二进制。
- **binwalk 3.1.0 走 REA 正式路径**（`REA_BINWALK_COMMAND` 指向本地可执行）：
  `npx rea-agents@6.4.0 inspect-firmware-regions /opt/Freebuff/resources/app.asar --format json`
  → exit 0，17,732 B evidence（`work/firmware/rea_inspect_firmware_regions_freebuff.json`，
  evidence_id `ev_70b384e16c1848b5d54e075e9f0f453b00d6b381464d6bc0d869bb9aa856a101`）。
  engine 记录：`binwalk 3.1.0`，executable_sha256 `54b03df2d3ff66311595fafaf315d260ae84756b86ff9a37aabc9a3180fa4173`，
  coverage=`signature_scan`，**regions=29**（zlib 10 / copyright 8 / gpg_signed 8 / elf 2 / svg 1）。
  与裸跑 11 hits 的差异来源：REA 额外传 `--search-all`（扫描全部签名类别），裸跑只出默认类别。
- **unblob 26.6.4 走 REA 正式路径**（`REA_UNBLOB_COMMAND` → `work/engines/.venv-pwntools/bin/unblob`）：
  `npx rea-agents@6.4.0 extract-firmware /opt/Freebuff/resources/app.asar /tmp/rea-unblob-out --max-depth 2 --format json`
  → exit 0，13,763 B evidence（`work/firmware/rea_extract_firmware_freebuff.json`）。
  engine `unblob 26.6.4`，executable_sha256 `afd2e6eb0717a1069bb9c42975d4a459e258930ffd85aa4b518c27a7f5d59f0c`，
  coverage=`partial`，**files=5**、chunks=7、derivations=4、published_bytes=21,374,479（与 ASAR 全长相等）、
  unpublished_entries=[]、depth_limited_paths=[]、diagnostics=[]。
  **关键交叉验证**：unblob carve 出的两个 `carved.elf` 与 ASAR 内嵌 ripgrep 二进制**逐字节哈希一致**——
  5,408,904 B / `e62198eb19b136b88c330af83647b5a962cb99b6b1f066758568f12de1974849` =
  `node_modules/@codebuff/sdk/vendor/ripgrep/x64-linux/rg`；
  4,506,992 B / `e36d0eb52e70696bdf1781392722e05a21bb91d3b7b762ef5ec20e5df2ec687b` =
  `node_modules/@codebuff/sdk/vendor/ripgrep/arm64-linux/rg`。
  即 binwalk 的 2 个 elf 签名命中已被 unblob 的真实提取 + ASAR 目录哈希三方闭合。
- **jadx-headless-mcp 0.7.1 走 REA 正式路径**（`REA_JADX_MCP_JAR` 指向 Release JAR，
  SHA256 `6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75`）：
  `npx rea-agents@6.4.0 inspect-android-package <rustdesk-1.5.0-universal-signed.apk> --format json`
  → exit 0，24,125 B evidence（`work/firmware/rea_inspect_android_package_rustdesk.json`）。
  另：直接 MCP stdio 会话 initialize → tools/list → load_apk → get_android_manifest **全通**
  （`work/firmware/jadx_mcp_rustdesk_smoke.json`，`ok:true`，零 error）。
  REA 内部钉定值与 Release 资产逐字一致（`STEP4_TOOLCHAIN.md`）。

### 5.1 STEP4_TOOLCHAIN.md 的同源错误更正（2026-11-10）

`reports/STEP4_TOOLCHAIN.md:15` 写「both expect … produce JSON reports at `--report` paths
following the schema in `dist/firmware/FirmwareReports.js:66-85` (binwalk)」——**binwalk 半句错**：
`--report` 是 unblob 的参数；binwalk 走 `--log`。该文件由子代理产出，本轮按实测更正：

| 引擎 | REA 命令 | REA 实参（源码行号） | 报告参数 |
|---|---|---|---|
| binwalk | `inspect-firmware-regions` | `FirmwareProvider.js:193-201`：`--quiet --search-all --threads 1 --log <reportPath> <input>` | `--log` |
| unblob | `extract-firmware` | `FirmwareProvider.js:227-240`：`--process-num 1 --depth N --randomness-depth 0 --report <reportPath> --log <log> --extract-dir <out> <input>` | `--report` |

`FirmwareReports.js:66-85` 是 `normalizeBinwalkReport()`——**binwalk 报告的 schema 解析函数**，
它读的是 `--log` 落盘的 JSON，不是 `--report` 落盘的 JSON；原句把「schema 位置」与「参数名」混为一谈。

### 5.2 各 ASAR 内嵌原生二进制普查（自写 ASAR 目录解析器）

用 `reports/compare_asar_trees.py` 的目录解析能力扫 7 个已装 ASAR，按 magic 判定原生二进制：

| ASAR | 文件数 | 原生二进制 | 明细 |
|---|---|---|---|
| Freebuff | 332 | 4 | `@codebuff/sdk/vendor/ripgrep/{x64-linux,arm64-linux,x64-darwin,arm64-darwin}/rg`（各 4.0–5.4 MB） |
| baidunetdisk | 37,271 | **13 条记录 = 7 个运行时可执行 + 6 个 unpacked 桩**（唯一哈希 11 个） | 运行时：`electron-panel-window.node` ×2（各 14,040 B，`d2cbd3ba265eb10e`）、`pc-electron-native-util.node` ×2（89,744 B，`4808b2223cfc3418`）、`koffi.node` ×2（各 5,944,784 B，`89023ea4dc3e8fd2`）、`uiohook_napi.node`（62,664 B，`77ea9366c9da10d4`）；构建探测物 4 个（CMake C/CXX ABI + `CompilerIdC/CXX` 的 `a.out`，ELF **EXEC**）；unpacked 桩 6 个 / 3 哈希（`macos-notification-state` 8,344 B、`windows-notification-state` 7,472 B、`windows-quiet-hours` 7,472 B，Linux 上无实现）。详见 `reports/2026-11-11-native-binary-analysis.md` |
| baidunetdisk `core.asar` / `video_player.asar` | 483 / 91 | **0 / 0** | 原生模块全在 `app.asar` |
| WorkBuddy / Qoder / Qoder-CN / OpenCode / GrokBot / Obsidian | 20,388 / 6,322 / 6,322 / 6,971 / 898 / 40 | **0** | 无原生二进制 |

**结论**：原生分析（Ghidra / 逆向）的唯一有价值靶点是 **baidunetdisk 的 13 条原生记录**
（koffi FFI、uiohook 全局键鼠钩子、Electron 窗口原生扩展、两个百度自研 util）——这是
Freebuff/WorkBuddy/Qoder/OpenCode/GrokBot 五个案例都不存在的维度，且 `uiohook_napi.node` 是键盘输入钩子，
源码层分析给不出这个信息。本节原写「11 个 `.node`」，2026-11-10 更正为：
**asar 内 11 个 ELF = 7 个运行时插件（4 唯一哈希）+ 4 个 CMake 构建探测物**，另有 unpacked 6 个平台桩；
把「另 3 个待列」查清后是 4 个 CMake 产物 + 6 个 unpacked 桩，都不是运行时模块。

## 6. 复算命令

```bash
cd ~/rea-work-20261108
python3 -c "import json; d=json.load(open('work/electron/qoder_trace_stats.json')); print(json.dumps(d,indent=1))"
# 五案例命中表 ← work/electron/qoder_trace_stats.json + reports/TRACE_INDEX.md
# BaiduNetdisk 全量结果的 headline（1.1GB，勿一次 json.load；下面只取标量字段）
python3 - <<'EOF'
import json
d=json.load(open('work/electron/BaiduNetdisk.evidence.json'))
nr=d['normalized_result']
print('evidence_id:', d['evidence_id'])
print('subject.sha256:', d['subject']['digest']['sha256'])
print('statistics:', json.dumps(nr['statistics'], indent=1))
print('ipc:', json.dumps(nr['summary']['ipc'], indent=1))
print('coverage:', nr['graph']['coverage']['status'], '| semantic truncated:', nr['semantic_graph']['coverage']['truncated'])
print('graph:', len(nr['graph']['nodes']), 'nodes /', len(nr['graph']['edges']), 'edges')
EOF
# partial 中断边界（历史对照，682MB，用 ijson 流式读）
python3 - <<'EOF'
import ijson
p='work/electron/BaiduNetdisk.partial.evidence.json'
want=('statistics.','summary.ipc')
with open(p,'rb') as f:
    for pre,ev,val in ijson.parse(f,buf_size=262144):
        if pre.startswith('normalized_result.') and ev in ('string','number') \
           and any(pre.startswith('normalized_result.'+w) for w in want):
            print(pre.split('.',2)[2],'=',val)
EOF

# 原生模块：提取 + 全二进制 + 函数级（需两环境变量，缺任一报 provider_unavailable）
export GHIDRA_INSTALL_DIR=$PWD/work/engines/ghidra-dist/ghidra_12.1.3_PUBLIC
export JAVA_HOME=$PWD/work/engines/jdk          # 系统 java 是 JRE(runtime only)，REA 要 full JDK
python3 reports/extract_native_binaries.py      # → work/natives/native_binaries.json
python3 reports/scan_all_natives.py             # → work/natives/baidunetdisk_all_natives.json
npx -y rea-agents@6.4.0 analyze work/natives/resources__node_modules__uiohook-napi__build__Release__uiohook_napi.node --format json \
  > work/natives/rea_analyze_uiohook.json       # procedures=392 / segments=30 / strings=584
bash reports/run_rea_native_functions.sh \
  work/natives/resources__node_modules__uiohook-napi__build__Release__uiohook_napi.node \
  AddonStart AddonStop AddonKeyTap AddonCleanUp dispatch_proc 0x103ed0
# 注意 uiohook_to_js_event 有两份同名 entry（0x102ef0 / 0x103ed0），按名字调用返回 invalid_value 歧义错误，必须传地址
node work/runtime-probe/probe_wb_skills.js          # 27/27
node work/runtime-probe/probe_wb_apps_host.js       # 12/12
node work/runtime-probe/probe_wb_compact.js         # 14/14
cat work/firmware/jadx_mcp_rustdesk_smoke.json      # ok:true, 4 steps

# REA 固件两条正式路径复算（2026-11-10 实测）
export REA_BINWALK_COMMAND=$PWD/work/engines/binwalk/binwalk
export REA_UNBLOB_COMMAND=$PWD/work/engines/.venv-pwntools/bin/unblob
npx -y rea-agents@6.4.0 inspect-firmware-regions /opt/Freebuff/resources/app.asar --format json \
  > work/firmware/rea_inspect_firmware_regions_freebuff.json    # exit 0, regions=29
rm -rf /tmp/rea-unblob-out
npx -y rea-agents@6.4.0 extract-firmware /opt/Freebuff/resources/app.asar /tmp/rea-unblob-out --max-depth 2 --format json \
  > work/firmware/rea_extract_firmware_freebuff.json              # exit 0, files=5, published_bytes=21374479
python3 -c "import json;d=json.load(open('work/firmware/rea_extract_firmware_freebuff.json'))['normalized_result'];print(len(d['files']),'files');[print(f['size'],f['sha256'],f['relative_path']) for f in d['files'] if f['relative_path'].endswith('.elf')]"
# 5408904 e62198eb19b136b88c330af83647b5a962cb99b6b1f066758568f12de1974849 .../20142708.elf64_extract/carved.elf
# 4506992 e36d0eb52e70696bdf1781392722e05a21bb91d3b7b762ef5ec20e5df2ec687b .../5839812-10346804.elf64_extract/carved.elf

# REA Android 正式路径复算
export REA_JADX_MCP_JAR=$PWD/dist/android/jadx-headless-mcp-0.7.1-all.jar
npx -y rea-agents@6.4.0 inspect-android-package \
  <HOME>/Downloads/rustdesk-1.5.0/rustdesk-1.5.0-universal-signed.apk --format json \
  > work/firmware/rea_inspect_android_package_rustdesk.json        # exit 0, 24125 B

# Qoder vs Qoder-CN ASAR 逐文件比对
python3 reports/compare_asar_trees.py /opt/Qoder/resources/app.asar /opt/Qoder-CN/resources/app.asar \
  > work/electron/qoder_vs_qodercn_asar_diff.json
# 6322 vs 6322 files | common_paths=6315 | only_left=7 | only_right=7
# identical=6279 / different=5 | identical_ratio=0.999204
python3 -c "import json;d=json.load(open('work/firmware/freebuff_asar_binwalk_report.json'));print(len(d[0]['Analysis']['file_map']),'hits')"
```

## 7. 边界与不做的事

- 不把 `matched_seeds=0` 写成"功能不存在"——那是字符串级追踪的有效负结果，语义存在性归探针 层。
- 不把 Qoder/Qoder-CN 命中分布逐位相同写成"代码相同"——**2026-11-10 已用 ASAR 逐文件哈希证实**：
  6,284 个共同文件中 6,279 个内容逐字节相同（99.92%），差异仅 5 个文件
  （`out/main/electronMain.js` +37,408 B、`out/main/remoteControlProcess.js` +78 B、
  `qoder-dark.png` +4,476 B、`qoder-light.png` +4,767 B、`package.json` +6 B），
  另有 7 个路径仅存一侧（`@qoder-ai/qoder-agent-sdk` ↔ `@qoder-ai/qoder-cn-agent-sdk` 整套 +
  一个 minify chunk 改名）。可下的结论是「同源不同品牌定制」，**不是「代码相同」**。
- BaiduNetdisk **partial 包裹**的全零行是"阶段未达"，写成"无 IPC"就是编造；**全量包裹**的 `ipc.paired_renderer_transmissions=0` 也不是"无 IPC"，而是 66 条里 62 条用动态通道表达式、静态不可配对（`limitations` 原话）。
- WorkBuddy 3 条 integrity contradictions 文件（node-pty/better-sqlite3）引用必须带 untrusted 标记。
- OpenCode compact/approve **已于 2026-11-10 补跑**（compact 命中 2 / 109,851,405 B / coverage=partial；
  approve 命中 0 / 2,124 B / coverage=no-match）。旧 684 B 的 ENOENT 错误 stub 已被覆盖，不再是「未跑」。
- 原生二进制普查只覆盖 7 个已装 ASAR；未装应用不在范围内。反编译 pseudocode 是 Ghidra 表示，
  不等于原始源码；结论只到「做了哪些 X11 / N-API 调用」，不到意图层。
- 没有启动过 BaiduNetdisk，没有观测真实键盘事件流：`uiohook` 的「会被启用」来自依赖声明 + 导出符号 +
  `AddonStart` 的存在，不是运行时会话证据。要说「实测到键盘事件外泄」还差一次 ptrace/strace 级观测。
