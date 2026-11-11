# PROGRESS — CS:GO 2019 (build 730) 自编译

> 本文只写「什么问题 → 怎么解决、动了哪个模块」。函数名 / 地址 / 伪代码这类证据不在这里堆（要翻的话看 git 历史里的旧版本文档和源码注释）。
> 硬性要求、构建部署红线在 `AGENTS.md`。
> 当前分支为 `csgo_legacy`，x64 安装目录 `E:\steam\steamapps\common\csgo legacy`；64 位构建与引擎移植见 `X64_PORT.md`。

## Legacy 静态道具光照（2026-11-12，已部署）

- 对齐本机官方 2023 engine.dll：`mem_max_heapsize` 默认由 512 改为 1024 MiB。Legacy 地图超过旧预算，导致烘焙光照缓存刚读完就被逐出，反复重载时亮暗切换。
- x64 engine 已编译、部署并校验。原生进图及往返观察复测：3158 次读取、0 I/O 错误、0 光照缓存逐出；标牌只读取一次，正常退出码 0。

## Legacy 装备分类页（2026-11-12，已部署）

- 补齐装备页事件、库存列表 `GetItem` 与随机配装接口；合法空槽返回 `"0"`，空物品 ID 可卸下装备，修复后半分类页脚本中断、列表和预览不刷新的问题。
- 探员 SO 稀有度按官方 schema 修正，品质文字读取 `loc_key_character`；63 件正确区分高级、卓越、非凡、大师及蓝、紫、粉、红。
- 原生界面逐页验证通过：涂鸦 203、音乐盒 38 加默认、展示品正常空状态、CT/T 探员 29/34 加默认；近战和手套回归通过，退出码 0。x64 Release client 已同步部署并校验哈希。

## 大厅角色动画（2026-11-12，已部署）

- 对照 2023 官方 client.dll 修正预览：保留官方 `animset_uiplayer` 动画根模型，角色模型作为合并模型；补齐六个共享界面动作（993～998），原有动作编号不变。
- x64 Release client/server 已编译并部署，构建输出、game、两安装目录 SHA256 一致。原生调试器捕获 CT/T 待机与出场动作，菜单实机绘制通过；独立菜单启动/退出为 0。

## 全量 Legacy 资产兼容（2026-11-11，进行中）

- 按本机 2023 官方 DLL 适配自编 x64，直接使用 Legacy 官方资源。91 件官方程序/库（含插件）已备份至 `E:\csgo_legacy_binary_backup_20261111` 并核验，原件移到 `E:\垃圾`；Legacy 安装目录已部署自编 x64，官方 VPK、`code.pbin` 和数据文件原样保留。
- 文件系统修正 VPK 最优读取的未初始化对齐参数、无缓冲分配及 `ReadToBuffer` 少末字节；原生挂载/读取回归 474 项通过，filesystem 已编译部署。
- Panorama 按官方 v2 公钥和签名内 build 校验支持 PAN02，保留 PAN01；14 项原生正反例通过，panorama 已编译部署，实际通过原版 Legacy 包校验。
- Character 对齐官方 2023 VS/PS 组合、默认 masks 与新增常量；UnlitTwoTexture 补新增模式。HUD 控件、启动事件/API 与 CircularProgressBar 工厂已接通，声音 / Scenes 表及网络字段改为官方 32768 项；Legacy 菜单、de_dust2 第一 / 第三人称 GPU 绘制通过。
- 修正静态道具光照异步缓存的交叉等待与提交引用竞态；退出 AV 的 mask regenerator 按官方标准纹理 30/31 迁回材质系统。快速进图退出通过；本轮正式目录完整进图及隔离探员重装、冷启动共三次完整进图退出均为 0，无新增游戏 dump。
- 正式存档已迁移到官方编号：28 条 paint kit、1 条音乐引用及 2 条 StatTrak 账本键更新；2931 个唯一物品 ID、48 项配装、42 项属性及计数 3/1 保留，无缺失引用。原档已备份；正式目录与 Legacy 副本三文件哈希一致，实测后未变。
- schema、vmtcache、本地化和 Shader 直接使用官方数据，已移除旧副本、运行时编号映射及重复 VPK / Shader 包；四件自有散装资源归入 `extra-pak/csgo`，由用户手动部署，部署脚本仅处理二进制和运行库。部署检查 50 项及 SHA256 通过，client/server 构建输出、game、两安装目录与隔离副本一致。
- 付费探员 5404 使用官方 CT/38：原生库存接口卸下、重装、存档写回及冷启动通过；同一 item ID 的实际模型 `ctm_st6_varianti.mdl`、网络定义 5404、第一 / 第三人称均正常。闭源 DLL 未改；Spawn / 模型缓存 / playerresource 及官方 77 项手臂链已接通，新增 2 件仅留隔离副本。
- 准备入口：`tools/legacy_assets/prepare.ps1 [-UseExistingInventory] [-Sync2019Config] [-Launch]`，只准备二进制、配置和存档；资产由用户手动部署。`gameinfo.txt` 统一放 `extra-pak/csgo`，搜索路径相对当前安装目录，保留 `custom/*` 优先挂载。2019 的 106 个配置文件已同步。仍有活动面板 API / 本地化告警；Retakes、盾牌、历史统计等新版玩法/后端尚未移植。

## VPK 工具与新增资产分卷（2026-11-10，已部署）

