# x64 输入库清单（从零复现依据）

> `src\lib` 整个被 `src/.gitignore` 忽略（`/lib`），x64 移植需要的输入库**不会进 git**。
> 本文档记录每个 x64 输入文件的来源与重建方式；拉原始工程后按本文档 + `tools\build_x64.cmd` 即可复现。
> 校验：`powershell -NoProfile -File tools\check_x64_inputs.ps1`
> 机器相关路径（本机安装位置、恢复源 zip 等）统一见 `tools\PATHS.md`。

## A. 构建输出（重跑 x64 构建即生成，不用备份）

`src\lib\public\x64\*.lib` 里由本仓库源码编译出来的部分：
`appframework / bitmap / bitmap_byteswap / bonesetup / choreoobjects / datamodel / dme_controls /
dmserializers / dmxloader / fgdlib / game_controls / interfaces / kv3lib / libz / mathlib /
mathlib_extended / materialobjects / matsys_controls / mdlobjects / meshutils / movieobjects /
panorama_client / panorama_s1wrapper / particles / quickhull / raytrace / resourcefile /
responserules_runtime / shaderlib / socketlib / soundsystem_lowlevel / tier0..3 / vgui_controls /
vgui_surfacelib / videocfg / vpklib / vstdlib / vtf`

重建：按 `X64_PORT.md §2` 跑 VPC + `tools\fix_x64_projects.ps1` + `tools\build_x64.cmd all`。

## B. 仓库内自制（脚本已跟踪 / 源码在树内）

