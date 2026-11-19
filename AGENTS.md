# 项目要求

新增要求按日期追加，只增不删。冲突时以最新条目为准。

## 操作

- 禁止网络下载或在线抓取。先找本地文件，找不到就报告用户，由用户自行下载。
- 只读信息和分析可以在沙箱内执行。有写入的 shell 操作在沙箱外执行，包括构建、部署、文件增删和临时脚本。
- 操作前后查 `git status`。commit、rebase 由用户执行。
- 长任务用后台会话并定期汇报。中断后先检查 MSBuild 等残留进程。
- 日志、临时脚本和测试数据放 `%TEMP%\csgo2019_work\`。清理时核对显式源路径和目标路径，再移至 `E:\垃圾\`，禁止直接删除。
- 跟踪源码、文档和必要脚本。库存快照可放 `extra-pak/userdata/` 纳入版本管理。构建输出、解包数据和 IDA 数据库保持忽略，长期工具放 `tools/`。
- 部分源码是 Latin-1，遇到 `apply_patch` 编码错误先转 UTF-8。文档保持简洁。
- 使用子代理时统一用 GPT-6.2 Sol、ultra。客户端测试使用原生劫持、调试器和真实接口，禁用 `computer-use`。

## 构建和部署

- x64 相关工作先看 [X64_PORT.md](X64_PORT.md)。改源码后编对应模块的 Release x64，产物先到 `game/`，再部署到 `E:\steam\steamapps\common\csgo legacy`。修改 `.vpc` 后重新生成工程。
- 部署通过 `-Dst` 或 `GAME_DST` 指定 Legacy 安装目录，同步自编二进制和 ZIP 运行库并校验 SHA256。自编 DLL、EXE 及配套启动 `.dat` 可直接覆盖对应自编件。PDB 留在本地。
- `game/` 只放构建产物。`offline_steam_x64.dll` 和 `offline_inventory_x64.dll` 的仓库副本只放 `extra-pak/CSGO-2019-Libs-x64-add.zip`，重打包时保留，部署时解到安装目录 `bin/x64`。
- 客户端启动、冒烟和调试命令统一加 `-d3d9ex`。在 Legacy 安装目录执行 `csgo_win64.exe -insecure -novid -d3d9ex`，进图追加 `+map de_dust2`。
- 保护 `src/lib/` 和 `src/thirdparty/`。禁止清理这两个目录或重编预编译库，缺件从本地包补齐。清理构建产物只用显式路径白名单，严禁在 `src/` 下递归匹配 `Release*` 或 `Debug*`。

## 2023 Legacy

- 以本机官方 2023 Legacy 为唯一基础资源，直接使用官方 schema、vmtcache、本地化、VPK、`code.pbin` 和 Shader。官方 DLL 保持只读，禁止改动 `pak01_*.vpk` 或 `code.pbin`。`O:\csgo_2019_exe` 只读，只允许复制出来。
- 自有资源统一放 `extra-pak/csgo/`，由用户按相对路径手动部署，禁止另打 VPK。`gameinfo.txt` 用相对安装目录的搜索路径。
- Panorama 缺失功能对照官方 2023 DLL 补齐，引用二进制结论时注明官方 DLL 及版本或自编 DLL。x64 移植优先参考 [Goldy 的移植](https://github.com/jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64)。大厅官匹入口与机器人训练都走本地游戏。
- 库存使用官方 def、kit 和探员槽 38，旧编号转换只在离线迁移时执行。旧档迁移前保存原档，保留物品唯一 ID、配装、属性和计数。迁移方式见 [extra-pak/README.md](extra-pak/README.md#离线库存)。

## 追加要求（2026-11-13）

- 游戏性功能和通过二进制分析补回的功能随代码提交即可，无需在文档记修复过程或历史。`PROGRESS.md` 只记当前状态、重大节点和遗留问题。
