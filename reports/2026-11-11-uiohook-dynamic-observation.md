# 动态观测证据卡：uiohook-napi 的运行时行为（含一次结论更正）

日期：2026-11-10
范围：`/opt/baidunetdisk/resources/app.asar` 内的 `uiohook_napi.node`（62,664 B，SHA-256 `77ea9366c9da10d4…`）在**系统 node 24.20.0** 下直接加载后的运行时行为；观测面为 Xvfb `:99`。
前置：静态结论见 `reports/2026-11-11-native-binary-analysis.md`（同一日期）。本卡只补静态层拿不到的三件事：**事件真的会到吗、keyTap 真的会发吗、真实客户端会不会加载它**。

> **本卡推翻了本工作区此前的一条结论。** 先前记作「`keyTap` 在本环境不产生任何可观测事件 ⇒ 注入能力未证实」。该结论**错在仪器**：用 uiohook 自身的钩子（XRecord）去看 uiohook 自己用 `XSendEvent` 合成的事件，而 XRecord 不记录合成事件。改用独立 X11 接收端后，keyTap 的投递被逐条量到。更正过程见 §3，两边原始产物都保留。

---

## 1. 为什么这件事必须动态做（静态层的三处天花板）

静态反编译能给出「`AddonKeyTap` 会调 `hook_post_event`」「`hook_post_event` case 4/5 会 `XSendEvent`」，但三件事仍然悬着：

| 静态层能说 | 静态层不能说 | 本卡怎么回答 |
|---|---|---|
| `dispatch_proc` 里有 `if (iVar6 == 10) *ptr = 9` | 这条改写**在运行时真的发生**吗（还是死分支） | §2 用 XTEST 注入拖动，事件类型里 `10` 计数为 0、拖动全报 `9` |
| `hook_post_event` 有 `helper_disp == 0` 早退 | `helper_disp` 在真实进程里是不是 0（若为 0 则整条注入链是 no-op） | §3 焦点窗口真的收到了 `send_event=1` 的 KeyPress/KeyRelease |
| 导出符号有 `start/stop/keyTap` | 打包进客户端后**什么时候被调用**、会不会被加载 | §4 静态定位 JS 调用者 + §5 端到端观测 `/proc/*/maps` |

另外，**静态层还漏了一处事实**：先前记录「app.asar 全文只有 2 处提到 `uiohook-napi`，JS 侧无直接 require 调用点」——那句话只查了 `app.asar`。真正的调用者在 **`core.asar`**（93,875,094 B），`grep -aob -i uiohook` 在它里面命中 10+ 处，含 `e.exports=require("uiohook-napi")` 的 webpack 模块体和完整的长按监听类。见 §4。

---

## 2. 正向结果：钩子真的在收事件，且「10→9」改写运行时成立

### 2.1 可加载性（推翻「必须匹配 Electron ABI」的默认假设）

该 `.node` 是 **Node-API（N-API）模块**——符号表里有 `napi_register_module_v1`。N-API 的 ABI 跨 Node 大版本稳定，因此**系统 node 24.20.0（modules=137）可以直接 `require()`**：

```bash
node -e "const l=require('.../resources__node_modules__uiohook-napi__build__Release__uiohook_napi.node');
        console.log(JSON.stringify({loaded:true,exports:Object.keys(l)}))"
# → {"loaded":true,"exports":["start","stop","keyTap"]}
```

这省掉了整条「必须用 Electron 运行时」的弯路。顺带记下 Electron 那条路走不通的实测证据：`ELECTRON_RUN_AS_NODE=1 /opt/baidunetdisk/baidunetdisk` → `setuid_sandbox_host.cc(157)` FATAL；加 `--no-sandbox` → `gpu_data_manager_impl_private.cc(440) FATAL: GPU process isn't usable. Goodbye.`。**不是权限问题，是 GPU 进程起不来。**

### 2.2 注入—捕获 1:1（`work/natives/dynamic/capture2.json`）

