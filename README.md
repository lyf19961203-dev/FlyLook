<div align="center">
  <img src="assets/logo.png" alt="Fly Picture Logo" width="108" height="108" />
  <h1>Fly Picture</h1>
  <p><b>Windows 设计师极速缩略图 + 按空格高清看图套件 · 15 种专业格式 · 零第三方依赖 · 整包仅 323 KB</b></p>
  <p>
    <a href="README_EN.md">English</a> ·
    <a href="#快速开始">快速开始</a> ·
    <a href="#支持格式一览">支持格式</a> ·
    <a href="#实测性能对比">性能实测</a> ·
    <a href="#从源码编译">源码编译</a> ·
    <a href="CHANGELOG.md">更新日志</a>
  </p>
  <p>
    <img alt="Platform" src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-0067C0?style=flat-square" />
    <img alt="Dependencies" src="https://img.shields.io/badge/Dependencies-Zero-10A34A?style=flat-square" />
    <img alt="License" src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" />
    <img alt="Language" src="https://img.shields.io/badge/C%2B%2B17-Native%20Win32%20COM-orange?style=flat-square" />
  </p>
</div>

---

## 为什么做 Fly Picture？

Windows 10/11 资源管理器默认无法预览 `.ai`、`.psd`、`.eps`、`.cdr`、`.sketch`、`.fig`、`.dds` 等设计师常用源文件；而市面上常见的传统看图工具或第三方扩展往往存在以下痛点：

- **广告臃肿 / 绑定流氓组件**：商业看图软件常伴随弹窗、后台驻留或劫持默认关联。
- **重度依赖外部软件**：老牌开源插件（如 SageThumbs）必须额外安装体积庞大的 **Ghostscript** 才能看 `.eps`/`.ai`/`.pdf`，且容易导致资源管理器缩略图崩溃、小图标错乱或劫持普通图片预览。
- **超大源文件卡顿**：动辄数百 MB 的 `.ai` / `.pdf` / `.psd` 文件夹，打开要等 5–10 秒才能逐张加载。
- **源文件与普通图片傻傻分不清**：没有视觉区分，且手环、横幅、易拉宝等极端长宽比文件容易丢掉右下角软件角标。

**Fly Picture** 从零用原生 C++17 / Win32 COM 编写，彻底解决上述所有问题：

- **真正零依赖**：不依赖 Ghostscript、ImageMagick、.NET、Electron 或 VC++ 运行库，整套产品仅两个极小原生文件（`FlyPicture.exe` + `FlyPicture.dll`，压缩后仅 **323 KB**）。
- **全新「按空格高清快看」（零依赖取代 QuickLook）**：在资源管理器或桌面选中任意设计稿/图片，按 **空格键** 秒开无边框暗色高清大图——支持滚轮缩放、拖拽、方向键切图、多页 `.pdf`/`.ai` 翻页，底部信息栏直显**精确物理尺寸（mm）/ 像素尺寸 / 色彩模式与位深 / 文件大小**，常驻内存仅约 **2–4 MB**！
- **100×–1,000× 缩略图极速加载**：内置 SIMD 级头尾 XMP 极速扫描引擎 + 原生 5 级 EPS 渲染器 + 持久化 WIC/Direct2D 渲染管线，700 MB 级 `.ai` 与多页 `.pdf` 毫秒级出图。
- **设计师专属视觉辨识**：
  - **2345 风格顶部彩色格式条**：一眼区分 `.ai` / `.pdf` / `.psd` / `.cdr` / `.eps` / `.svg` 等源文件；普通图片（`.jpg` / `.png` / `.webp` / `.gif` / `.tif` 等）100% 走 Windows 原生引擎，保持纯净无条。
  - **极端比例智能补白卡片**：超宽手环（25×1.9cm）、超长易拉宝（80×200cm）完整展示，不再丢失右下角软件图标。
  - **动态保留原生软件角标**：自动读取你电脑上已安装的 Illustrator / Photoshop / Acrobat / CorelDRAW 等软件原生图标，绝不篡改双击打开方式，同时修正「详细信息 / 另存为」窗口的 16×16 小图标显示。
- **纯用户态绿色安装 & 无感清缓存**：完全基于 `HKCU` 注册表，**无需管理员（UAC）权限**，采用 Windows 官方 `thumbcache.dll` COM 接口无感清空缩略图缓存（不重启资源管理器、不关文件夹），随时一键无痕卸载。

