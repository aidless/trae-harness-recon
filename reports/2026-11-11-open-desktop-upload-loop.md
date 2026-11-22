# 百度网盘 8.7.0：`OPEN_DESKTOP_UPLOAD` 真实加载闭环（运行时实证）

- 记录日期：2026-11-11
- 目标：`/opt/baidunetdisk/baidunetdisk`（163,362,048 B，Electron 22.3.27 / Chrome 108.0.5359.215）
- 环境：Xvfb `:99`（1920×1080×24，RECORD / XInputExtension / XTEST 齐全）；隔离 `HOME`/`XDG_*`/`--user-data-dir`；`--no-sandbox --disable-gpu --disable-gpu-sandbox --disable-dev-shm-usage --remote-debugging-port=9229`
- 本文回答一个问题：**`uiohook-napi` 到底什么时候把原生代码带进进程、钩子什么时候真的启动**。

## 1. 两条被撤回的旧结论

| 旧结论 | 出处 | 撤回原因 |
|---|---|---|
| 「真实客户端冷启动 120 s / 75 s，8 个进程 `/proc/<pid>/maps` 里 `uiohook` 与任何 `.node` 都是 0 行 ⇒ 钩子未加载」 | `reports/2026-11-11-uiohook-dynamic-observation.md` §5 | **仪器错误**：判据是「maps 路径里含 `uiohook` 字样」。Electron 会把 asar 内的 `.node` 解包成随机名临时文件（实测 `/data2/tmp/.org.chromium.Chromium.PlVgmi`），路径里根本不含该字样。按路径名搜索零命中 ≠ 未加载 |
| 「`grep -c "\.node" /proc/<pid>/maps` = 0 ⇒ 无原生模块」 | 同上 | 同一错误。asar 内原生模块走 Electron 的临时解包，不是按原名映射 |

## 2. 正确的判据：按**字节身份**比对，不按路径名

原生模块被解包成随机名后，唯一可靠的身份是**内容哈希**。做法：把 `/proc/<pid>/map_files/<addr>`（可以读 `(deleted)` 的映射）直接读字节算 SHA-256，与 `work/natives/native_binaries.json` 里的已提取哈希比对。

脚本：`work/natives/dynamic/ab_hash_load.sh`（内含 Python 内联扫描器）。四个已知原生哈希来自 `work/natives/native_binaries.json` 的 `natives[].sha256`。

## 3. A/B 实测结果（决定性）

对照组 = 启动后**不发** IPC；实验组 = 启动后经 CDP 在 renderer 执行 `require('electron').ipcRenderer.send('openDesktop', 300, true)`。

| 观测点 | control（不触发） | trigger（发 openDesktop） |
|---|---|---|
| 启动后 4 s，临时映射命中已知原生 | **3 个**：`uiohook_napi.node`(62,664 B) / `NativeExtension.node`(14,040 B) / `koffi.node`(5,944,784 B) | 同左，**3 个** |
| `app.log` 中 `hook_thread_proc` 行数 | **0** | **1** |
| 关停后 `pre-stopping uiohook` / `fully released` | 0 / 0 | **1 / 1** |

trigger 组逐行证据（`work/natives/dynamic/e2e_hash/pre.json`、`post.json`）：

```
r-xp  size=62664    sha256=77ea9366c9da10d4d7872529bb36ca50c7ade66ed84ef08499b3a04bb7cb1145
      match=node_modules/uiohook-napi/build/Release/uiohook_napi.node
      path=/data2/tmp/.org.chromium.Chromium.PlVgmi
r-xp  size=14040    sha256=d2cbd3ba265eb10ed00bd9e9367c137eb0532d207ca28ce5e449317a96b1360f
      match=node_modules/@baidu/electron-panel-window/build/Release/NativeExtension.node
r-xp  size=5944784  sha256=89023ea4dc3e8fd28999703cbf79444c766046508d3fc7c089c989864dec49af
      match=node_modules/koffi/build/koffi/linux_x64/v16.20.2_native/RelWithDebInfo/Output/koffi.node
```

## 4. 由此得出的机制结论（三层，可分别引用）

1. **加载层（启动即加载）**：`uiohook_napi.node` 在**客户端冷启动时**就已被 dlopen 进主进程（control 组同样命中）。对应 `core.asar` 内的 webpack 模块体 `e.exports = require("uiohook-napi")`（off 78833954）——JS 侧 `require` 在启动阶段执行，N-API 模块被解包+映射。
2. **启动层（按需启动钩子）**：`AddonStart`（原生 `uiohook_worker_start`）**不**在启动时执行。只有渲染层发出 `openDesktop` → 主进程 `ipcMain.on(L.OPEN_DESKTOP_UPLOAD)` 命中 → `Se.start()` → `uIOhook.start()` → 原生钩子线程起来。控制面证据就是 `hook_thread_proc … Could not set thread priority 49` 这一行**只出现在 trigger 组**。
3. **关停层**：trigger 组关停时出现 `App before quit, pre-stopping uiohook` + `uiohook resources fully released`（对应 `app.on('before-quit')` 与 `stop()` 里 `setTimeout(…,100)` 的那条日志）。control 组两条都没有，说明 `startFlag` 从未置真，`stop()` 直接 return。