仪器：`work/natives/dynamic/capture_probe.js`（`lib.start(cb)` 收事件，只留结构字段 type/keycode/修饰位/button/clicks/amount/direction/rotation/x/y，**不记录任何文本**）+ `work/natives/dynamic/xtest_inject.py`（ctypes 调 libX11/libXtst 合成输入，不依赖 xdotool）。

注入序列：① `a`(X keycode 38) 按放 ② LeftShift(50)+`a` ③ motion(400,300) ④ button1 按下 → motion(420,320) → motion(440,340) → button1 抬起。

捕获到的 **11 条，与注入序列逐条对应**：

| # | type | keycode | 修饰位/坐标 | 对应注入 |
|---|---|---|---|---|
| 1 | 4 | 30 | — | `a` 按下（X 38 → uiohook 30） |
| 2 | 5 | 30 | — | `a` 抬起 |
| 3 | 4 | 42 | `shiftKey=true` | Shift 按下（X 50 → uiohook 42） |
| 4 | 4 | 30 | `shiftKey=true` | `a` 按下（带修饰） |
| 5 | 5 | 30 | `shiftKey=true` | `a` 抬起 |
| 6 | 5 | 42 | — | Shift 抬起 |
| 7 | 9 | — | x=400 y=300 | 移动到 (400,300) |
| 8 | 7 | — | button=1 clicks=1 x=400 y=300 | 左键按下 |
| 9 | **9** | — | clicks=1 x=420 y=320 | **拖动中移动** |
| 10 | 9 | — | x=440 y=340 | 继续拖动 |
| 11 | 8 | — | button=1 x=440 y=340 | 左键抬起 |

三个可直接引用的读数：
- **X keycode → uiohook keycode 是减 8**：38→30、50→42（同一换算在 §3 的 matrix 里复现：30→38、48→56、42→50、56→64）。
- **修饰键状态被正确置位**：第 3–5 条 `shiftKey=true`，第 1–2、6 条为 false。
- **事件类型 `10` 全程为 0 次**；第 9、10 条（按下与抬起之间的移动）报的是 **`9`**。这正面证实了 `dispatch_proc` 里那条静态改写：`if (iVar6 == 10) *(undefined4 *)__ptr = 9;`——**拖动被并入移动，JS 侧拿不到 type 10**。与 JS 包装层一致：`uiohook_napi_index.js` 的 `EventType` 有 4/5/6/7/8/9/11，**没有 10**。

另一次跑（`capture_events.json`）拿到 304 条、histogram `{4:7, 5:7, 6:2, 7:3, 8:3, 9:282}`，`any(type==10)` 仍为 false——但那次混入了用户真实鼠标活动，所以**唯一可引用的纯净样本是 `capture2.json` 的 11 条**。

### 2.3 一条踩过的坑（判据写法）

早期 `dbg1.js` / `dbg3.js` 得 0 事件，我一度读成「钩子失效」。实际原因是那 2.5 s 内桌面**真的没有任何输入**。正确判据是「注入与捕获 1:1 对应」，不是「事件数 > 0」——空白期的 0 事件不构成否定证据。

---

## 3. 结论更正：keyTap 会投递事件，XRecord 看不见它

### 3.1 错误是怎么产生的

我用 uiohook 的钩子（XRecord 后端）去观察 `lib.keyTap(48, 0)`，跨三次独立实验都是 **0 事件**：
- `keytap_control.js`（同进程：实验组 keyTap B=48 / 对照组 XTEST `a`=30）：**只有** `control_a` 的 `4/30`、`5/30` 被捕获，两次 keyTap 零事件（`keytap_control.json`）。
- 跨进程对照（观察者 9 s + 注入者另进程）：注入者 `calls:[{args:[48,0]},{args:[48,0]}]`、`errors:[]`；观察者总事件 **0**（`keytap_injector.json` / `capture_cross.json`）。
- `dbg4.js`（keyTap 48 + XTEST 38 与 48 同窗）：捕获 `[{4:30},{5:30},{4:40},{5:40}]` —— 全来自 XTEST（X 38→uiohook 30，X 48→uiohook 40），keyTap 无贡献。