<div align="center">
  <img src="assets/viewer-preview.png" alt="Fly Picture Spacebar HD Quick Preview" width="760" />
  <br /><br />
  <img src="assets/ui-preview.png" alt="Fly Picture Control Panel" width="520" />
</div>

---

## 快速开始

### 方式一：直接下载发布版（推荐）

1. 前往 [Releases](../../releases) 下载最新的 `FlyPicture-vX.Y.Z-win64.zip`（如 `FlyPicture-v1.0.1-win64.zip`）并解压。
2. 双击运行 **`FlyPicture.exe`**，点击 **「一键安装 / 应用设置」** 即可生效！

> **提示**：全程无需管理员权限；安装后会自动在开始菜单创建 `Fly Picture` 快捷方式，随时可重新打开调整偏好设置或一键卸载。

### 方式二：命令行静默部署

```powershell
# 命令行静默管理
.\FlyPicture.exe --install                 # 一键安装缩略图 + 启动空格高清看图托盘
.\FlyPicture.exe --refresh                 # 无感清空系统缩略图缓存（不重启资源管理器）
.\FlyPicture.exe --preview "poster.ai"     # 命令行直接打开高清预览窗
.\FlyPicture.exe --uninstall               # 彻底卸载并还原所有注册表项
```

### 空格高清看图快捷键

| 操作 / 快捷键 | 功能 |
| :--- | :--- |
| **`Space` / `Esc`** | 秒开 / 秒关高清悬浮看图窗（严格仅在文件列表焦点生效，绝不误触搜索/重命名） |
| **`←` / `→`（或 `↑` / `↓`）** | 按资源管理器当前排序切换上 / 下一张文件 |
| **`PgUp` / `PgDn`（或 `[` / `]`）** | 多页 PDF / 多画板 AI / 多帧 TIFF 翻页 |
| **滚轮 / `+` / `-` / 双击** | 围绕鼠标位置无级缩放（10%–800%）/ 切换 `1:1` 与适应窗口 |
| **`Enter` / `F`** | 用默认设计软件打开并关闭预览 / 窗口最大化切换 |

---

## 支持格式一览

| 类别 | 格式 | 顶部色条 | 零依赖原生解析引擎 |
| :--- | :--- | :---: | :--- |
| **平面矢量 / 印刷** | `.ai` | 🟠 `AI` | Head/Tail SIMD XMP 极速通道 → 嵌入式 PDF WinRT 渲染回退 |
| **文档 / 印刷稿** | `.pdf` | 🔴 `PDF` | Head/Tail SIMD XMP 极速通道 → Windows 原生 WinRT PDF 无压缩 BMP 渲染 |
| **矢量封装** | `.eps` | 🟣 `EPS` | **自研 5 级零依赖引擎**：XMP → Photoshop 8BIM → DOS TIFF/WMF → ASCII EPSI → 纯 C++ Direct2D PostScript 矢量渲染 |
| **网页矢量** | `.svg` | 🟢 `SVG` | Direct2D 1.1 WARP 原生 SVG DOM 渲染（无头安全、零 GPU 驱动兼容问题） |
| **CorelDRAW** | `.cdr` | 🟢 `CDR` | RIFF / ZIP 容器内置 `preview.png` / `thumbnail.png` / `DISP` / `BMP` 极速提取 |
| **位图 / 后期** | `.psd` / `.psb` | 🔵 `PSD` / `PSB` | 原生 Photoshop 8BIM `1036`/`1033` 缩略图块 + 合成图像解析（支持 4 GB+ 大文件） |
| **UI / 插画** | `.sketch` / `.fig` | 🟡 / 🟣 | ZIP 容器 `previews/preview.png` / `canvas.png` / `thumbnail.png` 秒级提取 |
| **Affinity 套件** | `.afdesign` / `.afphoto` / `.afpub` | 🔵 / 🟣 / 🟠 | 原生扫描内嵌 `PNG` 预览流提取 |
| **3D / 游戏贴图** | `.tga` / `.hdr` / `.dds` | ⚫ / 🟣 / 🟢 | 原生 RLE/Raw TGA 解码、RGBE Radiance HDR 色调映射、WIC + 未压缩 RGBA/BGRA DDS 解析 |
| **普通图片（纯净保护）** | `.jpg` `.png` `.webp` `.gif` `.bmp` `.tif` | *(无条)* | 强制交还 Windows 原生 `PhotoMetadataHandler`，清爽无干扰 |

---

## 实测性能对比

