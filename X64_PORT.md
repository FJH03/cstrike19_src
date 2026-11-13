# CS:GO 2023 Legacy x64 构建与部署

本机路径见 [tools/PATHS.md](tools/PATHS.md)，输入库见 [tools/x64_inputs.md](tools/x64_inputs.md)。

## 增量构建

从仓库根目录用 cmd 执行，按需选择模块或全量构建。需要记录日志时，用第三个参数传入 `%TEMP%\csgo2019_work\` 下的日志路径。

```bat
tools\build_x64.cmd src\engine\engine_win64.vcxproj
tools\build_x64.cmd all
```

`build_x64.cmd` 使用 VS2022 MSBuild、VS2015 v140、SDK `10.0.19041.0` 和 `_vctargets\v170`。单工程平台为 `x64`，解决方案平台为 `win64`。脚本设置 `VALVE_NO_AUTO_P4=1`，并将 `VCInstallDir` 指向 VS2015 的 VC 目录，供 `vstdlib` 的 MASM 步骤使用。VPhysics-Jolt 用 `build_vjolt_x64.cmd` 和 v143。

## 生成工程

首次构建或修改 `.vpc` 后，在 cmd 中运行 VPC 和工程后处理。

```bat
pushd src
devtools\bin\vpc.exe /csgo +csgo_partner /win64 /nop4add /mksln csgo_partner_win64.sln
devtools\bin\vpc.exe /csgo +csgo_jolt /win64 /nop4add /mksln csgo_jolt_win64.sln
popd
powershell -NoProfile -File tools\fix_x64_projects.ps1
```

`fix_x64_projects.ps1` 修正仍指向 x86 的库路径，补 GC 链接依赖，必要时从 `gcsdk_gc.lib` 恢复 `gcsdk.lib`。

## 从零构建

1. 从本地 `CSGO-2019-Libs.zip` 补齐 `src\lib` 和 `src\thirdparty`。补充 ZIP 的 `src/` 条目解到仓库根，V8 三件自编 DLL 恢复到 `game\bin\x64`。其余 ZIP 运行库留给部署脚本。
2. 建好 `game\bin\x64` 和 `game\csgo\bin\x64`，按上节生成工程。
3. 缺 `libz.lib` 时跑 `tools\build_zlib_x64.cmd`。用 `tools\build_x64.cmd all` 构建。若启动器后处理缺 `newdat.exe`，等 `game\bin\x64\newdat.exe` 就位后重编 `launcher_main`。
4. 构建缺少的自编模块，入口为 `tools\build_vjolt_x64.cmd all`、`tools\build_video_player_x64.cmd`、`tools\build_vaudio_miles_x64.cmd`、`tools\build_runtime_stubs_x64.cmd`。V8 重建方式见输入清单。
5. 跑 `tools\check_x64_inputs.ps1` 与 `tools\verify_build_x64.ps1 -LegacyRoot <Legacy 目录>` 检查构建产物和官方资源。

全量方案还包含 Hammer、`mxtoolkitwin32`、`FileSystemOpenDialog`、`shadercompile_dll`、`vrad_dll`、`vvis_dll` 等工具工程，部分仍有 x64 编译或链接问题。运行所需产物以校验脚本的检查结果为准。`phonon.dll` 和 `steamnetworkingsockets.dll` 使用空桩，普通 IP 专服直连走 UDP。

## 部署与冒烟

首次在官方安装上部署时，先备份原版程序与库，官方数据留在 Legacy 安装目录。由用户按 [资源清单](extra-pak/README.md#手动部署资源) 放好 `gameinfo.txt` 和散装资源。

本机从仓库根目录在 PowerShell 中执行。

```powershell
$legacy = 'E:\steam\steamapps\common\csgo legacy'
.\tools\deploy_x64.ps1 -Dst $legacy
.\tools\verify_build_x64.ps1 -LegacyRoot $legacy -Dst $legacy
```

校验通过后在同一个 PowerShell 中冒烟。

```powershell
Push-Location -LiteralPath $legacy
try {
    .\csgo_win64.exe -insecure -novid -d3d9ex +map de_dust2
} finally {
    Pop-Location
}
```

`game\` 的 `csgo_win64.exe`、`csgo_win64.dat`、`srcds_x64.exe` 同步到安装根，`bin\x64` 和 `csgo\bin\x64` 的 DLL 及 `bin\x64\vpk.exe` 同步到对应位置。预编译 DLL 从 ZIP 解到 `bin\x64`。

专服从同一目录启动 `.\srcds_x64.exe -console -game csgo -usercon -insecure +sv_lan 0 +map de_dust2`。
