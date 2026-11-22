# 探针证据包归档（2026-11-18）

来源：/tmp/{hst,th3,th4} + ecs-hz:/tmp 的探针脚本与日志。这些原本在 /tmp，重启会丢；此处固化成可复现证据。

## 目录
- `hst/` — 99 文件 / 4.8 MB。probe_grpc15 探针的 boot/dyn/cmd 配置、HPACK body dump、三轮 A/B 日志（c1_*/c2_*/ev_*/acc_*/bk_*）、双表 bp_tables.txt、宿主替身 fwd.py/run_full.sh、假 cloud fake_cloud.py/cloudtest.log、UI schema 探针 ui_*.py + ui_*.log。
- `th_scripts/` — pb.py（gRPC 裸 protobuf 客户端）/ rb.py / tb.py / th4_run.log。
- `ecs_hz/all_scripts_concat.txt` — ecs-hz 上 sandbox 执行链脚本合集（run_ath2.sh 启动模板 + sbtest/poll/sb_perm/sb_trace_on/turn_probe）。
- `harness_ffi_index.txt` — work/harness-ffi 的 52 个 .c 探针索引（本体已在仓库，不重复拷）。

## 关键复现入口
- 21 键 BootConfig：`hst/full21.json` / `hst/boot_ok.json`（1844 B，§26 全解）。
- socket 帧 body dump：`DUMP_BODY=1` 跑 probe_grpc13/15，`hst/grpc.txt` 是 HEX。
- sandbox 真执行（ecs-hz）：`run_ath2.sh` 模板 + `TRAE_SANDBOX_CLI_PATH=/tmp/thr/app/modules/trae-sandbox`，`sbtest3.py`/`poll_sb.py`。
- 权限边界：`sb_perm2.py`（readOnlyPaths 真拦 / networkDefault deny 假拦）。
- 双表：`hst/bp_tables.txt`（SERVER=CLIENT 左移一位）。

## 探针版本链（work/harness-ffi/probe_grpc{2..15}.c）
2 改 path 扫描 / 3 加流 / 4 嵌 huffman / 5 修 huffman / 6 真实 conn / 7 推 protobuf / 8 空流 / 9 unary 对照 / 10 字段枚举 / 11 wire-type 错法 / 12 复合载荷 / 13 DUMP_BODY / 15 死路径配置读取。
