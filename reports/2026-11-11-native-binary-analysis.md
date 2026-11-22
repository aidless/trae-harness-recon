# 原生二进制分析证据卡：BaiduNetdisk 8.7.0 的 .node 模块

日期：2026-11-10
范围：`/opt/baidunetdisk/resources/{app,core,video_player}.asar` 内的原生模块提取 + REA 6.4.0 / Ghidra 12.1.3 反编译。
本卡只写实测可得的事实；每一条都能用 §7 的命令重算。

---

## 1. 为什么研究这个（动机与唯一性）

五个 Electron 目标（Freebuff / WorkBuddy / Qoder / Qoder-CN / OpenCode / GrokBot）里，**只有 Freebuff 和 BaiduNetdisk 带原生模块**：

| 目标 | ASAR 内文件数 | 原生模块（ELF/Mach-O/PE） | 备注 |
|---|---|---|---|
| Freebuff | 332 | 4 | 全是 `@codebuff/sdk/vendor/ripgrep/{x64-linux,arm64-linux,x64-darwin,arm64-darwin}/rg`，即打包的 ripgrep，非自研 |
| **BaiduNetdisk** | **37,271** | **11（asar 内）+ 6（unpacked）** | 唯一带**自研 / 第三方 N-API 插件**的目标 |
| WorkBuddy / Qoder / Qoder-CN / OpenCode / GrokBot / Obsidian | 6,322–16,000 | 0 | 纯 JavaScript |

因此「JS 源码层拿不到的行为」只能在 BaiduNetdisk 上验证。这一维度在 Freebuff / WorkBuddy 的既有结论里完全缺失。

---

## 2. 原生模块清单（17 个 ELF 文件 / 11 个唯一哈希）

`app.asar`（242,015,293 B，37,271 文件）内 **11 个 ELF**，`app.asar.unpacked/` 另有 **6 个 ELF**（asar 目录把它们标为 `unpacked`，字节不在 asar 体内）。按用途分三类：

### 2.1 运行时 N-API 插件（asar 内，4 个唯一哈希 / 7 个文件）

| 路径 | 大小 | SHA-256（前 16） | 类型 | 说明 |
|---|---|---|---|---|
| `node_modules/@baidu/electron-panel-window/bin/linux-x64-110/electron-panel-window.node` | 14,040 | `d2cbd3ba265eb10e` | ELF64 DYN | 百度自研：X11 面板窗口控制 |
| `node_modules/@baidu/electron-panel-window/build/Release/NativeExtension.node` | 14,040 | 同上 | 同上 | 同一二进制的构建产物副本 |
| `node_modules/@baidu/pc-electron-native-util/bin/linux-x64-110/pc-electron-native-util.node` | 89,744 | `4808b2223cfc3418` | ELF64 DYN | 百度自研：字符串比较 / 排序工具 |
| `node_modules/@baidu/pc-electron-native-util/build/Release/native-util.node` | 89,744 | 同上 | 同上 | 同上副本 |
| `node_modules/koffi/build/koffi/linux_x64/koffi.node` | 5,944,784 | `89023ea4dc3e8fd2` | ELF64 DYN | 第三方：Node.js FFI 调用框架 |
| `node_modules/koffi/build/koffi/linux_x64/v16.20.2_native/RelWithDebInfo/Output/koffi.node` | 5,944,784 | 同上 | 同上 | 同上副本 |
| `node_modules/uiohook-napi/build/Release/uiohook_napi.node` | 62,664 | `77ea9366c9da10d4` | ELF64 DYN | 第三方：全局键盘/鼠标事件钩子 |

### 2.2 平台桩模块（unpacked，3 个唯一哈希 / 6 个文件）

