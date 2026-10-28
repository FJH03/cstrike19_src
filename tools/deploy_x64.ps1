# ===========================================================================
#  [CSGO2019] Deploy the x64 build from the source tree to the test install.
#
#  Layout (matches launcher_main / GAMEBIN x64 fallback):
#    game\csgo_win64.exe / csgo_win64.dat / srcds_x64.exe -> <dst>\
#    game\bin\x64\*.dll                                   -> <dst>\bin\x64\
#    game\csgo\bin\x64\*.dll                              -> <dst>\csgo\bin\x64\
#
#  game\ only carries *our* build outputs.  The prebuilt runtime modules
#  (offline_steam_x64 / offline_inventory_x64 / steam_api64 / MSYS2 pango+cairo stack) live only in
#  extra-pak\CSGO-2019-Libs-x64-add.zip and are unpacked into <dst>\bin\x64
#  here.  video.dll + vaudio_miles.dll (FFmpeg-backed) and the FFmpeg 8.1
#  runtime DLLs: our two modules are build products and come from the tree,
#  the FFmpeg runtime DLLs live in the zip (nothing in the tree to take).
#
#  Usage:
#    powershell -NoProfile -File tools\deploy_x64.ps1 [-Dst E:\csgo_2019] [-Zip <add.zip>] [-SkipHashCheck]
# ===========================================================================
param(
    # 部署目标目录（游戏安装目录）；不传时取 GAME_DST 环境变量，未设则 E:\csgo_2019
    [string]$Dst = '',
    # 预编译运行库包；默认 <repo>\extra-pak\CSGO-2019-Libs-x64-add.zip
    [string]$Zip = '',
    [switch]$SkipHashCheck
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$Src = Join-Path $Root 'game'
if (-not $Dst) { $Dst = if ($env:GAME_DST) { $env:GAME_DST } else { 'E:\csgo_2019' } }
if (-not $Zip) { $Zip = Join-Path $Root 'extra-pak\CSGO-2019-Libs-x64-add.zip' }

# built by this repo and deployed straight from game\bin\x64
$BuildOwned = @('v8.dll', 'v8_libbase.dll', 'v8_libplatform.dll',
                'video.dll', 'vaudio_miles.dll')

# third-party runtime that only exists in the zip (never copied from the tree)
$ZipOwned = @('avcodec-62.dll', 'avformat-62.dll', 'avutil-60.dll',
              'swscale-9.dll', 'swresample-6.dll', 'steam_api64.dll',
              'offline_steam_x64.dll', 'offline_inventory_x64.dll')

if (-not (Test-Path $Src)) { throw "找不到 game 目录: $Src" }
if (-not (Test-Path $Dst)) { throw "找不到目标目录: $Dst" }
if (-not (Test-Path -LiteralPath $Zip)) { throw "找不到预编译运行库包: $Zip" }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$checkArchive = [System.IO.Compression.ZipFile]::OpenRead($Zip)
try {
    foreach ($name in $ZipOwned) {
        if (-not $checkArchive.GetEntry("game/bin/x64/$name")) { throw "运行库包缺少 $name" }
    }
} finally { $checkArchive.Dispose() }

New-Item -ItemType Directory -Force -Path (Join-Path $Dst 'bin\x64'), (Join-Path $Dst 'csgo\bin\x64') | Out-Null

$files = @()

# Keep the stock event/UI packs intact; ship the kill feed additions as loose files.
$killfeedData = @(
    'resource\csgo2019_killfeed_events.res',
    'materials\panorama\images\icons\csgo2019_killfeed\noscope.svg',
    'materials\panorama\images\icons\csgo2019_killfeed\smoke_kill.svg',
    'materials\panorama\images\icons\csgo2019_killfeed\blind_kill.svg',
    'materials\panorama\images\icons\csgo2019_killfeed\flashbang_assist.svg',
    'materials\panorama\images\icons\csgo2019_killfeed\inair.svg'
)
foreach ($relativePath in $killfeedData) {
    $dataSrc = Join-Path (Join-Path $Root 'extra-pak\csgo') $relativePath
    if (-not (Test-Path -LiteralPath $dataSrc -PathType Leaf)) { throw "Missing killfeed data: $dataSrc" }
    $dataDst = Join-Path (Join-Path $Dst 'csgo') $relativePath
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dataDst) | Out-Null
    Copy-Item -LiteralPath $dataSrc -Destination $dataDst -Force
    $files += [pscustomobject]@{ Src = $dataSrc; Dst = $dataDst }
}