据此我写了「keyTap 不产生任何可观测事件」。**判据本身选错了。**

### 3.2 换仪器：独立 X11 焦点窗口

新写 `work/natives/dynamic/xrecv.py`：ctypes 调 libX11，建窗口 → `XSelectInput(KeyPressMask|KeyReleaseMask)` → `XMapWindow` → `XSetInputFocus(win, RevertToParent=2, CurrentTime=0)` → `XNextEvent` 循环，把 `send_event` 标志一起打印。

两个必须的 offset（踩过才记）：
- `XEvent` 是 **192 字节 union**，必须用 `create_string_buffer(256)` 接。用 `c_ulong*4` 之类小缓冲接会让 `XNextEvent` 越界写 → **Segmentation fault**。
- `XKeyEvent`：`send_event` 在 **offset 16**（offset 8 是 `serial`），`keycode` 在 **offset 84**，`state` 在 **offset 80**。

**对照实验 `contrast_run.js`（同一 display 同时跑钩子 + 焦点接收端）**：

| 观测者 | 收到的 | 内容 |
|---|---|---|
| uiohook 钩子（XRecord） | **2 条** | 只有 XTEST 注入的 `a`：`t=4/5, k=30`（`contrast_hook.json`） |
| 焦点窗口（XSelectInput） | **4 条** | `keyTap` 的 `keycode=56 send_event=1` ×2 + XTEST 的 `keycode=38 send_event=0` ×2（`contrast_recv.json`） |

→ **`keyTap` 的 `XSendEvent` 合成事件不进入 XRecord 记录流。** 同一时刻、同一 display，两个观测者看到的东西不一样，差别就在 `send_event`：真实输入 `send_event=0`，合成输入 `send_event=1`。

### 3.3 因此早退分支在运行时未触发

`hook_post_event`（0x1030d0）开头是 `if (helper_disp == 0) { logger(4,"…XDisplay helper_disp is unavailable!"); return; }`。此前我据「反编译函数集里 grep 不到任何 `helper_disp =` 赋值」推断它恒为 0、整条注入链是 no-op —— 现在被运行时否掉：焦点窗口确实收到了事件，说明 `helper_disp` 在真实进程里非空（赋值在本次未反编译的函数里）。`strace -f -e trace=connect` 显示：只 require + keyTap、不调 start 的进程，在启动时对 `/tmp/.X11-unix/X99` 建了 **3 条 AF_UNIX 连接**（`/tmp/kt_strace.log` 第 40/42/44 行）。

### 3.4 复刻业务调用点：`simulateCopy()` 的 Ctrl+C 真的发出去了

§4 定位到 `core.asar` 里 `simulateCopy()` 的非 darwin 分支是 `uIOhook.keyTap(UiohookKey.C, [UiohookKey.Ctrl])`。用 `work/natives/dynamic/ctrlc_replica.js` 逐字复刻（`Ctrl=0x001d` Down(1) → `C=0x002e` Tap(0) → `Ctrl` Up(2)），焦点窗口收到 **4 条**（`ctrlc_recv.json`）：

| # | type | keycode | state | send_event |
|---|---|---|---|---|
| 1 | 2 (KeyPress) | 37 | 0 | 1 |
| 2 | 2 (KeyPress) | 54 | **4** (ControlMask) | 1 |
| 3 | 3 (KeyRelease) | 54 | 4 | 1 |
| 4 | 3 (KeyRelease) | 37 | 4 | 1 |

keycode 换算一致：uiohook `Ctrl=29` → X **37**（29+8）、`C=46` → X **54**（46+8）。**修饰位 `state=4` 说明 Ctrl 的按下被正确反映到后续事件的修饰掩码上**——这就是一次可用的 Ctrl+C 合成。

### 3.5 更正后的结论表述