- `vpk` 补入 csgo_partner，修正 x64 库/输出路径和整包提取路径，Release 工具已同步两安装目录；部署和产物检查入口补齐。
- 新增资产合入独立 `csgo2019_extra` VPK：索引 + 3 个数据卷，每件低于 100 MiB，普通 Git 管理；`gameinfo.txt` 显式挂载，仓库及两安装目录的对应散装副本已删除。2026-11-11 按 Legacy 布局恢复 `items_game.txt` / `vmtcache.txt` 散装，最终包内 138 件；中英本地化、配置与 Shader 同样保持散装，官方包和库存未改。
- `tools/package_extra_assets.py` 从现有包合并新增/修改资产并部署，不自动生成库存 catalog。初版原生文件系统 866 项检查通过；散装布局修正后按用户要求未追加测试。

## Legacy 闪耀贴纸 Shader（2026-11-10，已部署）

- 对齐官方 Legacy WeaponDecal：接通 style 6 的三张纹理、色调/缩放/镜头偏移，PS30 组合头改七种 style；客户端补第一人称 viewmodelglitterscale 覆盖，第三人称保留原值。SM2b 保留旧 Shader 并降级为普通贴纸。
- 两件官方 VS/PS 已并入 extra-pak 的 Shader 分卷包，两张默认纹理保留在 extra-pak/csgo；均已部署。x64 client/stdshader 编译通过，构建/game/安装 SHA256 一致，分别为 F01364D8…7B0FD1A5 / 7132A254…63ABAC36。资源路径及恢复见 tools/SHADERS.md。
- 29 次原生 D3D9Ex 离屏绘制通过，旧 style 3/4/5 六组对照最大像素差 0；实际客户端确认六参数、三采样器、c50/c11 与成功 Draw，真绑定 VS/PS 字节码匹配官方成品。无注入客户端启动/退出正常，正式库存及配装未被探针改动；本轮未追加贴纸库存。

## Legacy 珠光与 Shader 工具链（2026-11-10，已部署）

- 已核对珠光库存 12004～12010：7 款均为 style 7，CustomWeapon 四件及 Phong VS/PS 与官方 Legacy 成品一致；法线、高光遮罩、珠光和 FastPath 参数链已覆盖，无需补 Shader。正式客户端原生查询确认 VS/PS 3.0、DX95；本次为代码/字节码及运行配置核对，未新增逐款画面验收。
- 按用户授权复用本地官方 Legacy 1.38.8.1 VCS，直接覆盖安装目录散装 `platform/shaders/fxc/phong_ps30.vcs`；SM3 Phong 统一使用它，零值由 Shader 保留原色。全量源码 Shader 编译已停止，临时 HLSL 移植已撤掉；工具保留，TMP 由用户统一清理。
- C++ 接通 schema → 合成材质/缓存键 → `c42.w`，原始数值不缩放、默认零，沿用原组合 INC；已移除独立名称选择及新增生成头依赖。
- 官方与原版 42,624 个静态 ID、1,655,424 个合法组合及编号语义一致；新增输入由原 2019 VS 提供，常量/采样器绑定兼容。412,212 份 canonical 字节码验证通过。
- x64 client/server/stdshader 已编译部署，构建/game/安装哈希一致；最终 client `F9BABB04…65F8199`、stdshader `F51EC235…9354CF0`。三款皮肤真实 GPU 珠光值 20/120/100 及官方字节码绑定已核对；统一版另测零/20.5/-20/120/reset、原皮 AK 零值、第一/第三人称，均正常。测试进程已退出。
- 分卷包手动部署与通用编译入口见 `tools/SHADERS.md`；官方 VCS 压缩分卷位于 `extra-pak/CSGO-2019-Shaders.zip.001/.002`，由普通 Git 管理；用户手动解压覆盖，无需 Git LFS。`deploy_x64.ps1` 仅同步二进制与运行库，已移除 Shader 和击杀提示资源复制；原独立名称方案已废弃。
- Win32 编译工具最终构建通过，Release/TEMP/game 两件哈希一致；构建已收为单一 `tools/build_shaders.py` 入口，移除一次性 Legacy 搬运脚本；D3DX43、MSYS Perl CR/SKIP 修复保留供后续 HLSL 开发。离线 GPU 对照 112 组最大像素差 0，ps_2_b 对照组合不变。直接换图仍可能触发现有“向服务器发送命令过多”断开，本轮未扩大修改。

## 装备涂鸦后存档稀有度变 1（2026-10-28）

- 外部闭源 `offline_steam_x64.dll` 读档时用基础定义等级覆盖涂鸦稀有度，装备触发保存后整库写成 1。按用户授权打二进制补丁：仅对涂鸦按当前 schema 的 205 个图案恢复等级，保留其他物品及已有 StatTrak 补丁；可复现工具为 `tools/fix_offline_graffiti_rarity.py`。
- 原生函数 265 万组回归通过；隔离实机从损坏档起跑，装备、保存及冷启后 203 件等级正确，其他物品字段、使用次数、颜色元数据不变。
- ZIP 仅更新该 DLL 和 manifest，正式及发行目录从 ZIP 部署并校验，SHA256 `4863E7E9…440D2A2`。正式存档已恢复被改坏的 162 件稀有度，保留当前装备；库存共 2743 件。

## 启动库存同步卡顿（2026-10-28）

