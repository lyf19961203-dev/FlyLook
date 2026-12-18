<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Windows 设计师极速缩略图 + 矢量无损看图 + PDF 拖拽排序删除 + CAD 原生预览 · 零第三方依赖 · 整包仅 439 KB</b></p>
  <p>
    <a href="https://lyf19961203-dev.github.io/FlyLook/">官方下载页</a> ·
    <a href="README_EN.md">English</a> ·
    <a href="#快速开始">快速开始</a> ·
    <a href="#支持格式一览">支持格式</a> ·
    <a href="#实测性能对比">性能实测</a> ·
    <a href="CHANGELOG.md">更新日志</a>
  </p>
  <p>
    <img alt="Platform" src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-007AFF?style=flat-square" />
    <img alt="Dependencies" src="https://img.shields.io/badge/Dependencies-Zero-34C759?style=flat-square" />
    <img alt="License" src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" />
    <img alt="Language" src="https://img.shields.io/badge/C%2B%2B17-Direct2D%20Native-orange?style=flat-square" />
  </p>
</div>

---

## 为什么做 FlyLook？

Windows 10/11 资源管理器默认无法预览 `.ai`、`.psd`、`.eps`、`.cdr`、`.sketch`、`.fig`、`.dds` 等设计师常用源文件；而常见的第三方看图软件或插件往往存在广告弹窗臃肿、重度依赖外置 Ghostscript、超大文件加载卡顿、以及无法快速按空格核对全图尺寸的痛点。

**FlyLook** 从零采用原生 C++17 / Direct2D / Win32 COM 编写，彻底解决上述所有问题：

- **真正零依赖**：不依赖 Ghostscript、ImageMagick、.NET、Electron 或 VC++ 运行库，整套产品仅两个极小原生文件（`FlyLook.exe` + `FlyLook.dll`，压缩后仅 **439 KB**）。
- **纯矢量无限无损放大 & 1600% 防黑屏**：`.ai` / `.pdf` / `.svg` / `.dxf` 放大任意倍数自动按可见视口矢量重渲染，文字线条永无马赛克；GPU 视口裁剪支持稳定放大至 `1600%`，告别高倍黑屏。
- **多页 PDF 拖拽排序与删除页面**：点击顶部「整理页面」即可拖拽重排页序、删除多余页、`Ctrl+Z` 撤销，并以 ISO 32000-1 无损增量更新保存（零画质/字体损失）。
- **新增 CAD 原生预览（`.dwg` / `.dxf` / `.dwf`）**：零依赖原生支持 AutoCAD `.dwg` 内嵌预览、纯 C++ Direct2D `.dxf` 矢量渲染（同样支持无损放大）与 `.dwf`，总覆盖 **26 种**设计/CAD/图片格式。
- **独立钩子微线程 + 全 GPU Direct2D 硬件加速**：全局空格钩子独立运行于零阻塞微线程（`< 0.05 ms`）；看图与 4 线程并行子文件夹画廊全走显卡显存纹理，待机托盘仅 **~2 MB**。
- **软件内检查更新 + 零中断热升级**：内置原生 `WinHTTP` 在线检测与 NTFS 原地热替换引擎，点击「检查更新 → 立即热更新」即可在线升级，免重下离线包。
- **可拖拽响应式多主题主界面**：内置 **纸艺暖白 / 极简浅色 / 暗房深灰 / 自动** 4 档主题，主窗支持自由缩放与自适应排布；主页精炼呈现 8 种最高频格式，其余 18 种专业/CAD 格式收入折叠抽屉；看图顶栏内置直达「设置」入口。

<div align="center">
  <img src="assets/themes-preview.png" alt="FlyLook 3 Designer Themes: Atelier, Apple Light, Studio Dark" width="840" />
  <br /><br />
  <img src="assets/pdf-organizer-preview.png" alt="FlyLook Multi-Page PDF Drag-to-Reorder & Delete Organizer" width="760" />
  <br /><br />
  <img src="assets/folder-preview.png" alt="FlyLook Folder Grid Quick Preview" width="760" />