| 结论 | 状态 |
|---|---|
| `keyTap` 能向焦点窗口投递合成的 KeyPress/KeyRelease，`send_event=1`，修饰掩码正确 | **已实测**（§3.2/§3.4） |
| `keyTap` 的事件**不会**出现在 uiohook 自己的钩子流里（XRecord 不记录合成事件） | **已实测**（§3.2 对照） |
| 「keyTap 是 no-op」 | **已撤回**，错因是仪器选错（本卡 §3.1） |
| 合成事件能否被**目标应用**接受（有的应用忽略 `send_event=1` 的事件） | **部分已测（2026-11-12 补）**：Chromium 渲染进程接受 `keyTap` 合成的 `Ctrl+C` 并执行复制（`Emulation.setFocusEmulationEnabled` + `getSelection()` 造选区后，剪贴板出现整页可见文本）；`xedit` **不**接受（它在 `:99` 上根本不绑 `Ctrl+C`）。⇒「目标应用会不会响应」**依应用而异，必须逐个实测**，不能整体断言。详见 `reports/2026-11-12-longpress-clipboard-loop.md` §2 |

---

## 4. 静态侧补完：谁在调它、什么时候调（`core.asar` 定位）

先前只扫 `app.asar`，漏了主入口 `core.asar`。逐条定位（offset 为 `grep -aob` 结果）：

| offset | 内容 |
|---|---|
| `78833954` | webpack 模块体：`function(e){e.exports=require("uiohook-napi")}` ← **JS 侧直接 require 确实存在** |
| `79242447` | `package.json` 的 `files` 白名单逐字含 `"node_modules/uiohook-napi/build/Release/uiohook_napi.node"`，并排除 `src/`、`libuiohook/`、`prebuilds/`、`build/` 其余部分 |
| `79312497`–`79316000` | 长按监听类（webpack `n.default`） |
| `79314484` | `readFiles()`：`o.clipboard.read("text/plain").split("\r\n").filter(e=>e).map(e=>JSON.parse(...))` |
| `79314659` | `writeFiles(e)`：把数组转义成 `\r\n` 分隔串写入 `o.clipboard.write({"text/plain":n})` |
| `79314940` | **`simulateCopy()`** ← keyTap 的业务调用点 |
| `79741794` | `.on("longPress", ...)` 消费方 |
| `79743310` | `He()`：`P.clipboard.clear(); Se.simulateCopy(); setTimeout(()=>{ De.new=We(); ... },500)` |
| `79745740` | `ipcMain.on(L.OPEN_DESKTOP_UPLOAD, … Se.start(Re))` ← **钩子的启停闸** |

### 4.1 监听类（`79312497` 起）

字段 `startFlag=false / interval=250 / longPressTimer=null / longPressCallback=null`；`app.on("will-quit")` 与 `app.on("before-quit")` 里各一条 `this.startFlag && this.stop()`（log 分别是 `App will quit, stopping uiohook listeners`、`App before quit, pre-stopping uiohook`）。

```js
start(e=250){ if(!0!==this.startFlag){ this.interval=e; this.startFlag=!0;
  uIOhook.on("mousedown"/"mouseup"/"keydown"); try{uIOhook.start()}catch(n){console.error(n)} } }
onKeyDown(e){ "darwin"!==process.platform && this.startFlag && 2===e.keycode && !0===e.ctrlKey
  → setTimeout(...100) 后 this.emit("longPress", e.x, e.y, "") }
onMouseDown(e){ darwin 用 2===e.button，其它平台用 3===e.button（右键）
  → longPressTimer=setTimeout(..., this.interval=250) ; onMouseUp 反向 clearTimeout }
stop(){ removeAllListeners("mousedown"/"mouseup"/"keydown"); clearTimeout(longPressTimer);
  uIOhook.stop(); 100ms 后 log "uiohook resources fully released" ; finally{ this.startFlag=!1 } }
restart(e){ this.stop() && setTimeout(()=>this.start(e),200) }
simulateCopy(){ darwin ? (keyTap(Escape), keyTap(C,[Meta])) : keyTap(C,[Ctrl]) }
```