- repo-b 附加属性首验逐物品重读整库，42 条喷漆颜色记录触发 42 次扫描；原生调试确认单次约 0.41 秒，累计约 17 秒。改为同一完整 SO 消息共享一次校验快照，并整块读取存档；后续交易仍读取当时存档。
- 自编 x64 客户端已编译部署，三处 DLL 哈希一致。原生复核 2743 件物品处理耗时 0.57 秒、整库读取 1 次，42 条元数据全部验证通过；库存就绪后音乐槽取到 ID 26。库存及颜色存档哈希未变。

## 贴纸迁移与局内显示（2026-10-27）

- 已迁入 repo-b `575feed` 的贴纸应用、刮除、保存与四属性配装同步；另对照官方 DLL 补齐第一人称附件和武器创建时的贴纸材质生成，USP 实机及用户截图确认显示。
- x64 client/server 已编译并同步到 `game`、正式及发行目录。正式库存快照纳入 `extra-pak/userdata/13371337/730/local/stub_items.txt`，包含本轮发放的贴纸及已保存配装。
- 用户实机截图已确认 AK、R8 的第一人称和掉落 w 模均显示贴纸，贴纸随拾取保留；USP 按用户要求不再追加验证。物理穿地暂不处理。

## 全屏切窗枪皮短暂回退（2026-10-25）

- 对照官方 build 730 材质系统、ShaderAPI 和客户端：普通 D3D9 的失焦释放、线程事件转交及纹理重合成策略与源码一致；重建期间允许显示基础材质，物品属性仍保留。
- 原生隔离抓到先保留 managed 资源、随后主线程事件按全部释放处理的调用链。使用官方已有 -d3d9ex 后确认 Ex 已启用，两次全屏切出/切回均未触发 ReleaseResources。
- 正式 / 发行启动脚本、仓库窗口化脚本及文档命令已加入 -d3d9ex；默认 D3D9 路径的恢复延迟仍保留。自定义 CPU 缓存试验已撤回，未部署。

## 真人头像与重复 SteamID（2026-10-25，已部署）

- 复用原生头像分片传输，按真人连接绑定图片；界面使用可反查的会话编号，真实 SteamID 和库存身份不变。支持本地 PNG/JPG/BMP、默认图及离线 Steam 图片来源，用法见 `extra-pak/README.md`。
- 隔离专服两个相同 SteamID、不同头像实测通过：计分板独立成行，实时换图/清空、冷启动、槽位复用重连及换图正常，BOT 保留默认。另恢复原来被注释的观战底部头像入口，真人实时更新、切 BOT 不残留已实机确认。
- x64 Release engine/client 已编译部署，三处 SHA256 一致：engine `8DF495D2…062200A6`，client `B4D366ED…F6BA1E4E`；正式库存、配置、官方包及闭源运行库等 118 件文件哈希未变。

## 死亡后尸体手套不可见（2026-10-25，已修复并部署）

- 自编副本把父级检查放入 `ShouldDraw`，初始化时漏注册。对照官方 build 730 客户端 DLL 改为继承基类显隐、在 `DrawModel` 检查骨骼跟随；删除两处显隐补刷及自编永久 Think。
- 按官方尸体附着分支恢复直接继承 `CEconEntity`、掉落类型检查、模型实例转移、肤色和一次材质复制，由尸体析构释放。隔离实机 T/CT 死亡无需切视角即可显示，复活、新回合及换图清理通过；手动诊断保留渲染注册和可见状态。
- x64 Release client 编译部署，构建/game/安装 SHA256 `FEDF199B…BA56B6FE` 一致；正式库存、配置及运行库等 117 件文件哈希未变。

## 冷启动配装与手套材质链（2026-10-25）

- 大厅同时等待布局和真实库存就绪后再通知，避免首次人物预览缓存基础装备。首次同步优先本队手枪、刀、手套，收到必要槽后才出生；保留 100ms 限速，删除超时发默认装备的回退。
- 对照官方 build 730 DLL 恢复手套附件关联、按槽增删、同一物品材质应用世界模型/手臂及帧末交换；移除自定义世界材质副本和逐帧补偿，不改官方资源。
- x64 Release client/server 已编译部署，构建/game/安装 SHA256 一致：client `B46619C6…6934E21`，server `623E1593…9CD04F`。冷启动大厅、首发 USP 和独立专服直连通过；正式库存、配置、官方包及运行库 114 件文件哈希未变。
- 隔离目录漏放 `resource/vmtcache.txt` 导致黑手套；补齐后物品/世界材质恢复。自动手臂诊断仍曾报 `arm=-1`，用户确认可停止后未继续扩查；隔离进程和临时目录已清理，官方分析库保留于 `_ida_work`。

## CSS 背景 WebM 首帧停住（2026-10-18，已修复并部署）

- IDA 对照官方 2019 `video.dll` / `panorama.dll`：加载未播放时返回 Stop，CSS 可见时只启动 Stop。自编 FFmpeg 后端错误返回 Pause，导致新物品背景与 Blacksite 预览停在首帧；仅修正自编 `BLoad()` 初态为 Stop，保留官方 CSS / 脚本包。
- 30 件 WebM 全程解码无坏帧；实际加载新 DLL 的 78 项回归通过，覆盖首次显示、持续显示、隐藏 / 重显、显式暂停恢复和循环。隔离实机原新物品弹窗及 Blacksite 预览均确认 Play、时间 / 画面帧持续变化，切换页面后预览仍正常。
- VS2015 Release x64 自编 `video.dll` 已编译部署，构建 / 两处 `game` / 正式安装 SHA256 `01BF3AFB…7046C1` 一致；正式库存、配置、官方包及闭源运行库 133 件文件哈希未变。未消耗正式库存、未改预编译库，测试进程已退出。
- 独立遗留：非循环视频 EOF 后直接 Play 不回到开头；控件“后退 15 秒”的 Seek 使用 MAX。两者未在本次扩大修改。

