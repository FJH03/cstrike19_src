# [CSGO2019] Verify the x64 input libraries exist (src\lib is gitignored).
# See tools\x64_inputs.md for where each file comes from / how to rebuild it.
param([string]$RepoRoot = (Join-Path $PSScriptRoot '..'))

$RepoRoot = (Resolve-Path $RepoRoot).Path
$checks = @(
    @{ Path = 'src\lib\common\win64\2015\v8.dll.lib';           How = 'tools\build_v8_x64.cmd (see tools\x64_inputs.md)' },
    @{ Path = 'src\lib\common\win64\2015\v8_libbase.dll.lib';   How = 'tools\build_v8_x64.cmd' },
    @{ Path = 'src\lib\common\win64\2015\v8_libplatform.dll.lib'; How = 'tools\build_v8_x64.cmd' },
    @{ Path = 'game\bin\x64\v8.dll';                            How = 'tools\build_v8_x64.cmd' },
    @{ Path = 'game\bin\x64\v8_libbase.dll';                    How = 'tools\build_v8_x64.cmd' },
    @{ Path = 'game\bin\x64\v8_libplatform.dll';                How = 'tools\build_v8_x64.cmd' },
    @{ Path = 'src\lib\common\win64\pcre.lib';                  How = 'PCRE 8.45 rebuild (tools\x64_inputs.md B)' },
    @{ Path = 'src\lib\common\win64\pcrecpp.lib';               How = 'PCRE 8.45 rebuild' },
    @{ Path = 'src\lib\common\x64\jpeglib.lib';                 How = 'IJG jpeg-8d rebuild' },
    @{ Path = 'src\lib\common\win64\video64.lib';               How = 'tools\build_video_stub_x64.cmd' },
    @{ Path = 'game\bin\x64\video.dll';                         How = 'tools\build_video_stub_x64.cmd' },
    @{ Path = 'src\lib\public\x64\gcsdk.lib';                   How = 'copy of gcsdk_gc.lib (external, category C)' },
    @{ Path = 'src\lib\public\x64\gcsdk_gc.lib';                How = 'external prebuilt (category C)' },
    @{ Path = 'src\lib\public\x64\gcsdk_shims.lib';             How = 'tools\build_gcsdk_shims_x64.cmd' },
    @{ Path = 'src\lib\public\x64\steam_api64.lib';             How = 'steam_api_stub rebuild' },
    @{ Path = 'src\lib\public\x64\socketlib.lib';               How = 'build socketlib_win64' },
    @{ Path = 'src\lib\public\x64\kv3lib.lib';                  How = 'build kv3lib_win64' },
    @{ Path = 'src\lib\public\x64\libz.lib';                    How = 'rebuild from thirdparty\zlib-1.2.5' },
    @{ Path = 'src\lib\public\x64\libprotobuf.lib';             How = 'external prebuilt (category C)' },
    @{ Path = 'src\lib\common\x64\phonon.lib';                  How = 'external prebuilt (category C)' },
    @{ Path = 'src\lib\public\x64\cairo.lib';                   How = 'external (source unknown - see tools\x64_inputs.md)' },
    @{ Path = 'src\dx9sdk\lib\x64\d3d9.lib';                    How = 'copy from src\thirdparty\dxsdk\lib\x64' }
)

$missing = 0
foreach ($c in $checks) {
    $full = Join-Path $RepoRoot $c.Path
    if (Test-Path $full) {
        '{0,-58} OK' -f $c.Path
    } else {
        $missing++
        '{0,-58} MISSING  ->  {1}' -f $c.Path, $c.How
    }
}

Write-Output ("`n{0} checked, {1} missing.  See tools\x64_inputs.md" -f $checks.Count, $missing)
if ($missing -gt 0) { exit 1 }
