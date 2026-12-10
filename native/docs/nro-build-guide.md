# 红果 Switch 原生客户端：NRO 生成流程

本流程对应 `ly-wo/switch-hongguo` 的 `native/` 原生客户端，依据仓库现有脚本整理。公开版本由 `native/VERSION` 管理，目前为 `0.1.0`；它对应已完成真机播放验收的内部开发基线 `0.1.11`。

**最短路径：在当前电脑的仓库根目录执行 `native/scripts/build-native.ps1`，得到 `dist/native/hongguo-native.nro`。NRO 构建不需要 `prod.keys`，运行不需要 PC 桥接。**

## 1. 生成链路

```mermaid
flowchart TD
    A[源码与 native/VERSION] --> B[固定样例检查与主机回归测试]
    B --> C[CMake + Ninja 配置 Switch 工具链]
    C --> D[devkitA64 编译 C/C++ 并链接 ELF]
    E[标题、作者、版本] --> F[nacptool 生成 NACP]
    D --> G[elf2nro 打包]
    F --> G
    H[图标与 resources / RomFS] --> G
    G --> I[Release / Debug NRO]
    I --> J[格式、版本、SHA256 与安装包校验]
    J --> K[复制到 SD 卡并在完整应用模式验收]
```

这是推荐验收顺序。Windows 包装脚本实际先构建和校验，再执行主机测试；可以按下文先单独运行测试。仅生成了 NRO 文件，不代表整个构建命令成功，应确认最终退出码和测试结果。

底层打包规则见 [`../CMakeLists.txt`](../CMakeLists.txt)：先生成 `hongguo-native.elf`，再通过 `nacptool --create` 生成应用元数据，最后由 `elf2nro` 将 ELF、图标、NACP 与资源合成 NRO。网页、EXE 或现成 NSP 不能通过修改扩展名变成可运行 NRO。

## 2. 当前 Windows 环境

| 项目 | 当前路径 / 要求 |
|---|---|
| 发布仓库 | `D:\Projects\dm\ns\switch-hongguo` |
| 本地构建脚本 | `native\scripts\build-native.ps1` |
| MSYS Bash | `D:\NS\msys64\usr\bin\bash.exe` |
| devkitPro | `D:\NS\devkitPro`，MSYS 内映射为 `/opt/devkitpro` |
| Switch 编译器 | devkitA64 / `aarch64-none-elf-g++` |
| 构建工具 | CMake、Ninja、pkg-config、libnx 工具（含 nacptool、elf2nro） |
| 测试环境 | WSL Linux，含 Bash、CMake、g++、make；脚本使用默认 WSL 发行版 |
| 主要 Switch 包 | `switch-dev`、`switch-libmpv`、`switch-curl`、`switch-ffmpeg`、`switch-sdl2` |
| 第三方源码 | `native/deps/` 已随仓库保存，包括 Borealis、CPR、pystring |

当前 PowerShell 脚本内写有 `D:\NS` 的工具路径，在其他电脑上不能只复制脚本就假设可用。新机器优先使用后面的官方 Linux 容器流程；继续使用 Windows 时，先安装工具链并对应调整脚本路径。

使用 devkitPro 官方 `switch-libmpv`。不要直接替换成其他项目的旧版 patched libmpv；该项目的链接与播放验证以当前官方库为基础。

## 3. 本机一键生成

在 PowerShell 中执行：

```powershell
Set-Location 'D:\Projects\dm\ns\switch-hongguo'
Get-Content .\native\VERSION

# 可选：先单独执行主机回归测试
powershell -NoProfile -ExecutionPolicy Bypass -File .\native\scripts\build-native.ps1 -HostTestsOnly

# 日常发布版构建（结束前也会执行主机测试）
powershell -NoProfile -ExecutionPolicy Bypass -File .\native\scripts\build-native.ps1
```

需要调试版本时，任选相应命令：

```powershell
# 同时生成 Release、Debug NRO 及调试 ELF
powershell -NoProfile -ExecutionPolicy Bypass -File .\native\scripts\build-native.ps1 -WithDebug

# 只构建 Debug
powershell -NoProfile -ExecutionPolicy Bypass -File .\native\scripts\build-native.ps1 -DebugOnly

# 工具链或 CMake 配置变更后，删除对应构建目录并重新编译
powershell -NoProfile -ExecutionPolicy Bypass -File .\native\scripts\build-native.ps1 -Clean -WithDebug
```

