# PROGRESS — CS:GO 2019 (build 730) 自编译

> 本文只写「什么问题 → 怎么解决、动了哪个模块」。函数名 / 地址 / 伪代码这类证据不在这里堆（要翻的话看 git 历史里的旧版本文档和源码注释）。
> 硬性要求、构建部署红线在 `AGENTS.md`。
> 64 位移植见 `X64_PORT.md`（现在部署到 `E:\csgo_2019` 的就是 x64 版本），关于64位引擎内容请在这个文档去看。

## 现状（2026-10-01）

- **能玩**：启动 → 主菜单 → 离线 Play 选模式/地图 → 进图；主菜单、库存页、购买菜单、记分板、好友栏都正常，JS 异常 0。
- **武器**：有模型、有后坐力、消音器可切换、killfeed 图标正确、买到的枪与装备一致。
- **接管人机**：武器 / 防暴服 / 护甲 / 钱随库存转移（问题 22）。
- **没有 GC 客户端**（官方后端已随 CS2 下线）：等级 / 经验 / 段位 / 库存拥有状态、官匹匹配、市场都用不了；库存 / 商城里显示的是本地数据。
- **已知遗留**：
  - base loadout 里 `GenerateRandomItem` 的 criteria 匹配不到物品 → 发枪实际走"按 item 定义建实体"的兜底路径。
  - 少量美术资源缺失（reticle 贴图、部分 radar / 材质）。
  - 中文输入法在聊天框打不了字（英文正常，官方 DLL 同样如此），见问题 21。

## 问题 → 解决

| # | 现象 | 根因（哪个模块） | 处理（动了哪） |
|---|---|---|---|
| 1 | 主菜单起不来：`Unable to load layout mainmenu.xml` | `mainmenu.xml` 用到的 `CSGOChat` 面板在 VPC 里被注释掉，且它依赖的 3 个 UI 组件源码缺失 | 放回 `csgo_chat.cpp`，按官方接口补 FriendsList / GameTypes / Lobby 组件并注册 |
| 2 | 进图后满屏 `XxxAPI is not defined`（MatchStats / PartyList / MyPersona / Inventory …） | 29 个 Panorama 组件整块缺失 | 从官方 DLL 提取 API 面生成组件（`tools/gen_uicomponent.py`），补齐事件；现在 JS 异常 0 |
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

- 别用"旧备份"还原 bin（会把当天修复全退回去）——直接从仓库 `game\` 全量重部署 + 哈希校验。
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
| `tools\gen_uicomponent.py`、`tools\gen_uievent_shim.py` | 组件与事件生成 |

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

## 字体 `.vfont`（2026-10-09）

四个问题，都在 `pango_valve_hooks_stub_win64.cpp`（纯 IAT 重定向，不改第三方 DLL）解决：

1. `.vfont` 是加密容器，官方靠私有钩子 `*_ft2_new_face_substitute` 喂解密数据，MSYS2 版没这些导出
   → 重定向 `FT_New_Face`（libpangoft2 / libfontconfig / cairo）到游戏注册的 override。
2. pango 1.54 用 HarfBuzz 取字形，hb_face 从磁盘原文件建（没 cmap）→ 所有字形 unknown、HUD 数字/计时全空
   → 重定向 `hb_blob_create_from_file`，改喂已解密的缓冲。
3. 游戏用 `SDL_setenv` 设的 `FONTCONFIG_PATH` 被 msvcrt `getenv` 读不到（MSYS2 fontconfig 链 msvcrt），
   `<include>conf.d</include>` 解析失败 → 整份 `fonts.conf` 被丢弃 → 用 `msvcrt.dll!_putenv` 补写并提前建配置。
4. `<fontpattern>` 白名单是 Valve 私有扩展，stock fontconfig 不认，系统雅黑/Adobe Song 会顶掉自带字体 →
   按同一清单过滤（文件名不区分大小写子串匹配），并把自带字体优先于同族系统字体（fontconfig 2.15 把系统
   `NotoSansSC-VF.ttf` 展开成每字重一个实例，不然任何字重请求都被它抢先）。

实机：Stratum2 / Monodigit / Noto Sans / CJK 全部走游戏自带 `.vfont`，无 unknown 字形。

遗留：官方 freetype 是 2.5.3、这边 2.13.3，CFF 字形轮廓本身不同（同字 `电` 官方 50 点/ink 17269，
这边 46 点/13608，CJK 看着略细）。Valve 自己的 64 位 freetype（CS:S x64）也是 2.13.3、渲染和这边完全
一致。要对齐只能移植旧 CFF 引擎（需要 2.5.3 源码，本地没有）或做 embolden 近似补偿（实测 2.3% px 可对上
ink，未采用）。详见 `X64_PORT.md` §14.3。

- 字体目录缓存是粘性的：钩子失效时跑过一次（新装机首跑 / 旧 DLL / `bin\x64` 里 pango·fontconfig·harfbuzz
  与源码不匹配）会把 `.vfont` 记成"用不了"并一直沿用。现在每次启动 bump 一次 `panorama\fonts` 目录
  mtime，只让这一条缓存失效并重扫（实测 2ms → 32ms），不用手工清缓存；`fonts.conf` 缺失或自带字体没注册
  时跳过白名单，退回系统字体（不会变成只剩方块）。
