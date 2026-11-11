param(
    [string]$LegacyRoot = 'E:\steam\steamapps\common\csgo legacy',
    [string]$Dst = $LegacyRoot,
    [string]$InventoryFile = 'E:\csgo_2019\userdata\13371337\730\local\stub_items.txt',
    [switch]$UseExistingInventory,
    [string]$ConfigSource = 'E:\csgo_2019',
    [switch]$Sync2019Config,
    [switch]$Launch
)

$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$LegacyRoot = [IO.Path]::GetFullPath($LegacyRoot).TrimEnd('\')
$Dst = [IO.Path]::GetFullPath($Dst).TrimEnd('\')
foreach ($relative in @('csgo\pak01_dir.vpk', 'csgo\panorama\code.pbin', 'platform\platform_pak01_dir.vpk', 'chrome.pak')) {
    if (!(Test-Path -LiteralPath (Join-Path $LegacyRoot $relative))) { throw "Missing Legacy resource: $relative" }
}

[IO.Directory]::CreateDirectory($Dst) | Out-Null
& (Join-Path $repo 'tools\deploy_x64.ps1') -Dst $Dst
$game = Join-Path $Dst 'csgo'
$local = Join-Path $Dst 'userdata\13371337\730\local'
foreach ($directory in @('csgo\cfg', 'platform', 'userdata\13371337\730\local\cfg')) {
    [IO.Directory]::CreateDirectory((Join-Path $Dst $directory)) | Out-Null
}

# Game assets and extra-pak/csgo/gameinfo.txt are installed manually.
[IO.File]::WriteAllText((Join-Path $Dst 'steam_appid.txt'), "730`r`n", [Text.Encoding]::ASCII)

if ($Sync2019Config) {
    $configCount = 0
    foreach ($pair in @(@('csgo\cfg', 'csgo\cfg'), @('userdata\13371337\730\local\cfg', 'userdata\13371337\730\local\cfg'))) {
        $from = [IO.Path]::GetFullPath((Join-Path $ConfigSource $pair[0]))
        $to = [IO.Path]::GetFullPath((Join-Path $Dst $pair[1]))
        if ($from -eq $to) { throw 'The configuration source must be outside the test install.' }
        if (!(Test-Path -LiteralPath $from)) { continue }
        foreach ($file in Get-ChildItem -LiteralPath $from -Recurse -File) {
            if ($file.Name -like 'stub_bridge_*' -or $file.Name -eq 'stub_automm_go.flag' -or
                $file.Name -in @('offline_inventory_catalog.json', 'inventory_compat_manifest.json')) { continue }
            $target = [IO.Path]::GetFullPath((Join-Path $to $file.FullName.Substring($from.Length + 1)))
            if (!$target.StartsWith($to + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Invalid configuration target.' }
            [IO.Directory]::CreateDirectory((Split-Path $target -Parent)) | Out-Null
            Copy-Item -LiteralPath $file.FullName -Destination $target -Force
            if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $target).Hash) {
                throw "Configuration copy verification failed: $($file.Name)"
            }
            ++$configCount
        }
    }
    Write-Output "Synchronized $configCount configuration files."
}

if ($UseExistingInventory) {
    if (!(Test-Path -LiteralPath $InventoryFile)) { throw "Missing inventory: $InventoryFile" }
    $inventoryDirectory = Split-Path ([IO.Path]::GetFullPath($InventoryFile)) -Parent
    foreach ($name in @('stub_items.txt', 'csgo2019_inventory_attributes.vdf', 'csgo2019_stattrak_counts.dat')) {
        $source = Join-Path $inventoryDirectory $name
        if (!(Test-Path -LiteralPath $source)) { continue }
        $before = (Get-FileHash -LiteralPath $source).Hash
        $target = Join-Path $local $name
        if ([IO.Path]::GetFullPath($source) -eq [IO.Path]::GetFullPath($target)) {
            throw 'The inventory source must be outside the isolated test install.'
        }
        Copy-Item -LiteralPath $source -Destination $target -Force
        if ((Get-FileHash -LiteralPath $target).Hash -ne $before -or
            (Get-FileHash -LiteralPath $source).Hash -ne $before) { throw "Inventory copy verification failed: $name" }
    }
    Write-Output 'Imported inventory, metadata and StatTrak ledger into the isolated user directory.'
}

& python -B (Join-Path $repo 'tools\offline_inventory_catalog.py') `
    --schema (Join-Path $LegacyRoot 'csgo\scripts\items\items_game.txt') `
    --catalog (Join-Path $game 'cfg\offline_inventory_catalog.json')
if ($LASTEXITCODE -ne 0) { throw 'Official inventory catalog generation failed.' }

Write-Output "Test install: $Dst"
Write-Output "Resources: $LegacyRoot"
Write-Output "User data: $local"
if ($Launch) {
    $savedLocal = $env:USRLOCALCSGO
    try {
        $env:USRLOCALCSGO = $local
        Start-Process -FilePath (Join-Path $Dst 'csgo_win64.exe') -WorkingDirectory $Dst `
            -ArgumentList '-insecure -novid -d3d9ex -worldwide -windowed -noborder -w 1280 -h 720' `
            -WindowStyle Hidden
    } finally {
        $env:USRLOCALCSGO = $savedLocal
    }
}
