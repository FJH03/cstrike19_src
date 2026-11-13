# x64 输入库

先从本地基础库包和 x64 补充 ZIP 恢复缺件。路径见 [PATHS.md](PATHS.md)，恢复顺序见 [X64_PORT.md](../X64_PORT.md#从零构建)。用 `tools\check_x64_inputs.ps1` 检查输入和配套产物。

## A. 仓库工程产物

`src\lib\public\x64` 的 `tier0`、`vstdlib`、`appframework`、`interfaces`、`mathlib`、`socketlib`、`vpklib`、`kv3lib` 等由本仓库工程生成。对应模块用 `tools\build_x64.cmd` 增量构建。若链接报 ICC 的 `__libm_sse2_sincos*` 未解析，先定位引用符号的库，再重建受影响的仓库工程产物。

## B. 自编模块与导入库

下表的 `lib\` 路径相对 `src\`。

| 文件 | 来源或构建入口 |
|---|---|
| `lib\public\x64\libz.lib` | `tools\build_zlib_x64.cmd`，VPC 未生成 zlib 的 x64 工程 |
| `lib\public\x64\gcsdk_shims.lib` | `tools\build_gcsdk_shims_x64.cmd` |
| `lib\win64\release\libeay32.lib` | `tools\build_openssl_aes_stub_x64.cmd`，用 bcrypt 实现所需 AES 接口 |
| `lib\common\win64\video64.lib`、`lib\common\x64\video64.lib`、`game\bin\x64\video.dll` | `tools\build_video_player_x64.cmd`，链接 `tools\video_player\ffmpeg` 的 FFmpeg 8.1 x64 导入库 |
| `game\bin\x64\vaudio_miles.dll` | `tools\build_vaudio_miles_x64.cmd`，共用 FFmpeg 输入 |
| `lib\common\win64\2015\v8*.dll.lib`、`game\bin\x64\v8*.dll` | 补充 ZIP，重建用 `tools\build_v8_x64.cmd` |
| `lib\common\x64\jpeglib.lib`、`bzip2.lib` | IJG jpeg-8d、仓库 `utils\bzip2` |
| PCRE / PCRECPP x64 库 | PCRE 8.45，`SUPPORT_UTF/UCP`、`/MT` |
| Pango、Fontconfig、GLib、FreeType 导入库 | `tools\gen_implib_from_dll.ps1` 从补充 ZIP 中的 MSYS2 x64 DLL 生成 |
| `lib\public\x64\steam_api.lib`、`steam_api64.lib` | Goldy 的 Steam API stub |
| `lib\public\x64\joltphysics_{sse2,sse42,avx2}.lib`、`game\bin\x64\vphysics*.dll` | `src\vphysics_jolt\`，用 `tools\build_vjolt_x64.cmd all` 和 v143 |

V8 重建依赖本地 V8 5.8.283、`chromium/gyp@e7079f0`、Python 2.7.18 和 Windows `which.cmd`。用 v140 编译，并通过 `-Dv8_use_external_startup_data=0` 内嵌启动数据。

## C. 外部预编译输入

| 文件 | 本地来源 |
|---|---|
| `lib\public\x64\gcsdk_gc.lib` | 基础库包，`fix_x64_projects.ps1` 在缺失时复制为 `gcsdk.lib` |
| `lib\public\x64\libprotobuf.lib` 及 2015 变体、`cairo.lib`、`pixman.lib`、`steamnetworkingsockets.lib` | 基础库包 |
| `lib\common\x64\phonon.lib`、`lib\public\x64\steamdatagram_ticketgen.lib` | 基础库包 |
| `src\dx9sdk\lib\x64\*.lib` | `src\thirdparty\dxsdk\lib\x64` |
| `lib\common\libpng\x64\2015\libpng.lib` | 基础库包，libpng 1.5.2 |
| FFmpeg 8.1 x64、MSYS2 pango/cairo、`steam_api64.dll` 和两件离线 DLL | 补充 ZIP，运行库部署见 [extra-pak/README.md](../extra-pak/README.md#运行库) |
