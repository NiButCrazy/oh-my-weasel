# 更新日志

本文件记录 oh-my-weasel（基于 rime/weasel 的个人构建）的变更。上游历史见 [rime/weasel 的 CHANGELOG](https://github.com/rime/weasel/blob/master/CHANGELOG.md)。

## [0.17.4.0] - 2026-11-28

首个公开发布，基于上游 weasel 0.17.4。

### 新增

- 深色模式图标变体：`schema/icon_dark`、`schema/ascii_icon_dark`，未配置时回落普通图标
- 语言栏自定义图标改由 server 通过 IPC 下发图标内容，TSF 侧在内存中构造 `HICON`
- 托盘图标在状态图标暂时为空时沿用上一次结果，避免闪回内置图标

### 修复

- 语言栏图标在开始菜单、搜索框、UWP 应用等 AppContainer 宿主中回落到内置图标（宿主无权读取 `%APPDATA%\Rime` 下的 ico 文件）
- 切换系统深色模式后语言栏、托盘与候选窗图标不刷新
- `UpdateColorTheme` 在无活动会话时用空样式覆盖界面样式
- 候选窗样式（字体/配色/图标）在运行时变更后不立即重绘
- 中英切换提示与候选窗位置重叠：提示面板改为优先显示在光标上方
- `ascii_mode` 切换提示只显示状态图标，不再附带多余文字
- Release 构建请求 Direct2D 调试层（`D2D1_DEBUG_LEVEL_INFORMATION`），导致宿主进程退出时被 `D2D1Debug3.dll` 判定资源泄漏并 `DebugBreak`（微信、Edge、VS Code 等应用退出时报错，并在 `%TEMP%\rime.weasel` 生成无用 dump）

### 构建

- 补充 xmake 构建 RC 资源所需的 `afxres.h` / `atlres.h` 桩文件