| 文件 | 重建方式 |
|---|---|
| `lib\common\win64\video64.lib`、`lib\common\x64\video64.lib` | 导入库（panorama 链接用）：`tools\build_video_player_x64.cmd`（FFmpeg 版）或 `tools\build_video_stub_x64.cmd` 都产出同一套导出 |
| `game\bin\x64\video.dll`（自编，**不进 zip**，deploy 从树里拷） | `tools\build_video_player_x64.cmd`（源码 `tools\video_player\video_player.cpp`，FFmpeg 8.1 解 webm；头文件/导入库见 `tools\video_player\ffmpeg\`） |
| `game\bin\x64\vaudio_miles.dll`（自编，**不进 zip**，deploy 从树里拷） | `tools\build_vaudio_miles_x64.cmd`（源码 `tools\vaudio_miles\vaudio_ffmpeg.cpp`，FFmpeg 8.1 解 MP3，`IVAudio`/VAudio002） |
| `tools\video_player\ffmpeg\include` + `lib`（入库） | FFmpeg 8.1 x64 头文件 + MSVC 导入库，来自 BtbN `lgpl-shared-8.1`（sha256 见 `tools\video_player\README.md`） |
| `lib\public\x64\gcsdk_shims.lib` | `tools\build_gcsdk_shims_x64.cmd`（源码 `tools\gcsdk_shims\`） |
| `lib\public\x64\2015\v8*.dll.lib`、`game\bin\x64\v8*.dll` | 见下方 V8 小节（`tools\build_v8_x64.cmd`，待补） |
| `lib\common\x64\jpeglib.lib` | IJG jpeg-8d 源码自编（/MT；树内 `public\jpeglib\jpeglib.h` 为 `JPEG_LIB_VERSION 80`） |
| `lib\common\win64\pcre.lib`、`pcrecpp.lib`、`x64\win64\pcrecpp.lib`、`x64\win64\2015\pcre.lib` | PCRE 8.45 源码自编（NON-AUTOTOOLS，`SUPPORT_UTF/UCP`，/MT） |
| `lib\public\x64\libz.lib` | `tools\build_zlib_x64.cmd`（nmake `win32\Makefile.msc` + `ml64`，/MT；VPC 不生成 win64 zlib 工程） |
| `lib\public\x64\socketlib.lib` | 树内 `src\socketlib\`（vpc 为本仓库补写） |
| `lib\public\x64\steam_api.lib`、`steam_api64.lib` | Goldy 的 steam_api_stub 源码自编（DLL 只留在 `extra-pak` zip 里，见下） |
| `src\dx9sdk\lib\x64\*.lib`（26 个） | 从 `src\thirdparty\dxsdk\lib\x64` 复制 |
| `lib\public\x64\*.lib`（libpng） | 树内 `thirdparty\libpng-1.5.2` 源码编译 |
| `lib\public\x64\joltphysics_{sse2,sse42,avx2}.lib` + `game\bin\x64\vphysics*.dll` | `src\vphysics_jolt\`（VPhysics-Jolt + Jolt 源码，MIT）→ `tools\build_vjolt_x64.cmd all`（v143 编，见 `X64_PORT.md §11`） |
| `lib\common\win64\{pango-1.0,pangoft2-1.0,fontconfig,glib-2.0,gobject-2.0,libfreetype-6}.lib` | `tools\gen_implib_from_dll.ps1` 从 MSYS2 x64 GTK 栈（DLL 只在 `extra-pak` zip 里，来源见 `X64_PORT.md §12.2`）的导出表生成 |
| `src\lib\win64\release\libeay32.lib` | `tools\build_openssl_aes_stub_x64.cmd`（只实现 `AES_set_decrypt_key`/`AES_decrypt`，内部走 `bcrypt`） |

## C. 外部预编译（**无法自制，必须外部获取或备份**）

| 文件 | 来源 | 备注 |
|---|---|---|
| `lib\public\x64\gcsdk_gc.lib`（→ 复制成 `gcsdk.lib`） | Goldy 发布包 / 外部 x64 构建 | 无源码可编；`fix_x64_projects.ps1` 会在缺失时自动从 `gcsdk_gc.lib` 恢复 |
| `lib\public\x64\libprotobuf.lib`（含 `2015\`、`2015\debug\`） | 外部预编译 | 树内只有 32 位 |
| `lib\common\x64\phonon.lib` | Goldy 的 phonon64 构建 | 对应 `build_phonon64` 流程 |
| `lib\public\x64\cairo.lib`、`pixman.lib` | **来源待确认** | 需要补来源/校验 |
| `lib\common\x64\bzip2.lib` | 树内源码可重建（`utils\bzip2`） | 待补脚本 |
| `lib\public\x64\steamdatagram_ticketgen.lib`、`steamnetworkingsockets.lib` | 外部预编译 | 小 lib，仅 3KB/20KB |
| FFmpeg 8.1 x64 运行库（`avcodec-62` / `avformat-62` / `avutil-60` / `swscale-9` / `swresample-6`） | BtbN `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`（sha256 `210fc2bb…17496`） | `video.dll` / `vaudio_miles.dll` 依赖；唯一副本在 `extra-pak` zip 里 |

> C 类最脆弱：换机器/重拉仓库先确认备份（恢复源见 `AGENTS.md` §4）。
> 与 2026-09-01 基线 `CSGO-2019-Libs.zip`（3151 条目）对比：`src\lib` 新增 73 个 = 49 个 `public\x64` 构建产物 + 24 个输入件（上表 B 类）；C 类外部预编译全在基线包内。

> 补丁包 `extra-pak\CSGO-2019-Libs-x64-add.zip`（64 条目 = 24 树内文件 + 39 预编译 + `x64-add-manifest.txt`，**已进 git**）：含 v8 重编 DLL/导入库、FFmpeg 8.1 运行库（video/vaudio 的运行依赖）、`libeay32.lib` AES stub、gcsdk_shims、pcre/jpeglib/bzip2、pango/fontconfig 导入库、Goldy `offline_steam_x64.dll` / `offline_inventory_x64.dll`（闭源后端与命令桥）、MSYS2 pango/cairo 栈（`lib*.dll` + `cairo.dll` + `zlib1.dll`）。
> **zip 只放"不方便自己编"的东西**：`game/bin/x64/` 42 个 = 34 个第三方预编译 + 5 个 FFmpeg 运行库 + v8 三件套；
> `video.dll` / `vaudio_miles.dll` 是自编产物，留在 `game\bin\x64\`，`tools\deploy_x64.ps1` 从树里拷（`$BuildOwned`），其余从 zip 解包。
> 重打包 `tools\make_x64_add_zip.py`：树内文件从树取；预编译条目从现有 zip 保留（FFmpeg DLL 首次入包要设 `X64_FFMPEG_DLL_DIR`）。离线两件 DLL 同等作为 ZIP-owned 运行库，首次入包/更新用 `--offline-runtime-dir <本地目录>`；不在 `game/` 保存。

## V8 5.8.283 x64（自编，2026-10-05 打通）

- 产物：`v8.dll`（10.4MB）、`v8_libbase.dll`、`v8_libplatform.dll` + 三个导入库
- 配方：V8 5.8.283 源码（github.com/v8/v8 tag）+ `chromium/gyp@e7079f0` + Python 2.7.18
  + `gypfiles\gyp_v8 -f msvs -G msvs_version=2015 -Dtarget_arch=x64 -Dcomponent=shared_library
  -Dv8_enable_i18n_support=0 -Dclang=0 -Dhost_clang=0`
  + MSBuild v140（`/wd4251 /wd4275`，cygwin→cmd 的 msvs.py 补丁，补 gtest + trace_event_common 两个 DEPS）
- 耗时：下载 ~40MB + 装 py2.7 + 编译 ~10 分钟
- 待补：把这套步骤固化成 `tools\build_v8_x64.cmd`
