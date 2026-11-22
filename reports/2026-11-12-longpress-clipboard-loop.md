# 百度网盘 8.7.0：长按剪贴板链（`longPress → He() → 面板`）运行时闭环 + 网络面明文观测

- 记录日期：2026-11-12（America/Los_Angeles）
- 目标二进制：`/opt/baidunetdisk/baidunetdisk` **163,362,048 B**，SHA-256 `088c58f4a58d5f0743336c624dd1590e6a3fed4c9da308015d0cce58f3648647`
- 载荷容器：`/opt/baidunetdisk/resources/core.asar` **93,875,094 B**，SHA-256 `ec9806dbfd0c714e9b90ab4fe9c05fa533e85d346dde520dce711783c68ac912`（Electron 22.3.27 / Chrome 108.0.5359.215）
- 环境：Xvfb `:99`（1920×1080×24；RECORD / XInputExtension / XTEST 齐全，**无窗口管理器**）；隔离 `HOME=/tmp/bnd-clip/home` + `--user-data-dir=/tmp/bnd-clip/ud*` + CDP `9232`；启动参数 `--no-sandbox --disable-gpu --disable-gpu-sandbox --disable-dev-shm-usage --remote-debugging-port=<p>`
- 本文回答两个问题：
  1. **`simulateCopy()` / `longPress` 这条「按下 Ctrl+数字 → 复制当前选中 → 读剪贴板 → 弹上传面板」的链，到底能不能在真实进程里跑通？闸门在哪？**
  2. **网络面从「只能看 IP:port」升级到什么程度？**（明文 Host、明文请求行、POST body）

---

## 1. 静态链（`core.asar` 逐字，均按字节偏移引用）

| 符号 | 偏移 | 逐字要点 |
|---|---|---|
| `We=(e=!1)=>`（`readFiles` 包装） | `79739654` | `const n=Se.readFiles(); if(0<n.length) return n.map((e,t)=>{const i=decodeURIComponent(e).replace("file://",""); try{const e=se.a.lstatSync(i), r={type:e.isFile()?"files":e.isDirectory()?"directory":"other",content:i,name:…basename(i)||i}; return 0===t&&(r.reduction=()=>{Se.writeFiles(n)}),r}catch(e){return {}}` —— **`lstatSync` 失败的条目直接落空** |
| `He=()=>` | `79743234` | `let e=We(!0); De.old=e; return new Promise(n=>{P.clipboard.clear(), Se.simulateCopy(), clearTimeout(Ue), Ue=setTimeout(()=>{De.new=We(), 0<De.new.length?Ie.webContents.send(L.DESKTOP_RENDERER_DATA_SELECT):be.a.stat(\`op=dtuPanelSelectEmty@#type=${Le}@#count=$1\`), …},500)})` |
| `Se.on("longPress",…)` | `79741792` | 首句 `Ie.hide()`；**闸门 `i&&i.isFocused()\|\|` 在 `79741862`**：`const i=P.app.mainBrowserwindow; i&&i.isFocused()\|\|(Le=t, …, He(), Be({x:e,y:n}, …))` ⇒ **主窗口持焦时整条链被静默跳过** |
| `onKeyDown(e){` | `79313299` | `"darwin"!==process.platform&&this.startFlag&&2===e.keycode&&!0===e.ctrlKey&&setTimeout(()=>{…this.emit("longPress",e.x,e.y,"")},100)` |
| `onMouseDown`（非 darwin 分支） | 同上类内 | 判 `3===e.button`，延迟 `this.interval`（`250`） |
| `readFiles(){` | `79314484` | `return o.clipboard.read("text/plain").split("\r\n").filter(e=>e).map(e=>JSON.parse(\`"${e}"\`))` —— **只按 CRLF 切** |
| `writeFiles(e){` | `79314659` | 非 win32/darwin：逐字符 `>127` → `\\uXXXX`，`join("\r\n")` 后 `clipboard.write({"text/plain":n})` |
| `simulateCopy(){` | `79314940` | `"darwin"===process.platform?(keyTap(Escape), keyTap(C,[Meta])):uIOhook.keyTap(C,[Ctrl])` |
| `checkAccessibility(e=0){` | `79315129` | `return"darwin"!==process.platform\|\|…isTrustedAccessibilityClient(0!==e)` ⇒ Linux 恒真，无障碍闸不拦 |
| IPC 频道常量三处同名块 | 块首 `78614813` / `78760655` / `88582377`；`"openDesktop"` 字面量分别在 `78614856` / `78760698` / `88582420` | `He="openDesktop"` / `Ge="closeDesktop"` / `Ve="restartDesktop"` / `$e=Ye="desktopOpenClient"` … `an="desktopRendererDataSelect"`（`78615258`） |