| 路径 | 大小 | SHA-256（前 16） | 导出符号 | 说明 |
|---|---|---|---|---|
| `node_modules/macos-notification-state/{bin/linux-x64-110/macos-notification-state.node, build/Release/notificationstate.node}` | 8,344 | `0042dee61564acbf` | `_init` `_fini` `napi_register_module_v1` | macOS 通知状态，Linux 上是空桩 |
| `node_modules/windows-notification-state/{bin/…/windows-notification-state.node, build/Release/notificationstate.node}` | 7,472 | `df747a468c05c254` | `_init` `_fini` | Windows 通知状态，Linux 空桩 |
| `node_modules/windows-quiet-hours/{bin/…/windows-quiet-hours.node, build/Release/quiethours.node}` | 7,472 | `80d4574668a37482` | `_init` `_fini` | Windows 免打扰时间，Linux 空桩 |

这三个包在 Linux 上**没有 napi_register_module_v1**（除 macos 那个有，但内部同样无事件实现），属编译期保留的跨平台桩，不是运行时行为面。

### 2.3 构建期探测产物（asar 内，4 个，非运行时）

`node_modules/koffi/build/koffi/linux_x64/v16.20.2_native/RelWithDebInfo/CMakeFiles/3.17.5/` 下四个 **ELF64 EXEC**（不是 DYN）：`CMakeDetermineCompilerABI_C.bin` 8,264 B `d8cf3c1cdb1f844c`、`CMakeDetermineCompilerABI_CXX.bin` 8,280 B `32968ca9d6d978c2`、`CompilerIdC/a.out` 8,432 B `96e94e6031fd6c55`、`CompilerIdCXX/a.out` 8,440 B `34424bbd2adff32b`。这些是 CMake 编译期探测编译器 ABI 与时生成的可执行文件，与运行时无关——先前把它们算进「11 个原生」的说法**已在本卡更正为「11 个 ELF = 4 个运行时插件 + 3 个平台桩（unpacked 另算）+ 4 个构建探测物」**。

---

## 3. `uiohook_napi.node`（62,664 B）——唯一带完整键盘钩子能力的模块

### 3.1 声明为直接依赖

`app.asar` 内根 `package.json`（2742 B，`{off:1961305, size:2742}`，紧接一段混淆 JS）的依赖块逐字含：

```json
"auto-launch": "^5.0.6",
"uiohook-napi": "1.5.4",
"@baiducloud/sdk": "1.0.7",
"uuid": "10.0.0"
```

即 **`uiohook-napi@1.5.4` 是百度网盘 8.7.0 的顶层直接依赖**，不是别的包拖进来的传递依赖。根 `package.json` 的 `dependencies` 段还逐字含 `@baidu/electron-panel-window: ^1.0.5`、`@baidu/pc-electron-native-util: ^1.0.3`、`koffi: ^2.11.0`、`electron-notification-state: ^1.0.4`。

### 3.2 全二进制分析（REA `analyze`）

- evidence_id `ev_959bee8db3d0b1da57f14996a589e64003c6f9ae6f89defd12f3abce03c5df26`
- provider `rea-workflow` → upstream `ghidra 12.1.3`；subject `format=elf` / `architecture=x86_64`
- **segments 30、procedures 392、strings 584**

### 3.3 函数级反编译（16 份证据，每份一个 evidence_id）

| 函数 | 地址 | 基本块 | 汇编行 | evidence_id |
|---|---|---|---|---|
| `AddonStart` | `0x103a80` | 41 | 180 | `ev_bacba55c…` |
| `AddonStop` | `0x103de0` | 12 | 60 | `ev_fd62b8c1…` |
| `AddonKeyTap` | `0x103790` | 10 | 61 | `ev_9fb8b5a4…` |
| `AddonCleanUp` | `0x103770` | 3 | 5 | `ev_524266007…` |
| `dispatch_proc` | `0x1039c0` | 8 | 51 | `ev_b7ec48af…` |
| **`uiohook_to_js_event`** | `0x103ed0` | 36 | 456 | `ev_61a3ed35…` |

### 3.4 `uiohook_to_js_event` 暴露给 JS 的字段全集（二进制层证据）

