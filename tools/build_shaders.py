"""Build a local shader, preparing the Win32 compiler when needed."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import uuid

sys.dont_write_bytecode = True
from shader_vcs import VCS


ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'src/materialsystem/stdshaders'
WORK = Path(tempfile.gettempdir()) / 'csgo2019_work/shader_toolchain'
RUNTIME = WORK / 'bin'
RUNTIME_FILES = ('shadercompile.exe', 'shadercompile_dll.dll', 'tier0.dll',
                 'vstdlib.dll', 'filesystem_stdio.dll', 'libcurl.dll')


def run(command, env, log, cwd=ROOT):
    executable = shutil.which(str(command[0]), path=env.get('PATH'))
    if not executable:
        raise RuntimeError('Missing local tool: ' + str(command[0]))
    with log.open('wb') as output:
        result = subprocess.run([executable, *map(str, command[1:])], cwd=cwd,
                                env=env, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError('%s failed (%d); log: %s' %
                           (Path(executable).name, result.returncode, log))


def get_cmd_env(script, env, log, arguments=''):
    # Capture only SET as UTF-16; native setup diagnostics stay in their log.
    command = 'call "%s" %s > "%s" 2>&1 && set' % (script, arguments, log)
    command = subprocess.list2cmdline([env.get('COMSPEC', 'cmd.exe')]) + ' /d /u /s /c "' + command + '"'
    result = subprocess.run(command, cwd=ROOT, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError('Environment setup failed; log: ' + str(log))
    updated = {}
    for line in result.stdout.decode('utf-16le').splitlines():
        key, separator, value = line.partition('=')
        if key and separator:
            updated[key.upper()] = value
    return updated


def build_tool(env):
    libraries = WORK / 'lib'
    libraries.mkdir(parents=True, exist_ok=True)
    RUNTIME.mkdir(parents=True, exist_ok=True)
    run([ROOT / 'src/devtools/bin/vpc.exe', '/csgo', '+tier1', '+tier2',
         '+interfaces', '+shadercompile_dll', '+shadercompile_launcher',
         '/win32', '/nop4add'], env, WORK / 'vpc.log', ROOT / 'src')
    official = Path(env['OFFICIAL_DUMP_DIR']) / 'bin'
    for name in ('tier0', 'vstdlib'):
        dll = official / (name + '.dll')
        log = WORK / ('exports_' + name + '.log')
        run(['dumpbin.exe', '/exports', dll], env, log)
        symbols = re.findall(r'^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)',
                             log.read_text(encoding='latin-1'), re.MULTILINE)
        if not symbols:
            raise RuntimeError('No DLL exports; log: ' + str(log))
        definition = libraries / (name + '.def')
        definition.write_text('LIBRARY %s.dll\nEXPORTS\n%s\n' %
                              (name, '\n'.join(symbols)), encoding='ascii')
        run(['lib.exe', '/nologo', '/machine:x86', '/def:' + str(definition),
             '/out:' + str(libraries / (name + '.lib'))], env,
            WORK / ('import_' + name + '.log'))
        shutil.copyfile(dll, RUNTIME / dll.name)
    shutil.copyfile(official / 'filesystem_stdio.dll', RUNTIME / 'filesystem_stdio.dll')
    curl = Path(env.get('CSGO2019_SHADER_CURL_DLL',
                       r'E:\steam\steamapps\common\Counter-Strike Global Offensive\bin\libcurl.dll'))
    if not curl.is_file():
        raise RuntimeError('Missing local x86 libcurl.dll; set CSGO2019_SHADER_CURL_DLL')
    shutil.copyfile(curl, RUNTIME / 'libcurl.dll')

    # Source-owned helpers go to TEMP; never write or rebuild src/lib inputs.
    override = WORK / 'shader_toolchain.targets'
    override.write_text('''<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup>
    <IntDir Condition="'$(ConfigurationType)' == 'StaticLibrary'">$(ShaderToolWork)\\obj\\$(ProjectName)\\</IntDir>
    <OutDir Condition="'$(ConfigurationType)' == 'StaticLibrary'">$(ShaderToolWork)\\build\\$(ProjectName)\\</OutDir>
  </PropertyGroup>
  <ItemDefinitionGroup>
    <Lib><OutputFile>$(ShaderToolWork)\\lib\\$(TargetName).lib</OutputFile></Lib>
    <PreBuildEvent><Command></Command></PreBuildEvent>
    <PostBuildEvent><Command></Command></PostBuildEvent>
  </ItemDefinitionGroup>
  <ItemGroup>
    <Library Remove="..\\..\\lib\\public\\tier0.lib;..\\..\\lib\\public\\vstdlib.lib;..\\..\\lib\\public\\tier1.lib;..\\..\\lib\\public\\tier2.lib;..\\..\\lib\\public\\interfaces.lib" />
    <Library Include="$(ShaderToolWork)\\lib\\tier0.lib;$(ShaderToolWork)\\lib\\vstdlib.lib;$(ShaderToolWork)\\lib\\tier1.lib;$(ShaderToolWork)\\lib\\tier2.lib;$(ShaderToolWork)\\lib\\interfaces.lib" Condition="'$(ConfigurationType)' != 'StaticLibrary'" />
  </ItemGroup>
</Project>
''', encoding='utf-8')
    properties = [
        '/nologo', '/v:m', '/nodeReuse:false', '/p:Configuration=Release',
        '/p:Platform=Win32', '/p:PlatformToolset=v140', '/p:UseEnv=true',
        '/p:CheckMSVCComponents=false', '/p:VCTargetsPath=' + env['VCTARGETS_DIR'] + '/',
        '/p:VCInstallDir=' + env['VS2015_DIR'] + '/VC/',
        '/p:WindowsSdkDir=' + env['WINDOWSSDK_DIR'] + '/',
        '/p:WindowsSDKVersion=' + env['WINDOWSSDK_VERSION'] + '/',
        '/p:WindowsTargetPlatformVersion=' + env['WINDOWSSDK_VERSION'],
        '/p:ForceImportBeforeCppTargets=' + str(override), '/p:ShaderToolWork=' + str(WORK)]
    for project in ('tier1/tier1', 'tier2/tier2', 'interfaces/interfaces',
                    'utils/shadercompile/shadercompile_dll',
                    'utils/shadercompile_launcher/shadercompile_launcher'):
        run([env['MSBUILD_EXE'], ROOT / ('src/' + project + '.vcxproj'), *properties],
            env, WORK / (Path(project).name + '.log'))
        print('Built ' + Path(project).name, flush=True)
    drop = ROOT / 'game/bin'
    drop.mkdir(parents=True, exist_ok=True)
    for module, name in (('shadercompile', 'shadercompile_dll.dll'),
                         ('shadercompile_launcher', 'shadercompile.exe')):
        built = ROOT / 'src/utils' / module / 'Release' / name
        digest = hashlib.sha256(built.read_bytes()).hexdigest()
        for destination in (RUNTIME / name, drop / name):
            shutil.copyfile(built, destination)
            if hashlib.sha256(destination.read_bytes()).hexdigest() != digest:
                raise RuntimeError('Tool copy hash mismatch: ' + str(destination))
        print('%s SHA256 %s' % (name, digest), flush=True)


def build_shader(source, name, threads, no_publish, env):
    perl = env.get('CSGO2019_SHADER_PERL', r'E:\Git\usr\bin\perl.exe')
    job = WORK / 'jobs' / (name + '_' + uuid.uuid4().hex)
    (job / 'shaders/fxc').mkdir(parents=True)
    for pattern in ('*.h', '*.fxc'):
        for path in SOURCE.glob(pattern):
            shutil.copyfile(path, job / path.name)
    shutil.copyfile(source, job / source.name)
    for path in RUNTIME.iterdir():
        if path.is_file() and path.suffix.lower() in ('.dll', '.exe'):
            shutil.copyfile(path, job / path.name)
    (job / 'uniquefilestocopy.txt').write_text(
        ''.join(path.name + '\n' for path in job.iterdir() if path.is_file()), encoding='ascii')
    cache = WORK / 'cache_d3dx43'
    cache.mkdir(exist_ok=True)
    env = dict(env, CSGO2019_SHADER_CACHE=str(cache))
    run([perl, (ROOT / 'src/devtools/bin/fxc_prep.pl').as_posix(),
         source.name + '-----' + name], env, job / 'prepare.log', job)
    shutil.copyfile(job / 'filelistgen.txt', job / 'filelist.txt')
    log = job / 'compile.log'
    print('Shader job: ' + str(job), flush=True)
    run([RUNTIME / 'shadercompile.exe', '-nompi', '-allowdebug', '-threads', threads,
         '-shaderpath', job], env, log, job)
    vcs = job / ('shaders/fxc/' + name + '.vcs')
    if not vcs.is_file():
        raise RuntimeError('Compiler produced no VCS; log: ' + str(log))
    total = VCS(vcs).verify()
    print('Verified %d bytecodes: %s' % (total, vcs), flush=True)
    if not no_publish:
        drop = ROOT / 'game/platform/shaders/fxc'
        drop.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(vcs, drop / vcs.name)
        shutil.copyfile(job / ('fxctmp9_tmp/' + name + '.inc'),
                        SOURCE / ('fxctmp9/' + name + '.inc'))
        print('Published: ' + str(drop / vcs.name), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', help='FXC file, or a name in stdshaders')
    parser.add_argument('output', nargs='?', help='shader name ending in _ps20b, _ps30, etc.')
    parser.add_argument('--threads', type=int, default=max(1, (os.cpu_count() or 1) - 1))
    parser.add_argument('--no-publish', action='store_true', help='keep VCS and INC only in TEMP')
    parser.add_argument('--rebuild-tool', action='store_true', help='rebuild the compiler; may be used alone')
    args = parser.parse_args()
    if bool(args.source) != bool(args.output) or not (args.source or args.rebuild_tool):
        parser.error('supply source and output together, or use --rebuild-tool alone')
    if args.threads < 1:
        parser.error('--threads must be positive')
    source = None
    if args.source:
        source = Path(args.source)
        if not source.is_file():
            source = SOURCE / args.source
        if not source.is_file() or not re.fullmatch(r'[A-Za-z0-9_]+\.fxc', source.name):
            parser.error('missing or invalid FXC source: ' + args.source)
        source = source.resolve()
        if not re.fullmatch(r'[A-Za-z0-9_]+_(ps|vs)(20b?|30)', args.output):
            parser.error('invalid output shader name: ' + args.output)
    try:
        WORK.mkdir(parents=True, exist_ok=True)
        env = get_cmd_env(ROOT / 'tools/build_env.cmd', dict(os.environ), WORK / 'build_env.log')
        env = get_cmd_env(Path(env['VS2015_DIR']) / 'VC/vcvarsall.bat', env,
                          WORK / 'vcvarsall.log', 'x86')
        env['PATH'] = str(Path(env['WINDOWSSDK_DIR']) / 'bin' /
                          env['WINDOWSSDK_VERSION'] / 'x86') + os.pathsep + env['PATH']
        env.update(VALVE_NO_AUTO_P4='1', VALVE_NO_AUTO_P4_SHADERS='1')
        if args.rebuild_tool or not all((RUNTIME / name).is_file() for name in RUNTIME_FILES):
            build_tool(env)
        if source:
            build_shader(source, args.output, args.threads, args.no_publish, env)
        return 0
    except (OSError, RuntimeError, ValueError, KeyError) as error:
        print('Error: ' + str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
