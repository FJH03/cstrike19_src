# ===========================================================================
#  [CSGO2019] Generate an x64 import library (.lib) from a DLL's export table.
#
#  用途：手头只有 DLL（没有 .lib）时，用 dumpbin 的导出表生成 .def，
#  再用 lib.exe 生成导入库。DLL 名字会被写进 .lib，运行时按该名字查找。
#
#  用法:
#    powershell -NoProfile -File tools\gen_implib_from_dll.ps1 `
#        -Dll <path.dll> -OutLib <path.lib> [-SymbolsFile symbols.txt]
#
#  -SymbolsFile: 可选，只导出文件里列出的符号（一行一个）。
# ===========================================================================
param(
    [Parameter(Mandatory = $true)][string]$Dll,
    [Parameter(Mandatory = $true)][string]$OutLib,
    [string]$SymbolsFile = "",
    [string]$Dumpbin = "",
    [string]$LibExe = ""
)

$ErrorActionPreference = 'Stop'

if (-not $Dumpbin) {
    # 可用 -Dumpbin 参数或 DUMPBIN_EXE 环境变量指定；下面是常见安装位置
    $candidates = @()
    if ($env:DUMPBIN_EXE) { $candidates += $env:DUMPBIN_EXE }
    if ($env:VS2015_DIR) { $candidates += (Join-Path $env:VS2015_DIR 'VC\bin\amd64\dumpbin.exe') }
    if ($env:VS2022_DIR) {
        $msvcRoot = Join-Path $env:VS2022_DIR 'VC\Tools\MSVC'
        if (Test-Path $msvcRoot) {
            $candidates += Get-ChildItem $msvcRoot -Directory | Sort-Object Name -Descending |
                ForEach-Object { Join-Path $_.FullName 'bin\Hostx64\x64\dumpbin.exe' }
        }
    }
    $candidates += @(
        'E:\vs\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\dumpbin.exe',
        'E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\bin\amd64\dumpbin.exe'
    )
    $Dumpbin = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $LibExe) {
    # 可用 -LibExe 参数或 LIB_EXE 环境变量指定；下面是常见安装位置
    $candidates = @()
    if ($env:LIB_EXE) { $candidates += $env:LIB_EXE }
    if ($env:VS2015_DIR) { $candidates += (Join-Path $env:VS2015_DIR 'VC\bin\amd64\lib.exe') }
    if ($env:VS2022_DIR) {
        $msvcRoot = Join-Path $env:VS2022_DIR 'VC\Tools\MSVC'
        if (Test-Path $msvcRoot) {
            $candidates += Get-ChildItem $msvcRoot -Directory | Sort-Object Name -Descending |
                ForEach-Object { Join-Path $_.FullName 'bin\Hostx64\x64\lib.exe' }
        }
    }
    $candidates += @(
        'E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\bin\amd64\lib.exe',
        'E:\vs\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\lib.exe'
    )
    $LibExe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $Dumpbin -or -not (Test-Path $Dumpbin)) { throw "找不到 dumpbin.exe" }
if (-not $LibExe -or -not (Test-Path $LibExe)) { throw "找不到 lib.exe" }
if (-not (Test-Path $Dll)) { throw "找不到 DLL: $Dll" }

$dllName = Split-Path $Dll -Leaf
$outDir = Split-Path $OutLib -Parent
if ($outDir -and -not (Test-Path $outDir)) { New-Item -ItemType Directory -Force -Path $outDir | Out-Null }

$allowed = @()
if ($SymbolsFile) {
    $allowed = Get-Content $SymbolsFile | ForEach-Object { $_.Trim() } | Where-Object { $_ }
}

$lines = & $Dumpbin /exports $Dll 2>&1
$names = New-Object System.Collections.Generic.List[string]
foreach ($line in $lines) {
    if ($line -match '^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]{8}\s+(\S+)\s*$') {
        $name = $Matches[1]
        # 跳过 C++ 修饰名（这些库是 C API，理论上是干净的未修饰名）
        if ($name -match '[?@]') { continue }
        if ($allowed.Count -gt 0 -and ($allowed -notcontains $name)) { continue }
        $names.Add($name)
    }
}
if ($names.Count -eq 0) { throw "没从 $dllName 解析到导出符号" }

$defPath = [System.IO.Path]::ChangeExtension($OutLib, '.def')
$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("LIBRARY $dllName")
[void]$sb.AppendLine('EXPORTS')
foreach ($n in ($names | Sort-Object -Unique)) { [void]$sb.AppendLine("    $n") }
[System.IO.File]::WriteAllText($defPath, $sb.ToString(), (New-Object System.Text.ASCIIEncoding))

& $LibExe "/def:$defPath" /machine:x64 "/out:$OutLib" /nologo
if ($LASTEXITCODE -ne 0) { throw "lib.exe 失败 ($LASTEXITCODE)" }

Write-Output ("OK: {0} ({1} exports) -> {2}" -f $dllName, ($names | Sort-Object -Unique).Count, $OutLib)
