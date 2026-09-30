param(
	[string]$Path = 'E:\steam\steamapps\common\csgo legacy\csgo\bin\client_panorama.dll',
	[string]$OutDir = 'E:\cstrike19_src\_official_api'
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir | Out-Null }

$bytes = [System.IO.File]::ReadAllBytes($Path)
Write-Output ("scanning $Path (" + $bytes.Length + " bytes)")

$strings = New-Object System.Collections.Generic.List[string]
$sb = New-Object System.Text.StringBuilder
for ($i = 0; $i -lt $bytes.Length; $i++) {
	$b = $bytes[$i]
	if ($b -ge 32 -and $b -lt 127) { [void]$sb.Append([char]$b); continue }
	if ($sb.Length -ge 8) { [void]$strings.Add($sb.ToString()) }
	[void]$sb.Clear()
}
if ($sb.Length -ge 8) { [void]$strings.Add($sb.ToString()) }
Write-Output ("ascii strings >=8 chars: " + $strings.Count)

$funcs = $strings | Where-Object { $_ -match '^CUiComponent_[A-Za-z0-9_]+::UiComponentFunction_[A-Za-z0-9_]+$' } | Sort-Object -Unique
$types = $strings | Where-Object { $_ -match '^CUiComponent_[A-Za-z0-9_]+$' } | Sort-Object -Unique
$events = $strings | Where-Object { $_ -match '^PanoramaComponent_[A-Za-z0-9_]+$' } | Sort-Object -Unique
$apis = $strings | Where-Object { $_ -match '^[A-Za-z0-9_]+API$' } | Sort-Object -Unique

$funcs | Set-Content (Join-Path $OutDir 'component_functions.txt') -Encoding UTF8
$types | Set-Content (Join-Path $OutDir 'component_types.txt') -Encoding UTF8
$events | Set-Content (Join-Path $OutDir 'panorama_events.txt') -Encoding UTF8
$apis | Set-Content (Join-Path $OutDir 'api_globals.txt') -Encoding UTF8

Write-Output ("component functions : " + $funcs.Count)
Write-Output ("component types     : " + $types.Count)
Write-Output ("panorama events     : " + $events.Count)
Write-Output ("API globals         : " + $apis.Count)

Write-Output '=== API globals ==='
$apis | ForEach-Object { "  $_" }
Write-Output '=== component types ==='
$types | ForEach-Object { "  $_" }

Write-Output '=== functions per component ==='
$funcs | ForEach-Object { ($_ -split '::')[0] } | Group-Object | Sort-Object Count -Descending |
	ForEach-Object { "{0,-40} {1}" -f $_.Name, $_.Count }
