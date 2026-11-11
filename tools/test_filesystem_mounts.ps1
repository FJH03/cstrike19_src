param(
    [string]$BinDir = (Join-Path $PSScriptRoot '..\game\bin\x64')
)

# Build a v140 x64 integration runner, generate tiny local VPKs, and exercise the
# actual loader against filesystem_stdio.dll. No game data or library is changed.
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$BinDir = [IO.Path]::GetFullPath($BinDir)
$tempBase = [IO.Path]::GetFullPath((Join-Path $env:TEMP 'csgo2019_work'))
$testRoot = Join-Path $tempBase ('filesystem_mounts_' + [guid]::NewGuid().ToString('N'))
$savedPath = $env:PATH
$exitCode = 1

function Write-Text([string]$Path, [string]$Text) {
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path)) | Out-Null
    [IO.File]::WriteAllText($Path, $Text, [Text.Encoding]::ASCII)
}

function Get-Crc32([byte[]]$Bytes) {
    [uint32]$crc = [uint32]::MaxValue
    foreach ($byte in $Bytes) {
        $crc = $crc -bxor [uint32]$byte
        for ($bit = 0; $bit -lt 8; $bit++) {
            if ($crc -band 1) { $crc = ($crc -shr 1) -bxor [uint32]3988292384 }
            else { $crc = $crc -shr 1 }
        }
    }
    return [uint32]($crc -bxor [uint32]::MaxValue)
}

function Write-ZeroString([IO.BinaryWriter]$Writer, [string]$Text) {
    $Writer.Write([Text.Encoding]::ASCII.GetBytes($Text))
    $Writer.Write([byte]0)
}

function New-TestVpk([string]$Path, [System.Collections.IDictionary]$Files, [switch]$Split, [string]$Directory = 'probe') {
    # Match this tree's VPKDirHeader_t (version 2, 28 bytes). Its embedded-data
    # reader always adds that header size, including when reading a v1 directory.
    # Entries are <Directory>/<key>.txt. Hash/signature sections are optional and empty.
    $tree = New-Object IO.MemoryStream
    $data = New-Object IO.MemoryStream
    $writer = New-Object IO.BinaryWriter($tree)
    Write-ZeroString $writer 'txt'
    Write-ZeroString $writer $Directory
    foreach ($name in ($Files.Keys | Sort-Object)) {
        [byte[]]$bytes = [Text.Encoding]::ASCII.GetBytes([string]$Files[$name])
        Write-ZeroString $writer $name
        $writer.Write([uint32](Get-Crc32 $bytes))
        $writer.Write([uint16]0) # No preload bytes; exercise the actual data reader.
        if ($Split) { $writer.Write([uint16]0) } else { $writer.Write([uint16]0x7fff) }
        $writer.Write([uint32]$data.Length)
        $writer.Write([uint32]$bytes.Length)
        $writer.Write([uint16]0xffff)
        $data.Write($bytes, 0, $bytes.Length)
    }
    $writer.Write([byte[]]@(0, 0, 0)) # End names, paths, extensions.
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path)) | Out-Null
    $output = [IO.File]::Create($Path)
    $header = New-Object IO.BinaryWriter($output)
    try {
        $header.Write([uint32]0x55aa1234)
        $header.Write([uint32]2)
        $header.Write([uint32]$tree.Length)
        if ($Split) { $header.Write([uint32]0) } else { $header.Write([uint32]$data.Length) }
        $header.Write([uint32]0) # Archive MD5 section size.
        $header.Write([uint32]0) # Other MD5 section size.
        $header.Write([uint32]0) # Signature section size.
        $header.Write($tree.ToArray())
        if (!$Split) { $header.Write($data.ToArray()) }
    } finally { $header.Dispose(); $output.Dispose(); $writer.Dispose(); $tree.Dispose() }
    if ($Split) { [IO.File]::WriteAllBytes(($Path -replace '_dir\.vpk$', '_000.vpk'), $data.ToArray()) }
    $data.Dispose()
}

