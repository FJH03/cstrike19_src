# PROGRESS — CS:GO 2019 (build 730) 自编译

> 本文只写「什么问题 → 怎么解决、动了哪个模块」。函数名 / 地址 / 伪代码这类证据不在这里堆（要翻的话看 git 历史里的旧版本文档和源码注释）。
> 硬性要求、构建部署红线在 `AGENTS.md`。
> 当前部署为 x64，安装目录 `E:\csgo_2019`；64 位构建与引擎移植见 `X64_PORT.md`。

## 贴纸应用、刮除与局内同步（2026-10-18，已部署）

- REA 对照官方客户端，接通原版贴纸预览、位置选择、高亮、揭除、应用结果卡片与刮除确认；修复预览重建时内部物品名指针失效。未改官方脚本包或闭源 DLL。
- 使用离线运行库已有贴纸命令，严格校验拥有者、工具、空槽和 0–4 槽范围；等目标 SO 更新及源贴纸消失才确认应用，超时不重发消费。默认武器先创建真实库存实体，完成后保留原阵营装备，结果卡片只显示一次。
- 图标与材质随贴纸变化刷新；装备同步携带各槽属性，保留旧协议及其他 SO 字段。局内新购买 / 出生的武器使用更新后的贴纸。
- 刮磨步长采用本地 GC 参考的 1/9，并非官方服务端精确规则；兼容闭源库四位磨损与 0.99 移除阈值，先停在 0.9899，再由原版确认框移除。额外检查存档行长度，避免超出该库读取限制。
- 临时库存实测两槽应用、9 次刮磨、取消 / 确认移除、默认 AWP / 五槽 R8、双阵营装备、原结果卡片与继续、进图购买和重启保存通过；客户端 / 服务端贴纸一致。贴纸状态与真实函数提取 165、UI 55、同步 65156、旧事务 257 项回归通过。控制台 `csgo2019_inventory_grant 1209 <贴纸kit>` 支持合法贴纸，印花胶囊奖励也已接通。
- Release x64 客户端 / 服务端已编译部署，构建、两处 `game`、正式安装及临时副本哈希一致：客户端 `4A2FC727…52B5D75`，服务端 `174AD9EB…360C13F`。正式库存 / 配置、官方资源及闭源 DLL 共 49 件哈希未变，测试进程已退出。贴纸回归入口 `tools/check_inventory_stickers.cmd`。
- 本轮 7 件临时测试二进制的显式清理被安全审查以 `blocked by policy` 拒绝，保留未重试；未触碰此前被拒的清理路径。

## 库存标签本地化与物品分类（2026-10-18，已部署）

- REA 对照官方客户端：库存结构 API 应返回完整元数据。原实现丢掉 `nameprefix` 并回退英文内部名；现保留原元数据，9 个装备页签使用已有中文翻译。
- 本地库存更新原把全部拥有物品放进装备组；现按 schema 的装备、艺术作品、容器工具、展示品字段分配，同时填充组内“所有”和全局“全部”。音乐盒保留双组，离线基础装备路径保留。
- 隔离实机 24 个分类的全量 ID / 数量与 schema 基线一致，中文标签及新增钥匙后的工具分类更新通过，新日志 JS 异常 0；真实物品路由提取测试 4074 项通过，未消耗测试材料。
- Release x64 客户端已编译部署，构建、两处 `game`、正式安装及临时副本 SHA256 `467A76A1…9F0132D6` 一致。正式游戏退出后的库存 / 配置 44 件及官方资源 / 闭源 DLL 7 件哈希未变，临时测试进程已退出。

## 开箱稀有特殊物品卡片（2026-10-18，已部署，动画待手测）

