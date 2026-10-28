# CS:GO 2019 (build 730) x64 移植 — 进度 / 操作手册

> 只记 64 位移植：路线、构建参数、模块状态、坑、TODO。游戏性修复记录在 `PROGRESS.md`；硬性要求（构建/部署红线、保护目录）在 `AGENTS.md`。
> 当前运行状态见 `PROGRESS.md`；构建步骤见 §2，从零恢复见 §16。

## 1. 总路线

- 目标：源码树整体编 **Win64**（`csgo_win64.exe` + 各模块 DLL），x64 产物落 `game\bin\x64` / `game\csgo\bin\x64`，32 位产物不动。
- 流程：VPC `/win64` 生成 `*_win64.vcxproj` → MSBuild（VS2015 **v140** + 本仓库 `_vctargets/v170` + Windows SDK 10.0.19041）→ 逐工程补齐缺失的 x64 输入库。
- 构建 `tools\build_x64.cmd <proj|all>`；部署 `tools\deploy_x64.ps1` → `E:\csgo_2019`（`-Dst` / `GAME_DST` 可改；x64 已可玩，见 §15）。

## 2. 构建步骤（可复现）

在仓库根目录的 cmd 中执行；构建命令按需选单模块或整个 solution。

```bat
pushd src
devtools\bin\vpc.exe /csgo +csgo_partner /win64 /nop4add /mksln csgo_partner_win64.sln
popd
powershell -NoProfile -File tools\fix_x64_projects.ps1

rem 单个模块
tools\build_x64.cmd src\engine\engine_win64.vcxproj
rem 整个 solution
tools\build_x64.cmd all
```

### 2.1 路径配置（换机器只改这里）

机器相关路径**统一登记在 `tools\PATHS.md`**（构建工具链、部署目录、输入件/参考数据），
默认值 = 当前开发机布局。换机器不用改脚本：

- cmd 脚本：优先在调用前设置环境变量。也可写 `tools\build_env.local.cmd`（gitignore，最后加载）；其中覆盖 VS/SDK 根路径时，还需同步覆盖 `VCVARS_*`、`MSBUILD_EXE`、`WINDOWSSDK_BIN` 等相关派生变量，因为默认值已在加载前计算。
- PowerShell：用参数（`-Dst` / `-Zip`）或系统环境变量。

示例：`set "VS2015_DIR=D:\Programs\Microsoft Visual Studio 14.0" && tools\build_x64.cmd all`

部署/校验入口：`tools\deploy_x64.ps1 -Dst <安装目录> [-Zip <add.zip>]`（默认 `E:\csgo_2019`）；
`tools\verify_build_x64.ps1 [-Dst <安装目录>]` 检查产物是否齐。

要点：

- `tools\build_x64.cmd` = `vcvarsall amd64` + MSBuild `Release|x64` + `PlatformToolset=v140` + **`VCInstallDir` 指向 VS2015 的 VC 根**。
  不传 `VCInstallDir` 时 MSBuild(VS2022) 会解析到 VS2022 的目录，vstdlib 的 x64 MASM 步骤（`getstackptr64.masm` → `$(VCInstallDir)bin\x86_amd64\ml64.exe`）会失败。
