# oh-my-weasel

基于 [rime/weasel](https://github.com/rime/weasel) 0.18.0（小狼毫输入法）的个人构建版本，从上游 `4a21139` 重建。

- 下载安装包：[Releases](https://github.com/NiButCrazy/oh-my-weasel/releases/latest)
- 更新日志：见各版本 Release 说明
- 上游项目与文档：<https://rime.im>、<https://github.com/rime/weasel>

## 功能与修复

- **内置深浅色状态图标**：内置中/英 × 浅/深四种状态图标（`resource\中文.ico`、`resource\英文.ico`、`resource\中文dark.ico`、`resource\英文dark.ico`），由 Weasel 按中英模式与系统深浅色主题统一选择；不再读取方案中的 `schema/icon` 等自定义图标配置。
- **深色主题实时刷新**：切换系统深浅色主题后，托盘、语言栏、候选窗与通知提示图标立即刷新，无需等待下一次按键。
- **提示面板定位**：server 侧提示面板（选项/中英切换、部署通知）优先显示在光标上方，避免与候选窗重叠；上方空间不足时回落到下方。
- **提示面板刷新**：提示显示期间再次触发选项切换会立即刷新内容并重置隐藏计时，不再等待面板消失后才更新。
- **Release 构建不启用 Direct2D 调试层**：避免加载 `D2D1Debug3.dll` 导致宿主进程退出时被误判资源泄漏并触发 `DebugBreak`。
- **崩溃转储按需启用**：仅当环境变量 `WEASEL_CRASH_DUMP=1` 时安装未处理异常过滤器并写入 `%TEMP%\rime.weasel\*.dmp`，默认不接管宿主进程异常。
- **语言栏更新优化**：仅在状态实际变化时通知图标重取与写入 compartment。
- **横排候选按「下」展开为多行网格**：横排候选按「下」不再翻页，而是把后续页面一起摊开，最多显示 5 行；用上下左右移动高亮，Esc 或第一行按「上」收起，输入内容变化时自动收起；数字键与鼠标按展开后的实际候选选择。可在 `weasel.custom.yaml` 中设置 `weasel/expand_candidates: false` 关闭该功能，或设置 `weasel/linear_arrows: false` 让上下选词方案不展开。

## 安装

运行 Releases 中的安装包覆盖安装即可，用户数据（`%APPDATA%\Rime`）保持不变。安装包同时包含 x64 与 Win32 组件。

## 构建

依赖与上游相同（Visual Studio 2022+、Boost、`librime` 等）。构建时需同时重建 x64 与 Win32 两个平台后再打包：

```powershell
# 按需先配置 env.bat 中的 BOOST_ROOT
.\build-weasel.ps1
# Release 版本号（不带提交短哈希）：
$env:WEASEL_BUILD = '<构建号>'; .\build-weasel.ps1 -ReleaseBuild
```

其他参数：`-Configuration Debug`、`-Rebuild`、`-NoInstaller`、`-Platforms x64`。脚本会按 `build.bat` 规则生成 `weasel.props` 与版本号，依次构建 x64、Win32，再调用 NSIS 生成安装包。产物位于 `output\archives\weasel-<version>-installer.exe`。

也可沿用上游 `build.bat`：

```bat
copy env.bat.template env.bat
build.bat release weasel installer
```

## 软件更新

软件内检查更新使用本仓库 Releases 的最新发布资产：

- 默认频道：`https://github.com/NiButCrazy/oh-my-weasel/releases/latest/download/appcast.xml`
- 测试频道：`https://github.com/NiButCrazy/oh-my-weasel/releases/latest/download/testing-appcast.xml`（注册表 `HKCU\Software\Rime\Weasel\UpdateChannel` 设为 `testing` 时使用）

## 许可

GPLv3。输入法引擎与上游代码版权归 RIME 项目及其贡献者所有，详见上游 [rime/weasel](https://github.com/rime/weasel)。
