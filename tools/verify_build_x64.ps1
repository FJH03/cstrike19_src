# ===========================================================================
#  [CSGO2019] Verify that a Release|x64 build produced the expected artifacts.
#
#  用法:
#    powershell -NoProfile -File tools\verify_build_x64.ps1 [-Dst <install dir>] [-LegacyRoot <legacy dir>]
#
#  不带 -Dst 时检查 game\ 构建产物和 extra-pak\csgo 四件自有散装资源，并确认主要的
#  预编译输入存在（v8 导入库 / video64.lib 等），以及 ZIP 中的离线两件运行库。
#  官方数据直接读 Legacy；带 -Dst 时检查部署文件及其与 game\ 的 SHA256。
#
#  退出码 0 = 全部就位；1 = 有缺失（逐条列在输出里）。
# ===========================================================================
param(
    [string]$Dst = "",
    [string]$LegacyRoot = 'E:\steam\steamapps\common\csgo legacy'
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$ExtraAssets = Join-Path $Root 'extra-pak\csgo'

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
    'extra-pak\csgo\gameinfo.txt'
)

$customAssetFiles = @(
    'resource/csgo2019_killfeed_events.res',
    'materials/panorama/images/hud/deathnotice/inair.svg',
    'scripts/game_sounds_csgo2019.txt',
    'sound/csgo2019/items/flashlight1.wav'
)

$missing = New-Object System.Collections.Generic.List[string]
foreach ($rel in $treeChecks) {
    $full = Join-Path $Root $rel
    if (-not (Test-Path $full)) { $missing.Add($rel) }
}

# Legacy supplies the official assets through gameinfo search paths.
# The user manually deploys these four loose assets from extra-pak/csgo.
foreach ($rel in $customAssetFiles) {
    $full = Join-Path $ExtraAssets $rel
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
}

# Read the original Legacy loose files or VPK entries without extracting to disk.
$python = if ($env:PYTHON3_EXE) { $env:PYTHON3_EXE }
          elseif (Test-Path -LiteralPath 'E:\py 3.12\python.exe') { 'E:\py 3.12\python.exe' }
          else { (Get-Command python -ErrorAction Stop).Source }
$legacyProbe = @'
import hashlib, pathlib, sys
sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
from vpk_extract import read_tree, extract
root = pathlib.Path(sys.argv[2])
files = []
for folder, names in (
    ('csgo', ('scripts/items/items_game.txt', 'resource/vmtcache.txt',
              'resource/csgo_english.txt', 'resource/csgo_schinese.txt')),
    ('platform', ('shaders/fxc/phong_ps30.vcs', 'shaders/fxc/weapondecal_vs30.vcs',
                  'shaders/fxc/weapondecal_ps30.vcs'))):
    directory = root / folder
    archive = directory / ('pak01_dir.vpk' if folder == 'csgo' else 'platform_pak01_dir.vpk')
    entries, _ = read_tree(archive)
    for name in names:
        loose = directory / name
        if loose.is_file():
            data = loose.read_bytes()
        elif name in entries:
            data = extract(archive, entries[name])
        else:
            raise ValueError('Missing official Legacy asset: ' + folder + '/' + name)
        if not data:
            raise ValueError('Empty official Legacy asset: ' + name)
        files.append((folder + '/' + name, len(data), hashlib.sha256(data).hexdigest()))
pbin = root / 'csgo/panorama/code.pbin'
data = pbin.read_bytes()
if data[:4] != b'PAN\x02':
    raise ValueError('Legacy Panorama requires the original PAN02 code.pbin')
files.append(('csgo/panorama/code.pbin', len(data), hashlib.sha256(data).hexdigest()))
print('official Legacy data readable (' + str(len(files)) + ' files)')
'@
$legacyProbe | & $python -B - $PSScriptRoot $LegacyRoot
if ($LASTEXITCODE -ne 0) { throw 'Official Legacy data verification failed' }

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
    foreach ($rel in $treeChecks) {
        if (-not $rel.StartsWith('game\', [StringComparison]::OrdinalIgnoreCase)) { continue }
        $source = Join-Path $Root $rel
        $target = Join-Path $Dst $rel.Substring(5)
        if (-not (Test-Path -LiteralPath $target -PathType Leaf)) { $missing.Add($target) }
        elseif ((Test-Path -LiteralPath $source -PathType Leaf) -and
                (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne
                (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash) {
            $missing.Add("SHA256 mismatch: $target")
        }
    }
    foreach ($rel in @('bin\x64\vphysics.dll',
                       'bin\x64\vpk.exe',
                       'bin\x64\v8.dll', 'bin\x64\video.dll', 'bin\x64\vaudio_miles.dll',
                       'bin\x64\offline_steam_x64.dll', 'bin\x64\offline_inventory_x64.dll',
                       'bin\x64\avcodec-62.dll',
                       'csgo\bin\x64\server.dll', 'csgo\bin\x64\client_panorama.dll',
                       'csgo\gameinfo.txt')) {
        if (-not (Test-Path (Join-Path $Dst $rel))) { $missing.Add("$Dst\$rel") }
    }
    $installedGame = Join-Path $Dst 'csgo'
    foreach ($rel in $customAssetFiles) {
        $full = Join-Path $installedGame $rel
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $missing.Add($full) }
        else {
            $source = Join-Path $ExtraAssets $rel
            if ((Test-Path -LiteralPath $source -PathType Leaf) -and
                (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne
                (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash) {
                $missing.Add("SHA256 mismatch: $full")
            }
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
