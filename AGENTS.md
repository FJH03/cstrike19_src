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

## 追加要求（2026-11-08）：库存内容追加流程

以后加皮肤 / 印花 / 手套照这个走，别临场发明：

1. **源数据**：`E:\steam\steamapps\common\csgo legacy\`（2023 legacy）。kit 在 `csgo\scripts\items\items_game.txt` 里按 `paint_kits.name` 找；中文名在 `csgo\resource\csgo_schinese.txt`（UTF-16）搜。
2. **抽资产**：`python tools\vpk_extract.py <csgo\pak01_dir.vpk> extract <VPK 路径> extra-pak\csgo`，保持原相对路径。
   - 枪皮：`materials/models/weapons/customization/paints/<风格目录>/<pattern>.vtf`；`use_normal 1` 的再抽 `_normal.vtf`
   - 风格目录就是 `style`：0 original / 1 solid / 2 hydrographic / 3 spray / 4 anodized / 5 anodized_multi / 6 anodized_air / 7 custom / 8 antiqued / 9 gunsmith
   - 手套：`paints_gloves/<name>.vmt`；贴图 2019 基本都有，缺了再抽
3. **改 schema**：`extra-pak\csgo\scripts\items\items_game.txt` 四处 + 本地化两处。
   - `paint_kits` 一块：新 id 从 12000 往后顺延，必须 `<16384` 且全局唯一；字段照抄源块（`pearlescent` 也保留）
   - `paint_kits_rarity` 一行
   - `alternate_icons2 > weapon_icons` 三条：key = `def<<16 | kit<<2 | 0/1/2`（light/medium/heavy）
   - `resource\csgo_english.txt` / `csgo_schinese.txt`（UTF-16LE）：`#PaintKit_<name>` + `#PaintKit_<name>_Tag`
4. **手套额外**：`resource\vmtcache.txt` 加 `"vmt" "<vmt 路径>"`。不加会合成失败，退化成白铬的 `glove_specialist.vmt`。
5. **验证**：`python tools\offline_inventory_catalog.py --schema <repo items_game> --catalog <临时 json>` 干跑，label 出现且计数 +1 才算过。
6. **部署**：extra-pak 按相对路径拷到 `E:\csgo_2019`，重生成 `csgo\cfg\offline_inventory_catalog.json`。
7. **发放**：`csgo2019_inventory_grant <def> <kit> 0.01 1`（末尾 `1` = StatTrak）；贴纸 `csgo2019_inventory_grant 1209 <kit>`。
8. **坑**：
   - defindex 现存 max 20139、kit id 上限 16383；id 不能复用（存档按 def + paint 索引）
   - 图标缓存 `csgo\resource\flash\econ\weapons\cached\*.iic` 不随材质变化失效，效果不对就删对应时间的文件
   - 珠光已接通：C++ 按原值传递 `pearlescent`，SM3 直接使用官方 Legacy 成品 `phong_ps30.vcs`（手动覆盖散装文件），无需重编 Phong；ps_2_b 仍不支持珠光
   - 手套没有 StatTrak；任何情况下不动 `pak01_*.vpk` / `code.pbin`

## 追加要求（2026-11-11）

- 需要清理的文件移到 `E:\垃圾\`，不直接删除；移动前核对显式源路径和目标路径。测试文件可以继续放 `%TEMP%\csgo2019_work\`。
- `csgo_legacy` 分支以本机 2023 Legacy 为唯一基础资源：schema、vmtcache、本地化和 Shader 使用官方数据；重复额外资源移除，少量项目自有资源散装放 `game\csgo`，不再另打 VPK。
- 已授权把现有库存存档迁移到 2023 官方编号，不保留运行时兼容映射；迁移前保存原档，保留物品唯一 ID、配装、属性和计数。角色槽直接采用官方 38。

## 追加要求（2026-11-11）：额外资源目录与部署

- 项目自有额外资源统一存于 `extra-pak\csgo`，`game\` 只放构建产物，不另打 VPK。
- 资产由用户手动部署；部署脚本只处理自编二进制和预编译运行库，不复制资产。
- `gameinfo.txt` 的资源搜索路径使用相对安装目录的路径，不写本机绝对路径。
