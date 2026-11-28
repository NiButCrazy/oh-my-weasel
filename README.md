# oh-my-weasel

基于 [rime/weasel](https://github.com/rime/weasel)（小狼毫輸入法）的个人构建版本，针对 Windows 10/11 下自定义图标、深色模式、候选窗渲染与退出稳定性做了一批修复。

- 下载安装包：[Releases](https://github.com/NiButCrazy/oh-my-weasel/releases)
- 更新日志：[CHANGELOG.md](CHANGELOG.md)
- 上游项目与文档：https://rime.im 、https://github.com/rime/weasel

## 新特性

- **深色模式图标变体**：新增 `schema/icon_dark`、`schema/ascii_icon_dark`，与 `style/color_scheme_dark` 对称；深色模式下优先使用暗色图标，未配置时回落普通图标。
- **语言栏自定义图标走 IPC**：server 把图标内容裁剪（16/24/32 px，≤8 KB）并 base64 后随样式的 IPC 消息下发，TSF 侧在内存中构造 `HICON`。开始菜单、搜索框、UWP 应用等 AppContainer 宿主里也能显示自定义中英文图标。
- **运行时换肤**：候选窗每次更新都会同步 server 下发的最新样式，字体、配色、图标在运行中修改后立即生效。
- **托盘图标沿用上次结果**：状态图标短暂为空（会话重建、方案加载中）时沿用上一次的自定义图标，不再闪回内置图标。

## 修复

- 语言栏图标在开始菜单、搜索框等 AppContainer 宿主中读不到 `%APPDATA%\Rime` 下的 ico 文件，回落到内置图标的问题。
- 切换系统深色模式后语言栏、托盘与候选窗图标不刷新；`UpdateColorTheme` 在无活动会话时用空样式覆盖界面样式。
- 候选窗样式在主题/字体/图标变更后不重新渲染。
- 中英切换提示与候选窗位置重叠：server 侧的提示面板改为优先显示在光标上方；`ascii_mode` 切换只显示状态图标，不再附带多余文字。
- Release 构建请求 Direct2D 调试层（`D2D1_DEBUG_LEVEL_INFORMATION`）导致宿主进程退出时被 `D2D1Debug3.dll` 判定资源泄漏并 `DebugBreak`（0x80000003），表现为微信、Edge、VS Code 等应用退出时报错、并生成无用的 `%TEMP%\rime.weasel\*.dmp`；现在仅 `_DEBUG` 构建启用调试层。
- 补充 xmake 构建 RC 资源所需的 `afxres.h` / `atlres.h` 桩文件。

## 安装

与上游一致的覆盖安装：运行 Releases 中的安装包即可，用户数据（`%APPDATA%\Rime`）保持不变。

## 构建

依赖与上游相同（Visual Studio 2022+、Boost、`librime` 子模块）：

```bat
git clone --recursive https://github.com/NiButCrazy/oh-my-weasel.git
cd oh-my-weasel
copy env.bat.template env.bat
rem 按需修改 env.bat 中的 BOOST_ROOT
build.bat release weasel installer
```

产物：`output\archives\weasel-<version>-installer.exe`。

## 许可

GPLv3。输入法引擎与上游代码版权归 RIME 项目及其贡献者所有。