</div>

---

## 快速开始

### 方式一：直接下载发布版（推荐）

1. 打开 **[官方下载主页](https://lyf19961203-dev.github.io/FlyLook/)**（提供国内加速 + GitHub 直连双通道）或前往 [GitHub Releases](../../releases/latest) 下载最新 `FlyLook-v1.5.0-win64.zip` 并解压。
2. 双击运行 **`FlyLook.exe`**，点击 **「一键安装并生效」** 即可启用；之后新版本直接在软件内点击 **「检查更新 → 立即热更新」** 即可在线升级！点击 **「设为默认看图」** 可一键将常见图片双击关联至 FlyLook。

### 方式二：命令行静默管理

```powershell
.\FlyLook.exe --install                 # 一键安装缩略图 + 启动空格高清快看托盘
.\FlyLook.exe --refresh                 # 无感清空系统缩略图缓存（不重启资源管理器）
.\FlyLook.exe --preview "poster.ai"     # 命令行直接打开高清预览窗
.\FlyLook.exe --uninstall               # 彻底卸载并还原所有注册表项
```

### 按空格高清快看快捷键

| 操作 / 快捷键 | 功能 |
| :--- | :--- |
| **`Space` / `Esc`** | 秒开 / 秒关高清悬浮看图窗（严格仅在文件列表焦点生效，绝不误触搜索/重命名） |
| **`Shift + 滚轮`（或 `Alt + 滚轮` / `PgUp` / `PgDn`）** | 多页 PDF / 多画板 AI / 多页 CDR / 多帧 TIFF 快捷翻页 |
| **滚轮 / `+` / `-` / 双击** | 围绕指针无级缩放（10%–800%）/ 切换 `1:1` 与适应窗口 |
| **`←` / `→`（或 `↑` / `↓`）** | 按资源管理器当前排序切换上 / 下一张文件 |
| **`Enter` / `F`** | 用默认设计软件打开并关闭预览 / 窗口最大化切换 |

---

## 支持格式一览

| 类别 | 格式 | 顶部色带 | 零依赖原生解析引擎 |
| :--- | :--- | :---: | :--- |
| **平面矢量 / 印刷** | `.ai` | 🟠 `AI` | Head/Tail SIMD XMP 极速缩略图 + WinRT PDF 2200px 高清矢量与物理 mm 尺寸 |
| **文档 / 印刷稿** | `.pdf` | 🔴 `PDF` | Head/Tail SIMD XMP 极速通道 + WinRT PDF 无压缩 BMP 渲染与多页翻页 |
| **矢量封装** | `.eps` | 🟣 `EPS` | **自研 5 级零依赖引擎**：XMP → Photoshop 8BIM → DOS TIFF/WMF → ASCII EPSI → 纯 C++ Direct2D PostScript 矢量渲染 |
| **网页矢量** | `.svg` | 🟢 `SVG` | Direct2D 1.1 WARP 原生 SVG DOM 渲染（无头安全、任意高清无损缩放） |
| **CorelDRAW** | `.cdr` | 🟢 `CDR` | `META-INF/metadata.xml` 真实物理尺寸（mm / m）+ CMYK/DPI + 内嵌预览与多页提取 |
| **位图 / 后期** | `.psd` / `.psb` | 🔵 `PSD` / `PSB` | 8BIM 极速缩略图 + **2 MB 滑动流式合成图解码**（支持 888 MB – 4 GB+ 超大文件 2200px 高清与色域/位深） |
| **UI / 插画** | `.sketch` / `.fig` | 🟡 / 🟣 | ZIP 容器 `previews/preview.png` / `thumbnail.png` 秒级提取 |
| **Affinity 套件** | `.afdesign` / `.afphoto` / `.afpub` | 🔵 / 🟣 / 🟠 | 原生扫描内嵌 `PNG` 预览流提取 |
| **3D / 游戏贴图** | `.tga` / `.hdr` / `.dds` | ⚫ / 🟣 / 🟢 | 原生 RLE/Raw TGA 解码、RGBE Radiance HDR 色调映射、WIC + 未压缩 RGBA/BGRA DDS |
| **工程制图 / CAD** | `.dwg` / `.dxf` / `.dwf` | 🩵 `DWG` / `DXF` / `DWF` | AutoCAD DWG 内嵌预览解析 + **纯 C++ Direct2D DXF 矢量渲染（支持无限无损缩放）** + DWF 预览提取 |
| **普通图片（纯净保护）** | `.jpg` `.png` `.webp` `.gif` `.bmp` `.tif` `.heic` `.avif` | *(无条)* | 缩略图走 Windows 原生引擎保持纯净；空格快看支持 EXIF 自动旋转与透明棋盘格 |

---

## 实测性能对比

在真实商业设计目录（含 721 MB `.ai`、888 MB `.psd`、多张超长手环矢量稿与高精印刷 `.pdf`）下实测：

| 测试场景 | 优化前耗时 | FlyLook 耗时 | 提速倍率 |
| :--- | :---: | :---: | :---: |
| **大型活动目录缩略图（29 个源文件，含 721 MB `.ai`）** | `5,577 ms` | **`34.0 ms`** | **164×** |
| **单张超精印刷稿缩略图（`210×75cm` `.pdf`）** | `1,895 ms` | **`1.81 ms`** | **1,047×** |
| **全套物料目录缩略图（43 个设计源文件）** | `4,170 ms` | **`96.7 ms`**（热盘 `44.7 ms`） | **43×–93×** |
| **46.8 MB 复杂矢量 `.eps`（零 Ghostscript）** | 依赖外置进程 | **`24 ms`** | 零进程启动开销 |
| **空格高清快看后台托盘常驻内存** | 常见托管工具 ~150 MB | **`~1.7–2.5 MB`** | 极致轻量 |

---

## 从源码编译

只需安装轻量级 [Zig](https://ziglang.org/) 编译器（无需安装数 GB 的 Visual Studio）：

```powershell
# 1. 使用 winget 安装 Zig（如尚未安装）
winget install zig.zig

# 2. 一键编译 FlyLook.dll、FlyLook.exe 并生成发布 ZIP
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1

# 3. 命令行一键安装测试
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1
```

---

## 常见问题 (FAQ)

<details>
<summary><b>Q1：为什么部分 <code>.cdr</code> 文件的空格全图预览相对偏柔和？</b></summary>
CorelDRAW 保存 <code>.cdr</code> 时在文件内部默认只嵌入了一张 <code>512×256</code> 左右的预览位图（<code>previews/thumbnail.png</code>），完整矢量数据为私有二进制格式。FlyLook 为了坚持「零第三方依赖、不启动 CorelDRAW 进程」原则，直接读取其内嵌预览并在底部信息栏准确解析显示真实的物理尺寸（如 <code>6000 × 3000 mm</code>）、CMYK 与 DPI 信息。
</details>

<details>
<summary><b>Q2：安装后会修改我双击打开 AI / PS / PDF 的默认软件吗？</b></summary>
不会。FlyLook 仅注册缩略图提供程序与空格快捷预览，完全不修改任何文件关联（<code>UserChoice</code>）或默认打开方式。
</details>

<details>
<summary><b>Q3：支持云同步盘（如网盘同步盘 / OneDrive）目录吗？</b></summary>
支持！凡是已同步到本地（设为「始终保留在此设备上」）的文件均可毫秒级出图与空格高清预览。
</details>

---

## 代码签名与隐私政策

本项目严格遵守开源安全与隐私原则：**100% 本地离线解析与编辑，零遥测、零数据收集**。免费开源代码签名流程由 [SignPath.io](https://signpath.io) 与 [SignPath Foundation](https://signpath.org) 支持，详见 [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md)。

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源，欢迎提交 Issue、PR 或分享给更多设计师朋友！