- REA 对照官方客户端：公开奖池的稀有特殊物品是合法 `0` 占位，原展开函数保留它；自编客户端误过滤，导致原脚本未初始化金色问号图标。已保留该项，未改官方脚本包或稀有奖池。
- 隔离运行确认武器箱 10 项含唯一末项 `0`，无稀有胶囊及无效 ID 无占位；补库存枚举 / 卡片诊断。金色中奖动画由用户手测。
- 按用户要求增加 `csgo2019_inventory_unusual_chance`：`-1` 为现有概率，`0..100` 为测试百分比，不保存；仅对已校验且有稀有池的箱生效。默认与旧选择一致、0 / 100 端点及空池检查通过，50% 分层抽样十万次各占一半；临时副本已重启，控制台确认 50%，保留给用户测试。
- Release x64 客户端编译部署完成，构建、两处 `game`、正式安装及临时副本 SHA256 `2AFED4B4…5078588` 一致；正式库存 / 装备、官方文件和闭源 DLL 共 48 件哈希未变。

## CSS 背景 WebM 首帧停住（2026-10-18，已修复并部署）

- REA 对照官方 2019 `video.dll` / `panorama.dll`：加载未播放时返回 Stop，CSS 可见时只启动 Stop。自编 FFmpeg 后端错误返回 Pause，导致新物品背景与 Blacksite 预览停在首帧；仅修正自编 `BLoad()` 初态为 Stop，保留官方 CSS / 脚本包。
- 30 件 WebM 全程解码无坏帧；实际加载新 DLL 的 78 项回归通过，覆盖首次显示、持续显示、隐藏 / 重显、显式暂停恢复和循环。隔离实机原新物品弹窗及 Blacksite 预览均确认 Play、时间 / 画面帧持续变化，切换页面后预览仍正常。
- VS2015 Release x64 自编 `video.dll` 已编译部署，构建 / 两处 `game` / 正式安装 SHA256 `01BF3AFB…7046C1` 一致；正式库存、配置、官方包及闭源运行库 133 件文件哈希未变。未消耗正式库存、未改预编译库，测试进程已退出。
- 本轮新建约 1.85 GB 隔离测试副本清理被安全审查以 `blocked by policy` 拒绝，保留未重试；未清理此前被拒路径。
- 独立遗留：非循环视频 EOF 后直接 Play 不回到开头；控件“后退 15 秒”的 Seek 使用 MAX。两者未在本次扩大修改。

## 随机材料汰换误拒绝（2026-10-16，已部署）

- 完整库存副本随机 68 组复现 55 组误拒绝：38 组旧磨损低于涂装默认下限，17 组后端稀有度与本地 schema 不一致。客户端校正枪皮 SO 稀有度；材料磨损只校验 0–1，输出仍按目标涂装范围映射，不回写旧物品。
- 清单生成器补默认涂装磨损范围继承；汰换失败不再使用开箱错误文案，失败日志记录具体分支和材料。只读 `csgo2019_inventory_craft_check` 补提交校验。
- 修复后 68 组覆盖 666 件材料全部通过，783 件枪皮稀有度与 schema 一致；3 次普通 / StatTrak 汰换、原新物品卡片 / 继续、重启保存通过，5 类负例未消耗，交易回归 257 条断言通过，新日志 JS 异常 0。
- Release x64 客户端已编译部署，四处 SHA256 `0B9B1054…673EDBEA`；正式库存 / 装备三文件和闭源 DLL 哈希未变，测试进程已退出。

## 精确磨损信息与排序（2026-10-16，已部署）

- 对照官方 2019 客户端 DLL，补检视页 `i` 信息框：本地化皮肤风格、编号、图案模板和真实磨损率，按原脚本的标签 / 数值换行格式返回；普通值九位小数，极小值增加精度，0 / 1 使用原文案。
- 磨损比较改用旧属性的 uint32 → float 位读取，保留官方千分位分组；补只读诊断 `csgo_inventory_smoke wear <ID> [比较ID]`。
- Release x64 客户端已编译、同步、部署，四处 SHA256 `2EF440EC…32983607`。临时库存 20 个样本、133 项检查通过，覆盖五档边界、0 / 1、极小值、手套、无涂装物品、无效 ID 及正反向比较；原 `i` 按钮悬停实显 `0.010990000`，新日志 JS 异常 0。
- 正式库存、装备、官方文件及闭源 DLL 哈希未变。临时游戏保留供用户测试；最小非规格化浮点实机被运行时读为 0，界面按实际返回值显示。

