# ===========================================================================
#  [CSGO2019] Verify that a Release|x64 build produced the expected artifacts.
#
#  用法:
#    powershell -NoProfile -File tools\verify_build_x64.ps1 [-Dst <install dir>]
#
#  不带 -Dst 时只检查仓库内的构建产物（game\ 树），并顺带确认主要的
#  预编译输入存在（v8 导入库 / video64.lib 等），以及 ZIP 中的离线两件运行库。
#  带 -Dst 时额外检查部署目录里对应的文件（不做哈希，哈希在 deploy 脚本里）。
#
#  退出码 0 = 全部就位；1 = 有缺失（逐条列在输出里）。
# ===========================================================================
param(
    [string]$Dst = ""
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$Game = Join-Path $Root 'game'

# game\ tree artifacts (relative to repo root)
$treeChecks = @(
    'game\csgo_win64.exe',
    'game\csgo_win64.dat',
    'game\srcds_x64.exe',
    'game\bin\x64\vpk.exe',
    'game\csgo\bin\x64\client_panorama.dll',
    'game\csgo\bin\x64\server.dll',
    'game\csgo\bin\x64\matchmaking.dll',
    'game\csgo\bin\x64\matchmaking_ds.dll',
    'game\bin\x64\engine.dll',
    'game\bin\x64\engine_ds.dll',
    'game\bin\x64\materialsystem.dll',
    'game\bin\x64\studiorender.dll',
    'game\bin\x64\tier0.dll',
    'game\bin\x64\vstdlib.dll',
    'game\bin\x64\inputsystem.dll',
    'game\bin\x64\filesystem_stdio.dll',
    'game\bin\x64\launcher.dll',
    'game\bin\x64\dedicated.dll',
    'game\bin\x64\soundsystem.dll',
    'game\bin\x64\soundemittersystem.dll',
    'game\bin\x64\panorama.dll',
    'game\bin\x64\panoramauiclient.dll',
    'game\bin\x64\panorama_text_pango.dll',
    'game\bin\x64\serverbrowser.dll',
    'game\bin\x64\scenefilecache.dll',
    'game\bin\x64\valve_avi.dll',
    'game\bin\x64\vguimatsurface.dll',
    'game\bin\x64\vgui2.dll',
    'game\bin\x64\vscript.dll',
    'game\bin\x64\shaderapidx9.dll',
    'game\bin\x64\shaderapiempty.dll',
    'game\bin\x64\stdshader_dx9.dll',
    'game\bin\x64\stdshader_dbg.dll',
    'game\bin\x64\vphysics.dll',
    'game\bin\x64\vphysics_jolt_sse2.dll',
    'game\bin\x64\vphysics_jolt_sse42.dll',
    'game\bin\x64\vphysics_jolt_avx2.dll',
    'game\bin\x64\video.dll',
    'game\bin\x64\vaudio_miles.dll',
    'game\bin\x64\phonon.dll',
    'game\bin\x64\steamnetworkingsockets.dll',
    'game\bin\x64\v8.dll',
    'game\bin\x64\v8_libbase.dll',
    'game\bin\x64\v8_libplatform.dll',
    'src\lib\common\win64\2015\v8.dll.lib',
    'src\lib\common\win64\video64.lib',
    'src\lib\public\x64\libz.lib',
    'src\lib\public\x64\gcsdk.lib',
    'src\lib\public\x64\joltphysics_sse2.lib',
    'extra-pak\csgo\scripts\items\items_game.txt',
    'extra-pak\csgo\resource\vmtcache.txt'
)

$killfeedFiles = @(
    'resource/csgo2019_killfeed_events.res',
    'materials/panorama/images/icons/csgo2019_killfeed/noscope.svg',
    'materials/panorama/images/icons/csgo2019_killfeed/smoke_kill.svg',
    'materials/panorama/images/icons/csgo2019_killfeed/blind_kill.svg',
    'materials/panorama/images/icons/csgo2019_killfeed/flashbang_assist.svg',
    'materials/panorama/images/icons/csgo2019_killfeed/inair.svg'
)

$missing = New-Object System.Collections.Generic.List[string]
foreach ($rel in $treeChecks) {
    $full = Join-Path $Root $rel
    if (-not (Test-Path $full)) { $missing.Add($rel) }
}

# Packed assets replace the loose source files; the manifest records every volume.
$packageRoot = Join-Path $Root 'extra-pak\vpk'
$manifestPath = Join-Path $packageRoot 'manifest.json'
$assetManifest = $null
if (Test-Path -LiteralPath $manifestPath -PathType Leaf) {
    $assetManifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
    $packedFiles = @($assetManifest.files | ForEach-Object { $_.path })
    foreach ($rel in @('scripts/items/items_game.txt', 'resource/vmtcache.txt')) {
        if ($packedFiles -contains $rel) { throw "Editable configuration must remain loose: $rel" }
    }
    foreach ($rel in $killfeedFiles) {
        if ($packedFiles -notcontains $rel) { $missing.Add("${manifestPath}!$rel") }
    }
    foreach ($item in $assetManifest.archives) {
        $full = Join-Path $packageRoot $item.path
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
    }
}
else {
    foreach ($rel in $killfeedFiles) {
        $full = Join-Path (Join-Path $Root 'extra-pak\csgo') $rel
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
    }
}

# Both closed offline modules are distributed only through the runtime ZIP.
$runtimeZip = Join-Path $Root 'extra-pak\CSGO-2019-Libs-x64-add.zip'
if (-not (Test-Path -LiteralPath $runtimeZip)) {
    $missing.Add($runtimeZip)
}
else {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::OpenRead($runtimeZip)
    try {
        foreach ($name in @('offline_steam_x64.dll', 'offline_inventory_x64.dll')) {
            if (-not $archive.GetEntry("game/bin/x64/$name")) { $missing.Add("$runtimeZip!game/bin/x64/$name") }
        }
    } finally { $archive.Dispose() }
}

if ($Dst) {
    if (-not (Test-Path $Dst)) { throw "找不到部署目录: $Dst" }
    foreach ($name in @('csgo_win64.exe', 'csgo_win64.dat', 'srcds_x64.exe')) {
        if (-not (Test-Path (Join-Path $Dst $name))) { $missing.Add("$Dst\$name") }
    }
    foreach ($rel in @('bin\x64\vphysics.dll',
                       'bin\x64\vpk.exe',
                       'bin\x64\v8.dll', 'bin\x64\video.dll', 'bin\x64\vaudio_miles.dll',
                       'bin\x64\offline_steam_x64.dll', 'bin\x64\offline_inventory_x64.dll',
                       'bin\x64\avcodec-62.dll',
                       'csgo\bin\x64\server.dll', 'csgo\bin\x64\client_panorama.dll',
                       'csgo\scripts\items\items_game.txt', 'csgo\resource\vmtcache.txt')) {
        if (-not (Test-Path (Join-Path $Dst $rel))) { $missing.Add("$Dst\$rel") }
    }
    $installedGame = Join-Path $Dst 'csgo'
    if (Test-Path -LiteralPath (Join-Path $installedGame 'csgo2019_extra_dir.vpk') -PathType Leaf) {
        if (-not $assetManifest) { $missing.Add($manifestPath) }
        else {
            foreach ($item in $assetManifest.archives) {
                $full = Join-Path $installedGame $item.path
                if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
            }
        }
    }
    else {
        foreach ($rel in $killfeedFiles) {
            $full = Join-Path $installedGame $rel
            if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
        }
    }
}

if ($missing.Count -gt 0) {
    Write-Output ("MISSING {0} artifact(s):" -f $missing.Count)
    $missing | ForEach-Object { Write-Output "  $_" }
    Write-Output ""
    Write-Output "提示: 先按 X64_PORT.md §16 的顺序重编缺失模块（工具类工程失败属预期）。"
    exit 1
}

Write-Output ("build artifacts OK ({0} checked){1}" -f $treeChecks.Count, $(if ($Dst) { " + deploy dir" } else { "" }))
exit 0
