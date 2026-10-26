# 项目要求（硬性要求 · 常驻）

> 本文件=用户给的硬性要求。**现状 / 进度 / 修复记录一律写 `PROGRESS.md`**，不要写回这里。
> 新增要求按「追加 + 日期」并入，只增不删；冲突时以最新条目为准。最近更新：2026-10-08

## 1. 操作规则

- **不要用网络下载**（curl / wget / 各种在线抓取都不行）：需要外部文件先在本地磁盘找；本地没有就报告给用户、由用户自己下载放进来。（2026-10-06）
- 一切 shell 操作（构建、部署、文件增删、临时脚本）都在**沙箱外**执行。
- 长任务用后台会话跑，定期汇报；中断后先确认残留进程（MSBuild 节点等）。
- 日志 / 临时脚本 / 临时数据放 `%TEMP%\csgo2019_work\`，用完即删；仓库里不落临时文件。
- 只跟踪重要内容（源码、文档、必要脚本）；构建输出、解包数据、IDA 数据库保持 ignore。
- 每次操作前后 `git status`；临时文件绝不提交；commit / rebase 由用户自己做。
- repo 里有 Latin-1 编码的源文件，`apply_patch` 会报 invalid utf-8 → 先转成 UTF-8 再改。
- 更新文档的时候，不要长篇累赘，用户是一个程序员，不喜欢这种罗里吧嗦的解释，直白点按照上下文总结风格就好。
- 游戏性功能添加 / 不用写 `PROGRESS.md`，git 提交里有就行；PROGRESS 只记重大节点和遗留问题。（2026-10-03）

## 2. 构建 → 部署（红线）

- 改完源码：编译对应模块 → `src\...\Release_*` → 同步 `E:\cstrike19_src\game\` → 部署 `E:\csgo_2019\`（直接覆盖，不做备份）。
- 只同步 `*.dll` / `*.exe`，不拷 PDB；部署后用 `Get-FileHash` 校验。
- 路径映射：`game\bin\*` → `E:\csgo_2019\bin\`；`game\csgo\bin\*` → `E:\csgo_2019\csgo\bin\`；`game\csgo.exe` / `srcds.exe` / `csgo.dat` → `E:\csgo_2019\`。
- 构建参数：MSBuild + `Release` + `Win32` + `PlatformToolset=v140` + `VCTargetsPath=E:/cstrike19_src/_vctargets/v170/` + `WindowsSDKVersion=10.0.19041.0/` + `VALVE_NO_AUTO_P4=1`（完整命令模板见 git 历史）。
- 改了 `.vpc` 必须重新生成工程（VPC / CreateSolution），否则增量缓存不生效。
- 冒烟：`cd /d E:\csgo_2019` → `csgo.exe -insecure -novid`（要进图追加 `+map de_dust2`）。

## 3. 铁律

- 不重编预编译库，缺什么补什么。
- 不覆盖官方 DLL / 数据包（`code.pbin` 等一律不改）。
- 引用二进制结论时说清是「官方 DLL」还是「自编译 DLL」。
- `O:\csgo_2019_exe` 只读：只允许复制出来用，禁止剪切 / 覆盖。

## 4. 保护目录（严禁清理 / 改动）

- `src\lib\`（全是预编译库）、`src\thirdparty\`。
- 清构建产物只能用显式路径白名单（如 `src\<module>\Release_*`）；禁止对 `src` 递归用 `Release*` / `Debug*`（Windows 大小写不敏感，已出过两次事故）。
- `src\lib` 若丢失，恢复源：`E:\个人文件\game\CSGO-2019-Libs.zip`。

## 5. 参考坐标

- 官方 build 730（只读）：`O:\csgo_2019_exe\csgo\bin\client_panorama.dll`（md5 `fb0bd43760874deef2ef901ae9f42cfb`）、`server.dll`。
- IDA 数据库（gitignore）：`_ida_work\client_panorama_730.dll.i64`、`_ida_work\server_official_730.dll.i64`；跑 idalib 脚本用 `PYTHONPATH=E:\ida\idalib\python`。
- 长期有用的脚本放受跟踪的 `tools\`，其余留在 `%TEMP%\csgo2019_work\`。
- 现状 / 进度 / 历史：`PROGRESS.md`。
- 64 位移植（路线 / 构建参数 / 已补的库 / 模块状态 / 坑 / TODO）：**`X64_PORT.md`**（64 位相关工作先看它）。
- 64 位移植适配**优先参考**：`https://github.com/jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64`。（2026-10-08）

## 追加要求（2026-10-11）

- 为获取信息和分析结果的操作可以在沙箱内执行；编译、部署仍必须在沙箱外执行。
- Panorama 缺失功能通过逆向官方 DLL 对齐；大厅的官匹入口与机器人训练一样走本地游戏，不恢复真实官匹后端。

## 追加要求（2026-10-12）

- `offline_inventory_x64.dll` 与 `offline_steam_x64.dll` 同等作为外部闭源预编译运行库：仓库副本只放 `extra-pak\CSGO-2019-Libs-x64-add.zip`，重打包保留，部署从 ZIP 解到安装目录 `bin\x64`；`game\` 只放自编产物，不保留这两件 DLL。

## 追加要求（2026-10-25）

- 正式客户端及文档、脚本中的客户端启动 / 冒烟 / 调试命令统一加入 `-d3d9ex`。当前 x64 冒烟命令：`cd /d E:\csgo_2019` → `csgo_win64.exe -insecure -novid -d3d9ex`（进图追加 `+map de_dust2`）。

## 追加要求（2026-10-26）

- 子代理统一使用 Sol，推理强度 ultra（当前 GPT-6.1 Sol）。
- 客户端测试使用原生劫持、调试器及真实接口，不使用 computer-use。
- 库存文件可以纳入版本管理，仓库快照放在 `extra-pak/userdata/`。
