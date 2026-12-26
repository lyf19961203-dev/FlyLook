<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Windows 设计师极速缩略图 · GPU 空格高清矢量看图 · 多 PDF 无损合并与调序 · CAD 原生预览</b></p>
  <p><b>零第三方依赖 · 主包仅 ~510 KB · 100% 本地离线与全链路国内直连</b></p>
  <p>
    <a href="https://lyf19961203-dev.github.io/FlyLook/">官方下载页（国内直连）</a> ·
    <a href="https://lyf19961203-dev.github.io/FlyLook/#demo">15 秒实录演示</a> ·
    <a href="README_EN.md">English</a> ·
    <a href="#快速开始">快速开始</a> ·
    <a href="#支持格式一览">支持格式</a> ·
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

## 15 秒实录演示 & 核心场景

> 🎬 **带 BGM 与 UI 音效实录视频**：[**点击前往官方演示页在线播放**](https://lyf19961203-dev.github.io/FlyLook/#demo) · 或查看仓库视频文件 [`FlyLook_Demo_BGM_1080p.mp4`](docs/assets/FlyLook_Demo_BGM_1080p.mp4)

<div align="center">
  <img src="assets/01_hero_spacebar_preview.png" alt="选中按空格，0.1 秒高清预览 26 种设计源文件" width="840" />
  <br /><br />
  <img src="assets/02_folder_gallery_psd.png" alt="选中文件夹按空格，4 线程并行缩略图画廊与 ICC 色彩管理" width="840" />
  <br /><br />
  <img src="assets/03_pdf_organizer.png" alt="多页 PDF 拖入合并、拖拽排序、删页与无损保存" width="840" />
  <br /><br />
  <img src="assets/04_themes_lightweight.png" alt="三套设计师主题 · 极简轻量控制面板" width="840" />
</div>

---

## 为什么做 FlyLook？

Windows 10/11 资源管理器默认无法预览 `.ai`、`.psd`、`.eps`、`.cdr`、`.sketch`、`.fig`、`.dds` 等设计师常用源文件；而常见的第三方看图软件或插件往往存在广告弹窗臃肿、重度依赖外置 Ghostscript、超大文件加载卡顿、自由渐变与 CMYK 偏色、以及无法快速按空格核对全图尺寸与合并 PDF 的痛点。

**FlyLook** 从零采用原生 C++17 / Direct2D / Win32 COM 编写，彻底解决上述所有问题：

- **真正零第三方强依赖**：无需提前安装 Adobe、Ghostscript、.NET 或 Electron，主程序包仅两个原生文件（`FlyLook.exe` + `FlyLook.dll`，压缩后仅 **~510 KB**），免管理员权限安装至当前用户目录。
- **AI 自由渐变（`/ShadingType 4/5/6/7`）& 透明画布真实还原**：内置按需后台直连升级的 Apache-2.0 **Google PDFium** 矢量引擎，完整还原 Illustrator 任意形状渐变与透明镂空棋盘格，并完美兼容精简版 Windows 10。
- **纯矢量无限无损放大（最高 `50000%` / `500×`）**：`.dwg` / `.dxf` / `.ai` / `.pdf` / `.svg` 放大任意倍数自动按可见视口矢量重渲染，文字线条永无马赛克；GPU 视口裁剪彻底告别高倍黑屏。位图最高 `1600%`。
- **多 PDF 无损合并 · 拖拽排序 · 旋转删页**：
  - 支持**右键「合并其他 PDF」**或**直接从资源管理器拖拽 `.pdf` 进预览窗**即时合并，多文件跨页随意拖拽调换顺序、单页旋转、删除与 `Ctrl+Z` 撤销；
  - 多画板 `.ai` 默认直接进入「**总览**」网格，支持**方向键 / 小键盘**移动挑选与回车进单页、右侧页面缩略图栏自动居中跟随当前页、**点击画布空白处一键返回总览**；
  - 关闭窗口或切换文件前自动检测未保存修改并弹出四选项防丢提醒，底层以 PDFium / ISO 32000-1 无损写盘。
- **选中文件夹按空格平铺速览**：4 线程并行生成子目录缩略图画廊，不用反复点进目录即可一眼看完所有设计稿与图片。
- **原厂级 ICC 色彩管理 + 完整右键菜单 + `Ctrl+C` 复制 / `Ctrl+E` 高清导出图片**：自动解析 PSD/PSB 与无标签 `DeviceCMYK` PDF 色彩，告别偏色发荧光；支持 0 ms GPU 旋转/镜像、一键复制图片到剪贴板，以及按 `Ctrl+E` **导出 PNG / JPEG / BMP 图片（可选 `2048–12000 px` 或自定义最大边长、JPEG 压缩精度 `75%–100%`、保留透明通道并自动应用当前旋转与镜像）**。
- **全链路国内直连 + 桌面/手机双端应用内一键热升级**：Windows 桌面端与 Android `v0.4.12-beta`（新增 `.dwg` 内嵌预览与 `256–12000 px` 自定义导出图）检查更新、热升级与官网下载全部优先走国内直连同源 CDN，无需代理工具，软件内点一下即可零中断更新。

---

## 快速开始

### 方式一：直接下载发布版（推荐）

1. 打开 **[官方下载主页（国内直连，含 Windows / Android / iOS / 网页版）](https://lyf19961203-dev.github.io/FlyLook/)** 或前往 [GitHub Releases](../../releases/latest) 下载最新 `FlyLook-v1.9.7-win64.zip` 并解压。
2. 双击运行 **`FlyLook.exe`**，点击 **「保存并应用设置 / 一键生效」** 即可启用；之后新版本直接在软件内点击 **「检查更新 → 一键热升级」** 即可在线更新！
3. 点击 **「设为默认看图」** 可一键将常见图片双击关联至 FlyLook，支持多窗口同时开启预览与对比。

> **Win11 新机提示**：部分品牌预装 Windows 11 默认开启「智能应用控制」，在正式代码签名生效前可能弹窗拦截。按 [`Win11 安装排错图文指南`](https://lyf19961203-dev.github.io/FlyLook/#sac-help) 关闭即可正常启动，不影响 Defender 安全防护。

### 方式二：命令行管理

```powershell
.\FlyLook.exe --install                 # 一键安装缩略图 + 启动空格高清快看托盘
.\FlyLook.exe --refresh                 # 无感清空系统缩略图缓存（不重启资源管理器）
.\FlyLook.exe --preview "poster.ai"     # 命令行直接打开高清预览窗
.\FlyLook.exe --organize "deck.pdf"     # 直接进入多页 PDF 总览与合并整理界面
.\FlyLook.exe --uninstall               # 彻底卸载并还原所有注册表项
```

### 常用操作 & 快捷键

| 操作 / 快捷键 | 功能 |
| :--- | :--- |
| **`Space` / `Esc`** | 秒开 / 秒关高清悬浮看图窗（严格仅在文件列表焦点生效，绝不误触重命名；支持多开独立窗口） |
| **`←` / `→` / `↑` / `↓` & 小键盘 `2/4/6/8`** | 单页中按顺序翻阅文件内部页面及上下文件；总览网格中自由移动选中卡片 |
| **`Shift + 滚轮`（或 `Alt + 滚轮` / `PgUp` / `PgDn`）** | 多页 PDF / 多画板 AI / 多页 CDR 快捷翻页 |
| **`G` / 单击画布空白处** | 在多页/多画板文件的「总览」网格与「单页高清视图」间一键切换 |
| **直接拖入 `.pdf` 文件 / 右键菜单** | 拖入新 PDF 自动合并进当前文档；右键直达复制图片、合并 PDF、单页旋转删除与无损保存 |
| **`Ctrl + C` / `Ctrl + E` / `Ctrl + Z`** | 一键复制当前高清渲染图 / 导出图片（可选尺寸 `256–12000 px`、格式与精度）/ 撤销上一步 PDF 合并、排序或删页 |
| **`L` / `R` / `H` / `V`** | 0 ms GPU 左旋 90° / 右旋 90° / 水平镜像 / 垂直镜像 |
| **滚轮 / `+` / `-` / 双击 / `1` / `0`** | 围绕指针无级缩放（矢量/CAD 最高 `50000%` 无损重绘，位图最高 `1600%`）/ 切换 `1:1` 与适应窗口 |
| **`Enter` / `F`** | 在总览中进入所选单页；在单页中用默认设计软件外部打开 / 窗口最大化切换 |

---

## 支持格式一览（26 种）

| 类别 | 格式 | 顶部色带 | 零依赖原生解析引擎 |
| :--- | :--- | :---: | :--- |
| **平面矢量 / 印刷** | `.ai` | 🟠 `AI` | Head/Tail SIMD XMP 极速缩略图 + PDFium/WinRT 矢量、自由渐变、透明画布与多画板总览 |
| **文档 / 印刷稿** | `.pdf` | 🔴 `PDF` | Head/Tail SIMD XMP 极速通道 + PDFium/WinRT 矢量、`DeviceCMYK` ICC 校色与多文件无损合并 |
| **矢量封装** | `.eps` | 🟣 `EPS` | **自研 5 级零依赖引擎**：XMP → Photoshop 8BIM → DOS TIFF/WMF → ASCII EPSI → 纯 C++ Direct2D PostScript 矢量渲染 |
| **网页矢量** | `.svg` | 🟢 `SVG` | Direct2D 1.1 WARP 原生 SVG DOM 渲染（无头安全、任意高清无损缩放） |
| **CorelDRAW** | `.cdr` | 🟢 `CDR` | `META-INF/metadata.xml` 真实物理尺寸（mm / m）+ CMYK/DPI + 内嵌预览与多页提取 |
| **位图 / 后期** | `.psd` / `.psb` | 🔵 `PSD` / `PSB` | 8BIM 极速缩略图 + **2 MB 滑动流式合成图解码**（支持 888 MB – 4 GB+ 超大文件高清与 ICC 色彩还原） |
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
| **空格高清快看后台托盘常驻内存** | 常见托管工具 ~150 MB | **`~2–3 MB`** | 极致轻量 |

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
<summary><b>Q1：安装后软件保存在哪里？需要一直联网吗？</b></summary>
免管理员权限安装至当前用户目录 <code>%LocalAppData%\FlyLook\</code>（仅 <code>FlyLook.exe</code>、<code>FlyLook.dll</code> 与按需引擎 <code>pdfium.dll</code>），日常 <b>100% 离线运行</b>，仅在首次自动获取独立矢量引擎或手动点「检查更新」时才会只读访问国内直连 CDN。
</details>

<details>
<summary><b>Q2：为什么部分 <code>.cdr</code> 文件的空格全图预览相对偏柔和？</b></summary>
CorelDRAW 保存 <code>.cdr</code> 时在文件内部默认只嵌入了一张 <code>512×256</code> 左右的预览位图（<code>previews/thumbnail.png</code>），完整矢量数据为私有二进制格式。FlyLook 为了坚持「零第三方依赖、不启动 CorelDRAW 进程」原则，直接读取其内嵌预览并在底部信息栏准确解析显示真实的物理尺寸、CMYK 与 DPI 信息。
</details>

<details>
<summary><b>Q3：安装后会修改我双击打开 AI / PS / PDF 的默认软件吗？</b></summary>
不会。FlyLook 默认仅注册缩略图提供程序与空格快捷预览，不修改任何设计软件默认打开方式。
</details>

<details>
<summary><b>Q4：支持云同步盘（如网盘同步盘 / OneDrive）目录吗？</b></summary>
支持！凡是已同步到本地（设为「始终保留在此设备上」）的文件均可毫秒级出图与空格高清预览。
</details>

---

## 代码签名与隐私政策

本项目严格遵守开源安全与隐私原则：**100% 本地离线解析与编辑，零遥测、零数据收集**。免费开源代码签名流程由 [SignPath.io](https://signpath.io) 与 [SignPath Foundation](https://signpath.org) 支持，详见 [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md)。

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源，欢迎提交 Issue、PR 或分享给更多设计师朋友！
