# 多评委复核 Bundle（2026-11-19）

> Chair 准备。仅列事实摘录与出处，不含评价词、不含评分。评委须自行打开出处核实。

## 复核范围
结论卡 `reports/FINAL-CONCLUSION-CARD.md` 所列「已闭合 16 项」。按三块分派给 3 名互不可见的评委：
- **Panelist A · 协议结构层**：protobuf 三结构 + BootConfig 嵌套 + wire-type/FIELDS 手法
- **Panelist B · 工具链执行层**：toolhost 命令链 + owner 隔离 + 四端口 + sandbox 真执行 + 宿主替身
- **Panelist C · 二进制/通道层**：BB_IPC 调用点 + 双表左移 + 跳表 Drop glue + 函数串映射 + JWT 归属

## 事实摘录（每条带出处，评委逐条核实）

### A 块事实
- A1. `CommandResponse` 六字段（1 result / 2 binary / 3 code varint / 4 error_message / 5 mime_type / 6 binary_size varint）—— `reports/FINAL-CONCLUSION-CARD.md:29-31`、`surface.md §21`。
- A2. `ExecuteCommandRequest` 四字段（field1 命令名 / field2 参数JSON / field3 / field4）—— `结论卡:28`、`surface.md §19.3`。
- A3. `SandboxTraceEvent` 七字段（1 session_id/2 request_id/3 execution_id/4 sandbox_impl_type/5 event_name/6 categories map<string,string>/7 metrics map<string,double>）—— `结论卡:33-36`、`surface.md §23/§32`。
- A4. BootConfig 顶层 21 键 + BootUserInfo 7 + BootUserAccount 4 + BootSaasConfig 1，被接受样例 1,844 B—— `结论卡:40-43`、`evidence/2026-11-18-probe-archive/hst/boot_ok.json`。
- A5. serde FIELDS 在 `.data.rel.ro` 16B 步长、字段名 `.rodata` 无 NUL—— `结论卡:41`、`surface.md §30/§31`。

### B 块事实
- B1. toolhost 命令链 host 目标真执行 shell `TOOLCALL_OK\n1000\n/tmp/th4` exitCode=0—— `结论:55`、`surface.md §22/§38`。
- B2. owner = session_id（field4）字符串前缀 + 进程内 registry；跨 owner poll/stop 得 TOOL_EXECUTION_FAILED—— `结论卡:52`、`surface.md §32`。
- B3. 四端口：9000 gRPC / 9001 HTTP JSON configure / 9003 MCP JSON-RPC / 19400 volo Thrift TTHeader；三个 sub-schema 查不到—— `结论卡:61-67`、`surface.md §36/§38`。
- B4. sandbox ecs-hz 真执行 `SANDBOX_OK\n0\n<iZbp…>` exitCode=0 sandboxImplType=ns outcome=completed；CLI 指错根因—— `结论卡:72-75`、`surface.md §40/§41`、evidence `ecs_hz/all_scripts_concat.txt:57,67`。
- B5. 文件真隔离（readOnlyPaths 拦）/ 网络假隔离（--share-net 不拦）—— `结论卡:74`、`surface.md §42`。
- B6. 宿主替身 Execute 转发闭环、完整启动链全绿—— `结论卡:82`、`surface.md §37`、`evidence/.../hst/fwd.log:2-5`、`fwd2.log:151-156`、`full1.log:140,182,187`。

### C 块事实
- C1. `BB_IPC_*` 静态调用点 5 站点，原生侧提供（libai_agent.so / trae-cn），JS 侧零命中—— `surface.md §35`。
- C2. CLIENT/SERVER 双表 `SERVER[k]==CLIENT[k+1]`（k=0..30）、`SERVER[31]=1`、表头差 +8—— `结论卡:79`、`evidence/.../hst/bp_tables.txt:3-69`、`surface.md §34/§37`。
- C3. 回调查 3 接口名 `BB_IPC_SERVER/CLIENT/AHANET_SERVER;1.0`，b 参数 i64 MIN sentinel—— `结论卡:80-81`、`surface.md §37`。
- C4. 两张跳表是 Drop glue（4B u32 相对偏移）；越界 arm 不是 arm；全量函数→串映射 FDE 92,899/6,454—— `结论卡 无专节`、`surface.md §31/§34/§35`、`evidence/2026-11-17-function-string-map/`。
- C5. JWT token 917 B RS256 无 kid/jku、签名 512B=4096bit、已过期；本机唯一 key 是第三方 3072bit，位数不匹配—— `surface.md §18/§43`、`reports/RECOVERY-B-HOWTO.md`。

## 判决标准（三态，评委统一）
- **PASS**：打开出处后，事实成立且推理方向正确；若报告自述了边界，边界与事实一致。
- **FAIL**：出处不支持，或存在反证，或推理方向错。
- **NOT_ASSESSED**：底物不在本地/需外部凭据/未被本轮覆盖，无法核实。

## 评委通用要求
1. 逐条打开出处（path:line），不信任本 bundle 转述。
2. 每条给 PASS/FAIL/NOT_ASSESSED + 一句理由 + 你实际打开的路径行号。
3. 发现「结论对但表述/口径有瑕疵」单列在末尾「瑕疵」节，不改上表判决。
4. 写到各自指定文件，bash verify（wc -l + sha256sum）后结束。