`onKeyDown` 里 `2===e.keycode` 配 uiohook 码表是**数字键 `1`**（`UiohookKey` 里 `1: 0x0002`）→ 即 **Ctrl+1** 也触发 `longPress`。

### 4.2 消费方与启停闸

- `79741794`：`.on("longPress",(e,n,t)=>{ Ie.hide(); … stat('op=dtuPanelLongPress@#type=…') … Be({x:e,y:n}, …) })`，同段还有 `.on("rightMouseDown")`（`checkAccessibility()` 为 false 时 `Se.stop()`）、`.on("startError")`、`.on("close")`、`.on("enabled")`。对应「桌面快捷上传」面板（`desktopUpload`、埋点前缀 `dtuPanel*`）。
- `He()`（`79743310`）是这套流程的核心：**先 `clipboard.clear()`，再 `simulateCopy()`，500 ms 后读剪贴板**——即「清空剪贴板 → 合成 Ctrl+C → 读回选中内容」。
- `79745740`：`ipcMain.on(L.OPEN_DESKTOP_UPLOAD, (e,n=300,t)=> … Se.start(Re))`、`ipcMain.on(L.CLOSE_DESKTOP_UPLOAD, ()=>Se.stop())`、`ipcMain.on(L.RESTART_DESKTOP_UPLOAD,(e,n)=>Se.restart(n))`。
  → **钩子不是启动即加载，而是渲染层发 `OPEN_DESKTOP_UPLOAD` 才启动。** 这一条直接解释了 §5 的端到端否定结果。

### 4.3 由此得到的一条完整行为链（可引用）

```
用户右键长按 ≥250ms（或 Ctrl+1）
  → 原生钩子 dispatch_proc 投递事件（拖动期间的 type 10 被改写成 9）
  → JS onMouseDown/onKeyDown → emit("longPress", x, y, "")
  → main 侧 Ie.hide() + 埋点 op=dtuPanelLongPress
  → He(): clipboard.clear() → simulateCopy() → 原生 hook_post_event → XSendEvent 合成 Ctrl+Press C/Release（send_event=1）
  → 500ms 后 readFiles() 读 clipboard（text/plain，按 \r\n 分行）
  → 面板显示/上传这些路径
```

每一环都有落盘证据：类型改写 §2.2、`emit("longPress")` §4.1、`He()` 的三步 §4.2、`XSendEvent` 投递 §3.4、`readFiles()` 的剪贴板读法 §4。**唯一没有动态验证的一环是「目标应用真的响应了合成 Ctrl+C」**——那需要 GUI 应用层面的观测，本卡不主张。

---

## 5. 端到端：真实客户端**启动即加载模块，按需才启动钩子**（本节已于 2026-11-11 更正）

> ⚠️ **本节结论被推翻过，保留原文以便追溯**。原判据是「逐 pid 读 `/proc/<pid>/maps`，数含 `uiohook` 的行」。该判据**错**：Electron 会把 asar 内的 `.node` 解包成**随机名临时文件**（实测 `/data2/tmp/.org.chromium.Chromium.PlVgmi`），路径里不含 `uiohook` 字样，按路径名搜索必然零命中。「零命中」不等于「未加载」。
>
> 正确判据 = **字节身份比对**：读 `/proc/<pid>/map_files/<addr>`（可直接读 `(deleted)` 映射）算 SHA-256，与 `work/natives/native_binaries.json` 里已提取的哈希对照。
>
> 完整更正后的实验与证据见 **`reports/2026-11-11-open-desktop-upload-loop.md`**。

### 5.1 原始观测（判据错误，仅作历史记录）

| 批次 | 观察窗 | 进程数 | 含 `uiohook` 的 maps 行 | 含 `.node` 的 maps 行 | app.log 里 `uiohook` 行 |
|---|---|---|---|---|---|
| 1（`/tmp/bnd-e2e`，`e2e_app.log`） | 120 s | 7 | **0** | **0** | 0 / 56 行 |
| 2（`work/natives/dynamic/e2e_probe2/`） | 75 s | 8 | **0** | **0** | 0 / 56 行 |