## custom / download 搜索路径（2026-10-15，已部署）

- 对照用户本地 CS 起源配置，接入复合路径 ID、`custom/*` 目录/VPK 挂载和独立 `download` 写入；custom 按名称升序、先匹配优先，下载目录最后搜索，配置等默认写入仍留在主游戏目录。
- 修正原来所有 VPK 抢在散装文件前的读取顺序；FastDL/BZ2/netchan 统一下载写路径，旧 `cache` / `downloads` 缓存保留原位置。
- x64 Release engine / filesystem_stdio / materialsystem / launcher / dedicated / vgui2 / client_panorama 已增量编译部署，三处 SHA256 一致。集成测试 250 项通过，含重复初始化及挂载卸载；客户端本地开图和直连独立专服 de_dust2 通过，玩家/BOT 正常，测试进程已退出。
- 安装目录 `gameinfo.txt` ，部署版同目录 `gameinfo.txt`；用法见 `extra-pak/README.md`，未改 VPK / code.pbin。
- 遗留：真实服务器下载传输未实测；预编译 vpklib 的 VPK v1 内嵌正文读取存在偏移问题，本轮验证 VPK v2，未改该库。

## 专服库存同步修复（2026-10-13，已部署）

- 修复专服只收到部分装备、首次出生未同步和断线后库存残留：接收完整装备，首次同步后补发装备，退出时释放库存；实体持有独立属性快照。
- 对照官方 build 730 server.dll 恢复武器 Spawn 发布动态属性和自定义名称；客户端通过网络属性生成材质，解决库存菜单有皮肤、独立专服出生仍是原版的问题。
- x64 Release client/server 编译并部署，构建输出/game/正式安装哈希一致：client 64F6F7F1…EF1E3156，server F0E15682…D697EAB0。独立 srcds_x64（sv_lan=0）实测 T/CT 出生、购买 AK/M4A1-S、刀/手套、死亡后新回合重生及重连；网络属性和截图一致，本地开图回归通过，正式库存三文件哈希未变。
- 遗留：源码审查发现 StatTrak 连续真人击杀计数及持久化仍需独立处理，本轮未实测。

## Goldy 离线库存接入（2026-10-11，已部署）

- 经授权分析 Goldy 第三方 DLL，复用现有离线 Steam DLL 的物品存档/SO 消息后端；新增窄范围库存适配层和库存命令桥，不恢复真实官匹后端。参考项目未公开 `src/game`，游戏侧接入由本项目补齐。
- 客户端接 Hello/Welcome、SO 增删改、真实物品库存视图及装备提交；客户端和服务端均注册库存，避免进图后 SO 查询回退到基础武器。装备同步每 100ms 发一条，修复逐槽突发导致“发送命令过多”。
- 对照官方 build 730 server.dll 保留物品视图发枪路径；对照官方 client_panorama.dll 恢复武器材质挂载、第一人称纹理升级和异步材质切换，解决枪名/StatTrak 生效但仍是原皮肤。官方 DLL/数据包未改。
- 首批导入本地 schema 的 749 款武器皮肤、355 个刀/刀皮肤组合、38 个音乐盒，共 1142 件普通版；之后追加手套与 StatTrak（见下）。外置清单 `E:\csgo_2019\csgo\cfg\offline_inventory_catalog.json`，工具 `tools/offline_inventory_catalog.py` 解析 schema 合法搭配、保留原存档并去重。
- 隔离存档发放、装备、重启恢复及刀实体通过；AK 火蛇的实际皮肤已确认，反复重生/换队未再触发命令限额。此前错误测试的 M4A1-S/309 已删除，控制台发放新增合法搭配校验；咆哮属于 M4A4。
- 库存图标原来仅按物品 ID 缓存，测试/正式存档同 ID 不同皮肤会串图；离线缓存已加入账号和外观指纹，M4A4 咆哮轮盘/卡片重新生成后颜色正确。音乐盒属性已加入本地装备同步。
- 对照官方 server.dll 修正默认发枪：先从团队固定基础装备表识别槽位，再取玩家装备，恢复 P2000→USP 映射及军备竞赛/爆破模式的同定义限制。局内实体确认 USP（100718 / def 61 / paint 705）及 M9 刀皮肤生效。
- x64 Release 客户端和服务端编译、同步、部署完成，三处 SHA256 一致：client `1C1BB60A…B360A14D`，server `FAD04CAE…21248359`；桥接安装脚本只读本地 ZIP，DLL 按用户要求放 `bin/x64`，适配层将 `bin/cfg` 命令原子交接给后端 `csgo/cfg`；已验证实际加载路径和装备存档回写。首条命令后 12 秒内装备请求需延迟提交。
- 遗留：贴纸/命名的离线存储、应用与完整交互链路待补；专服皮肤同步已补齐，见 2026-10-13 节点。控制台 `csgo2019_inventory_grant` / `equip` / `status` 可诊断和操作离线物品。
- 参考：`https://github.com/jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64`。

