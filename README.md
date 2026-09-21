# MusicSystem

MusicSystem 是一款面向 Windows 的桌面本地音乐播放器，使用 Qt 5 开发。它专注于个人离线曲库，提供歌曲导入、播放控制、收藏、播放历史、搜索与本地歌词展示，并使用 SQLite 保存曲库状态。

## 功能

- 导入 MP3、WAV、FLAC、M4A、AAC、OGG、WMA 等本地音频
- 播放、暂停、上一首、下一首和进度跳转
- 列表循环、随机播放和单曲循环
- 按歌曲、歌手或专辑搜索
- 收藏歌曲和最近播放记录
- 读取媒体标签并展示歌曲信息
- 加载同目录下与音频同名的 `.lrc` 歌词
- 使用 SQLite 持久化曲库、收藏和播放历史
- 支持单实例运行、系统托盘、音量调节和界面主题切换
- 对部分 Qt 无法直接解码的格式，通过 FFmpeg 生成本地兼容缓存；原音频不会被修改

## 使用

启动程序后，点击界面底部的“添加本地音乐”选择音频文件。成功导入的歌曲会进入本地曲库，可通过双击列表项目或“播放全部”开始播放。

歌词文件应与音频位于同一目录，并保持相同的基础文件名，例如：

```text
My Song.mp3
My Song.lrc
```

## 运行环境

- Windows 10 或更高版本
- 使用 Qt 5.14.x 构建
- 播放 M4A、AAC、FLAC、OGG、WMA 等需要兼容转换的格式时，需要在系统 `PATH` 中提供 FFmpeg，或将 `ffmpeg.exe` 放在 `MusicSystem.exe` 同目录

发布目录已经包含程序所需的 Qt 运行库，使用者无需另外安装 Qt。

## 构建

准备与 Qt 5.14 匹配的 MinGW 64-bit 工具链，并确保 `qmake` 可在 PowerShell 中调用：

```powershell
.\build.ps1 -Configuration release
```

也可以使用 Qt Creator 打开 [`Music/Music.pro`](Music/Music.pro) 后选择匹配的 Desktop MinGW Kit 构建。

## 发布

生成完整的可分发目录：

```powershell
.\build.ps1 -Configuration release -RunTests -Deploy
```

构建结果位于 `dist\MusicSystem`，脚本同时生成可直接发送的 `dist\MusicSystem.zip`。不要只复制 `MusicSystem.exe`。若需要在其他电脑上播放由 FFmpeg 兼容转换的格式，请先确认相应 FFmpeg 二进制的许可要求，再将 `ffmpeg.exe` 放入该目录并重新压缩。

## 数据与隐私

MusicSystem 不上传曲库或播放记录。数据库保存在系统应用数据目录，Windows 上通常为：

```text
%APPDATA%\MusicSystem\MusicSystem\MusicSystem.db
```

程序只记录原音频路径，不复制音频文件。移动或删除原文件后，对应歌曲将无法继续播放。

兼容音频缓存保存在系统缓存目录下的 `compatible-audio` 文件夹。缓存键包含源文件路径、大小和修改时间，源文件变化后会自动重新生成。

## 开发与第三方组件

测试、诊断参数和开发环境说明见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md)。第三方组件及分发注意事项见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。