## custom / download 搜索路径（2026-10-15，已部署）

- 对照用户本地 CS 起源配置，接入复合路径 ID、`custom/*` 目录/VPK 挂载和独立 `download` 写入；custom 按名称升序、先匹配优先，下载目录最后搜索，配置等默认写入仍留在主游戏目录。
- 修正原来所有 VPK 抢在散装文件前的读取顺序；FastDL/BZ2/netchan 统一下载写路径，旧 `cache` / `downloads` 缓存保留原位置。
- x64 Release engine / filesystem_stdio / materialsystem / launcher / dedicated / vgui2 / client_panorama 已增量编译部署，三处 SHA256 一致。集成测试 250 项通过，含重复初始化及挂载卸载；客户端本地开图和直连独立专服 de_dust2 通过，玩家/BOT 正常，测试进程已退出。
- 安装目录 `gameinfo.txt` 原件存于 `extra-pak/gameinfo/gameinfo.pre-custom-download.2026-10-15.txt`，部署版同目录 `gameinfo.txt`；用法见 `extra-pak/README.md`，未改 VPK / code.pbin。
- 遗留：真实服务器下载传输未实测；预编译 vpklib 的 VPK v1 内嵌正文读取存在偏移问题，本轮验证 VPK v2，未改该库。

## 钥匙右键与开箱新物品卡片（2026-10-16，已部署）

- `IsTool` 原把箱子也算工具，原界面从钥匙选箱时把两个 ID 传反；改为排除箱子。诊断补完整右键菜单 → 兼容箱列表 → 原解锁按钮，未改官方脚本包。
- 用户明确要原版“新物品 / 继续”卡片，此前只验证后方检视页，判定过早。现在记录本次开箱的实际奖励 ID，仅延后开箱脚本对该奖励的提前领取，由原卡片的“继续”确认落盘；不修改官方脚本或闭源运行库。
- 已领取查询仍排除客户端已确认的物品，避免 SO 回包前重复弹窗；提交领取后清除本次奖励标记，卡片与后方检视指向同一奖励。
- Release x64 客户端已编译、同步、部署，三处 SHA256 `B9A3097C…FF0A9D79`。完整库存副本多开、不注册诊断监听器，连续两箱均显示原卡片且 ID 正确；“继续”领取、未领取退出后重启恢复及再次领取通过，新日志 JS 异常 0，无关物品保留。正式库存未用于自动消耗，用户已有奖励保留；官方文件和闭源 DLL 哈希未变。
- 另有独立遗留：启动时桥接的 13 秒等待与原窗口 5 秒超时不一致，过早提交 / 窗口已关闭时的晚到奖励展示仍需补齐。

## 开箱 / 汰换（2026-10-16，已跑通并部署）

