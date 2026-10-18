# nxlink 调试构建（hongguo-native-debug）

日常网络、解析和播放问题优先使用无需 Debug NRO 的 [`telemetry.md`](telemetry.md)；nxlink 保留给早期崩溃和地址级定位。

## 构建

```powershell
& native\scripts\build-native.ps1 -WithDebug   # Release + Debug
& native\scripts\build-native.ps1 -DebugOnly   # 仅 Debug（build-switch-debug）
```

产物：

- `dist/native/debug/hongguo-native-debug.nro`
- `dist/native/debug/hongguo-native.elf`（未 strip，带符号）
- `dist/native/debug/build-verify.txt`

Release 安装包仍在 `dist/native/`（与 Debug 分离）。

## 真机上传（在 PC 上操作，非本仓库脚本）

1. PC 上启动 nxlink 监听（例如端口 **28771**）。
2. Switch 上通过 hbmenu / Title Override 上传并运行 **hongguo-native-debug.nro**。
3. Debug 构建在 `switch_wrapper.c` 中启用 `nxlinkStdio()`；`nativeLog()` 在 **DEBUG** 下同时 **stdout + flush**（nxlink）并写入 `sdmc:/switch/.hongguo-native/native.log`（或 `native-run.log` 若 `native.log` 误为目录）。

日志含：启动版本/模式、GUI 初始化步骤、HTTP 路由（脱敏 URL）、目录解析条数、mpv 初始化与 `loadfile`（脱敏），**不含** Cookie、token 或完整签名媒体 URL。
