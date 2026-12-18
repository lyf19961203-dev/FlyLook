# FlyLook Code Signing & Privacy Policy

## Code Signing Policy

Free code signing is provided by [SignPath.io](https://signpath.io), with certificates issued by the [SignPath Foundation](https://signpath.org).

### Scope & Build Provenance

- **Signed Artifacts**: Official Windows x64 release binaries (`FlyLook.exe` and `FlyLook.dll`) packaged inside `FlyLook-v*-win64.zip`.
- **Trusted Build System**: All official release binaries are compiled exclusively from this public GitHub repository (`lyf19961203-dev/FlyLook`) on **GitHub-hosted `windows-latest` runners** via [`.github/workflows/release.yml`](.github/workflows/release.yml) triggered by version tags (`v*`). Binaries are never signed locally on developer workstations.
- **License**: 100% open source under the OSI-approved [MIT License](LICENSE). All source code is publicly auditable with zero proprietary or closed-source components.

### Team Roles

| Role | GitHub Account | Responsibility |
| :--- | :--- | :--- |
| **Maintainer / Committer** | `@lyf19961203-dev` | Source development, release tagging, CI workflow maintenance |
| **Reviewer / Approver** | `@lyf19961203-dev` | Verifies CI build provenance and approves release signing requests |

*(When additional maintainers join the project, all roles and branch protection approvals will be updated transparently in this document.)*

---

## Privacy Policy

FlyLook is designed with strict local-first privacy:

1. **Zero Data Collection & Zero Telemetry**: FlyLook does **not** collect, log, or transmit any telemetry, analytics, crash dumps, file names, file contents, directory paths, or personal/device identifiers to any server.
2. **100% Offline Local Processing**: All Windows Explorer thumbnail generation, GPU quick previewing, color management (ICC), and lossless PDF page editing/merging happen strictly locally on the user's machine.
3. **Optional Read-Only Network Requests**: FlyLook only makes read-only HTTPS GET requests in two transparent cases:
   - **Update Check & Hot-Update**: Only when the user explicitly clicks *"Check for Updates"* or *"Update Now"* in Settings, FlyLook fetches the public version manifest (`https://lyf19961203-dev.github.io/FlyLook/version.json`) and release ZIP package.
   - **On-Demand Open-Source PDFium Engine**: When opening `.ai`/`.pdf` files on a machine that does not yet have the optional Apache-2.0 `pdfium.dll` installed locally, FlyLook performs a one-time read-only download of `pdfium-win64.zip` from the project's public release CDN (`https://lyf19961203-dev.github.io/FlyLook/downloads/pdfium-win64.zip`).
4. No personal information or user documents are ever uploaded during any network request.

---

## 中文说明（代码签名与隐私政策）

- **开源代码签名**：本项目采用 [SignPath.io](https://signpath.io) 提供的免费开源代码签名服务，数字证书由 [SignPath Foundation](https://signpath.org) 签发。所有正式发布包（`FlyLook.exe`、`FlyLook.dll`）均在 GitHub 官方云端构建环境（`windows-latest`）自动编译与签名，全程开源可溯源。
- **零遥测与隐私承诺**：FlyLook 的全部缩略图解析、高清预览与无损 PDF 合并整理均 100% 在本机离线运行，**绝不收集或上传任何用户文件、路径、使用统计或设备信息**。联网仅用于用户主动点击「检查更新 / 一键热升级」以及首次按需拉取开源 Apache-2.0 `pdfium.dll` 组件（均为纯只读下载）。