- 隔离客户端需复制并校验 `csgo/resource/vmtcache.txt`；清单及引用的 VMT 都按 `MOD` 读取，正式资源只读回退要挂 `game+mod`，`MOD_WRITE` / 默认写路径仍指隔离目录。启动前同时检查清单哈希和手套 VMT 的 `MOD` 可读性。
- 每次重跑 VPC 之后都要再跑一遍 `tools\fix_x64_projects.ps1`（见 §5）。它只把「仍指向 32 位路径、且 x64 版已存在」的库引用改到 `lib\public\x64\`，所以输出 `0 fix(es)` 属正常，最终以构建结果为准。
- `zlib` 在 csgo_partner 组里但 VPC 不生成 win64 工程 → `tools\build_zlib_x64.cmd` 单独编 `lib\public\x64\libz.lib`（server / panorama / vrad / vvis 都要链它）。
- 生成的 `*_win64.vcxproj` / `csgo_partner_win64.sln` 都是 gitignore 的，可随时重新生成。

## 3. 当前状态

- 2026-10-06：x64 全链路可玩（主菜单 / Play / HUD / 进图 + 背景视频 / 音乐盒），编译 + 部署可复现，见 §13/§14/§15。
- 2026-10-06 晚：FFmpeg 8.1 接入（`video.dll` 放 webm、自编 `vaudio_miles.dll` 放 MP3），退出崩溃修掉，见 §15。
- 当时的 `x64_survey`（101 个工程、逐工程日志）只留在 `%TEMP%\csgo2019_work\`，已过期不追。

## 4. x64 输入库

全部输入（构建产出 / 仓库内自制 / 外部预编译）和重建方式见 **`tools\x64_inputs.md`**；校验用 `tools\check_x64_inputs.ps1`（25 项）。

- `src\lib\` 受保护（AGENTS.md），不做清理。`public\x64\` 同时含工程产物和外部预编译输入；仅前者可重编，后者按清单从本地包恢复。
- `gcsdk.lib` 无源码可编 → 用预编译 `gcsdk_gc.lib` 顶替，另补 `tools\gcsdk_shims\` 三个惰性符号（见 §6）。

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
| `src\game\server\sm_exports.cpp`、`src\engine\sm_exports.cpp` | 新增：SourceMod gamedata 的符号导出（`/export:别名=修饰名`），两文件在 vpc 里标 `Not Using Precompiled Headers` |
| `src\game\server\server_base.vpc` | x64 补 `$Lib appframework [$WIN64]`：gcsdk 的 `gcinterface.obj` 引用 `CAppSystemGroup`，VPC 重新生成不会带这个库（旧工程文件里是"手工"存在的，重生成后 server 链接必失败） |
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
8. **cleanall 副作用**：MSBuild `/t:Clean` 会把 `src\lib\public\*.lib` 里由工程产出的库删掉（mathlib/tier2/... 以及 `gcsdk.lib` 这种“手放进去的”），预编译库（ivp/hk/mss32/Steam 等）不受影响；对照过 `CSGO-2019-Libs.zip`（291 个文件）没有缺失。
9. **x64 库按来源处理**：`src\lib\public\x64\` 混有源码产物和外部预编译输入（如 `gcsdk.lib`、`libprotobuf.lib`），分类见 `tools\x64_inputs.md`。遇到 ICC `__libm_sse2_sincos*` 未解析，先定位引用该符号的库；仅对确认由仓库工程生成的受影响库强制重建，外部预编译库从本地包恢复，不做整目录替换或清理。`build_x64.cmd all` 仍是增量 Build，不保证刷新被外部文件替换的库。（2026-10-15）

## 8. 外部参考与许可

- **Goldy 的开源 x64 移植**：`github.com/jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64`（MIT + 附加条款：保留作者署名、禁止逆向其闭源 `offline_*` DLL）。
  借鉴：`build_phonon64`（Steam Audio 2.0-beta.17 + phonon shim）、`build_video_x64`/`build_video_stub64`（FFmpeg 或 stub）、`build_vaudio_x64`（自写 vaudio_miles，FFmpeg 替代 Miles）、`build_pcre64`、`build_pango_vcpkg64`、`CreateSolution_NoSteam.bat`。
- **Kisak-Strike**：`github.com/SwagSoftware/Kisak-Strike`（100% 开源 CSGO，x64 release 里带预编译 DLL），本项目用它找缺的 x64 运行时 DLL。
- 本仓库工具：`tools\build_x64.cmd`、`tools\fix_x64_projects.ps1`、`tools\gcsdk_shims\`、`tools\video_player\`、`tools\build_gcsdk_shims_x64.cmd`、`tools\build_video_player_x64.cmd`。

## 9. TODO

- 工具类收尾：hammer_dll / hammer_launcher / mxtoolkitwin32 / shadercompile_dll / vrad_dll / vvis_dll / FileSystemOpenDialog（约 17 个 MFC/64 位错误），低优先级。
- 运行时替身换真实现：`phonon.dll`（Steam Audio 2.0-beta.17 + 自写 shim）、`steamnetworkingsockets.dll`（GameNetworkingSockets 自编）。
- vjolt 实机行为验证（载具 / 存档 / 物理）。

## 10. 2026-10-05 进展

### 10.1 V8 5.8.283 x64 —— 自己编出来了 ✅

- 产物：`v8.dll`（10.4MB）、`v8_libbase.dll`、`v8_libplatform.dll` + 三个导入库；导出 9747 个符号，之前缺的 24 个全在。
- 配方（全程不需要 GN/depot_tools/googlesource）：
  - V8 5.8.283 源码（github.com/v8/v8 tag）+ `chromium/gyp@e7079f0e` + Python 2.7.18（`msiexec /a` 免安装解包）
  - `gypfiles\gyp_v8 -f msvs -G msvs_version=2015 -Dtarget_arch=x64 -Dv8_target_arch=x64 -Dcomponent=shared_library -Dv8_enable_i18n_support=0 -Dclang=0 -Dhost_clang=0`
  - MSBuild v140 编 `src\v8.sln`（Release|x64）
  - 踩坑：VS2015 注册表无 InstallDir（用 `GYP_MSVS_OVERRIDE_PATH` 指到 E 盘）；gyp 里调 Unix `which`（加 shim）；component 构建的 C4251/C4275 被 `/WX` 转错（`CL=/wd4251 /wd4275`）；V8 默认用 cygwin 跑构建步骤（把 gyp msvs 生成器默认 `msvs_cygwin_shell` 改 0）；缺 `testing/gtest/gtest_prod.h` 和 `base/trace_event/common/trace_event_common.h` 两个 DEPS（分别从 googletest 钉版和 chromium 镜像取）。
- 替换掉了 Goldy def 生成的占位导入库（`src\lib\common\win64\2015\v8*.dll.lib`），运行时 DLL 进 `game\bin\x64\`。

### 10.2 四个原 V8 卡点模块已全部链接通过 ✅

`client_panorama.dll`（15.7MB）、`panorama.dll`（3.1MB）、`panoramauiclient.dll`（1.8MB）、`soundsystem.dll`。

- `soundsystem` 根因：`soundsystem.vpc` 的 `$Lib soundsystem_lowlevel [$WIN32]` 条件排除 x64 → 改 `[$WIN32 || $WIN64]`；dx9sdk 库改 `$PLATSUBDIR`，mss32 限 `$WIN32`。
- `panorama` 另外三处：libpng 链到 x86（fix 脚本加规则改 `libpng\x64\2015`）；video stub 缺 5 个导出（补齐到与官方一致的 26 个）；parsifal 上游源码已绝版 → 采用 `Nhqdfy/Source-Engine-PanoramaUI-Cascaded-Shadow-Maps` 的自研替代实现（见 §8），放在 `src\panorama\thirdparty\libparsifal-0.8.3\`，VPC 里只对 `$WIN64` 生效。

### 10.3 老客户端（client.dll / Scaleform）已整体移除

运行时只需要 Panorama 客户端（launcher 会 `RemoveParm("-scaleform")`，永远走 Panorama）。已移除：`groups.vgc` 的 `"client"`、`projects.vgc` 的 `$Project "client"`/`"client_sf_panorama"`、`client_cstrike15.vpc`、`client_cstrike15_sf_panorama.vpc`、`src\game\client\cstrike15\Scaleform\` 全部 84 个文件 + `client_cstrike15_inc.vpc` 里的 scaleform folder。

### 10.4 复现保障

- x64 输入清单 / 校验：`tools\x64_inputs.md`、`tools\check_x64_inputs.ps1`。
- 外部件备份 = `extra-pak\CSGO-2019-Libs-x64-add.zip`（已进 git；v8 重编 DLL/导入库、pango/fontconfig 导入库、AES stub、Goldy `offline_steam_x64.dll` / `offline_inventory_x64.dll`、MSYS2 pango/cairo 栈等，说明见 `extra-pak\README.md`）。
- 与 2026-09-01 基线 `CSGO-2019-Libs.zip` 对比：`src\lib` 新增 73 个文件 = 49 个 `public\x64` 构建产物 + 24 个输入件。
- `game\` 树只放构建产物；预编译运行时 DLL 保存在 zip 中，部署时解包（§15.4）。

## 11. vphysics 平替：VPhysics-Jolt（2026-10-05 晚）

- 采用上游 **VPhysics-Jolt**（`github.com/misyltoad/VPhysics-Jolt`，原 Joshua-Ashton，MIT，README 里叫 Volt），
  vendor 到 `src\vphysics_jolt\`：上游源码 + Jolt Physics 源码（钉在 `bbdece36`，直接内嵌，不依赖 submodule）。
- 产物（Release|x64）：
  - `game\bin\x64\vphysics.dll` —— CPU 分发 wrapper（按 CPUID 选 sse2/sse42/avx2），只导出 `CreateInterface`
  - `game\bin\x64\vphysics_jolt_{sse2,sse42,avx2}.dll`
  - `src\lib\public\x64\joltphysics_{sse2,sse42,avx2}.lib`
- 生成 + 编译（可复现）：
  ```bat
  pushd src
  devtools\bin\vpc.exe /csgo +csgo_jolt /win64 /nop4add /mksln csgo_jolt_win64.sln
  popd
  tools\build_vjolt_x64.cmd all
  ```
- **工具集**：vjolt 这 7 个工程用 VS2022 **v143** 编（Jolt 要 C++17/20，v140 编不了）；
  其余全树仍 v140。MSVC v140..v143 二进制兼容，vphysics 只通过 `VPhysics031` 虚接口进引擎。
- 对上游的本地修改（就地打补丁，diff 可见）：
  1. `joltphysics_settings.vpc`：AVX2 的 `$EnableEnhancedInstructionSet` 换成 `$AdditionalOptions /arch:AVX2`
     （本仓库 VPC 不认识 AVX2 ordinal）；统一加 `/std:c++20`。
  2. `vphysics_jolt_inc.vpc`：加 `GAME_CSGO` 定义（走 CSGO 分支）；`OUTBINDIR` 的 `$GAMEDIR` → `game`
     （否则发布到字面量 `$GAMEDIR` 目录）；`-$File` 去掉 `crtoverride.cpp`（用了老 CRT 内部符号
     `__crt_maximum_pointer_shift`，v143 的 UCRT 没有；launcher_main/hammer_launcher 同做法）。
  3. `vphysics_wrapper_inc.vpc`：`OUTBINDIR` 同上。
  4. `vjolt_projects.vgc`：删掉缺文件的 `vphysics_jolt_static` 工程项。
  5. `cbase.h`：补 `<optional>` / `<string_view>`。
  6. `vjolt_interface.cpp`：`AssertMsg_Internal`（新版 tier0 才有）→ `Warning`，Debug 下 `DBG_BREAK()`。
  7. `public\tier1\utlsymbol.h`：`HasElement` 改用 `IsValid()`，规避新编译器 C2666（`!=` 二义）。
- 基础进图已通过；载具、存档等专项物理行为仍需验证。

## 12. x64 实机跑起来的过程（2026-10-05 晚）

### 12.1 部署布局（目标目录默认 `E:\csgo_2019`，`-Dst` / `GAME_DST` 可改）

| 源 | 目标 |
|---|---|
| `game\csgo_win64.exe` / `csgo_win64.dat` / `srcds_x64.exe` | `E:\csgo_2019\`（根） |
| `game\bin\x64\*.dll` | `E:\csgo_2019\bin\x64\`（`launcher_main` 硬编码 `<base>\bin\x64\launcher.dll`） |
| `game\csgo\bin\x64\*.dll` | `E:\csgo_2019\csgo\bin\x64\`（GAMEBIN 在 Win64 下的 `x64\` 回退） |

部署脚本 `tools\deploy_x64.ps1` 同步树内构建产物（含 v8*/video.dll/vaudio_miles.dll），
从 `extra-pak` zip 解包第三方运行库到 `<dst>\bin\x64\`，最后逐文件校验 SHA256（规则见 §15.4）。

在安装目录的 cmd 中按需启动客户端或专服：

```bat
cd /d E:\csgo_2019
rem 客户端
start "" csgo_win64.exe -console -insecure -worldwide -d3d9ex
rem 专服
start "" srcds_x64.exe -console -game csgo -usercon -insecure +sv_lan 0 +map de_dust2
```

### 12.2 引擎需要的运行时 DLL 与来源

| DLL | 来源 / 处理 |
|---|---|
| `cairo.dll` + `libpixman-1-0` / `libfreetype-6` / `libfontconfig-1` / `libglib-2.0-0` / `libpango*` 等 30 个 | MSYS2 x64 GTK 栈（DLL 名与 CSGO 32 位一致）；`libcairo-2.dll` → `cairo.dll`。只在 `extra-pak` zip 里 |
| `panorama_text_pango.dll` | 自己编。导入库用 `tools\gen_implib_from_dll.ps1` 从上面那批 DLL 生成（`pango-1.0/pangoft2-1.0/fontconfig/gobject-2.0/glib-2.0/libfreetype-6`）；Valve 私有钩子 `*_ft2_new_face_substitute` 用 `text\pango_valve_hooks_stub_win64.cpp` 补 |
| x64 `libeay32.lib` | `tools\openssl_aes_stub\`：只实现 `AES_set_decrypt_key` / `AES_decrypt`（uifontfile 用），内部动态调 `bcrypt.dll`；不编 23MB 的 OpenSSL |
| `phonon.dll`（Steam Audio 2.x，engine 直接导入 12 个 `ipl*`） | 官方 `steamaudio_api_2.0-beta.17.zip` 的 `bin\Windows\x64\phonon.dll`（Goldy 同款；他额外加 shim，我们先用 stub 顶，见 12.3） |
| `steamnetworkingsockets.dll`（engine 导入 9 个 SDR 符号） | 先用 stub（`tools\sns_stub`）；Goldy 的做法是 GameNetworkingSockets + vcpkg 自编 |

### 12.3 运行时空桩

- `tools\phonon_stub\` → `game\bin\x64\phonon.dll`
- `tools\sns_stub\` → `game\bin\x64\steamnetworkingsockets.dll`
- 构建：`tools\build_runtime_stubs_x64.cmd`（真 `phonon.dll` 已下好，待接入）

### 12.3b Steam：用 Goldy 的离线 Steam 三件套

`steam_api64.dll` 是开源转发库，离线 Steam / GC 后端为 `offline_steam_x64.dll`，
库存命令桥为 `offline_inventory_x64.dll`；后两件是闭源预编译运行库。
三件 DLL 由 `tools\deploy_x64.ps1` 从 `extra-pak` ZIP 部署到 `bin\x64`，不存放在 `game\`。
本地配置位于 `<game>\userdata\13371337\730\local\`，运行不需要 Steam 客户端。

### 12.3c V8 必须内嵌启动数据

CSGO 引擎**从不调用** `V8::InitializeExternalStartupData()`，所以 V8 5.8.283 必须用
`-Dv8_use_external_startup_data=0` 编译（natives/snapshot 编进 v8.dll），否则
`v8::internal::NativesHolder` 直接 `V8_Fatal` → `OS::Abort`（表现是启动 2 秒内退出）。
固化脚本：`tools\build_v8_x64.cmd`。

### 12.3d launcher stub 需要把 bin\x64 加进 DLL 搜索路径

`engine`/`materialsystem` 会用**裸文件名**加载模块（`Sys_LoadModule("shaderapidx9.dll")`），
默认搜索顺序里没有 `bin\x64` → `SetShaderAPI()` 拿不到 factory → `CMaterialSystem::Connect`
调空指针崩溃。修法：`launcher_main\main.cpp` 启动时 `SetDllDirectoryW("<base>\bin\x64")`。

### 12.4 踩的坑（按出现顺序）

1. **vphysics_jolt wrapper 的 crtoverride.cpp**：`vphysics_wrapper_inc.vpc` 当时漏删，v143 UCRT 下
   `__vcrt_InitializeCriticalSectionEx` 调到坏指针（0x1418）→ 崩溃；wrapper 工程同样补 `-$File`。
2. **wrapper 找不到 jolt DLL**：`Sys_LoadInterface("vphysics_jolt_avx2.dll")` 只在 exe 目录/CWD 找，
   我们的模块在 `bin\x64`；改成按 vphysics.dll 自身目录拼全路径 `LoadLibraryW`（`vphysics_wrapper.cpp`）。
3. **一批 10-04 的旧二进制**：`PANORAMA_ENABLE` vpc 修复（10-04 20:25）后只重编了部分模块；
   `launcher.dll` 里 `bScaleform` 仍为 true（要 `scaleformui.dll`，已移除），`imemanager.dll` 没有
   `CreateInterface` 导出。launcher 的 `CAppSystemGroup::AddSystem` 拿到空 factory 直接 call → 崩溃。
   → **教训：改完 vpc 要么全量重编，要么逐个确认 DLL 比 vcxproj 新**。
4. **中文注释 + 无 BOM 源码**：MSVC（GBK 代码页）和 PowerShell 5.1 都会吃行，导致语法错误；
   编译的 .cpp/.h 里只用 ASCII 注释，脚本存 UTF-8 BOM。

### 12.5 崩溃定位

WER 全内存 dump + cdbX64 用法见 §13.4。

## 13. 2026-10-05 深夜 · 实机跑通到主菜单

### 13.1 2026-10-05 阶段状态

运行所需模块编译通过；101 个工程中仍有 hammer 工具类的 17 个 MFC 错误。一键部署后游戏能进主菜单，
装载 engine / materialsystem / vjolt / panorama / pango / cairo / v8 / 离线 Steam / SNS，VGUI 控制台正常。
当夜 Panorama 面板全黑、进图空指针崩 —— 次日修掉，见 §14.1。

### 13.2 该阶段修复的 x64 问题

| # | 问题 | 修法 |
|---|---|---|
| 1 | vjolt wrapper 也带 `crtoverride.cpp`，v143 UCRT 下崩 | wrapper vpc 同样 `-$File` |
| 2 | wrapper 裸名字加载 `vphysics_jolt_avx2.dll` 找不到 | 按 vphysics.dll 自身目录拼全路径 `LoadLibraryW` |
| 3 | 23 个模块是 10-04 旧二进制（launcher 仍要 scaleformui.dll、imemanager 无 CreateInterface） | 全量重编 |
| 4 | `cdll_client_int.cpp` 的 `PLATFORM_WINDOWS_PC64` 硬拦截 | 去掉拦截 |
| 5 | V8 带外部启动数据 → `V8_Fatal`/`OS::Abort`，2 秒退出 | `-Dv8_use_external_startup_data=0` 重编 |
| 6 | Steam 连不上 → `Error()` 退出 | Goldy 离线三件套（§12.3b） |
| 7 | `steamnetworkingsockets.dll` 返回空指针 → `NET_Init` AV | 完整空实现（`tools\sns_stub`） |
| 8 | 裸名字加载 `shaderapidx9.dll` 失败 → materialsystem 空指针 | launcher_main `SetDllDirectoryW("<base>\bin\x64")` |
| 9 | 主菜单未建时弹 insecure 框 → `CCSGO_MainMenu::GetInstance()` 空 | 加判空降级 |
| 10 | 4 处 `CCSGO_LoadingScreen::GetInstance()` 未判空 | 加判空 |
| 11 | `panorama_text_pango` 缺 x64 依赖 | 从 MSYS2 DLL 生成导入库 + AES 子集 + Valve 钩子 stub |

### 13.3 杂项 / TODO

- hammer 工具类还剩 17 个 MFC/64 位错误（`static_cast` 到 `void (CWnd::*)(UINT_PTR)`、`DoModal` 协变返回等），低优先级。
- `tools\deploy_x64.ps1` 只同步 `bin\x64` / `csgo\bin\x64` / 根 exe，`game\bin\` 里的工具不参与部署。
- phonon / SNS 仍是 stub：phonon（HRTF/空间化）需要按 2017 版 `phonon.h` 接适配层；SNS/SDR 功能尚未实现。普通 IP 专服直连走 UDP，不依赖 SNS。
  （MP3 / 音乐盒 2026-10-06 已由自编 `vaudio_miles` 解决，见 §15.3。）

### 13.4 调试工具链

- **逆向工具**：ida-pro-mcp `E:\ida-pro-mcp`；IDA `E:\ida`。配置与 Python 入口见 `tools\PATHS.md` §5。

- **WER 全内存 dump**：`C:\MyDump\csgo_win64.exe.<pid>.dmp`（目录由注册表 LocalDumps 决定，见 `tools\PATHS.md`）
- **调试器**：微软商店版 WinDbg 的命令行别名 `%LOCALAPPDATA%\Microsoft\WindowsApps\cdbX64.exe`
  ```bat
  cdbX64.exe -z <dump> -y "%REPO_ROOT%\game\bin\x64;%REPO_ROOT%\game\csgo\bin\x64" ^
      -c ".ecxr; r; kb; q"
  rem 直接跑并抓首次 AV
  cdbX64.exe -o -y <sym> -c "g; .ecxr; r; u @rip L10; kb; q" <exe> -insecure -novid -console -d3d9ex
  ```
  （别乱用 `.reload /f`，系统符号会拉很久）
- **弹窗内容**：UI Automation 读（本项目多次用，例如"Engine Error"文本、insecure 弹窗）；
- **窗口截图**：`tools\capture_window.ps1`（PrintWindow → PNG，可用来肉眼确认黑屏/UI 状态）
- **OutputDebugString 捕获**：`tools\capture_debug_output.ps1`（备用；游戏本身很少写 ODS）

### 13.5 今天新增/更新的工具一览

```
tools\build_v8_x64.cmd              V8 5.8.283 x64（内嵌启动数据 + 重编导入库提示）
tools\build_vjolt_x64.cmd           VPhysics-Jolt（v143）
tools\build_runtime_stubs_x64.cmd   phonon / steamnetworkingsockets 占位
tools\build_openssl_aes_stub_x64.cmd  libeay32.lib 的 AES 子集（bcrypt）
tools\deploy_x64.ps1                一键部署 + 哈希校验
tools\gen_implib_from_dll.ps1       DLL 导出表 → 导入库
tools\capture_window.ps1            窗口截图
tools\capture_debug_output.ps1      OutputDebugString 捕获
tools\sns_stub\gen_sns_stub.py      生成 SNS 空实现
src\vphysics_jolt\                  VPhysics-Jolt + Jolt（见 §11）
```

## 14. 2026-10-06 · 全景 UI 跑通 + 指针截断审计

### 14.1 Panorama 全黑的根因：替代 parsifal 返回值反了 ✅

官方 x86 `parsifal.lib` 的 `XMLParser_Parse` 成功返回 1、失败返回 0（panorama 判断 `!= XML_OK`）；
我们的替代实现 `src\panorama\thirdparty\libparsifal-0.8.3\src\parsifal.cpp` 写反了
（`bFailed ? ErrorCode : XML_OK`）→ 每个 layout 都被判解析失败 → 6 个顶层窗口全不建 →
主菜单/加载屏/HUD 全黑、进图空指针崩。改成 `bFailed ? 0 : 1` 后全部正常（README 已补说明）。

### 14.2 指针截断（x64 移植典型坑）

- **已修**：`engine\modelloader.cpp` `Hunk_AllocNameAlignedClear_` 用
  `(unsigned long)pMem` 对齐，Win64 上 `unsigned long` 是 32 位 → 指针被截断，
  `Mod_LoadFaces` 第一张图就崩。改成 `uintp`。
- **已修**：`studiorender\r_studiodraw.cpp` 两处 `(int)pX & ~0x1F` 的预取地址截断。
- **已修**：`panorama\uiengine.cpp` `CancelAsyncJSONWebAPIRequest`：JS 拿到的
  requestID 只有 `HTTPRequestHandle` 的低 32 位，按 64 位句柄查表永远查不到 →
  改成按低 32 位匹配。
- **审计方法**：VPC 工程把 C4311/C4302（指针→32 位）全 `/wd` 掉了，只剩 C4312
  能看（164 条，绝大多数是 `(void*)entindex()` 这类 int-as-pointer，无害）；
  另外用正则全树扫 `(32位类型)指针`，结果同上：运行路径里只有上面这些是真问题。
- **遗留（非致命/休眠，先记着）**：`d3d_async.h` 录音回放 pushbuffer 存指针
  （仅 ASyncMode）、`common\vgui\HtmlWindow.h` 的 `m_hIEWndProc` 是 `long`
  （旧 IE 面板）、`vgui2\...\InputWin32.cpp` IME 菜单把 `&g_ConversionMode_*`
  存进 `int handleValue`、`game\server\ai_network.cpp`（`AI_NODE_TREE` 未开）、
  `tier0\stacktools.cpp`（Xbox）、`sys_dll2.cpp` 的 breakpad 栈回溯（崩溃上传才走）。

### 14.3 字体（2026-10-10）

实现：src/panorama/text/pango_valve_hooks_stub_win64.cpp、uifontfileloaderlinux.cpp。

- FreeType / HarfBuzz 使用解密后的 .vfont；字体配置同步到运行库环境。
- 逐文件注册自带字体；Match/Sort 共用候选过滤，避免同族系统可变字体改变匹配结果。
- 按官方 x86 Pango 的字号减 1px，同步 FreeType 绘制和 HarfBuzz 排版，修复计分板裁字。
- 已增量编译部署；同伴确认粗细一致，用户确认“电脑”完整显示。尚未实现与官方逐像素一致。

### 14.4 视频（背景黑）→ 已解决，见 §15

当时 `tools\video_player\` 的 FFmpeg 版没法用：EVluping 那套其实是 32 位，
腾讯会议的 6.1 是 `--disable-everything` 精简版（无 VP8/VP9/matroska）。
后改用 BtbN 的 FFmpeg 8.1 x64，见 §15。

### 14.5 game 目录布局（2026-10-06）

- `game\bin\` 根目录不放二进制，x64 输出统一进 `game\bin\x64\`：8 个工具 vpc 补 `[$WIN64]` 的
  OUTBINDIR（newdat / vfont / vfont_decompiler / vlocalize / vtex_launcher / vbspinfo /
  shadercompile_launcher / hlmv）；`launcher_main.vpc` 改用 `$NEWDAT` 宏，不再手工塞 tier0/vstdlib。
  改完 vpc 后跑了 VPC（`/win64`）+ `tools\fix_x64_projects.ps1`。
- 删掉的非关键产物（`tools\build_x64.cmd <proj>` 可重建）：`game\bin\` 的 vfont / vfont_decompiler /
  vlocalize / vtex / vbspinfo / shadercompile 与 `bin\tools\`；`game\bin\x64\` 的 vbsp / vrad / vvis /
  vtex_dll / mdllib / unitlib，以及 phonon / SNS 的 `.exp/.lib/.obj` 中间件。
- 保留：根 exe（csgo_win64.exe / srcds_x64.exe / .dat）、`bin\x64` 运行模块 + `newdat.exe`（post-build 必需）、`csgo\bin\x64` 三个模块。
- **树里只留构建产物**：33 个预编译运行时 DLL（MSYS2 栈 30 + zlib1 + steam_api64 + offline_steam_x64）
  从 `game\bin\x64` 删除，唯一副本 = `extra-pak\CSGO-2019-Libs-x64-add.zip`
  （zip 内 `game/bin/x64/` 37 个 = 33 预编译 + v8 三件套/video.dll；§15.4 起变 41 个 = 33 + v8 三件套 + 5 个 FFmpeg 运行库）。
- `tools\make_x64_add_zip.py`：预编译条目从现有 zip 保留（重跑只更新 manifest 与树内文件）。
- `tools\deploy_x64.ps1`：同步树内产物 + 解包 33 个预编译 DLL（跳过 v8*/video.dll）+ SHA256 校验；
  当时 `copied 45` / `unpacked 33` / `hash OK (78)`，实机冒烟通过（菜单/HUD 正常）；
  2026-10-06 晚改成 zip 制，见 §15.4。

## 15. 2026-10-06 晚 · FFmpeg 接入：视频背景 + 音乐盒

### 15.1 FFmpeg 8.1 x64（一次搞定视频和音频）

- 来源：BtbN `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`
  （<https://github.com/BtbN/FFmpeg-Builds/releases>，sha256 `210fc2bb…17496`）。
  LGPL 变体，DLL 依赖只有系统库；VP8/VP9（native + libvpx）、matroska/webm 都在。
- 仓库内落 `tools\video_player\ffmpeg\{include,lib}`：公开头 + MSVC 导入库（BtbN 包里自带，不用再拿 dumpbin 生成）。
- 踩过的废路：`O:\...\EVluping` 的 FFmpeg 4.2 是 **32 位**（README 曾记错，4.2.11 头文件方案作废）；
  腾讯会议 `E:\meet\WeMeet\...avcodec_wm-61.dll` 是 x64 但 `--disable-everything`，没有 VP8/VP9/matroska。

### 15.2 `video.dll`（主菜单背景/开场动画）✅

`tools\video_player\video_player.cpp` 换 8.1 头文件后只需改 `const AVCodec *` 一处；
`tools\build_video_player_x64.cmd` 不再拷运行库（见 15.4）。实机：主菜单背景视频播放正常。

### 15.3 `vaudio_miles.dll`（音乐盒/主菜单音乐）✅

- 根因：引擎 MP3 混音器要 `IVAudio`（`VAudio002`，`snd_dma.cpp` → `FileSystem_LoadModule("vaudio_miles")`）；
  x64 没有这个模块 → `vaudio == NULL` → 所有 MP3 报
  `Failed to load sound '%music\...mainmenu.mp3'. File is missing from disk or is invalid.`（`SE_CANT_CREATE_MIXER`）。
  WAV 音效走引擎内置路径不受影响。
- 做法：`tools\vaudio_miles\vaudio_ffmpeg.cpp`（FFmpeg MP3 + `av_parser` 过 ID3v2 + `swresample` 转 S16），
  `tools\build_vaudio_miles_x64.cmd` 编成 `vaudio_miles.dll`。`CreateMilesAudioEngine()` 返回 NULL（各调用点都判空）。
- 验证：抽 VPK 里的 `valve_csgo_01/mainmenu.mp3` 解码 5s，与官方 `ffmpeg.exe` 逐样本一致（`max|diff|=4`，
  只差开头 2304 采样的 encoder padding）；实机主菜单音乐正常、报错归零。
- **退出崩溃（已修）**：`S_Shutdown` 里是 `delete vaudio;`，第一版把接口做成了静态对象 →
  引擎 free 静态地址，堆校验直接 `0xC0000374`（dump 栈：`engine!S_Shutdown` → vaudio_miles → `RtlFreeHeap`）。
  改成 `new CVAudio` 后，退出事件日志 / dump 均干净（修复前 2/2 崩，修复后连续 2 次退出正常）。

### 15.4 打包 / 部署

- `video.dll` / `vaudio_miles.dll` 不进 zip，和 `v8*.dll` 一起由 `deploy_x64.ps1` 从 `game\bin\x64\` 部署；zip 保留 V8 三件套供恢复。
- `extra-pak\CSGO-2019-Libs-x64-add.zip` 保存预编译输入及运行库，包括 MSYS2 栈、FFmpeg、`steam_api64.dll`、`offline_steam_x64.dll` 和 `offline_inventory_x64.dll`。预编译运行库不放 `game\`，部署从 zip 解到安装目录 `bin\x64`。
- `tools\make_x64_add_zip.py` 默认保留现有 zip 的预编译条目。FFmpeg 首次入包设置 `X64_FFMPEG_DLL_DIR=<本地解包目录>\bin`；离线两件 DLL 首次入包或更新用 `--offline-runtime-dir <本地目录>`。
- 部署结束校验全部部署文件的 SHA256；输出数量以当前脚本和包内容为准。

## 16. 从零重建 runbook（2026-10-07 实测，路径全部可配置）

新检出或输入缺失时按下列顺序恢复，不清理 `src\lib` / `src\thirdparty`。命令从仓库根目录的 cmd 执行，路径配置见 §2.1。

1. 恢复输入件
   - `CSGO-2019-Libs.zip`（路径见 `tools\PATHS.md` 的 `BASE_LIBS_ZIP`）解到 `src\` → 得到 `src\lib` + `src\thirdparty`；
   - `extra-pak\CSGO-2019-Libs-x64-add.zip` 里 `src/...` 的条目解到仓库根；
   - 跑 `tools\fix_x64_projects.ps1`（缺 `gcsdk.lib` 时自动从 `gcsdk_gc.lib` 恢复）；
   - 校验 `tools\check_x64_inputs.ps1` —— 此时缺 `video.dll` 等自编产物属正常。
2. 预建输出目录：`game\`、`game\bin\x64`、`game\csgo\bin\x64`（postbuild 的 `copy` 不会建目录）。
3. 生成 partner 和 Jolt 两套工程，再修正库路径：

   ```bat
   pushd src
   devtools\bin\vpc.exe /csgo +csgo_partner /win64 /nop4add /mksln csgo_partner_win64.sln
   devtools\bin\vpc.exe /csgo +csgo_jolt /win64 /nop4add /mksln csgo_jolt_win64.sln
   popd
   powershell -NoProfile -File tools\fix_x64_projects.ps1
   ```

4. 编 zlib：`tools\build_zlib_x64.cmd`。
5. 第一遍全量：`tools\build_x64.cmd all` —— **允许失败**：`launcher_main` 后处理要等
   `newdat.exe` 编出来（失败会自删 exe），缺 `libz.lib` 会连坐 panorama / server。
6. 第二遍全量：`tools\build_x64.cmd all`。收敛判据 = 只剩工具类工程失败。
7. 边缘模块：`tools\build_vjolt_x64.cmd all`（v143）→ `tools\build_video_player_x64.cmd`
   → `tools\build_vaudio_miles_x64.cmd` → `tools\build_runtime_stubs_x64.cmd`。
8. v8 三件套：从 add zip 的 `game/bin/x64/v8*.dll` 解到 `game\bin\x64`
   （重编走 `tools\build_v8_x64.cmd`，很慢）。
9. `tools\verify_build_x64.ps1` 确认产物齐全。
10. `tools\deploy_x64.ps1` 部署（末尾带 SHA256 校验）→ 冒烟 `csgo_win64.exe -insecure -novid -d3d9ex`。

预期失败白名单（工具类，不参与部署）：`hammer_dll` / `hammer_launcher` / `mxtoolkitwin32` /
`FileSystemOpenDialog` / `shadercompile_dll` / `vrad_dll` / `vvis_dll`（缺 `vmpi.lib` /
`dme_controls.lib` 链）。白名单之外的失败都要处理。