面板渲染侧（用户可见文案，`"剪贴板中的"` 字面量在 off `6483241`）：`t._v("剪贴板中的"+t._s(t.clipboardList.length)+"个文件")`；多文件时另加 `t._v("等"+t._s(t.clipboardList.length)+"个文件")`。⇒ **面板文案本身就是可判读的观测点**，不必依赖自建 IPC 监听。

---

## 2. 四条被撤回的仪器结论（本段最关键的部分）

| 曾写过 | 撤回原因（实测） |
|---|---|
| 「`:99` 无 WM ⇒ `XSetInputFocus` 不生效 ⇒ XTEST 键盘到不了 Chromium」 | **把 `BadMatch` 误读成「机制不存在」**。`0x800002` 可设焦（`x_focus=0x800002 revert=1`）；抛 `BadMatch` 的 `0x80000e`/`0xa00001`/`0xa00003` 是 InputOnly 或未映射窗口 |
| 「CDP 挂 keydown 监听，XTEST 注入后捕获 0 条 ⇒ 事件没到 DOM」 | **读错 target**。同一 URL `index.html#/login` 在 `/json` 里有 **2 个 page target**，只有 `hasFocus=true` 的那个活；改用 `[2]` 后 DOM 收到完整链 |
| 「`keyTap` 投递成功但无人响应（no-op）」 | **对照组选错**：`xedit` 在 `:99` 上根本不绑 `Ctrl+C`（真实 XTEST 注入也不改剪贴板），是假阴性。改为渲染进程 `Emulation.setFocusEmulationEnabled` + 造选区后，`keyTap` 的合成 `Ctrl+C` **能进剪贴板** |
| 「第三方窗口声明剪贴板后，Electron 侧读到空串 ⇒ 掩码/加密」 | **协议应答不全**：Chromium 先要 `TARGETS`（须回 **32-bit atom 列表** `UTF8/STRING/TEXT`），且具体 target 的 property type 必须是**被请求的 atom 本身**。两者都补齐后 `readText()` 与 `read('text/plain')` 得同值、`readBuffer` 非空、`availableFormats()=["text/plain"]` |

四处都是同一个病：**仪器没对靶就下「不存在」的结论**。判据换成「同一份内容能被两个独立观测者读到」之后，四次全部翻转。

另外两处 X11 结构事实（写报告时要一起带上）：
- **鼠标按钮编号重映射**：单发实测 `XTEST 1 → uiohook button 1`、`XTEST 2 → button 3`、`XTEST 3 → button 2`。所以 `onMouseDown` 判 `3===e.button` 实际命中 **X 中键（XTEST 2）**。
- **XTest 键盘 → uiohook keycode = X keycode − 8**：XTEST `Ctrl(37)+1(10)` → `{kc:29,ctrl:true}{kc:2,ctrl:true}`；`onKeyDown` 判 `2===e.keycode && e.ctrlKey` 精确命中「Ctrl+数字 1」。

---

## 3. 闸门三条件（判据 = 面板是否出现「剪贴板中的 N 个文件」）

| 条件 | 焦点持有者 | 剪贴板内容 | 结果 |
|---|---|---|---|
| **A** 主窗口持焦 + `Ctrl+1` | app 主窗口 | 标记文本 | **未命中**（`before=MARK_MAIN` → `after=MARK_MAIN`，一个字节没动） |
| **B** 旁路窗口持焦（`dummy_focus.py`）+ `Ctrl+1` | 自建 override-redirect 窗口 | 标记文本 | **`He()` 第一步执行**：`MARK_DUMMY` → `EMPTY`（`clipboard.clear()` 生效） |
| **C** 第三方窗口持焦且持剪贴板 + `Ctrl+1` | `foreign_sel.py` 窗口 | CRLF 两文件 | **面板出现「剪贴板中的2个文件 / a.txt 等2个文件」** |
| 对照 | 旁路窗口持焦 + **无按键** | 标记文本 | 3 s 后仍为原值 ⇒ 排除自然过期 |
| 对照 | 旁路窗口持焦 + **右键（XTEST 3）** | 标记文本 | 不动 ⇒ `onMouseDown` 的 `3===e.button` 不等于 XTEST 3 |

**决定性读数（5 轮，`work/net-probe/longpress_loop_evidence/`）**：`result.jsonl` 5/5 `panel_has_files=1`；`panel_1..5.json` 文本**逐字相同**（SHA-256 `f24bf6295acb2ec7704e41fd500a82ab1271396d48359c891376f6e7a152a855` ×5）：

```
百度网盘快捷上传
上传到：我的网盘
选择保存位置
打开百度网盘
剪贴板中的2个文件
a.txt 等2个文件
```

