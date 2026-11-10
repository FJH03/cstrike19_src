param(
    [string]$BinDir = (Join-Path $PSScriptRoot '..\game\bin\x64'),
    [string]$PackDir = (Join-Path $PSScriptRoot '..\extra-pak\vpk'),
    [string]$GameInfo = (Join-Path $PSScriptRoot '..\extra-pak\csgo\gameinfo.txt')
)

# Mount the shipped gameinfo/VPKs plus the loose schema, VMT cache and localizations.
# All generated projects, fixtures, logs, and write probes stay in TEMP.
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$BinDir = [IO.Path]::GetFullPath($BinDir)
$PackDir = [IO.Path]::GetFullPath($PackDir)
$GameInfo = [IO.Path]::GetFullPath($GameInfo)
$tempBase = [IO.Path]::GetFullPath((Join-Path $env:TEMP 'csgo2019_work'))
$testRoot = Join-Path $tempBase ('extra_assets_' + [guid]::NewGuid().ToString('N'))
$savedPath = $env:PATH
$exitCode = 1

try {
    & git -C $repo status --short
    foreach ($dll in @('filesystem_stdio.dll', 'tier0.dll', 'vstdlib.dll')) {
        if (!(Test-Path -LiteralPath (Join-Path $BinDir $dll))) { throw "Missing runtime: $BinDir\$dll" }
    }
    $manifest = Get-Content -LiteralPath (Join-Path $PackDir 'manifest.json') -Raw | ConvertFrom-Json
    if ($manifest.format -ne 1 -or !$manifest.files.Count -or !$manifest.archives.Count) { throw 'Invalid VPK manifest.' }
    $fixture = Join-Path $testRoot 'csgo'
    [IO.Directory]::CreateDirectory($fixture) | Out-Null
    Copy-Item -LiteralPath $GameInfo -Destination (Join-Path $fixture 'gameinfo.txt')
    foreach ($archive in $manifest.archives) {
        if ($archive.path -notmatch '^csgo2019_extra_(dir|[0-9]{3})\.vpk$') { throw "Invalid archive path: $($archive.path)" }
        $source = Join-Path $PackDir $archive.path
        if ((Get-Item -LiteralPath $source).Length -ne $archive.size -or
            (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ine $archive.sha256) { throw "Archive hash mismatch: $source" }
        Copy-Item -LiteralPath $source -Destination (Join-Path $fixture $archive.path)
    }
    $lines = @(foreach ($file in $manifest.files) {
        if ($file.path -notmatch '^[A-Za-z0-9_./-]+$' -or $file.path -match '(^|/)\.\.(/|$)' -or
            $file.sha256 -notmatch '^[A-Fa-f0-9]{64}$') { throw "Invalid manifest file: $($file.path)" }
        "{0}`t{1}" -f $file.path, $file.sha256
    })
    foreach ($relative in @('resource/csgo_english.txt', 'resource/csgo_schinese.txt',
            'scripts/items/items_game.txt', 'resource/vmtcache.txt')) {
        $source = Join-Path ([IO.Path]::GetDirectoryName($GameInfo)) $relative
        $destination = Join-Path $fixture $relative
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination)) | Out-Null
        Copy-Item -LiteralPath $source -Destination $destination
        $hash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
        $lines += "{0}`t{1}`tloose" -f $relative, $hash
    }
    $tsv = Join-Path $testRoot 'manifest.tsv'
    [IO.File]::WriteAllLines($tsv, [string[]]$lines, [Text.Encoding]::ASCII)
    $repoXml = [Security.SecurityElement]::Escape($repo)
    $tempXml = [Security.SecurityElement]::Escape($testRoot)
    $project = @'
