# video.dll

x64 模块实现 `IVideoPlayer`，用 FFmpeg 8.1 解码 Panorama 的 WebM 背景和开场动画。`VideoPlaybackRunFrame` 在主线程提交 YUV420 帧，菜单音乐由 Panorama 单独播放。`BLoad` 成功后保持 Stop，供 CSS 可见时开始播放。

```bat
tools\build_video_player_x64.cmd
```

产物为 `game\bin\x64\video.dll` 和 `src\lib\common\win64\video64.lib`，导入库同时放在 `src\lib\common\x64`。

头文件和导入库位于 `tools\video_player\ffmpeg`，来自 BtbN 的 `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`，SHA256 为 `210fc2bb1e9caf93500c97072ef9769bfcd39a8469a92f62c55206b112317496`。运行库由 [x64 补充 ZIP](../../extra-pak/README.md#运行库) 部署，`vaudio_miles.dll` 共用这套运行库。