36 个基本块 / 456 行汇编 / 3,663,265 B 证据体，callees = `napi_create_object` `napi_define_properties` `napi_create_uint32` `napi_create_int32` `napi_create_double` `napi_get_boolean` `napi_fatal_error`，**17 个 unique 字符串**：

- 修饰键 4 个：`altKey` `ctrlKey` `metaKey` `shiftKey`
- 键盘 1 个：`keycode`
- 鼠标 5 个：`button` `clicks` `amount` `direction` `rotation`
- 其余 7 个为 N-API 函数名与自身名

含义：这个钩子把**全局**键盘（含四个修饰键状态 + 硬件 keycode）与鼠标（键、点击次数、滚轮量/方向/旋转）事件全部暴露给 JS 侧。源码层只能看到 `EventType` 枚举（`EVENT_KEY_PRESSED=4` / `KEY_RELEASED=5` / `MOUSE_CLICKED=6` / `PRESSED=7` / `RELEASED=8` / `MOVED=9` / `WHEEL=11`），字段全集只有反编译能给出。

### 3.5 `dispatch_proc` 把事件类型 10 改写成 9（源码层不可见的行为）

```c
void dispatch_proc(int *param_1)
{
  lVar5 = threadsafe_fn;
  if (threadsafe_fn != 0) {
    __ptr = malloc(0x28);
    ... 复制 5 个 8 字节槽 ...
    iVar6 = *param_1;
    if (iVar6 == 10) {
      *(undefined4 *)__ptr = 9;      /* 事件类型 10 → 9 */
    }
    iVar6 = napi_call_threadsafe_function(lVar5,__ptr,0);
    if (iVar6 == 0x10) { threadsafe_fn = 0; free(__ptr); return; }
    if (iVar6 != 0) napi_fatal_error("dispatch_proc",0xffffffffffffffff,"napi_call_threadsafe_function");
  }
}
```

JS 侧 `EventType` 枚举里**没有 10**（有 9 = `EVENT_MOUSE_MOVED`、11 = `EVENT_MOUSE_WHEEL`）。即：上游 libuiohook 的「鼠标拖动（drag）」事件在进入 JS 前被就地改写成「鼠标移动」。JS 侧的 `mousemove` 监听器因此**同时收到移动与拖动**，源码层读不出来。

### 3.6 `AddonStart` 的错误码表（29 条错误字符串，逐条落盘）

`AddonStart`（41 块 / 180 行）的调用链：`is_worker_running` 门 → `napi_get_cb_info` → `napi_create_string_utf8("UIOHOOK_NAPI")` → `napi_create_threadsafe_function(..., tsfn_to_js_proxy, &threadsafe_fn)` → `uiohook_worker_start(dispatch_proc)`。启动失败时按返回码分派 `napi_throw_error(code, message)`：

| 返回码 | code | message |
|---|---|---|
| 默认 | `UIOHOOK_FAILURE` | An unknown hook error occurred. |
| 2 | `UIOHOOK_ERROR_OUT_OF_MEMORY` | Failed to allocate memory. |
| 0x10 | `UIOHOOK_ERROR_THREAD_CREATE` | Failed to create worker thread. |
| 0x20 | `UIOHOOK_ERROR_X_OPEN_DISPLAY` | Failed to open X11 display. |
| 0x21 | `UIOHOOK_ERROR_X_RECORD_NOT_FOUND` | Unable to locate XRecord extension. |
| 0x22 | `UIOHOOK_ERROR_X_RECORD_ALLOC_RANGE` | Unable to allocate XRecord range. |
| 0x23 | `UIOHOOK_ERROR_X_RECORD_CREATE_CONTEXT` | Unable to allocate XRecord context. |
| 0x24 | `UIOHOOK_ERROR_X_RECORD_ENABLE_CONTEXT` | Failed to enable XRecord context. |
| 0x30 | `UIOHOOK_ERROR_SET_WINDOWS_HOOK_EX` | Failed to register low level windows hook. |
| 0x40 | `UIOHOOK_ERROR_AXAPI_DISABLED` | Failed to enable access for assistive devices. |
| 0x41 | `UIOHOOK_ERROR_CREATE_EVENT_PORT` | Failed to create apple event port. |
| 0x42 | `UIOHOOK_ERROR_CREATE_RUN_LOOP_SOURCE` | Failed to create apple run loop source. |
| 0x43 | `UIOHOOK_ERROR_GET_RUNLOOP` | Failed to acquire apple run loop. |

