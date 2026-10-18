# hongguo-native（Switch 原生客户端）

**Borealis + libmpv** 直连 [hongguoduanju.com](https://hongguoduanju.com) 公开剧集，**不需要 PC、不需要 WebApplet**。仅解析网页上**公开**的播放地址，无 DRM 绕过。

版本号在 [`VERSION`](VERSION)。公开发布 **v0.1.0** 对应当前树；内部真机验收在 **v0.1.11** 开发基线上完成，公开发布重新从 0.1.0 编号。

## 安装（hbmenu）

1. 从 [GitHub Releases](https://github.com/ly-wo/switch-hongguo/releases) 下载 `hongguo-native-<version>-sd-install.zip`，或复制其中的  
   `switch/hongguo-native/hongguo-native.nro`  
   到 SD：`sdmc:/switch/hongguo-native/hongguo-native.nro`
2. 在 **hbmenu** 中启动（推荐 **Application / Title Override** 模式，内存更充足）。

### 桌面 forwarder（可选，v0.1.7 已可本地打包）

- **NRO 本体**仍放在 `sdmc:/switch/hongguo-native/hongguo-native.nro`（与 hbmenu 路径相同）；forwarder **不包含**视频应用，只从该路径加载。
- **NSP** `dist/native/hongguo-forwarder.nsp`：用常用 Homebrew 安装器安装后，从 HOME 菜单点「红果原生」以完整应用模式启动，**安装成功后一般无需再按 R**。
- 一键交付包：`dist/native/hongguo-v017-delivery.zip`（含 NRO 目录结构 + NSP + 中文说明 + `CHECKSUMS.txt`）。
- 打包元数据：`dist/native/nsp-build-verify.txt`（正式 NSP）；无密钥预检：`nsp-preflight-verify.txt` + `forwarder-input.zip`。

### 避免 2003-0008（相册 Applet 内存不足）

若未安装 forwarder，启动前 **按住 R** 选择已安装的任意游戏，用 **Title Override** 以 Application 模式运行 homebrew。

若从 **相册 / Album hbmenu** 进入，应用会在 **libnx 默认控制台** 显示 **英文 ASCII** 说明页（仅 256 字形，不能显示中文），并记录 `AppletType` / `IsApplication` 诊断到 `native.log`。这是**预期拦截**，不是播放器崩溃；按页内步骤 **HOME → 按住 R → 选游戏 → hbmenu 启动本 NRO** 即可，**无需 PC**。

详见 [`docs/application-mode-guard.md`](docs/application-mode-guard.md)。

## 操作说明

| 区域 | 操作 |
|------|------|
| **首页** | 真人剧 / 漫剧 / AI 剧 / 漫画、四类榜单、25 个题材、当前页完结状态筛选、继续观看、六列海报 |
| **搜索** | 系统软键盘输入关键词（URL 编码请求）、清除、真实封面结果 |
| **ID** | 输入数字剧集 ID 或官网分享链接、校验、清除并打开 |
| **历史** | `sdmc:/switch/.hongguo-native/history.json`，真实封面、继续观看、删除 |
| **播放** | 播放/暂停、绝对进度条、±10s、上/下一集、视频旋转 90°、屏幕方向、X 全屏、RB 隐藏/显示全屏控件、B 返回 |
| **日志** | 人类可读 `native.log`；结构化 `telemetry.jsonl` + 上一卷 `telemetry.previous.jsonl` |

视频 **旋转** 在横屏 UI 下仅旋转画面；**屏幕方向** 可切换整屏 UI（见下文）。真机竖屏触控与 Dock 模式尚未验证。

### 免 nxlink 遥测

应用默认把启动、网络、解析和播放关键事件写入 SD 卡结构化日志。需要实时查看时，可在电脑上运行：

```powershell
& native\scripts\Start-Telemetry.ps1 -SdRoot E:\   # 首次：写 SD 配置并监听
& native\scripts\Start-Telemetry.ps1                # 以后：直接监听
```

远程 UDP 默认关闭、非阻塞，不依赖公网服务；URL 会去掉 query。完整方案、配置和隐私边界见 [`docs/telemetry.md`](docs/telemetry.md)。

TLS：HTTPS 校验开启，CA 来自 romfs `ssl/cacert.pem`（[curl.se 源](https://curl.se/ca/cacert.pem)，见 `resources/ssl/PROVENANCE.txt`）。

## 诚实状态

| 项目 | 状态 |
|------|------|
| NRO 交叉编译 | ✅ `native/scripts/build-native.ps1`（devkitPro + Ninja） |
| 主机回归测试 | ✅ `native/scripts/run-host-tests.sh`（Linux/WSL；固定 fixture 在 `host-tests/fixtures/`） |
| Switch 真机（开发基线） | 画面 / 音频 / 全屏 / 自动下一集已验收；**竖屏握持与触控未作为发布承诺** |
| NSP forwarder | ✅ 本地 `pack-nsp.ps1` + 用户自有 `prod.keys` 可生成 `hongguo-forwarder.nsp`（仓库不收录密钥）；预检包 `forwarder-input.zip` 始终可无密钥验证 |
| 换行网格焦点 | ✅ `hongguo_wrap_spatial_focus_test` + Borealis `YGWrapWrap` 焦点分支（真机 dpad 待验证） |

CI 产物含 `SHA256SUMS` 与 `build-manifest.json`（devkitPro 包版本、镜像标签、git SHA）。

## 构建

**CI / Linux（推荐对照 GitHub Actions）：**

```bash
bash native/scripts/validate-fixtures.sh
bash native/scripts/run-host-tests.sh
export HONGGUO_CI_OUT=/tmp/hongguo-out
bash native/scripts/build-ci.sh
```

使用官方容器：`devkitpro/devkita64:20251117`。`dkp-pacman` 包：`switch-dev`、`switch-libmpv`、`switch-curl`、`switch-ffmpeg`、`switch-sdl2`（与 `CMakeLists.txt` 中 `mpv` / `curl` / `avformat` 一致）。**不**使用 wiliwili 旧版 patched libmpv。

**Windows（本地）：**

```powershell
& native\scripts\build-native.ps1              # Release → dist/native/
& native\scripts\build-native.ps1 -WithDebug     # Release + Debug（nxlink）→ dist/native/debug/
& native\scripts\build-native.ps1 -DebugOnly     # 仅 build-switch-debug
& native\scripts\build-native.ps1 -Clean       # 删除对应 build-switch* 目录后重建
```

日常遥测见 [`docs/telemetry.md`](docs/telemetry.md)；底层崩溃的 nxlink 调试见 [`docs/nxlink-debug.md`](docs/nxlink-debug.md)。Windows 环境示例：`D:\NS\devkitPro`（MSYS `/opt/devkitpro`）。代理**非**运行时必需。

## 可选 NSP forwarder

Forwarder 基于官方 nx-hbloader **2.4.5**（保留红果 NRO 路径选择），链接包含 `--wrap=exit`。统一的对齐基础 Application ID 为 `0500ff00ffff1000`；NPDM、NACP 和最终 CNMT 均由同一路径生成。工具说明中的 `0500ff000ffff1000` 有 17 个十六进制位，数值超出 hacBrewPack 接受的 `0x0100000000000000..0x0fffffffffffffff` 范围，因此不能用于可打包路径。

```powershell
# 无密钥：准备并验证可分发输入包、manifest、README 和嵌套 SD NRO
& native\scripts\pack-nsp.ps1 -PrepareOnly
& native\scripts\pack-nsp.ps1 -VerifyOnly

# 有用户自有真实密钥时才打包；脚本不会显示密钥内容
& native\scripts\pack-nsp.ps1 `
  -ProdKeys D:\private\prod.keys `
  -HacBrewPack D:\NS\projects\hacBrewPack-hongguo\hacbrewpack
```

无密钥产物位于 `dist/native/forwarder-input/`（`pack-nsp.ps1 -PrepareOnly` 同时生成 `forwarder-input.zip`），桌面名在全部 16 个 NACP 语言槽均为 **红果原生**，版本来自 `native/VERSION`，16 个语言图标均已验证。它是 unsigned forwarder input，**不是伪 NSP**。`nsp-preflight-verify.txt` 由 `write-nsp-preflight.py` 以 UTF-8 写入，避免 PowerShell 5 破坏中文。最终正向打包还会校验 PFS0 条目边界、NCA 数量，以及包内 NCA 与 hacbrewpack 生成内容逐字节一致。

## 屏幕方向（0.1.7）

- 首页侧栏 **屏幕方向** 与播放器 **屏幕** 可随时切换：横屏、竖屏·顺时针、竖屏·逆时针。
- 选择写入 `sdmc:/switch/.hongguo-native/screen-orientation.txt`，播放中切换不停止 MPV。
- 整屏 UI 使用逻辑 720×1280 布局并映射到 Switch 固定 1280×720 输出；触控与方向键/摇杆按方向重映射。
- 播放器 **旋转** 与整屏方向**独立**：竖屏 UI 下仍可旋转视频流；实现上通过共享 `orientation_mapping` 变换 MPV 顶点（stride 5，UV 保留）与 NanoVG，不会在竖屏时强制 `video-rotate=0`。
- **未**做陀螺仪/自动旋转；真机竖屏触控与 Dock 横屏尚未在本机构建中验证。
- 系统软键盘/IME 为独立系统小程序，通常仍以横屏呈现；关闭键盘后应用保持用户选择的屏幕方向。

## 与 `bridge/` 的关系

- `bridge/`、`switch/`：**不变**，仍为 PC + WebApplet。
- `native/`：**新增**原生栈，安装路径与图标独立（自有 256×256 JPEG 图标）。

## 许可与第三方

GPL-3.0；mpv 核心代码致谢 wiliwili / borealis / cpr（见 [`deps/MANIFEST.md`](deps/MANIFEST.md)）。
