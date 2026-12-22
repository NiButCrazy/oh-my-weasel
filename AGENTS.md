# 项目构建规范

## Weasel 构建

- 构建 Weasel 后必须同时构建 NSIS 安装包，不能只编译 `weasel.sln`。
- 构建 Weasel 时必须同时重新构建 x64 与 Win32 两个平台后再打包：MSBuild 分别执行 `/p:Platform=x64` 与 `/p:Platform=Win32`（与 `build.bat` 一致），不能只构建 x64；否则 `output\weasel.dll`、`output\Win32\*` 等 Win32 产物仍是旧版本，安装包会混入旧代码。
- 本机 `%ProgramFiles(x86)%\NSIS` 未安装，使用 `output\nsis-3.10\nsis-3.10\makensis.exe`（或 `output\nsis-3.08\nsis-3.08\makensis.exe`）。
- 参数与 `build.bat` 一致：`WEASEL_VERSION` 取版本号（如 `0.18.0`）；`WEASEL_BUILD` 为匹配该版本的 tag 到 HEAD 的提交数；非 release 构建 `PRODUCT_VERSION` 为 `WEASEL_VERSION.WEASEL_BUILD.短哈希`，release 为 `WEASEL_VERSION.WEASEL_BUILD`。
- 直接使用项目脚本（仓库根目录）：
  ```powershell
  .\build-weasel.ps1
  ```
  脚本自动导入 `env.bat` 与 VS 开发者环境、按 `build.bat` 规则生成 `weasel.props` 与版本号、依次构建 x64 与 Win32、再调用 NSIS 生成安装包。支持 `-Configuration Debug`、`-Rebuild`、`-ReleaseBuild`、`-NoInstaller`、`-Platforms x64`。
- 手工等价命令示例（仓库根目录）：
  ```powershell
  output\nsis-3.10\nsis-3.10\makensis.exe /DWEASEL_VERSION=0.18.0 /DWEASEL_BUILD=5 /DPRODUCT_VERSION=0.18.0.5.dadaa2f output\install.nsi
  ```
- 产物输出到 `output\archives\weasel-<PRODUCT_VERSION>-installer.exe`；`weaselARM*.dll`、`data\*.txt`、`data\*.gram` 的 warning 7010 属正常（未构建 ARM / 无附加数据）。