function New-Fixture([string]$Root, [switch]$Custom) {
    Write-Text (Join-Path $Root 'probe\base_only.txt') 'base-only'
    Write-Text (Join-Path $Root 'probe\root_vs_download.txt') 'root-wins'
    Write-Text (Join-Path $Root 'download\probe\root_vs_download.txt') 'download-shadow'
    Write-Text (Join-Path $Root 'download\probe\download_only.txt') 'download-only'
    Write-Text (Join-Path $Root 'download\probe\reload_priority.txt') 'download-reload'
    Write-Text (Join-Path $Root 'addons\test_addon\probe\reload_priority.txt') 'addon-reload'
    Write-Text (Join-Path $Root 'bin\module.txt') 'main-bin'
    if (!$Custom) {
        Write-Text (Join-Path $Root 'gameinfo.txt') @'
"GameInfo" { "FileSystem" { "SearchPaths" { "Game" "|gameinfo_path|." } } }
'@
        return
    }
    # Deliberately create later names first: directory enumeration order must not
    # affect the documented alphabetical, first-match-wins priority.
    Write-Text (Join-Path $Root 'custom\z_loose\probe\loose_order.txt') 'z-loose'
    New-TestVpk (Join-Path $Root 'custom\y_pack.vpk') @{ vpk_order = 'y-pack' }
    Write-Text (Join-Path $Root 'custom\c_loose\probe\vpk_first.txt') 'c-loose'
    Write-Text (Join-Path $Root 'custom\c_loose\probe\shadow.txt') 'custom-shadow'
    New-TestVpk (Join-Path $Root 'custom\d_split_dir.vpk') @{ split_chunk = 'split-chunk' } -Split
    New-TestVpk (Join-Path $Root 'custom\b_pack.vpk') @{
        loose_first = 'b-pack'; vpk_first = 'b-pack'; vpk_order = 'b-pack'
    }
    Write-Text (Join-Path $Root 'custom\a_loose\probe\loose_order.txt') 'a-loose'
    Write-Text (Join-Path $Root 'custom\a_loose\probe\loose_first.txt') 'a-loose'
    Write-Text (Join-Path $Root 'custom\a_loose\bin\module.txt') 'wrong-custom-bin'
    Write-Text (Join-Path $Root 'custom\ignored.txt') 'not-a-package'
    Write-Text (Join-Path $Root 'probe\shadow.txt') 'base-shadow'
    Write-Text (Join-Path $Root 'download\probe\vpk_vs_download.txt') 'download-shadow'
    New-TestVpk (Join-Path $Root 'pak01_dir.vpk') @{
        shadow = 'main-vpk-shadow'; vpk_vs_download = 'main-vpk'
    }
    Write-Text (Join-Path $Root 'alt\probe\alt_only.txt') 'alt-loose'
    New-TestVpk (Join-Path $Root 'altpack.vpk') @{ alt_pack_only = 'alt-pack' } -Directory 'altpack_only'
    # Same structure as the user's SDK-style gameinfo, using absolute-token paths
    # so the fixture is independent of the temporary runner's executable path.
    Write-Text (Join-Path $Root 'gameinfo.txt') @'
"GameInfo"
{
    "FileSystem"
    {
        "SearchPaths"
        {
            "game+mod" "|gameinfo_path|custom/*"
            "game+mod" "|gameinfo_path|pak01.vpk"
            "mod+mod_write+default_write_path" "|gameinfo_path|."
            "game+game_write" "|gameinfo_path|."
            "gamebin" "|gameinfo_path|bin"
            "ALT" "|gameinfo_path|alt"
            "ALTPACK" "|gameinfo_path|altpack.vpk"
            "game+download" "|gameinfo_path|download"
        }
    }
}
'@
}