## 库存装备审计修复（2026-10-12，已部署）

- 基础武器原走 `SG|eq`，第三方后端只认真实库存 ID；改走后端 GC 1059，P2000/USP、M4A4/M4A1-S 选择写入 `loadout.txt`，隔离存档重启恢复通过。
- 服务端更新某阵营装备时保留同物品的其他阵营状态；双阵营 PP-Bizon 同 ID/皮肤实测通过。音乐盒卸下补齐客户端空槽同步和服务端刷新，实际音乐 ID 从 2 恢复默认 1。
- 导入工具补认 `srcds_x64.exe`，进程运行时拒绝写档已验证。x64 Release client/server 已编译、同步和部署，三处 SHA256 一致：client `6307D074…B5A72EE`，server `FD921F05…CA4893A`；正式存档三个文件哈希未变。

## 手套 wearable 恢复（2026-10-11，已部署）

- 发放、校验和清理函数被删空，实体注册、网络句柄及第一人称挂接也缺失。对照官方 build 730 server.dll 和 client_panorama.dll，恢复 `wearable_item` / `DT_WearableItem`，接入出生及本地装备同步。
- 黑手套原因是第一人称模型匹配失败：MDL 内部名称与完整模型路径不同，合成材质没有复制到手臂。改用模型系统路径匹配；卸下时比较句柄序号，防止已删除实体留下旧手套。
- 外置清单加入 schema 中 48 套合法手套搭配。已实测运动手套 Vice、切换血猎手套及卸下恢复默认手臂；实体、属性、第一人称材质正常，用户截图确认颜色正确。
- 已移除自动库存/装备成功日志，保留手动诊断。x64 Release client/server 编译、部署三处哈希一致：client `BA48B244…5977F990`，server `9332EBED…872EA17F`。

- 第三人称修复（2026-10-12）：实体改用 `model_world` 并预缓存两套模型，第一/第三人称按各自材质槽位生成；装备隐藏角色默认 `gloves` bodygroup，卸下恢复，世界手套同步角色肤色。
- 对照官方 build 730 client_panorama.dll 的尸体副本路径补齐挂接：保留死亡时的物品、模型、材质及肤色，随尸体骨骼/显隐/淡出变化，尸体删除时清理。扩展手动诊断输出世界模型、bodygroup 和尸体状态。
- 隔离存档实测 Vice/血猎第一及第三人称、T/CT 切换、死亡保留原手套、复活、卸下恢复和换图清理通过。x64 client/server 已编译部署，三处 SHA256 一致：client `FDBBE1EF…4A70F962`，server `D06E4EF4…F8333217`；正式存档哈希未变。

## StatTrak 与贴纸（2026-10-12）

- 外置清单新增 34 件 StatTrak 枪皮，每种武器一款，计数初始为 0，保留普通版；正式存档共 1224 件，启动加载后 34 件计数仍为 0，重复导入新增 0 件。
- 生成器支持 `--stattrak-per-definition 1`，从普通武器箱清单选取合法枪皮。参考后端强制把刀转回普通版，刀的 StatTrak 暂列 TODO，已移除测试生成的 14 件重复刀。
- 参考项目 `offline_steam_x64.dll` 会给零计数填伪造值；`tools/fix_offline_stattrak.py` 校验原始 SHA256 后去掉读档和辅助函数中的填值分支，保留存档计数，不改官方 DLL。已随运行库 ZIP 分发并与正式目录一致，SHA256 `02ABB05D…73168B9`。
- 离线库存命令桥与离线 Steam DLL 同等作为闭源预编译运行库，仅存 `extra-pak` ZIP（64 条目）。打包支持 `--offline-runtime-dir` 一起导入/更新，普通重打包保留；部署/独立安装均从 ZIP 解到 `bin/x64`，已移除 `game` 临时副本。隔离部署 88 件哈希通过，正式两件与 ZIP 一致。
- TODO：贴纸发放/应用、槽位与磨损的离线属性保存及网络同步、局内显示和重进恢复。已有材质生成入口，但整条离线链路尚未接通；按用户要求暂不逆向。

## BOT 随机库存可行性（2026-10-11，暂缓）

- 可行性高、改动量中等：BOT 对象跨死亡/回合保留，加入时初始化一次临时装备表，不能在每次 `Spawn()` 重抽（首次加入也可能调用两次）。退出清理；跨换图保留需另做会话状态。
- 复用外置合法搭配清单、现有装备查询/发枪及网络动态属性；保留购买 AI，仅随机武器皮肤和刀，不写玩家库存存档。
- 重点：BOT 独立物品 ID/归属、皮肤网络回退、掉落拾取/接管 BOT 后的属性一致性。仅源码评估，尚未实现或运行验证。

## Panorama 接口复原（2026-10-11，进行中）

