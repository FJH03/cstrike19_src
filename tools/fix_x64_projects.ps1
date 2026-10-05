<#
    [CSGO2019] Post-VPC fixup for the generated *_win64.vcxproj files.

    VPC keeps a few $Lib references at the 32-bit location (e.g. "..\lib\public\mathlib.lib")
    even when generating for win64 -> those links fail with LNK1181 because the 32-bit
    edition of the library was never built/never shipped in the x64 dump.

    This script rewrites such references to the x64 location ("..\lib\public\x64\<name>.lib")
    but only when the x64 file actually exists, so 32-bit-only libraries (mss32, vmpi, ...)
    are left alone.

    Run it after every VPC win64 regeneration:
        powershell -File tools\fix_x64_projects.ps1
#>
param(
    [string]$SrcRoot = (Join-Path $PSScriptRoot '..\src')
)

$SrcRoot = (Resolve-Path $SrcRoot).Path
$pattern = '<Library Include="(?<pre>(?:\.\.\\)+)lib\\public\\(?<name>[^"\\]+\.lib)"'

$totalProjects = 0
$totalFixes = 0

Get-ChildItem $SrcRoot -Recurse -Filter '*_win64.vcxproj' | ForEach-Object {
    $proj = $_.FullName
    $dir = Split-Path $proj -Parent
    $text = [System.IO.File]::ReadAllText($proj)
    $script:fixesPerProject = 0

    $new = [regex]::Replace($text, $pattern, {
        param($m)
        $pre = $m.Groups['pre'].Value
        $name = $m.Groups['name'].Value
        $x64Rel = $pre + 'lib\public\x64\' + $name
        $x64Full = Join-Path $dir $x64Rel
        if (Test-Path $x64Full) {
            $script:fixesPerProject++
            return '<Library Include="' + $x64Rel + '"'
        }
        return $m.Value
    })

    # Some libs live under their own subdir (e.g. lib\common\libpng\2015\libpng.lib)
    # while the x64 edition sits next to it in an "x64" folder.  VPC emits the
    # 32-bit path for both platforms, so point x64 projects at the real file.
    $pattern2 = '<Library Include="(?<pre>(?:\.\.\\)+)lib\\common\\(?<sub>[^"\\]+)\\2015\\(?<name>[^"\\]+\.lib)"'
    $new = [regex]::Replace($new, $pattern2, {
        param($m)
        $pre = $m.Groups['pre'].Value
        $sub = $m.Groups['sub'].Value
        $name = $m.Groups['name'].Value
        $x64Rel = $pre + 'lib\common\' + $sub + '\x64\2015\' + $name
        $x64Full = Join-Path $dir $x64Rel
        if (Test-Path $x64Full) {
            $script:fixesPerProject++
            return '<Library Include="' + $x64Rel + '"'
        }
        return $m.Value
    })

    if ($new -ne $text) {
        [System.IO.File]::WriteAllText($proj, $new, (New-Object Text.UTF8Encoding($false)))
        $totalProjects++
        $totalFixes += $script:fixesPerProject
        '{0,-60} {1} fix(es)' -f (Split-Path $proj -Leaf), $script:fixesPerProject
    }
}

Write-Output ("done: {0} project file(s) touched, {1} reference(s) moved to lib\public\x64" -f $totalProjects, $totalFixes)

# ---------------------------------------------------------------------------
# gcsdk consumers: the prebuilt x64 gcsdk_gc.lib references three symbols from
# the closed Steam/GC runtime (see tools\gcsdk_shims) and GetProcessMemoryInfo.
# Make sure such projects link the shim library and psapi.
# ---------------------------------------------------------------------------
$shimProjects = 0

# The x64 drop only ships gcsdk_gc.lib; the game trees link "gcsdk.lib".
# Rebuilding the (unbuildable) gcsdk project deletes the copy - restore it here.
$gcsdkLib    = Join-Path $SrcRoot 'lib\public\x64\gcsdk.lib'
$gcsdkGcLib  = Join-Path $SrcRoot 'lib\public\x64\gcsdk_gc.lib'
if ((Test-Path $gcsdkGcLib) -and -not (Test-Path $gcsdkLib)) {
    Copy-Item $gcsdkGcLib $gcsdkLib -Force
    Write-Output 'restored lib\public\x64\gcsdk.lib from gcsdk_gc.lib'
}

Get-ChildItem $SrcRoot -Recurse -Filter '*_win64.vcxproj' | ForEach-Object {
    $proj = $_.FullName
    $text = [System.IO.File]::ReadAllText($proj)
    if ($text -notmatch 'gcsdk\.lib') { return }
    if ($text -match 'gcsdk_shims\.lib') { return }

    $anchor = '<Library Include="..\..\lib\public\x64\gcsdk.lib" />'
    if ($text -notmatch [regex]::Escape($anchor)) { return }

    $insert = $anchor + "`r`n    " +
              '<Library Include="..\..\lib\public\x64\gcsdk_shims.lib" />' + "`r`n    " +
              '<Library Include="psapi.lib" />'
    $new = $text.Replace($anchor, $insert)
    [System.IO.File]::WriteAllText($proj, $new, (New-Object Text.UTF8Encoding($false)))
    $shimProjects++
    'gcsdk shims added: {0}' -f (Split-Path $proj -Leaf)
}
Write-Output ("gcsdk shim rule: {0} project file(s) updated" -f $shimProjects)
