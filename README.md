# hongguo-switch

红果短剧（[hongguo-drama](https://github.com/jackotom/hongguo-drama)）的 **Nintendo Switch Homebrew** 移植。许可：**GPL-3.0**（见 [LICENSE](LICENSE)、[NOTICE](NOTICE)）。

**主交付物**为 Switch 原生客户端 [`native/`](native/)（Borealis + **libmpv**，直连官网公开页，**无需 PC**）。历史 **Web 桥接**栈（`bridge/`、`switch/`）仍保留在仓库中供参考，**不再是主要路径**。

## 版本与 CI

| 项 | 说明 |
|----|------|
| **公开发布号** | `native/VERSION`（首发 **v0.1.0**） |
| **开发验收基线** | 真机调试在内部 **v0.1.11** 代码线上完成；公开发布从 **0.1.0** 重新编号，功能对应当前原生栈 |
| **GitHub Actions** | [`.github/workflows/build.yml`](.github/workflows/build.yml)：推送/PR/标签 `v*`/`workflow_dispatch` |
| **下载发布包** | 在 [GitHub Releases](https://github.com/ly-wo/switch-hongguo/releases) 取对应标签的 NRO、SD 安装 ZIP、校验和与 `build-manifest.json` |

打标签 **`vX.Y.Z`** 时须满足 **`v` + `native/VERSION`**（例如 `v0.1.0`）。CI 在 Ubuntu 上跑主机回归测试，在官方 **`devkitpro/devkita64:20251117`** 容器内交叉编译 Release/Debug NRO；**不涉及** `prod.keys` 或 NSP 打包。

### 本地构建（Linux / WSL）

```bash
# 主机测试（g++，无需 devkitPro）
bash native/scripts/run-host-tests.sh

# Switch 产物（需 devkitPro 环境或上述 Docker 镜像）
export HONGGUO_CI_OUT=/tmp/hongguo-out
bash native/scripts/build-ci.sh
```

Windows 开发者仍可使用 `native/scripts/build-native.ps1`（MSYS devkitPro）。详见 [`native/README.md`](native/README.md)。

完整操作步骤见 [NRO 生成流程](native/docs/nro-build-guide.md)：环境准备、本机与 CI 构建、产物校验、SD 安装和真机验收。

### 真机验收（原生栈，非 CI 保证）

在开发基线上已确认：**画面、音频、全屏、自动下一集**等行为可用。**竖屏握持 / 触控**与部分 UI 细节**未**作为公开发布承诺；请勿假定竖屏硬件已完整验收。

---

## 两条交付路径（请区分）

| 路径 | 目录 / 产物 | 说明 |
|------|-------------|------|
| **原生客户端（主）** | [`native/`](native/) | Borealis + libmpv；安装与操作见 [`native/README.md`](native/README.md) |
| **Web 桥接（遗留）** | `bridge/`、`switch/` | libnx 启动器 + **局域网 Node 桥接** + **WebApplet** HTML5 |

---

**Web 桥接路径** 依赖同一局域网内的 PC 桥接服务，不是官方客户端，不提供付费解锁、CENC 解密或桌面版全部来源。播放为 **WebApplet 内 HTML5 `<video>`**，**非** mpv 原生管线。

## 架构（Web 桥接）

| 组件 | 作用 |
|------|------|
| **Switch NRO**（libnx） | 配置 PC 桥接 IPv4/端口；启动系统 **WebApplet** 打开桥接页 |
| **LAN Node 桥接**（`bridge/`） | 官网公开网页取址；中文桥接页 |
| **WebApplet** | 渲染桥接页；视频经 `/api/stream` 代理官网明文 MP4 |

默认：`http://<PC局域网IP>:8765/`

## 快速启动桥接（PC，遗留）

解压后运行根目录 **`Start-Bridge.cmd`**（或 `cd bridge && node server.js`）。环境变量与代理说明见历史文档；桥接 UI 更新后需重启 Node 并硬刷新浏览器。

Switch 启动器 **X** 填写 PC 局域网 IPv4，端口 **8765**，**A** 打开浏览页。

## 测试

- **原生主机回归**：`native/scripts/run-host-tests.sh`（固定 HTML 在 `native/host-tests/fixtures/`）
- **桥接 Node 测试**（遗留）：`scripts/run-tests.ps1`

## 上游

- [jackotom/hongguo-drama](https://github.com/jackotom/hongguo-drama)（GPL-3.0）

## 限制

- 片源与可用集数以平台为准；不解锁付费集
- 社区研究用途；非官方客户端
