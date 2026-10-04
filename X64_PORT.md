# CS:GO 2019 (build 730) x64 移植 — 进度 / 操作手册

> 本文只记录 **64 位移植** 专项：路线、构建参数、已补的库、模块状态、踩过的坑、Todo。
> 32 位的现状/问题记录仍在 `PROGRESS.md`；硬性要求（构建部署红线、保护目录）在 `AGENTS.md`。
> 最近更新：2026-10-04

## 1. 总路线

- 目标：源码树整体编 **Win64**（`csgo_win64.exe` + 各模块 DLL），与现有 32 位可玩版本并存。
- 流程：VPC `/win64` 生成 `*_win64.vcxproj` → MSBuild（VS2015 **v140** + 本仓库 `_vctargets/v170` + Windows SDK 10.0.19041）→ 逐工程补齐缺失的 x64 输入库。
- 目前 x64 产物只落在 `game\bin\x64` / `csgo\bin\x64`（未部署到 `E:\csgo_2019`，那还是 32 位可玩版本）。

## 2. 构建步骤（可复现）

```bat
cd src
devtools\bin\vpc.exe /csgo +csgo_partner /win64 /nop4add /mksln csgo_partner_win64.sln
powershell -NoProfile -File tools\fix_x64_projects.ps1

tools\build_x64.cmd src\engine\engine_win64.vcxproj      :: 单个模块
tools\build_x64.cmd all                                  :: 整个 solution
```

要点：

- `tools\build_x64.cmd` = `vcvarsall amd64` + MSBuild `Release|x64` + `PlatformToolset=v140` + **`VCInstallDir` 指向 VS2015 的 VC 根**。
  不传 `VCInstallDir` 时 MSBuild(VS2022) 会解析到 VS2022 的目录，vstdlib 的 x64 MASM 步骤（`getstackptr64.masm` → `$(VCInstallDir)bin\x86_amd64\ml64.exe`）会失败。
- 每次重跑 VPC 之后都要再跑一遍 `tools\fix_x64_projects.ps1`（见 §5）。
- 生成的 `*_win64.vcxproj` / `csgo_partner_win64.sln` 都是 gitignore 的，可随时重新生成。

## 3. 当前状态（2026-10-04）

### 3.1 已能编过 x64（核心）

```
csgo_win64.exe   engine.dll   engine_ds.dll   server.dll
materialsystem   shaderapidx9  studiorender   inputsystem   localize
vgui2(vgui_dll)  vgui_controls  vgui_surfacelib  vguimatsurface  matsys_controls
datacache  vscript  scenefilecache  particles  raytrace  stdshader_dx9  stdshader_dbg
shaderlib  shadercompile_launcher  materialobjects  resourcefile
panorama_client  panorama_s1wrapper  matchmaking(+ds/base)  serverbrowser
launcher  launcher_main(csgo.exe)  imemanager  soundemittersystem  valve_avi
tier0/1/2/3  vstdlib  mathlib(+extended)  interfaces  appframework  ...
```