每轮 `foreign_N.log` 尾部 `SUMMARY copied=True served=9 reclaim=0 focuslost=4 keep_focus=True keypress=[(0,37),(4,10),(0,37),(4,54)]`——`(0,37)`/`(4,10)` 是我们注入的 `Ctrl+1`，`(0,37)`/`(4,54)` 是 `He()` 里 `simulateCopy()` 发出的 `Ctrl+C`，`served=9` 是 Chromium 为取剪贴板发出的 9 次 `SelectionRequest`（含 `TARGETS`）。

---

## 4. 运行时指纹（证明 `He()` 真的跑到了 500 ms 定时器）

`/tmp/bnd-clip/app8.log`（144 行）中同一调用栈出现 6 次（1 次键盘 + 5 轮循环）：

```
at n.default.longPressCallback (/opt/baidunetdisk/resources/core.asar/main.js:1:993049)
at n.default.emit          (…core.asar/main.js:1:648767)
at Timeout._onTimeout      (…core.asar/main.js:1:649461)
at He                      (…core.asar/main.js:1:994303)
at We                      (…core.asar/main.js:1:990784)
at n.default.readFiles     (…core.asar/main.js:1:650642)
```

`hook_thread_proc [101]: Could not set thread priority 49 for thread 0x70E765DFD6C0!` **仅 1 次**（第 32 行）⇒ 钩子在首轮按需启动后持续在跑，与第四轮 A/B「模块启动即加载 / 钩子按需启动」一致。

另一条可当探测器的行为：**用 LF（而非 CRLF）两行载荷**时，`readFiles` 在 `JSON.parse` 抛 `SyntaxError: Bad control character in string literal in JSON at position 21`，栈里同样出现 `longPressCallback` ⇒ 可以拿「坏载荷是否让日志多一条栈」当「链是否被执行」的廉价探针（鼠标长按就是这样定案的）。

---

## 5. 焦点漂移（这条决定了实验必须带 `--keep-focus`）

注入 `Ctrl+1` 后约 `t+0.3s`，X 焦点从 `0x1a00001`（第三方窗口）漂到 `0x80000e`（**app 自己弹出的 dtu 面板窗口**）——因为 `Se.on("longPress")` 首句就是 `Ie.hide()`，随后 `Be()` 会 `Ie.show()`，窗口显隐会带走焦点。

`foreign_sel.py --keep-focus` 每 20 ms 复查 `XGetInputFocus`，漂走即夺回，5 轮均记 `focuslost=4`。**没有这一步，`He()` 发出 `Ctrl+C` 时的焦点已经不在第三方窗口，剪贴板不会被替换，闭环必然失败**（首版正是这么失败的）。

---

## 6. 网络面：从 IP:port 升级到明文请求 + body

三档观测，逐档加信息量：

| 档 | 手段 | 能看见 | 覆盖代价 |
|---|---|---|---|
| 1 | `ss -tnp` A/B 差分（上一轮） | 远端 `IP:port` | 无 |
| 2 | CONNECT 隧道代理 `work/net-probe/tunnel.py`（`:18081`） | **明文 Host**（TLS SNI 之外还含 CONNECT 的 `host:port`） | app 需加 `--proxy-server=`；无需 CA |
| 3 | 现场签发叶证书的 MITM `work/net-probe/mitm2.py`（`:18082`） | **请求行 + 头 + POST body** | app 必须信任 CA，否则只对部分 host 生效 |

**档 2 读数**（`work/net-probe/tunnel_run.log`，39 行 CONNECT，20 s 窗口；12 个端点去重）：

```
11 pan.baidu.com:443      9 passport.baidu.com:443     3 xlab.baidu.com:443
 3 wappass.baidu.com:443  3 nsclick.baidu.com:443     3 nd-static.bdstatic.com:443
 2 staticsns.cdn.bcebos.com:443   1 staticiot.cdn.bcebos.com:443
 1 ppui-static-pc.cdn.bcebos.com:443  1 mbd.baidu.com:443
 1 hercules.cdn.bcebos.com:443    1 b.bdstatic.com:443
```

**全部是百度自有域名，无第三方站点**。这一条把上一轮「只能到 IP 段、无法归属」的上限解决了。

**档 3 读数**（`work/net-probe/mitm_run.log`，61 行；CONNECT 11，解密成功 11）：

```
8  pan.baidu.com:443   2 passport.baidu.com:443   1 example.com:443（curl 自检）
```

明文命中（节选，均为 `cl` 与 `bodyn` 相等 ⇒ body 完整）：

```
POST /api/log/report/contentFe?clienttype=0&channel=chunlei&version=8.7.0&stats=1   cl=949  bodyn=949
POST /api/log/report/contentFe?…                                                   cl=1065 bodyn=1065
POST /api/log/report/contentFe?…                                                   cl=978  bodyn=978
POST /cap/log                                                                      cl=1381 bodyn=1381
GET  /api/analytics?sessionId=…&msgDes=PERFORMANCE%3A%20LCP&moduleName=MacLogin…    cl=0
GET  /rest/2.0/membership/user?clienttype=0&app_id=250528&…
GET  /v2/api/qrcode?sign=…&lp=pc&qrloginfrom=pc…
GET  /ztbox?action=zpblog&v=2.0&appname=wangpan&data=<URL 编码 JSON>
```

