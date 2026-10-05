# video_player (x64 video.dll)

官方 `bin\video.dll` 是闭源 32 位二进制，源码不在树里。x64 版用它当替身：
实现 `src\common\video\ivideoplayer.h` 那套 `IVideoPlayer` 接口，用 FFmpeg 解
游戏自己的 `.webm`（VP8/VP9），经 `BPresentYUV420Texture()` 交给 panorama。

之前的 `tools\video_stub` 每个工厂都返回 NULL，所以主菜单背景 / 开场动画全黑
（`mainmenu.js` 会把 `{resources}/videos/<blacksite|nuke|...>.webm` 塞给 `<Movie>`）。

## 组成

| 文件 | 说明 |
|---|---|
| `video_player.cpp` | 玩家实现 + 与官方一致的导出表（`CreateVideoPlayer` / `VideoPlayback*` 等） |
| `ffmpeg\include\` | FFmpeg 4.2.11 头文件（从 ffmpeg.org tag tarball 提取，`libavutil/avconfig.h` 手写） |
| `ffmpeg\lib\` | 由运行时 DLL 的导出表生成的导入库（`avcodec-58` …） |

运行时 DLL（`avcodec-58.dll` / `avformat-58.dll` / `avutil-56.dll` / `swscale-5.dll`）
不放进仓库，构建时从 `FFMPEG_DLL_DIR`（默认 `O:\LenovoSoftstore\Install\EVluping`，
FFmpeg 4.2 带 libvpx 的 x64 构建）复制到 `game\bin\x64\`。

## 构建

```bat
tools\build_video_player_x64.cmd
```

产物：`src\lib\common\win64\video.dll` + `video64.lib`（panorama 链接用）、
`game\bin\x64\video.dll` + 上面 4 个 FFmpeg DLL。

## 实现要点

- 解码在 `VideoPlaybackRunFrame()`（引擎每帧在主线程调用）里按墙钟时间推进，
  保证 `BPresentYUV420Texture()` 在主线程执行。
- 只处理视频轨：菜单背景视频本身没有音轨，菜单音乐是 JS 用 `SetSound()` 单独放的。
- `BLoad()` 会被调用多次（540p → 720p → 原分辨率），每次都要能干净重开。
