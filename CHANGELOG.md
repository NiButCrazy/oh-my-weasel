# 更新日志

本文件记录 oh-my-weasel（基于 rime/weasel 的个人构建）的变更。上游历史见 [rime/weasel 的 CHANGELOG](https://github.com/rime/weasel/blob/master/CHANGELOG.md)。

## [0.18.0.1] - 2026-12-21

同步上游 rime/weasel 至 `4a21139`（0.18.0 发布）并重新构建。

### 同步上游

- 上游 `78ca35b..4a21139` 仅包含 0.18.0 发布元数据（版本号、CHANGELOG、appcast）与 CI 调整，无代码变更
- 0.18.0 的代码改动已包含在基线 `78ca35b` 中
- CI 适配 Node.js 24（actions/checkout@v5、cache@v5、upload-artifact@v6，改用 setup-msvc-dev；本仓库不启用 CI）

### 变更

- 版本号升至 0.18.0.1

## [0.17.4.1] - 2026-11-28

同步上游 rime/weasel 至 `78ca35b` 并重新构建。

### 同步上游

- 图形资源在 loader lock 下延迟释放，避免 CRT 静态析构触发死锁；同时修复 resize 重入
- 空候选布局不再产生无效尺寸
- 安装/升级时保留 Windows 语言设置，迁移旧 Weasel 输入法时保留共享 profile
- 兼容可选的 preedit cursor 字段
- CI 适配 librime 发布产物命名变化（本仓库不启用 CI）

### 变更

- 版本号升至 0.17.4.1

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