截至 2026-10-04：`*_win64.vcxproj` 共 101 个（94 个基础 + 6 个 VPC 条件补出来的 + socketlib），
已确认编过 85+；能编过的清单和每工程日志在 `%TEMP%\csgo2019_work\x64_survey.tsv`、`%TEMP%\csgo2019_work\x64logs\`。

### 3.2 还差什么

| 模块 | 卡点 | 计划 |
|---|---|---|
| `client_panorama` / `panorama` / `panoramauiclient` | **V8 5.8.283 x64**。Goldy 的 `v8.def` 是另一个 V8 版本：我们需要的符号 37/37、17/17 不在其导出表里（`HandleScope::CreateHandle(Isolate*, Object*)` vs 他的 `(Isolate*, uint64)`），适配不了 | ① 从 Kisak-Strike release 取预编译 x64 `v8.dll`（451MB，**未下完，暂缓**，下次继续：`game_client-kphys.zip` v0.0.8）② 否则按 V8 5.8.283 源码自编 |
| `panorama_text_pango` | 需要 x64 的 pango/glib/freetype/fontconfig（`lib\common\win64\*.lib`） | 按 Goldy 的路子用 vcpkg 编（`pango:x64-windows fontconfig:x64-windows freetype:x64-windows glib:x64-windows`） |
| `soundsystem` | 缺 1 个符号 `CAudioDeviceList::BuildDeviceList` | 待查（可能是 x64 条件编译问题） |
| `hammer_dll` / `hammer_launcher` / `mxtoolkitwin32` / `hlmv` / `shadercompile_dll` / `FileSystemOpenDialog` / `vrad_dll` / `vvis_dll` | 工具类：MFC 强转、`GWL_USERDATA→GWLP_USERDATA`、`size_t` 传参、缺 `vmpi.lib`/libjpeg | 低优先级，逐个修 |
| 运行时 DLL | 缺 x64：`v8.dll`/`v8_libbase`/`v8_libplatform`、`cairo.dll`、`phonon.dll`、pango 栈、`mss32`/`vaudio_miles`（或其替代） | 见 §4/§6 |

## 4. 已补齐的 x64 输入库（都在 `src\lib\` 下）

| 库 | 来源 |
|---|---|
| `dx9sdk\lib\x64\*.lib`（26 个） | 从 `src\thirdparty\dxsdk\lib\x64` 复制（树里 dx9sdk 原本只有 x86） |
| `lib\common\x64\jpeglib.lib` | IJG **jpeg-8d** 源码自编（树里 `public\jpeglib\jpeglib.h` 是 `JPEG_LIB_VERSION 80`，必须用 8 系源码；/MT） |
| `lib\common\win64\2015\{v8,v8_libbase,v8_libplatform}.dll.lib` | 用 Goldy 的 `.def` 生成（`lib /def: /machine:x64`）——**ABI 不匹配，仅用于打通链接，等真正的 5.8.283 x64 DLL 替换** |
| `lib\common\x64\win64\2015\pcre.lib`、`lib\common\x64\win64\pcrecpp.lib` | **PCRE 8.45** 手工编译（NON-AUTOTOOLS：`config.h.generic` 开 `SUPPORT_UTF/UCP`，`pcrecpparg.h`/`pcre_stringpiece.h` 用树里 `src\common\pcre` 的成品，/MT） |
| `lib\common\x64\win64\video64.lib`、`src\lib\common\win64\video.dll` | 自写 **video stub**（`tools\video_stub\`），导出与官方 32 位 `video.dll` 一致的 18 个符号（工厂函数返回空） |
| `lib\public\x64\libz.lib` | 树内 `thirdparty\zlib-1.2.5` 源码编（逐文件，/MT） |
| `lib\public\x64\kv3lib.lib` | `kv3lib` 加入 csgo_partner group 后生成、编译 |
| `lib\public\x64\socketlib.lib` | 源码从 Goldy 树恢复（Valve 原版 `socketlib.cpp`），`socketlib.vpc` 为本仓库补写 |
| `lib\public\x64\steam_api64.lib` / `steam_api.lib` + `steam_api64.dll` | Goldy 的 MIT forwarder 源码（`steam_api_stub`）自编；导出 38 个，覆盖各模块需要的 23 个；无 Steam 时返回失败（离线行为） |
| `lib\public\x64\gcsdk.lib` | ⚠ 用预编译 `gcsdk_gc.lib` 顶替（真正 x64 `gcsdk.lib` 无源码可编，见 §6） |
| `lib\public\x64\gcsdk_shims.lib` | `tools\gcsdk_shims\`：补 `GetValveDatacenterIPToken`、`GetSDOMemcachedRevisionForType`、`CRatelimitedSpewController::RegisterSpew` 三个惰性符号 |

## 5. 生成工程的后处理 — `tools\fix_x64_projects.ps1`

每次 VPC 重新生成之后跑；做三件事（幂等）：

1. 把 x64 工程里仍写成 32 位路径的库引用改到 `lib\public\x64\`（仅当 x64 版真实存在；约 14 工程 / 84 处）
2. 给链接 `gcsdk.lib` 的 x64 工程补 `gcsdk_shims.lib` + `psapi.lib`
3. `lib\public\x64\gcsdk.lib` 缺失时自动从 `gcsdk_gc.lib` 复制恢复（**gcsdk 工程 Rebuild 会把它删掉**）

## 6. VPC / 源码层的改动（相对原始 dump）

| 文件 | 改动 |
|---|---|
| `src\vpc_scripts\projects.vgc` | 6 个项目条件补 `|| $WIN64`：`client_cstrike15_panorama`、`panorama`、`panorama_client`、`panorama_text_pango`、`panorama_s1wrapper`、`panoramauiclient` |
| `src\vpc_scripts\source_base.vpc` | `PANORAMA_ENABLE` 条件补 `$WIN64`（否则 `interfaces.cpp` 里 `g_pPanoramaUIEngine`/`g_pIMEManager` 不定义） |
| `src\vpc_scripts\groups.vgc` | `csgo_partner` 组新增 `shaderapidx9`、`kv3lib`、`socketlib`（原 group 未列；x64 需要） |
| `src\socketlib\socketlib.{cpp,vpc}` | 新增：源码来自 Goldy 树（Valve 原版），vpc 为本仓库补写 |
| `src\gcsdk\**`、`src\public\gcsdk\**` | ⚠ 从 Goldy 树恢复的 gcsdk 源码/头文件**编不过**（他发布的 .cpp 与 .h 不是同一修订，`job.cpp`/`workthreadpool.cpp` 等报成员不一致），当前未加入 group；保留作参考 |
| `src\dx9sdk\lib\x64\*` | 新增（26 个 x64 DX 库） |

> 改动 PANORAMA_ENABLE 之后必须**重编 `interfaces_win64`**，否则 `g_pPanoramaUIEngine` 未解析（踩过）。

## 7. 踩过的坑（按出现顺序）

1. **MASM / VCInstallDir**：vstdlib x64 的 `getstackptr64.masm` 自定义步骤用 `$(VCInstallDir)bin\x86_amd64\ml64.exe`；用 VS2022 的 MSBuild 时不传 `VCInstallDir` 必然失败。→ 已固化进 `tools\build_x64.cmd`。
2. **VPC 的 `$WIN32` 条件**会把工程整体排除在 win64 之外（6 个 UI/客户端工程）。→ 已按 Goldy 的做法补 `$WIN64`。
3. **32 位路径的库引用**：VPC 生成 x64 工程时部分 `$Lib` 仍指向 `lib\public\*.lib`（x64 不存在）。→ `fix_x64_projects.ps1` 批量改到 `lib\public\x64\`。
4. **PCH 顺序**：`steamextra\rtime.cpp` 这种 `#ifdef POSIX/#else/#include "stdafx.h"` 结构与 `/Yu` 冲突（C1020）。gcsdk 工程需把 PCH 关掉（`NotUsing`）。
5. **VS2015 的 cl.exe 一次编译多个源文件会崩**（`error D8000` + 内部编译器错误）。→ 脚本一律逐文件编译。
6. **Goldy 的 gcsdk 源码不可用**：他发布的 `.cpp` 与 `.h` 版本不一致（`k_EJobPauseReasonCount`、`CJob::StartJobFromNetworkMsg` 等找不到）。→ 放弃，改用 `gcsdk_gc.lib` + 3 个 shim 符号。
7. **Goldy 的 v8.def 不是 5.8.283**：导出表里 `CreateHandle` 是 `(Isolate*, unsigned __int64)`；我们头文件要 `(Isolate*, Object*)`，且 `TryCatch`/`Utf8Value` 等根本不在其导出表。→ 不能用，需要真正的 5.8.283 x64 构建。
8. **cleanall 副作用**：MSBuild `/t:Clean` 会把 `src\lib\public\*.lib` 里由工程产出的库删掉（mathlib/tier2/... 以及 `gcsdk.lib` 这种“手放进去”的），预编译库（ivp/hk/mss32/Steam 等）不受影响；对照过 `CSGO-2019-Libs.zip`（291 个文件）没有缺失。

