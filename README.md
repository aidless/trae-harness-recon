# TRAE-CN / harness 逆向工程证据包

> 对 TRAE CN 桌面客户端 ai-agent 子系统的**本地安装副本**做静态 + 动态逆向的实测记录（2026-11-08 → 2026-11-21）。全部结论来自可复现实验，数字可从证据重算；查不到的项如实标注为"收敛性查不到 / 环境边界 / 结构性死底物"，不编造。

## 内容

| 目录 | 内容 |
|---|---|
| `reports/` | 23 份报告：终版结论卡、方法论文章、OWNER 状态、surface 逐日记录、翻盘操作说明、项目封存决议 |
| `evidence/` | 14 组实测证据：findings + 探针脚本 + 原始 JSON/TXT（端口探测、双表 dump、函数-串映射、多评委复核、GREEN 验证等） |
| `probes/` | 52 个 C 探针源码（`probe_grpc*.c` 系列：HTTP/2 + HPACK + gRPC 自建应答、BootConfig schema 试探、wire-type 错法） |

## 核心结论速览

- **`libharness.so`（236 MB）** 是带完整 Rust `file!()` 路径的 release 构建；`strings` 2 分钟即可拿到全 schema 声明，无需 Ghidra。
- **IPC 链**：harness 不监听 TCP；进程内 towel/Aha JSON-RPC（2 方法）+ gRPC over HTTP/2（`Execute` 一元 / `SubscribeExecutionEvents` 服务端流）。
- **三张 protobuf 结构**（`BootConfig` 21 字段 / `ExecuteCommandRequest` 4 字段 / `CommandResponse` 6 字段）经 wire-type 错法逐字段坐实。
- **toolhost 独立运行**：4 端口（9000 gRPC / 9001 HTTP / 9003 MCP / 19400 volo），真调 `listFolder`/`readFile`/`commandExecution.start|poll|stop` 全走通，host 目标真执行 shell。
- **sandbox**：本机 apparmor 禁止非特权 userns；换无 apparmor 的 CPU 实例 + 正确的 `TRAE_SANDBOX_CLI_PATH`（指向 trae-sandbox 而非裸 bwrap）后 ns 沙箱真执行成功。
- **终态**：16 项闭合经独立复核 + 三评委 16/16 PASS；剩余项全部归入外部依赖（可控 LLM+turn / 真 Electron 登录态 / JWT 公钥结构性死底物）。三条抓 `create_agent_task` schema 的独立通道全部排除，判环境边界。

## 复现入口

见 `reports/REVERSE-ENGINEERING-METHODOLOGY.md`（六条可复用手法）与 `reports/RECOVERY-B-HOWTO.md`（翻盘条件的操作步骤 + 已实测结案标注）。探针源码在 `probes/`，编译需 `-ldl`（`gcc -O2 -o probe_grpc15 probe_grpc15.c -ldl`）。

## 边界与脱敏

- 所有本机路径、云主机 IP、SSH 目标已替换为 `<HOME>`/`<QUARANTINE>`/`<GPU_HOST>` 等占位符；不含任何 token 值或凭据。
- 证据中的消息 ID / session ID / UUID 是实验用标识，非真实用户凭据。
- 这是一份**研究证据归档**，不是可执行工具；部分探针依赖特定版本的 trae 安装，仅供方法论参考。

## License

MIT — 见 `LICENSE`。