- 对照官方 build 730 `client_panorama.dll`；官方 DLL、数据库来源盘和 `code.pbin` 未改。
- 已恢复库存过滤/六种排序、标签/工具兼容查询、基础及 StatTrak 物品描述、ItemData 定义编号查询、喷漆菜单与输入、GameTypes、SteamOverlay、好友列表、部分 MyPersona、Lobby，以及 MatchStats 43 个接口和观战切页。
- 大厅按官方规则恢复选择状态保存、地图有效性检查和特殊模式转换；官匹入口按用户要求同样启动本地游戏。日志已确认飞翔的侦察兵（casual / ID 3）和军备竞赛（gungameprogressive / ID 10）正确开图，训练地图也已通过。
- 补音乐盒元数据、试听及音量接口。第四批 x64 Release 客户端已编译部署，部署时三处 DLL SHA256 一致；此前 JS 冒烟 30/30，本批 34/35，唯一失败项混合了描述校验和音量字符串比较。音量实际按官方浮点方式恢复，检查已拆分并改数值比较，尚未复测。
- 音乐烟测和大厅诊断改动已随后续客户端构建部署。大厅自动烟测启动参数被引擎截断，完整自动回归待重跑。
- Microsoft Store CDB 抓到自编译 DLL 的库存图标崩溃：可选 `item_sub_position` 缺失却传入字符串比较。已修复，全库存图标和训练地图复测未再触发。
- 尚未全补齐：库存专用描述段、其余组件空桩，以及 GC/交易/签名后端、新闻/直播数据与播放器；Panorama 完整交互回归未完成。

### 投票换图断开（2026-10-11，按用户要求暂缓）

- SourceMod 已启用；两次换图在加载阶段断开，提示“向服务器发送命令过多”。未修改引擎限额、插件或配置。
- 已确认引擎默认每秒超过 40 条字符串命令会踢人。现场还有 60 多条未识别的 `sm_*` 配置命令；换图保留连接时，未知服务器命令可能被转发回服务器，是当前主要嫌疑，尚未抓全触发命令，不能定为最终根因。
- 对照官方 `engine.dll`：限额算法和未知命令转发分支与源码一致。库存同步已限速，重生 / 重连通过；SourceMod ConVar 未识别和投票换图断开仍待复测。

## 离线专服直连（2026-10-11，已修复并部署）

- 原因：默认 `sv_lan=0` 仍要求 GC 大厅预约；`127.0.0.1` 默认发往当前进程内部队列，独立专服收不到。
- 引擎已取消 Steam 登录 / 票据 / GSLT / GC 预约、重复 SteamID、联网许可证与后台断开限制；IP 直连不再区分同网段、私网或公网。保留协议 / 版本、密码、封禁、容量和连接限流。
- 数字 `127.0.0.1:端口` 改走 UDP；内部 `localhost` 开图继续走 loopback。普通 IP 直连不依赖 SNS 空桩；启动仍需要现有离线 Steam API DLL。
- x64 Release 引擎已编译并同步三处，SHA256 `108164CC…A61D4119`。实测 `sv_lan=0` 无账号 / 无预约下，127 直连进图、两个相同离线 SteamID 同时进图并保持一分钟、网卡 IP 重连、本地 listen server 开图全部通过；测试进程已退出。
- 尚未实测跨机器公网接入；按 AccountID 保存的数据仍由相同离线 SteamID 的玩家共享。多开需设置 `VPROJECT=<游戏目录>\csgo` 并加 `-allowmultiple`。

## 阶段记录（2026-10-01）

- **能玩**：启动 → 主菜单 → 离线 Play 选模式/地图 → 进图；主菜单、库存页、购买菜单、记分板、好友栏都正常，JS 异常 0。
- **武器**：有模型、有后坐力、消音器可切换、killfeed 图标正确、买到的枪与装备一致。
- **接管人机**：武器 / 防暴服 / 护甲 / 钱随库存转移（问题 22）。
- **官方后端功能**：等级 / 经验 / 段位、真实官匹和市场不可用。离线库存的真实物品视图、装备和存档已于 2026-10-11 接通，见上方节点。
- **已知遗留**：
  - base loadout 里 `GenerateRandomItem` 的 criteria 匹配不到物品 → 发枪实际走"按 item 定义建实体"的兜底路径。
  - 少量美术资源缺失（reticle 贴图、部分 radar / 材质）。
  - 中文输入法在聊天框打不了字（英文正常，官方 DLL 同样如此），见问题 21。

## 问题 → 解决

