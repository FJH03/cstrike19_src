# vaudio_miles.dll

x64 模块通过 `IVAudio` / `VAudio002` 为音乐盒和主菜单音乐提供 MP3 解码。`av_parser` 处理输入流及 ID3v2 头，FFmpeg 8.1 解码后经 `swresample` 输出交错的 16 位 PCM。`CreateInterface` 返回由引擎 `S_Shutdown` 释放的堆对象。

```bat
tools\build_vaudio_miles_x64.cmd
```

产物为 `game\bin\x64\vaudio_miles.dll`。编译输入和运行库与 [video.dll](../video_player/README.md) 共用。