原始产物：`e2e_probe2/maps_summary.jsonl` 8 条全 `dot_node_lines:0 / uiohook_lines:0`；`maps_hits.txt` 0 行；`app.log` 56 行。

### 5.2 更正后的结论（A/B 决定实验，`ab_hash_load.sh`）

| 观测点 | control（不触发） | trigger（CDP 发 `openDesktop`） |
|---|---|---|
| 临时映射按 SHA-256 命中已知原生 | **3 个**：`uiohook_napi.node` 62,664 B / `NativeExtension.node` 14,040 B / `koffi.node` 5,944,784 B | **3 个**（同左） |
| `app.log` 中 `hook_thread_proc` 行 | **0** | **1** |
| 关停时 `pre-stopping uiohook` / `fully released` | 0 / 0 | **1 / 1** |

逐字证据（`work/natives/dynamic/e2e_hash/pre.json`、`post.json`）：

```
r-xp size=62664   sha256=77ea9366c9da10d4d7872529bb36ca50c7ade66ed84ef08499b3a04bb7cb1145
     match=node_modules/uiohook-napi/build/Release/uiohook_napi.node
     path=/data2/tmp/.org.chromium.Chromium.PlVgmi
```

于是拆成两条**不可互相替代**的结论：

1. **模块加载 = 启动即发生**：`uiohook_napi.node` 在冷启动时已被 dlopen（control 组同样命中），对应 `core.asar` off 78833954 的 `e.exports = require("uiohook-napi")`。
2. **钩子启动 = 按需发生**：原生 `AddonStart` / `uiohook_worker_start` 只在渲染层发 `openDesktop` → `ipcMain.on(L.OPEN_DESKTOP_UPLOAD)` → `Se.start()` → `uIOhook.start()` 之后才跑。判据是 `hook_thread_proc … Could not set thread priority 49` 这一行**只在 trigger 组出现**。

IPC 频道字符串已解出为 **`"openDesktop"`**（`core.asar` off 78614860 / 78760702 / 88582424 三处同名常量），详见 `reports/2026-11-11-open-desktop-upload-loop.md` §5。

第一批还量到网络面（仅作背景，不作结论）：10 条 ESTAB TCP（`114.250.67.4:443`、`114.250.66.33:443`、`110.242.70.52:80` + 6 条 IPv6 `2408:*:443`），`https://pan.baidu.com/embed/manifest.json` 404、`/api/version/getlatestversion` 400 `errno=626`。网络 A/B 差分见新卡 §6。

---

## 6. 六条边界（不得越过）

1. **动态观测只在 Xvfb `:99` 上做，不在用户真实桌面 `:0` 上做**。`:0` 是用户正在用的 Xorg（pid 3812431），实验一律不碰。
2. **「keyTap 能投递」≠「目标应用会响应」**。§3.4 证明的是 X11 协议层投递（焦点窗口收到 `send_event=1`），不是「某个应用真的复制了文本」。**已实测的两例给出反例与正例**：Chromium 渲染进程接受并执行复制（`2026-11-12` 卡 §2/§3），`xedit` 不接受（不绑 `Ctrl+C`）。⇒ 这条边界应改写为「是否响应**依应用而异**，须逐个实测」，不能整体断言「都会/都不会」。
3. **端到端结论已更正（见 §5.2）**。原「冷启动窗口内未加载」的说法建立在错误判据（按路径名搜 `uiohook`）上；实测**模块启动即加载**（`map_files` 字节哈希命中 `uiohook_napi.node`，A/B 两组都有），只有**钩子启动**才按需（`hook_thread_proc` 仅 trigger 组出现）。不可再引用「未加载」这一表述。
4. **不记录任何按键内容**。`capture_probe.js` 只留结构字段（type/keycode/修饰位/坐标），不落文本；本卡全部产物里没有用户输入内容。
5. **`hook_enable` 两处地址（0x103290 / 0x104f50）的反编译体都只有 `return uVar2;`**，Ghidra 未展开，因此「钩子在什么条件下才允许 post」这条细节仍是空白，不作推断。
6. **反编译 ≠ 源码**（承接前置卡片）：`helper_disp` 的赋值点未定位，只能说「运行时非空」，不能说「在哪里赋值」。

