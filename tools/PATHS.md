# 本机路径

## 构建

`build_env.cmd` 从环境变量读路径。也可在忽略的 `tools/build_env.local.cmd` 中覆盖。改 VS 或 SDK 根目录时，同步修改对应的派生路径。

| 变量 | 默认值 |
|---|---|
| `VS2015_DIR` | `E:\Program Files (x86)\Microsoft Visual Studio 14.0` |
| `VS2022_DIR` | `E:\vs` |
| `MSBUILD_EXE` | `%VS2022_DIR%\MSBuild\Current\Bin\MSBuild.exe` |
| `VCVARS_2015_X64` | `%VS2015_DIR%\VC\vcvarsall.bat` |
| `VCVARS_2022_X64` | `%VS2022_DIR%\VC\Auxiliary\Build\vcvars64.bat` |
| `VCTARGETS_DIR` | `%REPO_ROOT%\_vctargets\v170` |
| `WINDOWSSDK_DIR` | `E:\Windows Kits\10` |
| `WINDOWSSDK_VERSION` | `10.0.19041.0` |
| `WINDOWSSDK_BIN` | `%WINDOWSSDK_DIR%\bin\%WINDOWSSDK_VERSION%\x64` |

## 安装与参考

| 用途 | 路径 |
|---|---|
| 2023 Legacy 安装和官方资源 | `E:\steam\steamapps\common\csgo legacy` |
| 官方 2023 DLL 备份 | `E:\csgo_legacy_binary_backup_20261111` |
| 基础库恢复包 | `E:\个人文件\game\CSGO-2019-Libs.zip` |
| x64 补充 ZIP（`deploy_x64.ps1 -Zip` 可覆盖） | `extra-pak\CSGO-2019-Libs-x64-add.zip` |
| Python 3（`PYTHON3_EXE`） | `E:\py 3.12\python.exe` |
| 临时文件与日志 | `%TEMP%\csgo2019_work\` |
| WER dump（由 LocalDumps 配置） | `C:\MyDump\` |

部署用 `-Dst`，窗口化脚本用第一个参数。两者也接受 `GAME_DST`。这些脚本及 `install_offline_inventory.ps1` 仍以 `E:\csgo_2019` 为缺省路径。

## 分析二进制工具

| 工具 | 路径 |
|---|---|
| IDA Pro（`IDADIR`） | `E:\ida` |
| idalib（设为 `PYTHONPATH`） | `E:\ida\idalib\python` |
| ida-pro-mcp | `E:\ida-pro-mcp` |
| MCP Python | `E:\ida-pro-mcp\.venv\Scripts\python.exe` |
| 商店版 CDB x64 | `%LOCALAPPDATA%\Microsoft\WindowsApps\cdbX64.exe` |

MCP 入口为 `-m ida_pro_mcp.idalib_supervisor --stdio --max-workers 1`。IDA 数据库保存在忽略的 `_ida_work/`。
