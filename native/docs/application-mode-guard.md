# Application 模式守卫（启动说明）

## 为什么守卫页是英文？

libnx 的默认 `console` 只有约 **256 个字形**，**无法正确显示中文 UTF-8**。守卫页在 Borealis / GPU / 播放器启动**之前**运行，故意使用 **纯 ASCII 英文**，避免真机上出现乱码。

应用内 Borealis GUI 仍为**中文**，与守卫页无关。

## 相册 / Album hbmenu 会看到什么？

从相册进入 hbmenu 再启动 `hongguo-native.nro` 时，进程处于 **Applet / 相册模式**，内存远低于 Application 模式，容易在进入播放器前触发 **2003-0008**。

此时守卫会拦截并显示英文说明：**本 NRO 尚未进入播放器**；这是**设计上的保护**，不是播放模块崩溃。

## 正确启动方式（无需 PC、无需 NSP）

1. 按 **HOME** 回到主菜单  
2. **按住 R**，选择任意**已安装游戏**（选游戏过程中**保持按住 R**，直到进入 hbmenu）  
3. 在 hbmenu 中启动 **hongguo-native**

**注意**：相册里的 hbmenu **仍然是 Applet 模式**，与「从相册直接进」同样不足；必须使用 **Title Override（按住 R）**。

## 日志与诊断

守卫触发时会写入 `sdmc:/switch/.hongguo-native/native.log`（目录会自动创建；写日志失败不影响退出）。

屏幕上会显示：

- `AppletType` 数值  
- `svcGetInfo(IsApplication)` 的返回码与 flag  

若 `svcGetInfo` 失败，文案为 **mode could not be verified**，不会武断写成「一定是相册」。

按 **B** 或 **+** 退出守卫页。