另有 `UIOHOOK_ERROR_CREATE_OBSERVER` / "Failed to create apple run loop observer."（字符串在建表里，但分派表本次反编译未命中对应 case）与 `AddonStop` 独有的一条 `UIOHOOK_ERROR_X_RECORD_GET_CONTEXT` / "Failed to get XRecord context."。**XRecord 是 X11 的全局输入记录扩展**——这条错误串本身就是「钩的是整个显示服务器的输入流」的直接证据。

`AddonCleanUp` 只有 3 个基本块：`if (is_worker_running == 0) return; uiohook_worker_stop();`——**它不重置 `is_worker_running` 标志**，`AddonStart` 靠该标志做幂等，`AddonStop` 走 `napi_release_threadsafe_function` + `uiohook_worker_stop`。二者路径不同（CleanUp 供进程退出用，Stop 供 JS 主动停用）。

### 3.7 JS 侧的调用者与启停闸（2026-11-10 补，含一处更正）

**更正**：本卡原稿判断「全 asar 搜 `uiohook-napi` 只有 2 处（根 package.json + 模块自身 package.json），`uIOhook` 在 `node_modules` 外 0 命中 ⇒ JS 侧无直接 require 调用点」。**这个判断只对 `app.asar` 成立**——`app.asar` 是资源包，主入口在 **`core.asar`**（93,875,094 B）。在 `core.asar` 里霍尔 10+ 处命中，完整行为链如下（offset = `grep -aob`）：

| offset | 内容 |
|---|---|
| `78833954` | webpack 模块体 `function(e){e.exports=require("uiohook-napi")}` ← **直接 require 存在** |
| `79242447` | `package.json` 的 `files` 白名单逐字含 `"node_modules/uiohook-napi/build/Release/uiohook_napi.node"`，排除 `src/`、`libuiohook/`、`prebuilds/`、`build/` 其余部分 |
| `79312497`–`79316000` | 长按监听类（`startFlag=false / interval=250 / longPressTimer`） |
| `79314484` | `readFiles()`：`o.clipboard.read("text/plain").split("\r\n")…` |
| `79314940` | **`simulateCopy()`**：非 darwin 分支 = `uIOhook.keyTap(UiohookKey.C, [UiohookKey.Ctrl])` |
| `79741794` | `.on("longPress", …)` 消费方（埋点 `op=dtuPanelLongPress`） |
| `79743310` | `He()`：`clipboard.clear()` → `Se.simulateCopy()` → 500 ms 后 `readFiles()` |
| `79745740` | `ipcMain.on(L.OPEN_DESKTOP_UPLOAD, … Se.start(Re))` ← **钩子的启停闸** |

监听类要点：`onKeyDown` = `"darwin"!==process.platform && startFlag && 2===e.keycode && !0===e.ctrlKey` → `setTimeout(100)` 后 `emit("longPress", x, y, "")`（`2` 在码表里是数字键 `1`，即 Ctrl+1）；`onMouseDown` 非 darwin 用 `3===e.button`（右键）配 250 ms 定时器；`app.on("will-quit"/"before-quit")` 均调 `this.startFlag && this.stop()`；`stop()` 走 `removeAllListeners` + `uiohook.stop()` + 100 ms 后 log `uiohook resources fully released`。

