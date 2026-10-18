# NRO 遥测方案

目标是把真机问题从“必须连着 nxlink 才能复现”改成“平时留现场，需要时实时看”。遥测只用于本地调试，不接第三方服务。

## 数据流

1. **SD 卡持久化（默认开启）**：每个事件写入 `sdmc:/switch/.hongguo-native/telemetry.jsonl`。达到 512 KiB 后轮换为 `telemetry.previous.jsonl`。
2. **局域网实时流（默认关闭）**：存在启用的 `telemetry.ini` 时，NRO 用非阻塞 UDP 把同一条 JSON 发给电脑；电脑不在线不会阻塞界面或播放。
3. **会话状态**：`telemetry.state` 在启动时标记为未正常结束，在正常退出时标记为已结束。下次启动的 `telemetry.session_start` 会指出上次是否疑似崩溃、断电或被强制关闭。

事件带 schema、UTC 时间、单调运行时、序号、临时会话 ID、版本、构建类型、级别、组件、事件名和少量字段。已覆盖启动、心跳、HTTP 状态与耗时、目录/搜索/分集解析、播放地址解析及 mpv 生命周期。

## 最省事的用法

首次启用时把 Switch SD 卡接到电脑，运行：

```powershell
& native\scripts\Start-Telemetry.ps1 -SdRoot E:\
```

把 `E:\` 换成 SD 卡盘符。脚本会自动检测电脑局域网 IPv4，写入配置并开始监听。安全弹窗出现时，只允许“专用网络”。之后一般不必再取 SD 卡，电脑上直接运行：

```powershell
& native\scripts\Start-Telemetry.ps1
```

再启动 NRO。原始捕获保存在 `hardware-debug/telemetry/hongguo-telemetry-时间.jsonl`。电脑 IP 变化时，重新用 `-SdRoot` 写一次，或用 `-ListenAddress 192.168.x.x` 指定地址。

也可手工把 [`resources/telemetry.ini.example`](../resources/telemetry.ini.example) 复制为 `sdmc:/switch/.hongguo-native/telemetry.ini` 并修改 `enabled`、`host`、`port`。设置 `enabled=false` 或删除该文件即可关闭远程流；SD 卡本地日志仍会保留。

## 隐私与失败策略

- 不生成稳定设备 ID，不采集账号、Cookie、Token、搜索词或剧名。
- URL 只记录主机与不超过 48 字符的路径，删除 query，避免签名参数进入日志。
- UDP 不重试、不等待确认，允许丢包；完整记录以 SD 卡 JSONL 为准。
- 单字段会截断到 256 字节，避免错误信息或页面内容把日志撑大。
- 远程流必须显式启用，只应在可信局域网使用；UDP 本身不加密。

## 与 nxlink 的关系

nxlink 仍适合抓早期原生崩溃和配合带符号 ELF 定位地址；日常功能链路优先用本方案。若 `telemetry.state` 显示上次异常退出，但最后一个 JSON 事件不足以定位，再用 Debug NRO + nxlink 缩小范围。
