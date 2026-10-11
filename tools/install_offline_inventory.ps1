# Install both closed offline runtime modules from the add-on ZIP.
# No network access and no prebuilt DLLs written into game/.
param(
    [Alias('ReferenceZip')][string]$Zip = '',
    [string]$Dst = 'E:\csgo_2019'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $Zip) { $Zip = Join-Path $root 'extra-pak\CSGO-2019-Libs-x64-add.zip' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Zip))
$modules = @()
$sha = [Security.Cryptography.SHA256]::Create()
try {
    foreach ($name in @('offline_steam_x64.dll', 'offline_inventory_x64.dll')) {
        $entries = @($archive.Entries | Where-Object { $_.FullName -eq "game/bin/x64/$name" })
        if ($entries.Count -ne 1) { throw "Runtime ZIP must contain exactly one $name" }
        $stream = $entries[0].Open()
        $buffer = New-Object IO.MemoryStream
        try { $stream.CopyTo($buffer); $bytes = $buffer.ToArray() }
        finally { $stream.Dispose(); $buffer.Dispose() }
        $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','')
        $modules += [pscustomobject]@{ Name=$name; Bytes=$bytes; Hash=$hash }
    }
} finally { $archive.Dispose(); $sha.Dispose() }
$directory = Join-Path $Dst 'bin\x64'
foreach ($module in $modules) {
    New-Item -ItemType Directory -Force -Path $directory | Out-Null
    $target = Join-Path $directory $module.Name
    # An unchanged installed DLL may be loaded by a running game.
    if (-not (Test-Path -LiteralPath $target) -or (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $module.Hash) {
        [IO.File]::WriteAllBytes($target,$module.Bytes)
    }
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $module.Hash) { throw "Hash mismatch: $target" }
    Write-Output "Installed and verified: $target"
}