## 8. 外部参考与许可

- **Goldy 的开源 x64 移植**：`github.com/jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64`（MIT + 附加条款：保留作者署名、禁止逆向其闭源 `offline_*` DLL）。
  借鉴：`build_phonon64`（Steam Audio 2.0-beta.17 + phonon shim）、`build_video_x64`/`build_video_stub64`（FFmpeg 或 stub）、`build_vaudio_x64`（自写 vaudio_miles，FFmpeg 替代 Miles）、`build_pcre64`、`build_pango_vcpkg64`、`CreateSolution_NoSteam.bat`。
- **Kisak-Strike**：`github.com/SwagSoftware/Kisak-Strike`（100% 开源 CSGO，x64 release 里带预编译 DLL），本项目用它找缺的 x64 运行时 DLL。
- 本仓库工具：`tools\build_x64.cmd`、`tools\fix_x64_projects.ps1`、`tools\gcsdk_shims\`、`tools\video_stub\`、`tools\build_gcsdk_shims_x64.cmd`、`tools\build_video_stub_x64.cmd`。

## 9. TODO

- [ ] **V8 5.8.283 x64**：从 Kisak-Strike release（`SwagSoftware/Kisak-Strike` v0.0.8，`game_client-kphys.zip`，451MB）里取 `v8.dll`/`v8_libbase`/`v8_libplatform`，先核对 `HandleScope::CreateHandle` 签名；对不上就自编 V8 5.8.283。（2026-10-04：下载中途取消，未完成文件已删，下次重下）
- [ ] `client_panorama_win64.vcxproj` 补 v8 库引用（VPC 条件只给了 `$WIN32`）
- [ ] pango/glib/freetype/fontconfig x64（vcpkg）→ `panorama_text_pango`
- [ ] `soundsystem` 缺的符号
- [ ] 运行时 x64 DLL：cairo、phonon、pango 栈、`mss32`/`vaudio_miles` 替代
- [ ] 工具类收尾（hammer / mxtk / shadercompile / vrad / vvis / FileSystemOpenDialog）
- [ ] 全量 x64 复跑 `x64_survey`，出一份最终"能编/不能编"清单