`-Clean` 会删除脚本选中的 `native/build-switch*` 构建目录，执行前确认该目录只有可重建的编译产物。日常增量构建不需要这个参数。

### 输出位置

| 文件 | 用途 |
|---|---|
| `dist/native/hongguo-native.nro` | 正式运行用 Release NRO |
| `dist/native/sd_install/switch/hongguo-native/hongguo-native.nro` | 按 SD 目录结构放置的同一份 NRO |
| `dist/native/hongguo-native-sd-install.zip` | Windows 本地生成的 SD 安装包 |
| `dist/native/build-verify.txt` | 版本、NRO 格式和 SHA256 检查记录 |
| `dist/native/debug/hongguo-native-debug.nro` | Debug NRO，仅使用 Debug 构建选项时生成 |
| `dist/native/debug/hongguo-native.elf` | 与 Debug NRO 对应的符号文件，保留用于分析崩溃 |
| `dist/native/debug/build-verify.txt` | Debug 校验记录 |

Windows `Compress-Archive` 生成的 ZIP 可能采用反斜线条目名。当前本地安装优先复制 `sd_install` 文件夹内容；跨平台公开分发优先使用 Linux CI 生成并校验过的 ZIP。

## 4. Linux / 容器构建

在安装了 Docker 的 Linux 或 WSL 环境中，从仓库根目录操作。当前电脑是否有 Docker 不属于本流程的前置假设；没有时可直接用 GitHub Actions。

先在主机准备并运行主机测试：

```bash
sudo apt-get update
sudo apt-get install -y cmake ninja-build g++ make pkg-config
bash native/scripts/validate-fixtures.sh
HONGGUO_PARALLEL_JOBS=4 bash native/scripts/run-host-tests.sh
```

在官方 devkitPro 容器内构建，产物输出到仓库外的新建空目录：

```bash
artifact_dir="$(mktemp -d /tmp/hongguo-artifacts.XXXXXX)"
docker run --rm \
  -v "$PWD:/work" \
  -v "$artifact_dir:/out" \
  -w /work \
  -e HONGGUO_CI_OUT=/out \
  -e HONGGUO_PARALLEL_JOBS=4 \
  -e GITHUB_SHA="$(git rev-parse HEAD)" \
  devkitpro/devkita64:20251117 \
  bash -lc 'apt-get update -qq && apt-get install -y -qq cmake ninja-build python3 zip pkg-config git && bash native/scripts/build-ci.sh'
printf '产物目录：%s\n' "$artifact_dir"
```

脚本会安装或更新 Switch 依赖，构建 Release 和 Debug，生成安装包、未签名 forwarder 输入包、构建清单与校验和。容器默认用户可能使挂载目录中的新文件归 root 所有。

`HONGGUO_CI_OUT` 必须是仓库外的绝对路径且为空；省略时脚本自动在 `/tmp` 创建新目录。不要把它设为仓库根目录、用户主目录或已有产物目录。

镜像标签固定，但脚本会执行 `dkp-pacman -Syu`，因此依赖包版本可能随构建时间变化。实际版本记录在 `build-manifest.json`，当前流程不保证跨日期二进制逐字节一致。

## 5. GitHub Actions 自动生成

工作流入口：[`.github/workflows/build.yml`](../../.github/workflows/build.yml)。

| 触发方式 | 行为 |
|---|---|
| 推送分支 / Pull Request | 主机测试 → Switch 构建 → 上传 Actions Artifact |
| Actions 页面手动 Run workflow | 同上，生成 Artifact；当前工作流不会自动发布 Release |
| 推送新标签 `vX.Y.Z` | 同上，通过后创建并发布 GitHub Release |