**登录页遥测 body 的结构**（949 B，逐字）：

```json
{"data":[{"sessionId":"17944888168130000000000000","type":2,"level":2,
 "msgDes":"PERFORMANCE: LCP","moduleName":"MacLogin",
 "extInfo":{"title":"LCP","type":204,"name":"LCP","value":1819.3,"rating":"good",
   "source":"web-vitals","eventId":"aaf8c48521f540deb1434ee962fdd143","isOffline":false},
 "cuid":"0abf32b93126466da78f2929c5ee7097","uk":0,"timestamp":1794492564010,
 "host":"Linux_Embed","env":"online",
 "userAgent":"Mozilla/5.0 (X11; Linux x86_64) … baidunetdisk/8.7.0 Chrome/108.0.5359.215 Electron/22.3.27 Safari/537.36;netdisk;8.7.0;PC;PC-Linux;7.0.0;UniBaiduYunGuanJia",
 "system":"Linux","browser":"Chrome","browserVersion":"108.0.5359.215",
 "url":"https://pan.baidu.com/disk/maclogin?…","webPath":"/disk/maclogin",
 "webAppId":"10005","webAppVersion":"2026_10_19_14_27_27","networkType":"4g",
 "tid":"bda7ef43ca274ccab43ba9a1b493c176"}]}
```

另两条同端点 body 是 `FPS_JANK_PAGE_VIEW` 与 `FPS: 48, Jank Rate: 0.021`（含 `"triggerType":"keydown"`、`sampleCount:48`、`durationMs:1005`、`jankRate:0.021`、`deviceTier:"high"`）。

**结论（严格限定）**：这一批遥测载荷里**只有性能指标 + 本机环境指纹**（UA / 系统 / 网络类型 / `cuid` / `tid`），**未见剪贴板内容、未见文件路径**。这与本轮的剪贴板闭环是两件事：闭环证明的是「应用会读剪贴板」，遥测证明的是「我们看到的这批上报不带剪贴板内容」。**不能**由后者推「应用从不外传剪贴板」。

**档 3 的上限**：CA 未被 app 信任（`--ignore-certificate-errors` 对 Electron `net::` 栈无效）。`/tmp/bnd-clip/app4.log` 里 `CertVerifyProcBuiltin for <host>` 计 **21** 次，覆盖 12 个 host（`pan.baidu.com` 5 / `passport.baidu.com` 4 / `nsclick.baidu.com` 3 / `b.bdstatic.com`、`hercules.cdn.bcebos.com`、`mbd.baidu.com`、`nd-static.bdstatic.com`、`ppui-static-pc.cdn.bcebos.com`、`staticiot.cdn.bcebos.com`、`staticsns.cdn.bcebos.com`、`wappass.baidu.com`、`xlab.baidu.com` 各 1），错误均为 `No matching issuer found` ⇒ 只有 3 个 host 走通解密。要全量解密得把 CA 装进 app 的证书库或改用 `--ignore-certificate-errors-spki-list` 做 SPKI pin。

---

## 7. 复算命令

```bash
cd ~/rea-work-20261108
export DISPLAY=:99

# 0) 前提：:99 上跑一份隔离实例（不要碰 :0 的用户实例）
cd /tmp/bnd-clip && rm -rf ud9 app9.log && \
  DISPLAY=:99 HOME=/tmp/bnd-clip/home setsid /opt/baidunetdisk/baidunetdisk \
    --no-sandbox --disable-gpu --disable-gpu-sandbox --disable-dev-shm-usage \
    --remote-debugging-port=9232 --user-data-dir=/tmp/bnd-clip/ud9 \
    > /tmp/bnd-clip/app9.log 2>&1 < /dev/null &

# 1) 单轮闭环（面板文本是判据）
node work/net-probe/dtu_reload.js                                   # 重置面板
DISPLAY=:99 python3 -u work/net-probe/foreign_sel.py \
  "$(printf '/tmp/probe_dtu/a.txt\r\n/tmp/probe_dtu/b.txt')" 14 --keep-focus \
  > /tmp/fs.log 2>&1 &
sleep 2
DISPLAY=:99 python3 work/net-probe/xtest_dom.py key 1 10            # Ctrl+1
sleep 2.5
node work/net-probe/dtu_text.js                                     # 期望含「剪贴板中的2个文件」
grep SUMMARY /tmp/fs.log                                            # 期望 served>=9 focuslost>0
kill %1

# 2) 闸门对照（主窗口持焦 → 应未命中）
DISPLAY=:99 python3 work/net-probe/xtest_dom.py focus 0x800002
# （重复第 1 步的注入与读面板；此时面板应无「剪贴板中的」）
#    ⚠️ 0x800002 每次启动会变：用 xwininfo 或 CDP /json 里的 target 对应窗口确认

# 3) 运行时指纹
grep -c longPressCallback /tmp/bnd-clip/app9.log                    # 期望 >= 轮数
grep -c hook_thread_proc  /tmp/bnd-clip/app9.log                    # 期望 1

# 4) 网络面档 2（明文 Host）
python3 work/net-probe/tunnel.py 18081 > /tmp/tunnel.log 2>&1 &
#   重启 app 时加 --proxy-server=http://127.0.0.1:18081，20 s 后：
awk -F'\t' '/CONNECT/{print $4}' /tmp/tunnel.log | sort | uniq -c | sort -rn

# 5) 网络面档 3（明文请求 + body）
python3 work/net-probe/mitm2.py 18082 > /tmp/mitm.log 2>&1 &
#   重启 app 时加 --proxy-server=http://127.0.0.1:18082 --ignore-certificate-errors
grep -c REQ /tmp/mitm.log ; grep -o 'BODY\[[0-9]*\]' /tmp/mitm.log | head
```