在真实设计师商业素材目录（含 721 MB `.ai`、63 MB `.psd`、多张超长手环矢量稿与高精印刷 `.pdf`）下，通过 Windows 真实 `IThumbnailProvider` 管线实测冷启动全目录加载耗时：

| 测试场景 | 优化前耗时 | Fly Picture v1.0 耗时 | 提速倍率 |
| :--- | :---: | :---: | :---: |
| **大型商业活动目录（29 个源文件，含 721 MB `.ai`）** | `5,577 ms` | **`34.0 ms`** | **164×** |
| **单张超精印刷稿（`210×75cm` `.pdf`）** | `1,895 ms` | **`1.81 ms`** | **1,047×** |
| **全套物料目录（43 个设计源文件）** | `4,170 ms` | **`96.7 ms`**（热盘 `44.7 ms`） | **43×–93×** |
| **46.8 MB 复杂矢量 `.eps`（零 Ghostscript）** | 依赖外置进程 | **`24 ms`** | 零进程启动开销 |

> 配合 Windows 系统自带的 `thumbcache` 持久化机制，打开过一次的文件夹在后续访问时几乎可实现 0 延迟秒开。

---

## 核心技术亮点

1. **三段式 SIMD XMP 极速定位**：对 `.ai` / `.pdf` 仅按需读取文件头 96 KB、文件尾 128 KB 与中头 512 KB，配合 `memchr` 快速定位 `<xmpGImg:image>` Base64 JPEG 缩略图，避免把几百 MB 的源文件整个扫进内存。
2. **Win11 沙箱 `DllHost.exe` 零崩溃架构**：
   - 自动为 `%LocalAppData%\FlyPicture` 配置 `ALL APPLICATION PACKAGES` / `RESTRICTED` 读取执行权限（ACL），完美兼容 Windows 11 沙箱宿主进程。
   - 内置持久 MTA 线程锚点、线程安全单实例 WIC 工厂与持久 Direct2D WARP 渲染上下文，彻底杜绝并发加载海量缩略图时的 COM 崩溃。
3. **动态 ProgID 优先级接管**：自动识别并适配已安装设计软件（如 CorelDRAW 27、Photoshop、Acrobat）在 `HKLM` 中注册的高优先级 ProgID，同时保留用户原本的双击默认打开程序。

---

## 从源码编译

只需安装轻量级 [Zig](https://ziglang.org/) 编译器（无需安装数 GB 的 Visual Studio）：

```powershell
# 1. 使用 winget 安装 Zig（如尚未安装）
winget install zig.zig

# 2. 一键编译 FlyPicture.dll、FlyPicture.exe 并生成发布 ZIP
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1

# 3. 命令行一键安装测试
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1
```

编译产物位于 `build/FlyPicture.dll`、`build/FlyPicture.exe`，发布压缩包位于 `dist/FlyPicture-v1.0.0-win64.zip`。

---

## 常见问题 (FAQ)

<details>
<summary><b>Q1：安装后会修改我双击打开 AI / PS / PDF 的默认软件吗？</b></summary>
不会。Fly Picture 仅注册缩略图提供程序（<code>IThumbnailProvider</code>），完全不修改任何文件关联（<code>UserChoice</code>）或打开命令。
</details>

<details>
<summary><b>Q2：为什么有些极旧或无内嵌预览的 EPS 预览不够精细？</b></summary>
为了坚持「绝对零第三方依赖」原则，Fly Picture 不捆绑庞大的 Ghostscript。对于带有 XMP / Photoshop / DOS TIFF / WMF / EPSI 预览的 EPS 会毫秒级原样呈现；对于完全不含预览图的老式纯矢量 EPS，则会回退至内置纯 C++ Direct2D PostScript 渲染器进行预览。
</details>

<details>
<summary><b>Q3：如何暂时关闭顶部的彩色格式条？</b></summary>
打开 <code>FlyPicture.exe</code>，取消勾选「设计源文件顶部显示彩色格式条」，点击「一键安装 / 应用设置」即可立即刷新生效。
</details>

<details>
<summary><b>Q4：支持百度网盘 / OneDrive 等同步盘目录吗？</b></summary>
支持！凡是已同步到本地（或设为「始终保留在此设备上」）的云盘文件均可毫秒级出图；对于尚未下载到本地的纯云端占位文件，建议在网盘客户端中将其设为本地可用以触发缩略图读取。
</details>

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源，欢迎提交 Issue、PR 或分享给更多设计师朋友！