| # | 现象 | 根因（哪个模块） | 处理（动了哪） |
|---|---|---|---|
| 1 | 主菜单起不来：`Unable to load layout mainmenu.xml` | `mainmenu.xml` 用到的 `CSGOChat` 面板在 VPC 里被注释掉，且它依赖的 3 个 UI 组件源码缺失 | 放回 `csgo_chat.cpp`，按官方接口补 FriendsList / GameTypes / Lobby 组件并注册 |
| 2 | 进图后满屏 `XxxAPI is not defined`（MatchStats / PartyList / MyPersona / Inventory …） | 29 个 Panorama 组件整块缺失 | 按官方 DLL 的 API 定义恢复组件和事件注册 |
| 3 | 主菜单右侧好友栏整块空白 | `mainmenu.js` 初始化时依赖的脚本还没执行（布局里脚本顺序问题），初始化直接中断，好友列表没被创建 | 最早用"只重跑抛异常的脚本"绕过，后按官方时序根治、重跑已删（见 23） |
| 4 | 好友栏回来了，但"本人卡片"（头像 / 名字 / 军衔）没了 | ① 上面那个"重跑"跑多了 → 侧栏被创建两次；② `PartyListAPI` 的阈值为 0（桩），队伍逻辑走了"隐藏本人卡片"分支 | ① "重跑"已删（见 23）；② 阈值按官方值 2、人数/成员列表改从会话读（`uicomponent_partylist.cpp`） |
| 5 | 选人后崩溃 / 进图没武器 | 武器的 econ item view 被掏空（`CBaseCombatWeapon` 相关空桩），武器数据取不到 | 补武器属性容器与联网表（`basecombatweapon_shared.*`）；服务端按 item 定义建武器实体兜底（`cs_player.cpp`） |
| 6 | 枪完全没有后坐力 | `CWeaponCSBase::Recoil()` 空桩 | 按官方 server.dll 恢复表驱动后坐力（`weapon_csbase.cpp`） |
| 7 | 按 B 开购买菜单直接崩 | 本构建没有 GC → item schema 恒为空 → 物品定义空指针 | 在 econ item system 初始化时本地解析 `scripts/items/items_game.txt` |
| 8 | 购买菜单右侧 3D 预览显示 ERROR | 预览面板解析物品的函数是空桩 | 接回 econ item view 查询（`ui_itempreview_panel.cpp`） |
| 9 | 主菜单弹"您当前并未拥有游戏许可证" | `MyPersonaAPI.GetLicenseType()` 返回空串，界面按"无许可"处理 | 返回 `purchased`（无 GC 下的既定值） |
| 10 | 库存页空白 | `CSGOLoadout` 面板在 VPC 里被注释掉 → `mainmenu_inventory.xml` 解析失败 | 放回 VPC 项，标签本地化，补根级分组 |
| 11 | 库存分组结构不对（用了自造文件） | 官方 `scripts/inventory_structure.txt` 之前被误判为不存在 | 从官方 depot manifest 找回原件（不进 git），库存视图按官方结构重建（`econ_item_inventory.cpp`） |
| 12 | 装备 M4A1-S，买枪却给 M4A4 | 装备只写在客户端本地库存，服务端没有 GC 同步拿不到 | 客户端把 loadout 用命令同步给 listen server（`uicomponent_loadout.cpp` + `cs_player.cpp`） |
| 13 | 物品右键菜单没有"装备" | `InventoryAPI` 的 slot 接口是恒 0 的桩 | 按 schema 的 `item_slot` / `item_sub_position` 实装 |
| 14 | 消音器不能切换（M4A1-S / USP-S） | `HasDetachableSilencer` / `HasSilencer` 恒 false | 恢复为读武器数据（`weapon_csbase.h`） |
| 15 | killfeed 把 M4A1-S 画成 M4A4 | 死亡事件没带 econ 物品定义名（两者共用实体类） | 按官方逻辑用定义名 + item id 填事件，含拆掉消音器的 `_off` 分支（`cs_gamerules.cpp`） |
| 16 | Play 菜单选不了模式/地图；选 de_mirage 却进 cs_assault | `LobbyAPI` 缺实现；客户端手拼 `game_type/game_mode/map` 会被拦 | 走引擎 match framework 的离线会话（创建会话 → 写入设置 → StartListenServer），地图按当前地图组重新解析（`uicomponent_lobby.cpp`） |
| 17 | 好友列表一直空 | `FriendsListAPI` 全是桩 | 名单 / 在线状态 / 关系改从 Steam 取（`uicomponent_friendslist.cpp`） |
| 18 | `-scaleform` 老 UI 起不来 | launcher 主动删掉该参数，且 Scaleform 初始化接口被删减 | 结论：不走 Scaleform，保持 Panorama |
| 19 | 聊天按 Y 打字后发不出去 | `SendChatMessage()` 被裁成空实现 | 按官方 DLL 还原：`say` / `say_team` 走 `engine->ClientCmd()`（`csgo_hudchat.cpp`） |
| 20 | 聊天 / 击杀 / 无线电消息左下角不显示 | `CS15ForwardStatusMsg()` 被裁成空实现 | 按官方 DLL 还原：转发 `CCSGO_HudVoiceStatus::PushNotice()`（`hud_basechat.cpp`） |
| 21 | 中文输入法在聊天框打字无反应（英文正常） | 换官方 DLL 复测同样打不了 → 非自编译代码问题（环境 / 输入法侧） | 不再追；游戏内用英文输入或控制台 `say` 代替 |
| 22 | 接管人机后自己只剩手枪/刀，bot 的装备没了 | `CCSPlayer::TransferInventory` 只剩"清空自己"的半截（partner depot 裁掉），`UpdateVoicePitch` 也丢了重甲分支 | 逆向官方 server.dll 730 还原：先清 target → 逐武器带 econ item view 移交 → 防暴服/护甲/钱随库存走；重甲音调 90（`cs_player.cpp`） |
| 23 | 库存里点一次"检视"弹两个窗 | 离线版 `IsInventoryValid()` 太早为 true，且 `Helper_NotifyMyPersonaInventoryUpdated` 被裁空 → `mainmenu.js` 顶层 IIFE 抛 `ReferenceError: CharacterAnims`；当时的"失败重跑"补丁把 mainmenu.js 跑了第二遍，`InventoryItemPreview` 注册两次 | 按官方时序修：`IsInventoryValid()` 改为"库存已投递"标志；还原 `Helper_NotifyMyPersonaInventoryUpdated`（发 `PanoramaComponent_MyPersona_InventoryUpdated`）；`csgo_mainmenu.cpp` 在主菜单布局应用完后触发一次；引擎回官方单遍、删除重跑 hack（`uipanel.cpp`） |