→ 由此得一条**可引用的完整行为链**（每一环都有落盘证据，详见动态卡 §4.3）：右键长按 ≥250 ms（或 Ctrl+1）→ 钩子投递事件 → JS `emit("longPress")` → `clipboard.clear()` → `simulateCopy()` 合成 Ctrl+C（`send_event=1`，动态卡 §3.4 实测）→ 500 ms 后读剪贴板 → 面板显示/上传路径。这也解释了为什么真实客户端冷启动时 `/proc/*/maps` 里没有该 `.node`：**钩子按需启动，不是启动即加载**（动态卡 §5）。

---

## 4. `electron-panel-window.node`（14,040 B）——强制激活窗口

- 全二进制：evidence_id `ev_08486db902ea1da3…`，**procedures 83 / segments 30 / strings 130**
- 导出 6 个符号：`electron_panel::MakeWindow` `MakePanel` `MakeKeyWindow` `MakeAlwaysOnTop(_XDisplay*, ulong, ulong)` `Init` + `_init`/`_fini`
- JS 包装 `node_modules/@baidu/electron-panel-window/index.js`（895 B）逐字把 `window.getNativeWindowHandle().readUInt32LE(0)`（X11 Window id）传进去

`MakeKeyWindow`（8 块 / 86 行，evidence `ev_7234bab63ef93666…`）反编译要点——**用 X11 客户端消息强制把窗口设为活跃窗口**：

```c
dVar3 = v8::Number::Value();          /* JS 传来的 X11 window id */
lVar1 = XOpenDisplay(0);
... XSetInputFocus(display, win, RevertToParent=1, CurrentTime=0) ...
uStack_c0 = XInternAtom(lVar1, "_NET_ACTIVE_WINDOW", 0);
local_b8 = 0x20;        /* ClientMessage format = 32 */
local_b0 = 1;           /* source indication = 1 (应用发起) */
local_e8[0] = 0x21;     /* ClientMessage */
local_d0 = lVar1; local_c8 = uVar2;   /* display, window */
XSendEvent(lVar1, root_window, 0, 0x180000 /* SubstructureRedirectMask|SubstructureNotifyMask */, local_e8);
XFlush(lVar1); XCloseDisplay(lVar1);
fflush(stdout);
```

即：向根窗口发一条 `_NET_ACTIVE_WINDOW` 客户端消息（source=1/应用），绕过常规焦点策略把自身提到前台。`MakePanel`（6 块 / 33 行）只做 `XOpenDisplay` 探测后返回 `undefined`；`MakeWindow`（1 块 / 5 行）只写返回值槽位、无 X 调用。

---

## 5. `pc-electron-native-util.node`（89,744 B）——两个导出，参数校验严格

- 全二进制：evidence_id `ev_048912fe08e5d729…`，**procedures 253 / segments 31 / strings 334**
- 导出 `BetterCompare`（41 块 / 264 行，`ev_0f5da7a6778…`）、`SortByKey`（80 块 / 556 行，`ev_85c29b6ba31…`）、`native::better_str_compare`（1 块 / 3 行，`ev_c1e93a867df…` 内部静态函数，只调 `strverscmp`）、`Init`（37 块 / 212 行，`ev_243fb831ac7…`，注册前两者到 exports）

`BetterCompare` 的 3 条错误字符串（参数校验，逐字）：`function needs 2 arguments!` / `1st argument should be a string!` / `2nd argument should be a string!`；底层 `native::better_str_compare` 就是 `strverscmp(a, b)`——即它做的是**自然排序（natural sort）**，不是字典序。

`SortByKey` 的 7 条错误字符串：`function needs 3 arguments!` / `key should be a string` / `2nd argument should be a string!` / `1st argument should be an array!` / `3rd argument should be a boolean!` / `1st argument should be an array of object` / `1st argument should be an array of object with key`。callees 里有 `napi_is_array` `napi_get_element` `napi_has_property` `std::vector<Napi::Object>::_M_realloc_insert`——它把对象数组按指定 key 排序。

### 5.1 与 JS 包装的对照（一处值得记的不一致）

