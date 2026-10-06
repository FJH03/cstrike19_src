# vaudio_miles (x64) — FFmpeg 版 MP3 流解码器

官方 `bin\vaudio_miles.dll` 是 32 位 Miles（mss32）封装，x64 用不了。
引擎 `snd_dma.cpp` 的 `VAudioInit()` 会 `FileSystem_LoadModule("vaudio_miles")`
取 `VAudio002`，拿不到时 `vaudio == NULL` → 所有 MP3（音乐盒 / 主菜单音乐）
建 mixer 失败，控制台刷
`[Sound] S_StartSound(): Failed to load sound '%music\...\mainmenu.mp3'`。
WAV 音效走引擎内置路径，不受影响。

本模块用 FFmpeg 8.1 的 MP3 解码器补上同一个 `IVAudio` 接口：

| 文件 | 说明 |
|---|---|
| `vaudio_ffmpeg.cpp` | `IVAudio` + `IAudioStream` 实现（MP3 → 16bit PCM） |
| `../build_vaudio_miles_x64.cmd` | 构建脚本（v140，用 `tools\video_player\ffmpeg` 的头文件/导入库） |

实现要点：

- 数据由引擎侧 `IAudioStreamEvent::StreamRequestData` 提供（offset -1 = 继续），
  先过 `av_parser`（游戏 mp3 带 ID3v2 头，裸喂 decoder 会 `Header missing`），
  再 `avcodec_send_packet`/`receive_frame`，`swresample` 转 S16 交错。
- `GetOutputRate/Channels` 取文件原生值（音乐都是 44.1k 立体声）；
  `GetPosition/SetPosition` 以解码输出字节计（仅存档恢复用，游戏正常播放不 seek）。
- `CreateMilesAudioEngine()` 返回 NULL（没有 Miles；引擎所有调用点都判空）。
- `CreateInterface` 必须返回 **new 出来的对象**：`S_Shutdown` 里会 `delete vaudio`，
  返回静态对象会让引擎 free 一个非堆指针（退出时 `0xC0000374` 堆损坏，踩过）。

验证：拿 VPK 里抽出的 `sound/music/valve_csgo_01/mainmenu.mp3` 解码 5s，
与 BtbN `ffmpeg.exe` 解码结果逐样本比对，`max|diff| = 4`（仅开头差 2304
采样=52ms 的 encoder padding，官方 CLI 保留了这段静音）；实机进主菜单
`Failed to load sound` 归零、音乐正常播放。

产物 `game\bin\x64\vaudio_miles.dll` 是自编件，**不进 zip**（本地几秒能编）：
`tools\deploy_x64.ps1` 直接从树里拷；它依赖的 FFmpeg 运行库才在
`extra-pak\CSGO-2019-Libs-x64-add.zip` 里解包。