操作路径：仓库 **Actions → build → Run workflow**，选择分支并运行；成功后进入该次运行的 **Artifacts** 下载 `hongguo-native-<commit SHA>`。有已成功发布的标签时，也可直接在 [Releases](https://github.com/ly-wo/switch-hongguo/releases) 下载。

发布新版本时，先更新 `native/VERSION`，完成提交和验证，再创建与版本完全一致的新标签。已有 `v0.1.0` 不要重复创建或覆盖。例如未来发布 `0.1.1` 时：

```bash
# 前提：native/VERSION 已改为 0.1.1，并已提交、通过检查
git push origin main
git tag -a v0.1.1 -m "Release v0.1.1"
git push origin v0.1.1
```

标签内容与 `native/VERSION` 不一致时 CI 会失败。已发布 Release 的资产不会被工作流自动覆盖。自动构建通过也不等于已通过 Switch 真机验收。

### CI 产物（以 0.1.0 为例）

```text
hongguo-native-0.1.0.nro
hongguo-native-debug-0.1.0.nro
hongguo-native-debug-0.1.0.elf
hongguo-native-0.1.0-sd-install.zip
forwarder-input-0.1.0.zip
build-manifest.json
SHA256SUMS
```

`forwarder-input-*.zip` 是未签名的桌面入口打包输入，**不是 NSP 安装包**；普通 NRO 用户只需要 Release NRO 或 SD 安装 ZIP。

## 6. 产物检查

Windows 本地构建完成后：

```powershell
Get-Content .\dist\native\build-verify.txt
Get-FileHash .\dist\native\hongguo-native.nro -Algorithm SHA256
```

CI 的完整产物下载到同一目录后，在 Linux / WSL 执行：

```bash
# /path/to/artifacts 替换为解压后的产物目录
bash native/scripts/verify-artifacts.sh /path/to/artifacts 0.1.0
```

完整校验包含：NRO 的 `NRO0` 格式标识、内嵌 NACP 版本、必要产物非空、SHA256 清单，以及 SD ZIP 中 `switch/hongguo-native/hongguo-native.nro` 与独立发布 NRO 一致。只下载一个 NRO 时不能运行要求全部七个文件的完整产物校验。

## 7. 安装与真机验收

1. 关闭正在运行的红果应用，备份 SD 卡上的旧 NRO。
2. 把正式版复制到 `sdmc:/switch/hongguo-native/hongguo-native.nro`。下载的版本化文件需要改成这个固定文件名；SD 安装包已经包含正确目录结构。
3. 已安装「红果原生」HOME forwarder 时，直接从 HOME 打开。仅更新 NRO 通常不需要重装这个入口。
4. 未安装入口时，使用完整 Application 模式的 hbmenu / sphaira 启动。相册 Applet 模式会被应用拦截，不能用来验收播放器。
5. 验证进入首页、选剧和选集、画面与声音、暂停、拖动进度、全屏控件隐藏/恢复、自然播完自动下一集、按 B 返回。横竖屏布局与触控需分别做真机验证。
6. 若异常，保留本次 NRO、匹配的 Debug ELF、构建清单和设备日志，再恢复已验证的旧 NRO。

编译、主机测试与格式校验只能检查各自覆盖的范围，不能代替视频解码、GPU 合成和控制器交互的真机验证。

## 8. 常见失败定位

| 现象 | 先检查 |
|---|---|
| MSYS bash not found | Windows 脚本中的固定 `D:\NS` 路径与实际安装位置 |
| CMake 找不到 mpv / Switch 库 | devkitPro 包是否安装，`DEVKITPRO` 与 Switch pkg-config 路径是否正确 |
| NRO 已生成但命令失败 | 后续 WSL 主机测试的错误；不要忽略命令退出码 |
| WSL 缺少 g++ / make | 实际默认 WSL 发行版中的构建工具，而非只检查 Windows 工具 |
| 输出目录被拒绝 | CI 输出目录是否为空、是否位于仓库之外 |
| 标签版本不匹配 | `vX.Y.Z` 是否等于 `v` 加 `native/VERSION` |
| Actions 没有启动任何步骤 | 查看 GitHub 的运行注释、账号计费和 Actions 权限；它不是编译器错误 |
| 手动运行成功但没有 Release | 当前 Release job 仅响应标签 push；手动运行下载 Artifact |
| 相册入口出现英文诊断页 | 改用完整应用模式，不必重新打包 NRO |
| 编译成功但播放黑屏 | 读取播放日志并复现，区分媒体请求、解码与图形合成问题 |

相关资料：[原生客户端说明](../README.md)、[应用模式检查](application-mode-guard.md)、[遥测日志](telemetry.md)、[nxlink 调试](nxlink-debug.md)。
