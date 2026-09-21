# MusicSystem 开发说明

本文档面向参与开发、测试和打包的维护者。普通使用者只需参考项目根目录的 README。

## 开发环境

- Qt 5.14.x
- 与所选 Qt Kit 匹配的 MinGW 64-bit 工具链
- Qt Widgets、Multimedia 和 SQL 模块
- PowerShell 5.1 或更高版本
- 可选：FFmpeg，用于验证需要兼容转换的音频格式

请确保 `qmake` 指向准备使用的 Qt Kit。`build.ps1` 会优先选择与该 Kit 匹配的 MinGW 工具链，避免编译器运行库与 Qt DLL 不兼容。

## 构建

Release 构建：

```powershell
.\build.ps1 -Configuration release
```

Debug 构建：

```powershell
.\build.ps1 -Configuration debug
```

在 Qt Creator 中开发时，可以直接打开 `Music/Music.pro`，选择匹配的 Desktop MinGW 64-bit Kit 后构建运行。

## 自动测试

执行核心测试：

```powershell
.\build.ps1 -Configuration release -RunTests
```

测试覆盖歌词时间标签解析、重复及伪装音频过滤、元数据回退、SQLite 建库与旧结构迁移等核心逻辑。

## 启动冒烟测试

以下参数用于自动化检查，不属于普通用户功能。

离屏初始化并自动退出：

```powershell
.\build\release\MusicSystem.exe -platform offscreen --smoke-test
```

成功时退出码为 `0`。程序会使用 Qt 测试数据目录，避免污染正常曲库。

保存界面截图：

```powershell
.\build\release\MusicSystem.exe -platform offscreen --smoke-test --screenshot screenshot.png
```

使用一份真实音频执行静音播放检查：

```powershell
.\build\release\MusicSystem.exe --playback-smoke "D:\Music\sample.m4a" --playback-report playback-report.txt
```

播放检查会等待播放器进入可播放状态并确认进度向前推进，随后将诊断信息写入报告文件。成功时退出码为 `0`。

## 发布验证

运行测试并生成部署目录：

```powershell
.\build.ps1 -Configuration release -RunTests -Deploy
```

默认输出目录为 `dist\MusicSystem`，并同步生成 `dist\MusicSystem.zip`。如果该目录正在被运行中的程序占用，可以生成并行目录：

```powershell
.\build.ps1 -Configuration release -RunTests -Deploy -DeployFolder MusicSystem-latest
```

发布前至少确认：

- 自动测试全部通过；
- 部署目录中的程序可以在未配置 Qt 开发环境的电脑上启动；
- MP3/WAV 可以直接播放；
- 计划支持的其他格式已使用随包 FFmpeg 或目标系统 FFmpeg 验证；
- `platforms`、`mediaservice`、`audio` 和 `sqldrivers` 等插件目录随程序一起分发；
- 已完成第三方许可证和素材授权检查。

## 本地数据

正常运行时，SQLite 数据库由 `QStandardPaths::AppDataLocation` 决定。测试模式使用独立的数据位置。排查数据问题时，不要把个人曲库数据库、音频文件或播放报告提交到版本库。