## 踩过的坑

- 部署用 `tools\deploy_x64.ps1`：自编产物取自 `game\`，预编译运行库（含两件离线 DLL）取自 `extra-pak` ZIP，并校验哈希。
- 全库还有 130+ 处 `Removed for partner depot` 删减点：清单和修复状态见 `REMOVED_FEATURES.md`；某个功能莫名无效时先怀疑这里。
- `%TEMP%\csgo2019_work\` 会被系统清理，脚本丢了重建即可。
- 编译必须带齐 AGENTS.md 的参数（v140 等）：工程默认是 v140_xp，漏参数会走错工具集并全量重编。

## 关键路径

| 位置 | 说明 |
|---|---|
| `src\game\shared\cstrike15\weapon_csbase.cpp` / `weapon_csbase.h` | 后坐力、消音器 |
| `src\game\shared\basecombatweapon_shared.{h,cpp}` | 武器属性容器 / econ item view |
| `src\game\shared\econ\econ_item_inventory.cpp` | 库存视图结构 |
| `src\game\shared\cstrike15\cs_gamerules.cpp` | killfeed 事件 |
| `src\game\client\cstrike15\uicomponents\*` | Panorama 组件（Inventory / Loadout / Lobby / FriendsList / PartyList / MyPersona …） |
| `src\game\client\panorama\ui_itempreview_panel.cpp` | 购买菜单预览 |
| `src\panorama\uipanel.cpp` / `uiengine.cpp` | 布局脚本执行（官方单遍，无重跑） |
| `src\game\server\cstrike15\cs_player.cpp` | 服务端发枪 / loadout 同步 / 接管人机 `TransferInventory` |
| `src\game\client\cstrike15\uicomponents\uicomponent_mypersona.cpp` | `IsInventoryValid`（时序）/ 库存更新通知 |
| `src\game\client\cstrike15\panorama\csgo_mainmenu.cpp` | 主菜单布局应用后触发库存更新事件 |
| `src\game\shared\cstrike15\cstrike15_item_inventory.cpp` | `Helper_NotifyMyPersonaInventoryUpdated`（还原官方通知） |
| `src\game\client\hud_basechat.cpp` | 聊天消息转发 `CS15ForwardStatusMsg` → `CCSGO_HudVoiceStatus::PushNotice` |
| `src\game\client\cstrike15\panorama\hud\csgo_hudchat.cpp` | 游戏内聊天面板（输入 / 发送 `SendChatMessage`） |
| `tools\gen_uievent_shim.py` | 缺失 UI 事件注册整理 |

## SourceMod 插件平台（2026-10-07）

- gamedata 的 `windows64` 定位方式从字节串签名改成**导出符号**（`"windows64" "@名字"`，SourceMod 走 `GetProcAddress`）。
  符号由 `src\game\server\sm_exports.cpp` / `src\engine\sm_exports.cpp` 用 `/export:别名=修饰名` 导出；对应改了 4 个 gamedata：
  `core.games/engine.csgo.txt`、`sdkhooks.games/engine.csgo.txt`、`sdktools.games/engine.csgo.txt`、`sm-cstrike.games/game.csgo.txt`（同步在 `E:\Plugins-Platform\sourcemod` 仓库）。
- 顺带修好一批 x64 下从来没生效过的条目：cstrike 的 `RoundRespawn` / `SwitchTeam` / `TerminateRound` / `CheckWinLimit` /
  `SetModelFromClass` / `GetCCSWeaponData`，以及 `windows64` 原本为空的 `HandleCommand_Buy_Internal` / `CSWeaponDropBB`；
  sdkhooks 补上它实际在用的 `AddListenerEntity` / `RemoveListenerEntity`。
- `core.games` 的 `EntInfo` 增加 `windows64 = 8`（`offsetof(CGlobalEntityList, m_EntPtrArray)`，已按 `AddEntityAtSlot` 反汇编确认），
  核心的 `gEntList` 路径因此可用（原来每次启动都报 `Failed lookup of gEntList`）。
- srcds 下怎么验：`srcds_x64.exe` 要加 `-usercon` 才会开 rcon（TCP，标准 Source RCON，端口=服务器端口）。
  srcds 里 SM 命令和扩展都正常，但 SM 收不到 level change（`_MapChange` 是唯一会开日志文件的入口），所以不生成 `logs/L*.log`；
  要日志就看客户端 listen server。本次在 srcds 实测通过：`sm_dump_classes`（`@EntityFactory`）、`sm_dump_teprops`（`@CBaseTempEntity` + 偏移 17）、
  `host_rules_show` 变成 1（`@NET_SendPacket` + MaxMTU）、`sm exts load sdkhooks.ext.2.csgo`（`@AddListenerEntity` + `@gEntList` + `EntInfo=8`）。
- 校验脚本（临时目录）：`%TEMP%\csgo2019_work\check_symbols.py`（拿 gamedata 里的 `@名字` 对已部署 DLL 做 GetProcAddress）、
  `compare_linklibs.py`（VPC 重新生成工程后，比对旧链接 tlog 里有没有丢链接库）。

## 字体（2026-10-10，已验证）

- 修复字体注册/匹配差异，并同步 FreeType 绘制字号与 HarfBuzz 排版字号。
- 已增量编译部署；同伴确认粗细一致，用户截图确认计分板“电脑”完整显示。实现见 X64_PORT.md §14.3。