`node_modules/@baidu/pc-electron-native-util/index.js`（97 B）逐字：

```js
var addon = require('bindings')('native-util.node')
exports.BetterCompare = addon.BetterCompare;
```

**只导出 `BetterCompare`，不导出 `SortByKey`**——但二进制里 `Init` 明确把两者都挂到了 exports（`strings: ['BetterCompare', 'SortByKey']`）。所以 `SortByKey` 在包内是「已编译、已注册、但未从入口导出」的能力。同理 `electron-panel-window` 的 `MakeAlwaysOnTop` 存在于符号表但 JS 包装只导出了 `makeKeyWindow` / `makePanel` / `makeWindow`（无 alwaysOnTop）。

---

## 6. `koffi.node`（5,944,784 B）——FFI 框架，与安全面无关但值得记录

- 全二进制：evidence_id `ev_864ccaab222532b6…`，**procedures 9,183 / segments 39 / strings 18,856**
- 8,249 条动态符号：`ForwardCall{DD,DG,F,GD,GG,XDD,XDG,XF,XGD,XGG}`（按 ABI 分类的调用转发器）、`Trampoline0` … `Trampoline1000+`、`SwitchAndRelay`、`napi_register_module_v1`
- 含义：`koffi` 让 JS 直接调用任意 C ABI 函数。它本身不是漏洞，但它把「JS 侧能做什么」的上界从 Node API 扩展到**整个进程可调用的原生符号**。凡是引用「百度网盘 JS 沙箱边界」的结论，都必须把这个模块算进去。

---

## 7. 复现命令（逐条可重算）

环境（两条都必需，缺任一则分析报 `provider_unavailable`）：

```bash
cd <HOME>/rea-work-20261108
export GHIDRA_INSTALL_DIR=$PWD/work/engines/ghidra-dist/ghidra_12.1.3_PUBLIC
export JAVA_HOME=$PWD/work/engines/jdk      # 系统 java 是 JRE(runtime only)，REA 要 full JDK
```

提取与普查：

```bash
python3 reports/extract_native_binaries.py     # → work/natives/native_binaries.json + work/natives/<name>
python3 reports/scan_all_natives.py            # → work/natives/baidunetdisk_all_natives.json（magic 判定，不靠扩展名）
```

全二进制分析：

```bash
npx -y rea-agents@6.4.0 analyze work/natives/<native> --format json > work/natives/rea_analyze_<short>.json
```

函数级（同名函数必须传精确地址，例如 `uiohook_to_js_event` 有 `0x102ef0` 与 `0x103ed0` 两份，按名字调用会返回 `invalid_value` 歧义错误）：

```bash
bash reports/run_rea_native_functions.sh work/natives/<native> <proc|0xADDR> [<proc|0xADDR> ...]
# → work/natives/functions/<basename>__<proc>.json + work/natives/functions_index.json
```

符号与字符串（不经 REA 的独立校验）：

```bash
nm -D --defined-only work/natives/<native>.node | awk '$2=="T"{print $3}'
strings -a work/natives/uiohook_napi.node | grep -E '^UIOHOOK_|^Failed to|^Unable to'
```

根 `package.json` 与 JS 包装的字节级读取（ASAR 头 `json_len` 在 offset 12，`base = 16 + json_len` 且**按 4 字节对齐**）：

```bash
python3 reports/compare_asar_trees.py --help   # read_asar() 是共用的安全解析器，含 base 对齐自校验
```

---

## 8. 边界与限制（不得越过）