---

## 7b. SPKI pin：把档 3 的上限解除（2026-11-12 补测）

档 3 原来只解密 3 个 host 是因为 **CA 未被 app 信任**（`--ignore-certificate-errors` 对 Electron `net::` 栈无效，`app4.log` 里 21 次 `No matching issuer found`，覆盖 12 个 host）。不改 CA、不碰系统证书库的另一条路是 **SPKI pin**：

```bash
# 所有叶证书共用一把固定密钥（否则每 host 现签一把新密钥，SPKI 每 host 不同，无从 pin）
openssl genrsa -out /tmp/mitm/leaf.key 2048
# 用该密钥签一张叶证书，取它的 SPKI 哈希（注意：钉的是【叶】不是 CA）
openssl x509 -in /tmp/mitm/leaf.crt -pubkey -noout   | openssl pkey -pubin -outform der | openssl dgst -sha256 -binary | base64
# → 1rNIPyjFPElQ5iPJJoNErD//XCTK/ZWyM04hRlaRfuI=
```

app 侧加 `--ignore-certificate-errors-spki-list=1rNIPyjFPElQ5iPJJoNErD//XCTK/ZWyM04hRlaRfuI=`，叶证书由 `mitm4.py`（18084）/`mitm5.py`（18085）用 `/tmp/mitm/leaf.key` 统一签发。

**读数（决定性）**：`CONNECT=33 / REQ=31 / ERR=2`，`app.log` 里 `CertVerifyProcBuiltin` **0 次**（对照旧路线 21 次），13 个 host 全部解密：`pan` 6 / `passport` 6 / `nd-static` 3 / `nsclick` 3 / `wappass` 3 / `ppui-static-pc` 2 / `staticsns` 2 / `b.bdstatic`、`hercules`、`mbd`、`staticiot`、`xlab` 各 1 / `example.com` 1（curl 自检）。

**SPKI 的语义边界（必须写清，否则会被误读成「pin 免掉了 CA」）**：`curl -s --pinnedpubkey 'sha256//1rNIP…' https://example.com`（不带 `-k`）仍 **rc=60**；`curl -sk --pinnedpubkey …` 才 rc=0。**pin 只管公钥匹配，不替代信任链**；Chromium 的 `--ignore-certificate-errors-spki-list` 之所以能放行，是因为它同时**跳过了链校验**——这是它比「装 CA」更粗暴的地方，引用时要一起说。

---

## 7c. 剪贴板内容会不会被上报：干净 A/B（2026-11-12 补测）

问题从「应用会读剪贴板」推进一步：**读到的内容有没有被发出去**。判据 = 剪贴板里放一个唯一标记，再在解密后的全部请求体里全文搜。

**前置条件（这一条踩过一次）**：客户端启动后**从未发 `openDesktop`** 时，`je()` 没执行 ⇒ `Se.on("longPress")` 等监听器**根本没注册**，注入 `Ctrl+1` 得到 `SUMMARY copied=False served=1`（面板不动）。必须先经 CDP 发一次 `require('electron').ipcRenderer.send('openDesktop',300,true)`（`/tmp/bnd-spki/open.js`），`hook_thread_proc` 才会出现 1 条。

**仪器自检（先证对靶，再下否定结论）**：`curl -sk -x http://127.0.0.1:18085 -d 'x=UNIQUE_MARKER_TEST' https://example.com/post` → `BODY[20] sha256=ea47d82bf0e5cc1d` + `MATCH[raw]/[urlquote]/[quote_plus] UNIQUE_MARKER count=1` ×3 ⇒ 扫描器**能**看见存在的东西。这一步在跑 A/B 之前完成。

