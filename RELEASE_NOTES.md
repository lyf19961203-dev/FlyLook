# FlyLook v1.5.1 — Windows 10 矢量引擎专项修复 & Direct2D 原生直出提速

**FlyLook v1.5.1** 彻底修复了 **Windows 10** 环境下查看 `.ai` 与 `.pdf` 文件时回退到低清内嵌缩略图（`256 × 160 px · Embedded Preview`）的问题，并将 PDF/AI 矢量渲染全面升级为 **Direct2D WARP 原生直出引擎**，渲染速度提升约 2 倍、内存占用减半，且完全不依赖是否安装 Adobe Illustrator。

---

### 核心修复与优化

1. **彻底修复 Windows 10 下 `.ai` / `.pdf` 预览模糊（回退 `Embedded Preview`）的问题**
   - **根因定位**：Windows 10 上 `CreateRandomAccessStreamOverStream(CreateStreamOnHGlobal)` 创建的输出流默认仅具只读权限标记，且 WinRT 异步渲染期间提前释放对象会导致 `Windows.Data.Pdf` 渲染中止并回退到 XMP 低清缩略图。
   - **四级高兼容矢量渲染引擎（覆盖全版本 Windows 10 1507–22H2 与 Windows 11）**：
     - **Tier 1（主引擎）**：直接调用 `Windows.Data.Pdf.dll` 导出的 **`PdfCreateRenderer`（`IPdfRendererNative::RenderPageToDeviceContext`）** 配合多版本兼容的 Direct2D WARP 软件上下文直出位图，彻底绕开 WinRT 输出流、编码器与显卡驱动兼容性问题，矢量渲染速度提升 2 倍并全面支持无损视口缩放。
     - **Tier 2 / 3 / 4（全链路兜底）**：使用原生可写 WinRT `InMemoryRandomAccessStream` + 完整对象生命周期守护，并依次兼容 BMP 编码、默认 PNG 编码与无选项渲染。
     - **零拷贝直连文件流**：优先使用 `CreateRandomAccessStreamOnFile` 直接打开本地 `.ai`/`.pdf`（免去大文件二次内存拷贝），若文件被设计软件独占锁定则自动回退 `SHCreateStreamOnFileEx` 共享读取。
2. **官方下载页国内无代理全同源加速**
   - 官网主页的图标、三主题预览图与安装包全部切换至同源 Pages CDN，无需任何第三方镜像或代理即可极速打开并直连下载。

---

### 升级方式

- **v1.4.0 / v1.5.0 用户**：打开 FlyLook 点击顶栏 **「检查更新 → 立即热更新」**，即可一键零中断升级至 **v1.5.1**（升级后立刻体验 Windows 10 超清矢量预览与无损放大）！
- **新用户安装**：访问官方下载主页或下载 `FlyLook-v1.5.1-win64.zip`，解压后双击 `FlyLook.exe` 点击「一键安装并生效」即可，免管理员权限（`HKCU`）。
