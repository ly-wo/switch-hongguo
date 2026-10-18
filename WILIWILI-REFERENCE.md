# wiliwili 参考说明（hongguo-switch）

本仓库现在包含 **两条 UI 栈**：

1. **`native/`（Borealis + libmpv）** — 真正的 Switch 原生客户端，借鉴 wiliwili 的卡片/Tab/焦点与 `MPVCore` 播放思路；`app/playback/mpv_core.*` 源自 wiliwili（GPL-3.0），已精简适配。产物：`dist/native/hongguo-native.nro`。
2. **`bridge/public/`（WebApplet）** — **未** 移植 wiliwili C++；仅借鉴交互与布局思路，用 ES5 + CSS 实现。**未复制** wiliwili 二进制资源。

下文表格若无特别说明，指的是 **Web 桥接** 对照；原生实现见 [`native/README.md`](native/README.md)。

## 上游来源（只读本地快照）

| 项目 | 链接 |
|------|------|
| wiliwili（xfangfang 维护线） | https://github.com/xfangfang/wiliwili |
| 本机只读参考树 | `D:\Projects\dm\ns\upstream\wiliwili-yoga` |

许可：wiliwili 为 GPL-3.0；**hongguo-switch 桥接 UI 为原创实现**（`bridge/public/*`），未复制其 C++/资源文件。

## 借鉴点（概念对照）

| wiliwili 位置 | 行为 | hongguo-switch 对应 |
|---------------|------|---------------------|
| `wiliwili/source/view/video_view.cpp` · `setFullScreen(bool)`（约 1222 行起） | 切换全屏 Activity，视频占满内容区，保留播放进度与 OSD | `#app.app-immersive` 下 `#screen-player` / `#video-stage` 铺满视口；`全屏观看`/`退出全屏`；隐藏页头与状态条；`#player-error` 沉浸时用 `.player-error-overlay` 浮层显示 |
| 同文件 · 全屏按钮（约 326–334 行） | 点击在全屏/小窗间切换 | `btn-fullscreen-video` + `player-immersive.js` |
| `wiliwili/source/view/mpv_core.cpp` · `MPVCore::setAspect`（约 1225 行） | mpv `keepaspect` / `video-aspect-override` | `player-layout.js` 字母盒 + `getVideoAreaSize()` 扣减顶栏/错误条/控件高度；可选 90° CSS 旋转（HTML5 `<video>`，非 mpv） |
| 列表/导航类 UI（Borealis 卡片、焦点） | 顶栏 + 内容区 + 可聚焦项 | `main-nav`、`.poster-card` / `.ep-card`、`focus-nav.js` 几何焦点 |
| `AGENTS.md` | Borealis + MPV + FFmpeg 架构 | **不采用**；仍为 Node 桥接 + WebApplet HTML5 |
| `scripts/build_switch.sh` / README | devkitPro、FFmpeg、mpv、libnx 等原生依赖 | **未接入**本交付包；Switch 侧仍为 libnx NRO + WebApplet |

## 差异与迁移含义

- **渲染**：wiliwili 使用 Borealis（NanoVG）+ **mpv** 硬解/软解；本项目 WebApplet 内 **`<video>` + 系统解码**，**无**独立原生播放器、**无** mpv 管线。
- **全屏**：wiliwili 可 push 全屏 Activity；本项目 **仅在 `#app` 内 CSS 绝对定位**（`.app-immersive`），**不**调用 `requestFullscreen`。
- **网络/片源**：wiliwili Bilibili API；hongguo-switch 官网公开页 + `/api/stream` 代理，架构不变。
- 若未来要做 **原生 MPV 播放器**：需独立 Homebrew 模块与 `devkitPro` 工具链，**超出当前 Web 桥接范围**；可参考 wiliwili 的 `MPVCore` 与 Switch 构建脚本，但与现有 NRO WebApplet 路径无直接替换关系。

## 本仓库实现文件

- `bridge/public/player-immersive.js` — 沉浸状态与 Esc 逻辑（纯函数，可单测）
- `bridge/public/app.js` — `setPlayerImmersive`、`syncPlayerErrorOverlay`、`getVideoAreaSize`、与旋转/布局共用，不重载 `src`
- `bridge/public/style.css` — `#app.app-immersive` 与 `#screen-player` / `.player-error-overlay`
- `bridge/public/focus-nav.js`、`cover-url.js`、`watch-history.js`、`episode-focus.js`、`playback-session.js`