try {
    & git -C $repo status --short
    foreach ($dll in @('filesystem_stdio.dll', 'tier0.dll', 'vstdlib.dll')) {
        if (!(Test-Path -LiteralPath (Join-Path $BinDir $dll))) { throw "Missing runtime: $BinDir\$dll" }
    }
    [IO.Directory]::CreateDirectory($testRoot) | Out-Null
    $projectPath = Join-Path $testRoot 'test_filesystem_mounts.vcxproj'
    # Escape paths as XML, leaving MSBuild property expressions literal.
    $repoXml = [Security.SecurityElement]::Escape($repo)
    $tempXml = [Security.SecurityElement]::Escape($testRoot)
    $project = @'
<Project DefaultTargets="Build" ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup Label="ProjectConfigurations"><ProjectConfiguration Include="Release|x64"><Configuration>Release</Configuration><Platform>x64</Platform></ProjectConfiguration></ItemGroup>
  <PropertyGroup Label="Globals"><ProjectName>test_filesystem_mounts</ProjectName></PropertyGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.Default.props" />
  <PropertyGroup Label="Configuration"><ConfigurationType>Application</ConfigurationType><PlatformToolset>v140</PlatformToolset><CharacterSet>MultiByte</CharacterSet></PropertyGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.props" />
  <PropertyGroup><OutDir>__TEMP__\bin\</OutDir><IntDir>__TEMP__\obj\</IntDir><TargetName>test_filesystem_mounts</TargetName><LinkIncremental>false</LinkIncremental></PropertyGroup>
  <ItemDefinitionGroup>
    <ClCompile>
      <AdditionalIncludeDirectories>__REPO__\src\public;__REPO__\src\public\tier0;__REPO__\src\public\tier1;__REPO__\src\common</AdditionalIncludeDirectories>
      <PreprocessorDefinitions>WIN32;_WIN32;WIN64;_WIN64;PLATFORM_64BITS;COMPILER_MSVC;COMPILER_MSVC64;NDEBUG;_WINDOWS;_CRT_SECURE_NO_DEPRECATE;_CRT_NONSTDC_NO_DEPRECATE;_ALLOW_RUNTIME_LIBRARY_MISMATCH;_ALLOW_ITERATOR_DEBUG_LEVEL_MISMATCH;_ALLOW_MSC_VER_MISMATCH;RAD_TELEMETRY_DISABLED;DONT_PROTECT_FILEIO_FUNCTIONS;_DLL_EXT=.dll;_EXTERNAL_DLL_EXT=.dll;_DLL_PREFIX=</PreprocessorDefinitions>
      <RuntimeLibrary>MultiThreaded</RuntimeLibrary><Optimization>MaxSpeed</Optimization><FunctionLevelLinking>true</FunctionLevelLinking><BufferSecurityCheck>false</BufferSecurityCheck><ExceptionHandling>false</ExceptionHandling><PrecompiledHeader>NotUsing</PrecompiledHeader><WarningLevel>Level3</WarningLevel><MultiProcessorCompilation>false</MultiProcessorCompilation><AdditionalOptions>/Zc:threadSafeInit- %(AdditionalOptions)</AdditionalOptions>
    </ClCompile>
    <Link><SubSystem>Console</SubSystem><TargetMachine>MachineX64</TargetMachine><OptimizeReferences>true</OptimizeReferences><IgnoreSpecificDefaultLibraries>libc;libcd;libcmtd</IgnoreSpecificDefaultLibraries><AdditionalDependencies>__REPO__\src\lib\public\x64\interfaces.lib;__REPO__\src\lib\public\x64\mathlib.lib;__REPO__\src\lib\public\x64\tier0.lib;__REPO__\src\lib\public\x64\tier1.lib;__REPO__\src\lib\public\x64\tier2.lib;__REPO__\src\lib\public\x64\vstdlib.lib;user32.lib;advapi32.lib;shell32.lib;%(AdditionalDependencies)</AdditionalDependencies></Link>
  </ItemDefinitionGroup>
  <ItemGroup><ClCompile Include="__REPO__\tools\test_filesystem_mounts.cpp" /><ClCompile Include="__REPO__\src\public\filesystem_init.cpp" /></ItemGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.targets" />
</Project>
'@
    Write-Text $projectPath ($project.Replace('__REPO__', $repoXml).Replace('__TEMP__', $tempXml))
    $buildLog = Join-Path $testRoot 'build.log'
    & (Join-Path $repo 'tools\build_x64.cmd') $projectPath Release $buildLog
    $exe = Join-Path $testRoot 'bin\test_filesystem_mounts.exe'
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $exe)) {
        if (Test-Path -LiteralPath $buildLog) { Get-Content -LiteralPath $buildLog -Tail 60 }
        throw 'Integration test runner build failed.'
    }
    New-Fixture (Join-Path $testRoot 'custom_case') -Custom
    New-Fixture (Join-Path $testRoot 'custom_unbuffered_case') -Custom
    New-Fixture (Join-Path $testRoot 'legacy_case')
    # Imported tier0/vstdlib must be visible before main() calls LoadLibrary.
    $env:PATH = "$BinDir;$savedPath"
    foreach ($case in @('custom', 'legacy', 'custom_unbuffered')) {
        $fixture = Join-Path $testRoot ($case + '_case')
        $stdout = Join-Path $testRoot ($case + '.log')
        $stderr = Join-Path $testRoot ($case + '.err.log')
        $mode = if ($case -eq 'custom_unbuffered') { 'custom' } else { $case }
        $arguments = '"{0}" "{1}" {2}' -f $BinDir, $fixture, $mode
        if ($case -eq 'custom_unbuffered') { $arguments += ' -unbuffered_io' }
        # Own the process handle throughout: Windows PowerShell Start-Process
        # can lose ExitCode for a runner that exits before its object is queried.
        $process = New-Object Diagnostics.Process
        $process.StartInfo.FileName = $exe
        $process.StartInfo.Arguments = $arguments
        $process.StartInfo.WorkingDirectory = $testRoot
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.CreateNoWindow = $true
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        try {
            if (!$process.Start()) { throw "Could not start $case test." }
            $readOut = $process.StandardOutput.ReadToEndAsync()
            $readErr = $process.StandardError.ReadToEndAsync()
            $finished = $process.WaitForExit(60000)
            if (!$finished) { $process.Kill(); $process.WaitForExit() }
            Write-Text $stdout $readOut.Result
            Write-Text $stderr $readErr.Result
            Get-Content -LiteralPath $stdout
            if ((Get-Item -LiteralPath $stderr).Length) { Get-Content -LiteralPath $stderr }
            if (!$finished) { throw "$case test timed out." }
            if ($process.ExitCode -ne 0) { throw "$case test failed with exit code $($process.ExitCode)." }
        } finally {
            $process.Dispose()
        }
    }
    $exitCode = 0
} catch {
    Write-Host $_ -ForegroundColor Red
} finally {
    $env:PATH = $savedPath
    # Only this invocation's explicit child of TEMP/csgo2019_work may be removed.
    $resolved = [IO.Path]::GetFullPath($testRoot)
    $allowed = $tempBase.TrimEnd('\') + '\'
    if (!$resolved.StartsWith($allowed, [StringComparison]::OrdinalIgnoreCase) -or $resolved -eq $tempBase) {
        throw "Refusing cleanup outside the temporary test directory: $resolved"
    }
    if (Test-Path -LiteralPath $resolved) {
        $trashRoot = [IO.Path]::GetFullPath('E:\垃圾')
        $trashTarget = [IO.Path]::GetFullPath((Join-Path $trashRoot (Split-Path $resolved -Leaf)))
        if (!$trashTarget.StartsWith($trashRoot.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
            throw "Refusing cleanup outside the trash directory: $trashTarget"
        }
        [IO.Directory]::CreateDirectory($trashRoot) | Out-Null
        Move-Item -LiteralPath $resolved -Destination $trashTarget
    }
    & git -C $repo status --short
}
exit $exitCode
