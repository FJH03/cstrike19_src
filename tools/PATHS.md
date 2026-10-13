# 机器相关路径总表（换机器先看这里）

> 构建 / 部署脚本的默认值对应当前开发机。路径通过以下变量或参数配置；参考资料和逆向工具列出本机实际位置。
> - cmd 脚本的变量由 `tools\build_env.cmd` 读取：命令行 `set`，或写进 `tools\build_env.local.cmd`
>   （被 .gitignore 忽略）。local 文件最后加载；修改 VS / SDK 根路径时，也需覆盖相关派生路径。
> - PowerShell 脚本用参数（`-Dst` / `-Zip`）或系统环境变量。
> - `REPO_ROOT` 自动指向仓库根，无需配置。

## 1. 构建工具链（tools\build_env.cmd 读取）

| 变量 | 用途 | 默认 |
|---|---|---|
| `VS2015_DIR` | VS2015 根（v140 工具集） | `E:\Program Files (x86)\Microsoft Visual Studio 14.0` |
| `VS2022_DIR` | VS2022 根（v143，vjolt 用） | `E:\vs` |
| `MSBUILD_EXE` | MSBuild.exe | `%VS2022_DIR%\MSBuild\Current\Bin\MSBuild.exe` |
| `VCVARS_2015_X64` | VS2015 x64 环境 | `%VS2015_DIR%\VC\vcvarsall.bat` |
| `VCVARS_2022_X64` | VS2022 x64 环境 | `%VS2022_DIR%\VC\Auxiliary\Build\vcvars64.bat` |
| `VCTARGETS_DIR` | 仓库内 v170 targets | `%REPO_ROOT%\_vctargets\v170` |
| `WINDOWSSDK_DIR` | Win10 SDK 根 | `E:\Windows Kits\10` |
| `WINDOWSSDK_VERSION` | SDK 版本 | `10.0.19041.0` |
| `WINDOWSSDK_BIN` | x64 SDK 工具 | `%WINDOWSSDK_DIR%\bin\%WINDOWSSDK_VERSION%\x64` |

## 2. 运行 / 部署

| 变量 / 参数 | 用途 | 默认 | 用在哪 |
|---|---|---|---|
| `GAME_DST`（或 `-Dst`） | 游戏安装目录 | `E:\csgo_2019` | `tools\deploy_x64.ps1`、`tools\run_csgo_windowed.cmd`（也接受第一个参数） |
| `-Zip` | 预编译运行库包 | `extra-pak\CSGO-2019-Libs-x64-add.zip` | `tools\deploy_x64.ps1` |

## 3. 输入件 / 参考资料（不参与构建，恢复与对照时用）

| 变量 | 用途 | 默认 | 备注 |
|---|---|---|---|
| 基线库包 | `src\lib` + `src\thirdparty` 的恢复源 | `E:\个人文件\game\CSGO-2019-Libs.zip` | 见 `AGENTS.md` §4 |
| `OFFICIAL_DUMP_DIR` | 官方 build 730 只读 dump | `O:\csgo_2019_exe` | 对照 md5 用（`AGENTS.md` §5） |
| `PYTHON3_EXE` | Python 3 | `E:\py 3.12\python.exe` | 用此解释器运行 `tools\make_x64_add_zip.py` 等脚本 |
| `IDA_PYTHONPATH` | idalib 的 PYTHONPATH | `E:\ida\idalib\python` | 跑 IDA 脚本时用；REA / MCP 入口见 §5 |
| 商店版 CDB x64 | 本地崩溃调试 | `%LOCALAPPDATA%\Microsoft\WindowsApps\Microsoft.WinDbg_8wekyb3d8bbwe\cdbX64.exe` | 使用注册入口；直接执行 WindowsApps 安装目录中的 `amd64\cdb.exe` 会拒绝访问 |
| `%TEMP%\csgo2019_work\` | 临时脚本 / 日志 / 中间文件 | — | `AGENTS.md` 约定；被系统清理后重建即可 |
| `C:\MyDump\` | WER 全内存 dump | — | 由 Windows 注册表 LocalDumps 决定，不受本仓库控制 |

## 4. 覆盖示例

```bat
:: A. 一次性（只影响当前 cmd 窗口）
set VS2015_DIR=D:\Programs\Microsoft Visual Studio 14.0
set GAME_DST=D:\games\csgo2019
tools\build_x64.cmd all
```

```bat
:: B. 持久（推荐）——新建 tools\build_env.local.cmd（gitignore），内容：
set "VS2015_DIR=D:\Programs\Microsoft Visual Studio 14.0"
set "VCVARS_2015_X64=%VS2015_DIR%\VC\vcvarsall.bat"
set "VS2022_DIR=D:\Programs\Microsoft Visual Studio\2022\Community"
set "MSBUILD_EXE=%VS2022_DIR%\MSBuild\Current\Bin\MSBuild.exe"
set "VCVARS_2022_X64=%VS2022_DIR%\VC\Auxiliary\Build\vcvars64.bat"
set "WINDOWSSDK_DIR=D:\Windows Kits\10"
set "WINDOWSSDK_BIN=%WINDOWSSDK_DIR%\bin\%WINDOWSSDK_VERSION%\x64"
set "GAME_DST=D:\games\csgo2019"
```

注意：`build_env.local.cmd` 只对走 `build_env.cmd` 的 cmd 脚本生效；PowerShell 的
`deploy_x64.ps1` 用 `-Dst`，或把 `GAME_DST` 设为系统环境变量。

## 5. 逆向工具

| 工具 / 配置 | 本机路径 | 用途 |
|---|---|---|
| REA | `E:\rea-runtime\rea.cmd` | 命令行入口；已设 `REA_ANALYSIS_PROVIDER=ida` |
| REA 的 MCP 配置 | `E:\rea-runtime\ida-mcp.json` | `rea.cmd` 通过 `REA_IDA_MCP_CONFIG` 加载 |
| ida-pro-mcp | `E:\ida-pro-mcp` | 本地源码与虚拟环境 |
| MCP Python | `E:\ida-pro-mcp\.venv\Scripts\python.exe` | 运行 `-m ida_pro_mcp.idalib_supervisor --stdio --max-workers 1` |
| IDA Pro | `E:\ida` | GUI：`ida.exe`；批处理：`idat.exe`；`IDADIR=E:\ida` |
| idalib Python | `E:\ida\idalib\python` | `PYTHONPATH`；与上表 `IDA_PYTHONPATH` 一致 |

REA 当前使用 headless idalib，工作目录为 `%TEMP%\csgo2019_work\`，配置超时 900000 ms。
REA 的路径和环境由上述入口及配置指定，独立于仓库的 `build_env.local.cmd`。