> 口径提醒：第 1 条只证明**模块被加载**，不证明钩子在工作。要证明「能收键鼠事件」需另做注入实验（已有：`capture2.json` 的 XTEST 1:1 对应）。第 2 条才证明「钩子真的 start 了」。两条**不可互相替代**。

## 5. IPC 频道名的静态闭合（本轮一并解出）

`core.asar` 里 `OPEN_DESKTOP_UPLOAD` 的真实字符串是三处同名常量之一，逐字为 **`"openDesktop"`**：

```
off 78614860: const je="desktopClickEvent",Ke="desktopWinShow",He="openDesktop",Ge="closeDesktop",Ve="restartDesktop"
off 78760702: Mn="desktopClickEvent",Un="desktopWinShow",Wn="openDesktop",Bn="closeDesktop",Fn="restartDesktop"
off 88582424: const Ae="desktopClickEvent",Ne="desktopWinShow",me="openDesktop",Ie="closeDesktop",De="restartDesktop"
```

对应导出声明 `t.d(n,"OPEN_DESKTOP_UPLOAD",(function(){return He / Wn / me}))`，主进程处理器在 off 79745483（`ipcMain.on(L.OPEN_DESKTOP_UPLOAD, (e, n=300, t) => … Se.start(Re))`）。本轮之前把它留作「未解出」，现已闭合，并已用 CDP 实测该字符串确实触发钩子启动。

## 6. 网络面（第二个深挖项）：A/B 对照，无新增可疑外传

`tcpdump` 在本机**无权限**（`socket: Operation not permitted`，缺 CAP_NET_RAW），`strace -p` 也被 `ptrace(PTRACE_SEIZE)` 拒绝（`Operation not permitted`，ptrace_scope 限制）。改用 `ss -tnp` 轮询 + A/B 差分。

| 组 | 窗口内新增远端端点 | 说明 |
|---|---|---|
| trigger（发 openDesktop） | 6 个：`110.242.69.202:443`、`110.242.69.43:443`、`113.200.2.156:80`、`121.228.183.215:443`、两条 IPv6 `2408:…:443` | 均为百度自有网段（`110.242.*`/`113.200.*`/`2408:871a:*` 属联通/百度 CDN） |
| control（不触发） | 3 个：`110.242.69.202:443`、`110.242.69.43:443`、`113.200.2.156:80` | 同样出现在 trigger 组里 ⇒ 属**周期性心跳/埋点**，不是触发钩子引起 |

**结论（限定表述）**：在本窗口内**未观测到**「启动钩子 ⇒ 新增外部数据外传」。trigger 组相对 control 多出的 3 个端点（`121.228.183.215:443` 与两条 IPv6）出现时机与 UI 面板渲染/埋点一致，且没有证据表明承载了键鼠或剪贴板内容（TLS 无法解析，无 payload 关联）。因此只能写「未观测到」，**不能**写「无外传」或「已证实外传」。

## 7. 复算命令

```bash
cd ~/rea-work-20261108
# A/B 决定性对照（约 2 分钟，自动清理进程）
bash work/natives/dynamic/ab_hash_load.sh
# 网络差分（约 2 分钟）
bash work/natives/dynamic/net_ab.sh
# 单次人工核对：启动后列出所有临时映射的字节身份
python3 - <<'PY'
import json,os,hashlib
known={n['sha256']:os.path.basename(n['path']) for n in json.load(open('work/natives/native_binaries.json'))['natives'] if n.get('sha256')}
pid=input('pid: ').strip()
for l in open(f'/proc/{pid}/maps'):
    f=l.split()
    if len(f)<6: continue
    p=f[-1]
    if '/.org.chromium' in p or '.node' in p:
        try:
            h=hashlib.sha256(open(f'/proc/{pid}/map_files/{f[0]}','rb').read()).hexdigest()
            print(f[1], known.get(h,'(unknown)'), p)
        except OSError: pass
PY
```

## 8. 边界与限制

1. **判据换了三次才正确**：路径名搜索（错）→ 全局 `grep uiohook`（错）→ `map_files` 字节哈希（对）。这条教训已入库（`m-6c689313`）。
2. `hook_thread_proc … Could not set thread priority 49` 是**良性的**（uiohook 试图把钩子线程提到实时优先级，被容器/权限拒绝后降级继续跑），不是失败信号。
3. 网络差分只能到「端点集合」，TLS 内容不可见（无 CA 注入）。要证 payload 需另做 MITM/证书注入实验，本轮未做。
4. `:99` 是 Xvfb，与用户真实桌面 `:0` 隔离；`--no-sandbox` 是实验必需（否则 `setuid_sandbox_host.cc(157)` FATAL），与正式安装的启动参数不同，可能影响行为（例如 GPU 路径）。
5. 所有实验进程在脚本末尾被显式清理；本轮结束后系统内无 `baidunetdisk` 残留进程。