**A/B（各 30 s，同一会话、同一代理）**：

| 窗口 | 动作 | 新增 REQ | `MATCH` 命中 |
|---|---|---|---|
| control | 不注入 | **0** | 3（全部是上面的 curl 自检） |
| trigger | 中点注入 `Ctrl+1`（foreign 持焦且持 `/tmp/probe_dtu/m1.txt\r\n/tmp/probe_dtu/m2.txt`） | **0** | **仍 3** |

面板在 trigger 窗口内命中「剪贴板中的2个文件 / m1.txt 等2个文件」⇒ **链路确实跑了**，但那两个路径**没有出现在任何解密后的请求行、URL 或请求体中**。

**`jnmq` 不能当因果证据**：`POST /jnmq`（`xlab.baidu.com`）在 60 s 内出现 5 次（`cl=660 / 14870 / 14894 / 678 / 918`），触发时刻只撞上其中一次；control 窗口 0 新增说明这段空窗里本来就没有它。它是**周期节律**，与触发无关。

**`jnmq` 的归属（2026-11-12 追加澄清）**：`jnmq` 与 `xlab` 字面量在 `core.asar` 各只有 1 处（@39474843 / @38061421），且都落在同一片 **8,286,432 B 的纯 base64 run `[33400599, 41687031)`**，run 前是 `xlink:href="data:image/png;base64,`、run 后是 `"/></defs></svg>` ⇒ 那是**一个内嵌 PNG 的 data-URI**。随机 4-gram 对照实测（20 个随机串均值 0.3，理论期望 0.494；`jnmq`=1、`xlab`=1、`qqqq`=2）⇒ **两处命中是巧合，不是端点定义**。`grep -rl jnmq /opt/baidunetdisk` 只命中 `resources/1.wav`（波形里的巧合字节）与 `core.asar`。`app.asar` 与 unpacked 树 **0 命中**。

⇒ `jnmq` 是**上游登录页 SDK 的遥测**，不在客户端安装面内，因此天然不属于「客户端读剪贴板后外传」这条路径。它的明文已在 §7d 捕获，可直接判定。

**结论的严格表述**：**「未观测到剪贴板内容外传」**，支撑有四——(a) 解密框架有效（SPKI pin 下 13 host 全解密、needle 扫描器自检过靶）；(b) A/B 两窗口新增 REQ 均为 0，无「触发即上报」行为；(c) 明文可覆盖的面上零命中；(d) 唯一曾是黑箱的 `jnmq` 已被断点捕获到加密前明文（§7d），其两条路径（`q=` 463 B / `p=` 126 B）**同样不含标记**。**仍不写「没有外传」**，因为 §7d 的第 2、3 条边界（密文不可离线解、变体未穷举）仍成立。

---

## 7d. `jnmq` 明文捕获：黑箱被打开（2026-11-12 补测）

§7c 的「剩余风险」原本只剩一条：`jnmq` 的 `q=`/`p=` 是不可解二进制，字符串匹配对它无效。本节把它打开——用 CDP 断点在**加密之前**取变量。

**发起链（五次尝试才定位）**：

```
ll(ld,lN,lQ) → lB（行为追踪实例）→ lH = lB['enpp'](…) 序列化成 463 B JSON
  → la(lH) → lN = JSON.parse(ld)，lQ = AES(l7, lN)
  → new Blob(['q='+lQ], lW) → navigator.sendBeacon(url, blob)
```

`url` 来自上下文对象 `lV` 的 `url` 字段（`"https://xlab.baidu.com/jnmq"`），`lV` 同时带 `version:"1.0.10"`、42/28 个短键与 `T:["ccq","cdo","sl","mj","ra","pg"]` ⇒ **端点是 SDK 自己拼的，不是安装包里的常量**。`lz` 外层还有 `setTimeout(()=>lz(...), 0x7530)`（30 s）重试闸 —— 这解释了 §7c 观察到的「60 s 内 5 次」周期节律。

**`q=` 路径明文（`ll` 帧，463 B，未击键）**：

```json
{"at":1794543571980,"gt":"6cec7bd0-df19-11f1-afb3-91c381a8a5c8",
 "href":"https://pan.baidu.com/disk/maclogin?openAtlogin=true&appleSign=true",
 "referrer":"","n":"1.0.10","ec":"c",
 "icc":{"idx":1,"ms":{"u":0,"d":0},"mm":{"mc":0},"c":{"cc":0,"cnt":false,"mcd":[],"acc":0},
        "t":{"tc":0,"td":[],"tm":false,"tmd":[]},"ws":{"wsc":false},"vc":{"vcc":false},
        "p":{"ps":0},"kl":{"kc":0,"sk":0,"iv":[]},"i":{"ic":0},"f":{"fc":0,"fi":true},"d":""},
 "dks":"init","dms":[],"dos":[]}
```