1. **反编译 ≠ 源码**。所有 pseudocode 是 Ghidra 表示，`undefined8` / `local_e8[0] = 0x21` 这类是反编译器产物；结论只到「这个函数做了这些 X11 / N-API 调用」，不到「百度的意图是什么」。
2. **X11 路径只在 X11 下成立**。`uiohook` 的 XRecord 分支、`electron-panel-window` 的 `XSendEvent` 都是 Linux/X11 实现；Windows/macOS 走另外的编译分支（`SET_WINDOWS_HOOK_EX` / AXAPI 错误码存在但本次没分析对应二进制）。
3. ~~**未做动态验证**。~~ **2026-11-10 已补：见 `reports/2026-11-11-uiohook-dynamic-observation.md`（265 行，SHA-256 `3895c948281f641e92b0bfd84e48fc10f2426c5494541b937191ed7459003b14`）。** 那张卡实测了两件事：① 钩子真的收事件（XTEST 注入与捕获 1:1，11 条纯净样本），且事件类型 `10` 全程 0 次、拖动全报 `9` ⇒ `dispatch_proc` 的「10→9 就地改写」运行时成立；② `keyTap` 能向焦点窗口投递 `send_event=1` 的合成 KeyPress/KeyRelease（复刻 `simulateCopy()` 的 Ctrl+C：keycode 37/54/54/37、`state=4`）。
   **2026-11-11 更正第三点**：原记「真实客户端冷启动 120 s / 75 s 两批，8 个进程 maps 里 `uiohook` 与任何 `.node` 都是 0 行 ⇒ 钩子未加载」——**判据错误**，Electron 把 asar 内 `.node` 解包为随机名临时文件，按路径名搜必然零命中。改用 `/proc/<pid>/map_files/<addr>` 字节哈希比对后：**模块冷启动即加载**（A/B 两组均命中 `uiohook_napi.node` 62,664 B `77ea9366…b7145`），**只有钩子线程按需启动**（`hook_thread_proc` 仅 trigger 组出现）。完整实验见 `reports/2026-11-11-open-desktop-upload-loop.md`。
   **同时撤回本卡原稿的一条推断**：原写「反编译函数集里 grep 不到 `helper_disp =` 赋值 ⇒ 恒为 0 ⇒ keyTap 是 no-op」。该推断**错**——运行时焦点窗口确实收到了事件，说明 `helper_disp` 非空；赋值在本次未反编译的函数里。撤回后的正确表述见动态卡 §3.5。
   仍不能说「实测到键盘事件外泄」：动态卡证明的是**钩子收得到系统输入**（本地鼠标/键盘 1:1），不是**事件被发往某个远端**；后者需要网络层关联，本卡与动态卡都没做。
4. **`private` 标记与死代码**。`SortByKey` 已注册未导出、`MakeAlwaysOnTop` 有符号无导出——这两个是「编译进去了但入口不给」，不能读成「运行时一定调用」或「一定不调用」。
5. **`graph` 类证据不含原生调用边**。REA 的 JavaScript application graph 把 `uiohook` 记成 `native-addon` 节点（`native_addon_bindings: 1` / `resolved_native_addon_bindings: 1`），但**不展开到符号级调用图**；本卡的原生结论全部来自 `analyze` / `function` 两条独立路径，不是从 JS 图推的。
6. Ghidra 侧固定 limitation（每条函数证据里都带）：`Unresolved computed or indirect flows without target addresses are not represented as reference edges.`；thunk/external 分类是 FunctionManager 观测，不是源码事实。

---

## 9. 与既有结论的关系

- 本卡**不改** Freebuff / WorkBuddy 的任何既有数字与结论。
- 它补的是「JS 层看不见的行为」这一维度：此前五个目标里只有 Freebuff 的 ripgrep 是原生二进制（且无自研逻辑），所以「原生行为」在跨案例对照里一直是空列。现在这一列有 BaiduNetdisk 的 17 个 ELF / 11 个唯一哈希 / 6 个已反编译函数族。
- **BaiduNetdisk 的全量 JS 分析已于同一时段成功完成**（`work/electron/BaiduNetdisk.evidence.json`，1,115,993,105 B，rc=0，此前 1800 s timeout 的 partial 已被替换），其 headline 数字见 `reports/2026-11-09-cross-case-comparison.md` 与 `reports/TRACE_INDEX.md`。本卡的二进制清单与那份 JS 证据是同一 artifact 的两个视角。