foreach ($name in @('csgo_win64.exe', 'csgo_win64.dat', 'srcds_x64.exe')) {
    $p = Join-Path $Src $name
    if (Test-Path $p) {
        Copy-Item $p $Dst -Force
        $files += [pscustomobject]@{ Src = $p; Dst = (Join-Path $Dst $name) }
    }
}

foreach ($pair in @(@('bin\x64', 'bin\x64'), @('csgo\bin\x64', 'csgo\bin\x64'))) {
    $from = Join-Path $Src $pair[0]
    $to = Join-Path $Dst $pair[1]
    if (-not (Test-Path $from)) { continue }
    foreach ($f in Get-ChildItem (Join-Path $from '*.dll')) {
        if ($ZipOwned -contains $f.Name) { continue }
        Copy-Item $f.FullName $to -Force
        $files += [pscustomobject]@{ Src = $f.FullName; Dst = (Join-Path $to $f.Name) }
    }
}

Write-Output ("copied {0} files -> {1}" -f $files.Count, $Dst)

# ---- prebuilt runtime pack straight from the add-on zip -------------------
if (Test-Path $Zip) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::OpenRead($Zip)
    $shaZip = [System.Security.Cryptography.SHA256]::Create()
    $nZip = 0
    try {
        foreach ($e in $archive.Entries) {
            if (-not $e.FullName.StartsWith('game/bin/x64/')) { continue }
            $name = $e.FullName.Substring($e.FullName.LastIndexOf('/') + 1)
            if (-not $name.EndsWith('.dll', [StringComparison]::OrdinalIgnoreCase) -or $BuildOwned -contains $name) { continue }
            $out = Join-Path (Join-Path $Dst 'bin\x64') $name
            $in = $e.Open()
            try {
                $ms = New-Object System.IO.MemoryStream
                try { $in.CopyTo($ms) } finally { $in.Dispose() }
                $bytes = $ms.ToArray()
                $ms.Dispose()
            }
            catch { $in.Dispose(); throw }
            $zipHash = [BitConverter]::ToString($shaZip.ComputeHash($bytes)).Replace('-', '')
            [System.IO.File]::WriteAllBytes($out, $bytes)
            $files += [pscustomobject]@{ ZipHash = $zipHash; Dst = $out }
            $nZip++
        }
    }
    finally { $archive.Dispose(); $shaZip.Dispose() }
    Write-Output ("unpacked {0} prebuilt runtime dlls from {1}" -f $nZip, (Split-Path $Zip -Leaf))
}
else {
    Write-Output ("WARNING: {0} not found - prebuilt runtime dlls not deployed" -f $Zip)
}

if (-not $SkipHashCheck) {
    $bad = @()
    foreach ($f in $files) {
        if ($f.PSObject.Properties['Src']) {
            if ((Get-FileHash $f.Src).Hash -ne (Get-FileHash $f.Dst).Hash) { $bad += $f.Dst }
        }
        elseif ($f.PSObject.Properties['ZipHash']) {
            if ($f.ZipHash -ne (Get-FileHash $f.Dst).Hash) { $bad += $f.Dst }
        }
    }
    if ($bad.Count -gt 0) {
        Write-Output ("HASH MISMATCH: {0} files" -f $bad.Count)
        $bad | ForEach-Object { Write-Output "  $_" }
        exit 1
    }
    Write-Output ("hash check OK ({0} files)" -f $files.Count)
}
