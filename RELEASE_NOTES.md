## FlyLook v1.9.2 — 修复设为默认看图后 PDF 缩略图与 Win11 详情窗格回退为应用图标问题

### v1.9.2 核心修复

- **新增 `FlyLook.Image` 通用智能缩略图提供程序（`NativeUniversalThumbnailProvider`）**：
  - 修复将 `.pdf` 或 `.png` / `.jpg` 等格式设为默认用 FlyLook 打开（`UserChoice = FlyLook.Image`）后，资源管理器中的 `.pdf` 缩略图以及 Windows 11 右侧「详细信息窗格」预览图回退显示为 FlyLook 蓝色应用图标的问题。
  - 自动按文件头毫秒级智能分发：`.pdf` / `.psd` / `.eps` / `.svg` 走 FlyLook 专业缩略图引擎，`.png` / `.jpg` / `.webp` / `.gif` 等普通图片走纯净无顶部色带的 WIC 缩略图引擎，列表与右侧详情窗格 100% 同步清晰显示。

### 安装与升级

- **已安装旧版用户**：打开 **FlyLook 设置 → 检查更新 → 一键热升级**（国内直连，升级后自动生效并刷新缩略图缓存）。
- **官方下载主页（国内直连）**：https://lyf19961203-dev.github.io/FlyLook/