<Project DefaultTargets="Build" ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup Label="ProjectConfigurations"><ProjectConfiguration Include="Release|x64"><Configuration>Release</Configuration><Platform>x64</Platform></ProjectConfiguration></ItemGroup>
  <PropertyGroup Label="Globals"><ProjectName>test_extra_assets</ProjectName></PropertyGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.Default.props" />
  <PropertyGroup Label="Configuration"><ConfigurationType>Application</ConfigurationType><PlatformToolset>v140</PlatformToolset><CharacterSet>MultiByte</CharacterSet></PropertyGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.props" />
  <PropertyGroup><OutDir>__TEMP__\bin\</OutDir><IntDir>__TEMP__\obj\</IntDir><TargetName>test_extra_assets</TargetName><LinkIncremental>false</LinkIncremental></PropertyGroup>
  <ItemDefinitionGroup>
    <ClCompile>
      <AdditionalIncludeDirectories>__REPO__\src\public;__REPO__\src\public\tier0;__REPO__\src\public\tier1;__REPO__\src\common</AdditionalIncludeDirectories>
      <PreprocessorDefinitions>WIN32;_WIN32;WIN64;_WIN64;PLATFORM_64BITS;COMPILER_MSVC;COMPILER_MSVC64;NDEBUG;_WINDOWS;_CRT_SECURE_NO_DEPRECATE;_CRT_NONSTDC_NO_DEPRECATE;_ALLOW_RUNTIME_LIBRARY_MISMATCH;_ALLOW_ITERATOR_DEBUG_LEVEL_MISMATCH;_ALLOW_MSC_VER_MISMATCH;RAD_TELEMETRY_DISABLED;DONT_PROTECT_FILEIO_FUNCTIONS;_DLL_EXT=.dll;_EXTERNAL_DLL_EXT=.dll;_DLL_PREFIX=</PreprocessorDefinitions>
      <RuntimeLibrary>MultiThreaded</RuntimeLibrary><Optimization>MaxSpeed</Optimization><FunctionLevelLinking>true</FunctionLevelLinking><BufferSecurityCheck>false</BufferSecurityCheck><ExceptionHandling>false</ExceptionHandling><PrecompiledHeader>NotUsing</PrecompiledHeader><WarningLevel>Level3</WarningLevel><MultiProcessorCompilation>false</MultiProcessorCompilation><AdditionalOptions>/Zc:threadSafeInit- %(AdditionalOptions)</AdditionalOptions>
    </ClCompile>
    <Link><SubSystem>Console</SubSystem><TargetMachine>MachineX64</TargetMachine><OptimizeReferences>true</OptimizeReferences><IgnoreSpecificDefaultLibraries>libc;libcd;libcmtd</IgnoreSpecificDefaultLibraries><AdditionalDependencies>__REPO__\src\lib\public\x64\interfaces.lib;__REPO__\src\lib\public\x64\mathlib.lib;__REPO__\src\lib\public\x64\tier0.lib;__REPO__\src\lib\public\x64\tier1.lib;__REPO__\src\lib\public\x64\tier2.lib;__REPO__\src\lib\public\x64\vstdlib.lib;user32.lib;advapi32.lib;shell32.lib;%(AdditionalDependencies)</AdditionalDependencies></Link>
  </ItemDefinitionGroup>
  <ItemGroup><ClCompile Include="__REPO__\tools\test_extra_assets.cpp" /><ClCompile Include="__REPO__\src\public\filesystem_init.cpp" /></ItemGroup>
  <Import Project="$(VCTargetsPath)\Microsoft.Cpp.targets" />
</Project>
'@
    $projectPath = Join-Path $testRoot 'test_extra_assets.vcxproj'
    [IO.File]::WriteAllText($projectPath, $project.Replace('__REPO__', $repoXml).Replace('__TEMP__', $tempXml), [Text.Encoding]::ASCII)
    $buildLog = Join-Path $testRoot 'build.log'
    & (Join-Path $repo 'tools\build_x64.cmd') $projectPath Release $buildLog
    $exe = Join-Path $testRoot 'bin\test_extra_assets.exe'
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $exe)) {
        if (Test-Path -LiteralPath $buildLog) { Get-Content -LiteralPath $buildLog -Tail 50 }
        throw 'Native asset integration runner build failed.'
    }
    $env:PATH = "$BinDir;$savedPath"
    $process = New-Object Diagnostics.Process
    $process.StartInfo.FileName = $exe
    $process.StartInfo.Arguments = '"{0}" "{1}" "{2}"' -f $BinDir, $fixture, $tsv
    $process.StartInfo.WorkingDirectory = $testRoot
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    $process.StartInfo.RedirectStandardOutput = $true
    $process.StartInfo.RedirectStandardError = $true
    try {
        if (!$process.Start()) { throw 'Could not start asset integration runner.' }
        $readOut = $process.StandardOutput.ReadToEndAsync()
        $readErr = $process.StandardError.ReadToEndAsync()
        $finished = $process.WaitForExit(60000)
        if (!$finished) { $process.Kill(); $process.WaitForExit() }
        Write-Host $readOut.Result
        if ($readErr.Result) { Write-Host $readErr.Result }
        if (!$finished) { throw 'Asset integration runner timed out.' }
        if ($process.ExitCode -ne 0) { throw "Asset integration runner failed: $($process.ExitCode)." }
    } finally { $process.Dispose() }
    $exitCode = 0
} catch {
    Write-Host $_ -ForegroundColor Red
} finally {
    $env:PATH = $savedPath
    $resolved = [IO.Path]::GetFullPath($testRoot)
    $allowed = $tempBase.TrimEnd('\') + '\'
    if (!$resolved.StartsWith($allowed, [StringComparison]::OrdinalIgnoreCase) -or $resolved -eq $tempBase) {
        throw "Refusing cleanup outside the temporary test directory: $resolved"
    }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
    & git -C $repo status --short
}
exit $exitCode