`icc` 是**行为计数器**（鼠标移动/点击/触摸/滚动/输入/焦点/按键），`kl` = `{kc,sk,iv}`，`d` 为空串。**没有文件路径、没有剪贴板内容**。

**按键段到底记什么（决定性）**：从 `page` target 注入 a/b/c/d/e 五键后，`kl` 从 `{"kc":0,"sk":0,"iv":[]}` 变为 **`{"kc":5,"sk":0,"iv":[18133,4,3,1,1]}`**：

- `kc` = 击键**次数**（5 次注入 → 5）；
- `sk` = 修饰键次数（本次无修饰键 → 0）；
- `iv` = **击键间隔毫秒数组**（首项 18,133 是距上次会话起点的偏移，其余 `4/3/1/1` 是相邻键间隔）；
- 静态印证：`bundle.js` 偏移 **235546** 的 `'kl':{'kc':this[…]['ar']['cr'],'sk':this[…]['ar']['ur'],'iv':this[…]['ar']['dr']}`；`'Pr'` 处理器 `cr++`；`'ur'` 对 `keyCode ∉ {0x10,0x11,0x12,0x5b,0x08}` 计数（即排除 Shift/Ctrl/Alt/Meta/Backspace）；`'Br'` 把 `performance.now()-wr.kr` 推入 `dr`。

⇒ **`kl` 只记「敲了几次、隔多久」，不记按了哪个键**。同轮 `i:{"ic":0}`、`f:{"fc":0,"fi":true}`、`d:""` ⇒ 输入字符数 0、焦点帧 0、`d` 空串。

**`p=` 路径明文（`sI` 帧，126 B）**：`{"v":"1.0","d":"MhBSw25IXnQhW7nV/Ov3WA7LIc58eByDn90QwTEZDDq6v+VSPiKmcyiGiQhB4QGl","c":"1794545480638_1785818671458_ugmsxv_P1"}` —— 信封结构（`v` 版本 / `d` 内层密文 / `c` 会话标识），与 `q=` 不同族。

**剪贴板标记判定**：app 启动**前**由 X 侧独立进程持有 CLIPBOARD 所有权（payload `UNIQUE_MARKER_7788123456`，应答 `TARGETS`/`UTF8_STRING`），四轮运行共 18 条 HIT，**`markerHits = 0`** ⇒ `q=` 与 `p=` 两条明文路径里都不含剪贴板内容。

**7d.1 证据包**（`work/net-probe/jnmq_plaintext_evidence/`，7 文件 / 84 K）：

| 文件 | 说明 |
|---|---|
| `lacaps_full.json` | 18 条 HIT 全量（每条的 `vars` 与 `tag`） |
| `summary.json` | 8 行摘要：`kl` 逐条、`len`、`has_marker`、`sha256` |
| `bp6_breakpoint_capture.js` | 5,315 B，无键盘注入版断点捕获 |
| `bp8_keys_page_target.js` | 6,925 B，page-target 注入版 |
| `kchk3_instrument_check.js` | 2,473 B，仪器对靶（page→webview 到达率） |
| `bp8_run.log` | 10,358 B，含 `KEYS INJECTED` 与 18 条 HIT |
| `clip_owner.log` | 82 B，`OWNER_SET payload=… seconds=300` |

七个文件的 SHA-256 前 16 位（前五个在 `reports/FILE_MANIFEST.tsv` 里，`.log` 按 manifest 的既定策略不入表）：`summary.json` `ba25e15f42ff2ad2`、`lacaps_full.json` `27f5e8b5160d3e12`、`bp6_breakpoint_capture.js` `6f82dde768947fc9`、`bp8_keys_page_target.js` `3eb4b9b64926e848`、`kchk3_instrument_check.js` `7efb3337a3dfb00c`、`bp8_run.log` `5e61a3514952bb2a`、`clip_owner.log` `e324576fa6ed324f`。

**7d.2 未证与边界**：① `jnmq` 的 AES key 由种子数组现算、IV 走 `WA('WqAs',-0x33)`，**密文本身未做离线解密**；「明文不含」是对捕获到的这一份成立，不是对所有可能变体成立。② 注入的是 5 个无修饰键击，`sk` 恒 0，**带修饰键与长按的情形未测**。③ `dms`/`dos` 两数组在本次全部为空，其填充条件未查。

**7d.3 六次仪器纠错（本节代价最高的部分）**：

