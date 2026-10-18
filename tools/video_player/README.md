# video_player (x64 video.dll)

官方 `bin\video.dll` 是闭源 32 位二进制，源码不在树里。x64 版用它当替身：
实现 `src\common\video\ivideoplayer.h` 那套 `IVideoPlayer` 接口，用 FFmpeg 解
游戏自己的 `.webm`（VP8/VP9），经 `BPresentYUV420Texture()` 交给 panorama。

主菜单背景 / 开场动画由 Panorama 的 `<Movie>` 播放，视频路径为
`{resources}/videos/<blacksite|nuke|...>.webm`。

## 组成

| 文件 | 说明 |
|---|---|
| `video_player.cpp` | 玩家实现 + 与官方一致的导出表（`CreateVideoPlayer` / `VideoPlayback*` 等） |
| `ffmpeg\include\` | FFmpeg 8.1 x64 头文件（BtbN `lgpl-shared-8.1` 构建的 include，只有公开头） |
| `ffmpeg\lib\` | 同一构建的 MSVC 导入库（`avcodec.lib` / `avformat.lib` / `avutil.lib` / `swscale.lib` / `swresample.lib`） |

FFmpeg 版本来源：`https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/`
`ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`（sha256
`210fc2bb1e9caf93500c97072ef9769bfcd39a8469a92f62c55206b112317496`，LGPL 变体，
依赖只有系统 DLL）。该构建支持 VP8/VP9（native + libvpx）与 matroska/webm demuxer。

运行时 DLL（`avcodec-62` / `avformat-62` / `avutil-60` / `swscale-9` / `swresample-6`）
不进仓库树，放在 `extra-pak\CSGO-2019-Libs-x64-add.zip`，部署时由
`tools\deploy_x64.ps1` 解包到 `bin\x64`（`vaudio_miles.dll` 共用同一套 DLL）。
`video.dll` 本身是自编产物，**不进 zip**：留在 `game\bin\x64\`，deploy 直接拷过去。

## 构建

```bat
tools\build_video_player_x64.cmd
```

产物：`src\lib\common\win64\video64.lib`（+ `common\x64\` 副本，panorama 链接用）、
`game\bin\x64\video.dll`。不碰运行库 DLL（它们在 zip 里）。

## 实现要点

- 解码在 `VideoPlaybackRunFrame()`（引擎每帧在主线程调用）里按墙钟时间推进，
  保证 `BPresentYUV420Texture()` 在主线程执行。
- 只处理视频轨：菜单背景视频本身没有音轨，菜单音乐是 JS 用 `SetSound()` 单独放的。
- `BLoad()` 会被调用多次（540p → 720p → 原分辨率），每次都要能干净重开。
- `BLoad()` 成功后保持 Stop，与官方 2019 `video.dll` 一致；CSS 背景可见时只启动 Stop，不能预先设成 Pause。显式暂停仍使用 Pause。
