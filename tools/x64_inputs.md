# x64 输入库清单（从零复现依据）

> `src\lib` 整个被 `src/.gitignore` 忽略（`/lib`），x64 移植需要的输入库**不会进 git**。
> 本文档记录 x64 输入文件的来源与恢复方式；完整构建顺序见 `X64_PORT.md` §16。`lib\...` 路径均相对 `src\`。
> 校验：`powershell -NoProfile -File tools\check_x64_inputs.ps1`
> 机器相关路径（本机安装位置、恢复源 zip 等）统一见 `tools\PATHS.md`。

## A. 仓库工程的构建输出

`src\lib\public\x64\*.lib` 里由本仓库源码编译出来的部分：
`appframework / bitmap / bitmap_byteswap / bonesetup / choreoobjects / datamodel / dme_controls /
dmserializers / dmxloader / fgdlib / game_controls / interfaces / kv3lib / libz / mathlib /
mathlib_extended / materialobjects / matsys_controls / mdlobjects / meshutils / movieobjects /
panorama_client / panorama_s1wrapper / particles / quickhull / raytrace / resourcefile /
responserules_runtime / shaderlib / socketlib / soundsystem_lowlevel / tier0..3 / vgui_controls /
vgui_surfacelib / videocfg / vpklib / vstdlib / vtf`

重建：按 `X64_PORT.md §2` 跑 VPC + `tools\fix_x64_projects.ps1` + `tools\build_x64.cmd all`。

## B. 自制库与导入库（恢复 / 重建方式）

| 文件 | 重建方式 |
|---|---|
| `lib\common\win64\video64.lib`、`lib\common\x64\video64.lib` | 导入库（panorama 链接用）：`tools\build_video_player_x64.cmd`（FFmpeg 版） |
| `game\bin\x64\video.dll`（自编，**不进 zip**，deploy 从树里拷） | `tools\build_video_player_x64.cmd`（源码 `tools\video_player\video_player.cpp`，FFmpeg 8.1 解 webm；头文件/导入库见 `tools\video_player\ffmpeg\`） |
| `game\bin\x64\vaudio_miles.dll`（自编，**不进 zip**，deploy 从树里拷） | `tools\build_vaudio_miles_x64.cmd`（源码 `tools\vaudio_miles\vaudio_ffmpeg.cpp`，FFmpeg 8.1 解 MP3，`IVAudio`/VAudio002） |
| `tools\video_player\ffmpeg\include` + `lib`（入库） | FFmpeg 8.1 x64 头文件 + MSVC 导入库，来自 BtbN `lgpl-shared-8.1`（sha256 见 `tools\video_player\README.md`） |
| `lib\public\x64\gcsdk_shims.lib` | `tools\build_gcsdk_shims_x64.cmd`（源码 `tools\gcsdk_shims\`） |
| `lib\common\win64\2015\v8*.dll.lib`、`game\bin\x64\v8*.dll` | `tools\build_v8_x64.cmd`，构建要求见下方 V8 小节 |
| `lib\common\x64\jpeglib.lib` | IJG jpeg-8d 源码自编（/MT；树内 `public\jpeglib\jpeglib.h` 为 `JPEG_LIB_VERSION 80`） |
| `lib\common\win64\pcre.lib`、`pcrecpp.lib`、`x64\win64\pcrecpp.lib`、`x64\win64\2015\pcre.lib` | PCRE 8.45 源码自编（NON-AUTOTOOLS，`SUPPORT_UTF/UCP`，/MT） |
| `lib\public\x64\libz.lib` | `tools\build_zlib_x64.cmd`（nmake `win32\Makefile.msc` + `ml64`，/MT；VPC 不生成 win64 zlib 工程） |
| `lib\public\x64\socketlib.lib` | 树内 `src\socketlib\`（vpc 为本仓库补写） |
| `lib\public\x64\steam_api.lib`、`steam_api64.lib` | Goldy 的 steam_api_stub 源码自编（DLL 只留在 `extra-pak` zip 里，见下） |
| `src\dx9sdk\lib\x64\*.lib`（26 个） | 从 `src\thirdparty\dxsdk\lib\x64` 复制 |
| `lib\common\libpng\x64\2015\libpng.lib` | 树内 `thirdparty\libpng-1.5.2` 源码编译 |
| `lib\public\x64\joltphysics_{sse2,sse42,avx2}.lib` + `game\bin\x64\vphysics*.dll` | `src\vphysics_jolt\`（VPhysics-Jolt + Jolt 源码，MIT）→ `tools\build_vjolt_x64.cmd all`（v143 编，见 `X64_PORT.md §11`） |
| `lib\common\win64\{pango-1.0,pangoft2-1.0,fontconfig,glib-2.0,gobject-2.0,libfreetype-6}.lib` | `tools\gen_implib_from_dll.ps1` 从 MSYS2 x64 GTK 栈（DLL 只在 `extra-pak` zip 里，来源见 `X64_PORT.md §12.2`）的导出表生成 |
| `src\lib\win64\release\libeay32.lib` | `tools\build_openssl_aes_stub_x64.cmd`（只实现 `AES_set_decrypt_key`/`AES_decrypt`，内部走 `bcrypt`） |

## C. 预编译输入（优先从本地包恢复）

| 文件 | 来源 | 备注 |
|---|---|---|
| `lib\public\x64\gcsdk_gc.lib`（→ 复制成 `gcsdk.lib`） | Goldy 发布包 / 外部 x64 构建 | 无源码可编；`fix_x64_projects.ps1` 会在缺失时自动从 `gcsdk_gc.lib` 恢复 |
| `lib\public\x64\libprotobuf.lib`（含 `2015\`、`2015\debug\`） | 外部预编译 | 树内只有 32 位 |
| `lib\common\x64\phonon.lib` | Goldy 的 phonon64 构建 | 对应 `build_phonon64` 流程 |
| `lib\public\x64\cairo.lib`、`pixman.lib` | **来源待确认** | 需要补来源/校验 |
| `lib\common\x64\bzip2.lib` | 树内源码可重建（`utils\bzip2`） | 待补脚本 |
| `lib\public\x64\steamdatagram_ticketgen.lib`、`steamnetworkingsockets.lib` | 外部预编译 | 小 lib，仅 3KB/20KB |
| FFmpeg 8.1 x64 运行库（`avcodec-62` / `avformat-62` / `avutil-60` / `swscale-9` / `swresample-6`） | BtbN `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`（sha256 `210fc2bb…17496`） | `video.dll` / `vaudio_miles.dll` 依赖；唯一副本在 `extra-pak` zip 里 |

> `src\lib` 受保护，不做清理。输入缺失时检查本地基础包和补充包；恢复源见 `tools\PATHS.md`。是否可重建按各条目判断。

> 补充包 `extra-pak\CSGO-2019-Libs-x64-add.zip` 已进 git：含 V8 DLL/导入库、FFmpeg 运行库、AES stub、gcsdk_shims、pcre/jpeglib/bzip2、pango/fontconfig 导入库、离线 Steam/库存两件 DLL 和 MSYS2 pango/cairo 栈。
> `tools\deploy_x64.ps1` 从 `game\bin\x64\` 部署 V8、`video.dll`、`vaudio_miles.dll`；第三方运行库从 zip 解包。zip 保留 V8 三件套用于恢复，video/vaudio 不入包。
> 重打包 `tools\make_x64_add_zip.py`：树内文件从树取；预编译条目从现有 zip 保留（FFmpeg DLL 首次入包要设 `X64_FFMPEG_DLL_DIR`）。离线两件 DLL 同等作为 ZIP-owned 运行库，首次入包/更新用 `--offline-runtime-dir <本地目录>`；不在 `game/` 保存。

## V8 5.8.283 x64（自编，2026-10-05 打通）

- 产物：`v8.dll`（10.4MB）、`v8_libbase.dll`、`v8_libplatform.dll` + 三个导入库
- 构建输入：本地 V8 5.8.283 源码、`chromium/gyp@e7079f0`、Python 2.7.18。
- 配方：`gypfiles\gyp_v8 -f msvs -G msvs_version=2015 -Dtarget_arch=x64 -Dcomponent=shared_library
  -Dv8_use_external_startup_data=0 -Dv8_enable_i18n_support=0 -Dclang=0 -Dhost_clang=0`
  + MSBuild v140（`/wd4251 /wd4275`，cygwin→cmd 的 msvs.py 补丁，补 gtest + trace_event_common 两个 DEPS）
- 构建脚本：`tools\build_v8_x64.cmd`（要求启动数据内嵌；路径配置见 `tools\PATHS.md`）。