| # | 错法 | 现象 | 正解 |
|---|---|---|---|
| 1 | `setBreakpointByUrl` 返回 `locs: []` 就当无效并 `removeBreakpoint` | 断点永不命中 | `locs` 空 = **脚本尚未加载**，必须保留；等 `SCRIPT_PARSED` |
| 2 | 用 `callFrame.url.includes('bundle.js')` 匹配帧 | 永不匹配 | `paused` 里 `callFrame.url` 是**空串**，改按 `functionLocation.columnNumber` |
| 3 | 用 `evaluateOnCallFrame` 按**变量名**求值 | 拿到同名闭包 function | 枚举 `scopeChain` 中 `type==='local'` 的 objectId，`Runtime.getProperties(ownProperties:true)` |
| 4 | 按 `241117` 取帧却以为是 `la` | 变量名全像 `la` 却取不到载荷 | 那是 **`ll(ld,lN,lQ)`**，形参名遮蔽了 `la` 的局部名；按 `functionName`+`location` 双重区分 |
| 5 | app 起来后才 attach / 靠 `Page.reload` 重发 | 0 命中；reload 后计数 17→17 | 登录首帧 5 s 内就发完了且 **reload 不重发** ⇒ **先起捕获脚本（轮询等端口），再起 app** |
| 6 | `Input.dispatchKeyEvent` 发 webview target | 页面收到 0 条（`hasFocus` 为 false 也无效） | 必须发 **`page` target** 且先 `webview.focus()` + `Page.bringToFront`；`kchk3` 实测 page→webview **3/3 到达** |

---

## 8. 边界（写引用时必须连这几条一起带）

1. **`:99` 无窗口管理器**。焦点行为与真实桌面不同（`XSetInputFocus` 可用但窗口不经 WM 映射）。第 3 节的三条件 A/B 只在「无 WM + 自建焦点持有者」下成立；`isFocused()` 闸门本身是**源码级可证**的（`79741862`），不依赖本环境。
2. **剪贴板内容由我们自己写的协作式第三方窗口提供**。这证明「应用会向当前焦点窗口发 `Ctrl+C` 并把结果读回来」，**不证明**它对任何真实第三方应用都能取到内容（真实应用未必应答应答链，例如 `xedit` 就不绑 `Ctrl+C`）。
3. **未观测到网络外传 ≠ 无外传**，且 2026-11-12 的 A/B 已把这句话的成本算清：SPKI pin 下 13 host 全解密、「触发 vs 不触发」两窗口新增 REQ 都是 0、needle 扫描器自检过靶而零命中 ⇒ 明文可见面上确实没有「触发即上报」。**`jnmq`（`xlab.baidu.com`）的 `p=`/`q=` 曾是唯一的黑箱（1,419 B 不可解二进制，字符串匹配无效），2026-11-12 已由 §7d 的断点捕获打开：加密前明文 463 B / 126 B，两条路径都不含剪贴板标记、按键只记次数与间隔**。仍未证的是：(i) 密文未做离线解密（key 由种子数组现算），所以「不含」只对捕获到的这一份成立；(ii) 带修饰键与长按的击键情形未测；(iii) 变体未穷举。
3b. **SPKI pin 不等于信任链**：`curl --pinnedpubkey` 不带 `-k` 仍 rc=60。Chromium 的 `--ignore-certificate-errors-spki-list` 之所以能放行，是因为它**同时跳过链校验**——这是它比「装 CA」更粗暴的地方，引用时要一起说。
4. **`n=0` 有两个正当成因**，引用时别混：① 剪贴板为空/被 `clear()`；② `We()` 的 `lstatSync` 失败让条目落空（载荷里的路径不存在时）。LF 载荷则直接抛 `SyntaxError`，属于第三条分支。
5. **行号口径**：本文偏移是 `core.asar` 原始字节偏移（非 `main.js` 展开后的行号）。运行时栈里的 `main.js:1:NNNNNN` 是另一套编号，**两套不能互相换算**，引用时写明是哪套。

## 9. 与既有结论的关系

- 本轮把 `reports/2026-11-11-open-desktop-upload-loop.md` 的「启动层」往下一层打通：那边证明的是**钩子起来**，本轮证明的是**钩子收到 `Ctrl+数字` 后会真的走完 `He()` 并把内容送到面板**。
- `reports/2026-11-11-uiohook-dynamic-observation.md` 的 `keyTap` 段需按本文 §2 第 3 条再更新一次（它此前只在「无人响应」的对照组下成立）。
- 网络面把这轮成果接到 `reports/2026-11-09-cross-case-comparison.md` §4.4 的「网络面」段：从 IP 差分升级到明文 Host + body。
- §7d 关掉了「不可解载荷 ⇒ 无法排除」这最后一道口子：`jnmq` 是**上游登录页 SDK 的遥测**（不在安装面内），其加密前明文已捕获，两条路径都不含剪贴板标记、按键段只记次数与间隔。这条同时收紧了 §7c 与 `reports/2026-11-09-cross-case-comparison.md` 网络面第 4 档的表述上限（从「结构不可穿透」改为「结构已穿透、定性边界有三条」）。