- 按官方 build 730 客户端处理奖励 ID 与库存对象到达顺序；过滤旧奖励和重复响应，同一时间只提交一笔消耗，提交后不自动重发。超时保留未确认事务，等待晚到同步，避免响应串到下一笔。
- 根因已定位：外部闭源运行库没有 GC 1007 / 1002 / 1001 / 1077 处理器，未知请求仍返回成功。自编译客户端改用其现有 `SG|ut|decode` / `tradeup` 和 `SG|ack`，按预定奖励 ID、奖励 SO 到达及材料全部消失确认完成；不改闭源 DLL。
- 奖励取本地 schema，补 12 个、400 条 2019 兼容稀有池；配置和许可证由部署脚本放 `csgo/cfg`，不修改官方 schema / `code.pbin`。补钥匙匹配、材料校验、领取落盘及批处理状态收尾；保留提交失败 / 超时反馈。诊断入口 `csgo_inventory_smoke`，回归入口 `tools\check_inventory_transactions.cmd`。
- VS2015 x64 回归 257 条断言通过；Release x64 客户端已编译、同步、部署，构建输出 / `game` / 正式安装 SHA256 一致：`DA423E6F…27D967BB`，独立奖池与许可证哈希也通过。隔离实测两次开箱、三次普通 / StatTrak 汰换；原开箱按钮、动画、奖励检视和自动领取，以及汰换领取窗口 / 继续按钮通过，5 件奖励位置及 StatTrak 零计数重启后保留；进图通过。
- 重复提交、错配 / 缺失钥匙及缺失稀有池均拒绝，负例存档哈希未变；正式库存未用于自动消耗测试。随后补箱 / 钥匙各 10、合同 1、普通 / StatTrak 战痕 AK 淬火各 10，共 1265 件，原 1224 件及装备保留。用户运行旧版期间的换装回写未回滚；官方文件和闭源 DLL 未改。测试进程已退出，约 20.8 GB 临时副本未清理；本轮独立临时日志 / 截图清理也被安全审查拒绝，均保留、未重试。
- 限制：使用本地开奖 / 汰换规则，未声称恢复官方精确赔率；贴纸、音乐盒、纪念包及不支持的特殊奖励在消耗前拒绝。刀 StatTrak、随机 seed 和手套磨损仍受闭源运行库限制。
- 用户实测的随机材料误拒绝已用完整库存副本复现并修复，见上方“随机材料汰换误拒绝”。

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

- 通过 REA → ida-pro-mcp 对照官方 build 730 `client_panorama.dll`；官方 DLL、数据库来源盘和 `code.pbin` 未改。
- 已恢复库存过滤/六种排序、标签/工具兼容查询、基础及 StatTrak 物品描述、ItemData 定义编号查询、喷漆菜单与输入、GameTypes、SteamOverlay、好友列表、部分 MyPersona、Lobby，以及 MatchStats 43 个接口和观战切页。
- 大厅按官方规则恢复选择状态保存、地图有效性检查和特殊模式转换；官匹入口按用户要求同样启动本地游戏。日志已确认飞翔的侦察兵（casual / ID 3）和军备竞赛（gungameprogressive / ID 10）正确开图，训练地图也已通过。
- 补音乐盒元数据、试听及音量接口。第四批 x64 Release 客户端已编译部署，部署时三处 DLL SHA256 一致；此前 JS 冒烟 30/30，本批 34/35，唯一失败项混合了描述校验和音量字符串比较。音量实际按官方浮点方式恢复，检查已拆分并改数值比较，尚未复测。
- 音乐烟测和大厅诊断改动已随后续客户端构建部署。大厅自动烟测启动参数被引擎截断，完整自动回归待重跑。
- Microsoft Store CDB 抓到自编译 DLL 的库存图标崩溃：可选 `item_sub_position` 缺失却传入字符串比较。已修复，全库存图标和训练地图复测未再触发。
- 尚未全补齐：库存专用描述段、其余组件空桩，以及 GC/交易/签名后端、新闻/直播数据与播放器；Panorama 完整交互回归未完成。

### 投票换图断开（2026-10-11，按用户要求暂缓）

- SourceMod 已启用；两次换图在加载阶段断开，提示“向服务器发送命令过多”。未修改引擎限额、插件或配置。
- 已确认引擎默认每秒超过 40 条字符串命令会踢人。现场还有 60 多条未识别的 `sm_*` 配置命令；换图保留连接时，未知服务器命令可能被转发回服务器，是当前主要嫌疑，尚未抓全触发命令，不能定为最终根因。
- REA 对照官方 `engine.dll`：限额算法和未知命令转发分支与源码一致。库存同步已限速，重生 / 重连通过；SourceMod ConVar 未识别和投票换图断开仍待复测。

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