---

## 7. 复算命令

```bash
WS=<HOME>/rea-work-20261108 ; NAT=$WS/work/natives
MOD=$NAT/resources__node_modules__uiohook-napi__build__Release__uiohook_napi.node
export DISPLAY=:99          # Xvfb，勿用 :0

# 0) 可加载性（N-API 跨 ABI）
node -e "const l=require('$MOD');console.log(JSON.stringify({loaded:true,exports:Object.keys(l)}))"

# 1) 注入—捕获 1:1（11 条纯净样本）
cd $NAT/dynamic && node capture_probe.js 12000 /tmp/cap.json & sleep 1
python3 xtest_inject.py ; wait
python3 -c "import json;d=json.load(open('/tmp/cap.json'));print(len(d['events']));print(sum(1 for e in d['events'] if e['type']==10))"   # → 11 / 0

# 2) 换仪器看 keyTap：焦点窗口接收端 + 同窗钩子对照
cd $NAT/dynamic && python3 xrecv.py 6 > /tmp/recv.json &
node contrast_run.js        # 钩子侧只 2 条；/tmp/recv.json 侧 4 条，send_event=1 的 keycode=56

# 3) 复刻 simulateCopy() 的 Ctrl+C
python3 xrecv.py 3 > /tmp/ctrlc.json & sleep 1 ; node ctrlc_replica.js ; sleep 2
python3 -c "import json;[print(e) for e in json.load(open('/tmp/ctrlc.json'))['events']]"   # 37/54/54/37，state=4

# 4) 静态定位 core.asar 里的调用者与启停闸
grep -aob -i uiohook /opt/baidunetdisk/resources/core.asar | head -20
grep -aob 'simulateCopy(){' /opt/baidunetdisk/resources/core.asar      # → 79314940
grep -aob 'OPEN_DESKTOP_UPLOAD' /opt/baidunetdisk/resources/core.asar  # → 启停闸

# 5) 端到端：真实客户端启动后是否加载该 .node
bash $NAT/dynamic/e2e_maps_probe.sh && cat $NAT/dynamic/e2e_probe2/maps_summary.jsonl
#   → 每条 dot_node_lines / uiohook_lines 均为 0
```

环境依赖：`Xvfb :99`（`<HOME>/tools/xvfbdeb/root/usr/bin/Xvfb :99 -screen 0 1920x1080x24`，需含 RECORD/XInputExtension/XTEST 三扩展）、系统 `libX11.so.6` / `libXtst.so.6`、node 24.20.0、`/opt/baidunetdisk/baidunetdisk`。

---

## 8. 与既有结论的关系

| 既有文件 | 本卡改变了什么 |
|---|---|
| `reports/2026-11-11-native-binary-analysis.md` §3.2（keyTap 段） | 该段「未做动态验证」的边界由本卡 §2–§3 补上；其中「`helper_disp` 恒为 0 ⇒ no-op」的推断被**撤回** |
| 同文件 §8 边界第 3 条（「未做动态验证」） | 已改写为「已做动态验证，并附一条结论更正」 |
| 同文件 §1 动机表（「JS 侧无 require 调用点」） | 该判断只对 `app.asar` 成立；`core.asar` 里**有**调用者与完整行为链（本卡 §4） |
| `reports/2026-11-09-cross-case-comparison.md` §4.4（原生模块段） | 可引用本卡 §2.2 / §3.4 的运行时读数，不再只写静态符号表 |
| 研究仓库 `reports/2026-11-11-baidunetdisk-native-modules.md` | 需追加本卡的动态段与更正段（零推送，本地 commit） |
