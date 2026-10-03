# 阉割点盘点 — `Removed for partner depot`

> 全库扫描（2026-10-03，晚）：共 **134 处**标记。
> 状态：✅ 已恢复 / ⏳ 未搞（可修或待评估）/ 🚫 不计划（无后端、有替代、与本项目用途无关）。
> 另有 3 处修复后标记已移除：聊天发送、聊天显示转发、视图模型手臂查找 `FindArmModelForLoadoutPosition`。
> Scaleform 一节：对应源码已于 2026-10-05 从树中删除（老客户端/Scaleform 客户端整体移除，`projects.vgc`/`groups.vgc` 同步清理）。

## ✅ 已恢复

| 功能 | 位置 | 备注 |
|---|---|---|
| 聊天发送（按 Y 发消息） | `csgo_hudchat.cpp` `SendChatMessage` | 按官方 730 DLL 还原；party 分支因无 GC 不走 |
| 聊天 / 击杀 / 无线电显示 | `hud_basechat.cpp` `CS15ForwardStatusMsg` | 还原为转发 `CCSGO_HudVoiceStatus::PushNotice` |
| 武器后坐力 | `weapon_csbase.cpp` `Recoil` | 按官方逻辑表驱动还原 |
| 消音器开关 | `weapon_csbase.h` `HasDetachableSilencer` | 改为读武器数据 |
| killfeed 武器图标 | `cs_gamerules.cpp` 死亡事件 | 按 item 定义名而非实体类 |
| 物品本地显示 | `econ_item_view.cpp` | `GetItemName` / `SetGrayedOutReason` / `MarkDescriptionDirty` 还原；`EnsureDescriptionIsBuilt` 依赖的 `CEconItemDescription` 整类缺失，保留空实现（不影响显示） |
| 喷漆签名校验 | `playerdecals_signature.h` `BValidateClientPlayerDecalSignature` | 验证被跳过（直接放行），功能不受影响 |
| 观战按键 | `clientmode_shared.cpp` `HandleSpectatorKeyInput` | 按官方 DLL 还原（数字键选人、左右键切目标、TAB 记分板、空格切模式、F2/F4） |
| 观察者统计面板 | `csgo_hudspecplayer.cpp` `UpdatePlayerStats` | 还原 K/A/D、KDR、ADR、HSP、3k/4k/5k 标签 |
| 武器拥有者显示 | `csgo_hudweaponselection.cpp` `GetOwnerXuid` | 还原（显示武器归属他人） |

| 按装备发枪 | `cs_player.cpp` `FindMatchingWeaponsForTeamLoadout` | 找到玩家实际装备的物品 |
| 刀按装备发放 / 显示 | `cs_player.cpp` `FindMatchingWeaponsForTeamLoadout` / `GiveNamedItem` / `csgo2019_loadout_set` | melee 槽匹配任意刀；换刀走 `DestroyWeapon` 释放槽位；faux def+paint itemID（否则 `Weapon_CanUse` 拒绝捡取） |
## 🚫 不计划 — 依赖 GC / 官方后端（已下线）

| 功能 | 位置 | 备注 |
|---|---|---|
| 服务器 GC 上报 / 验证（9 处） | `cs_gameinterface.cpp`：`UpdateGCInformation`、`ReportGCQueuedMatchStart`、`NetworkIDValidated`、`ShouldHoldGameServerReservation`、`OnPureServerFileValidationFailure`、`ClientConnectionValidatePreNetChan`、`OnEngineClientNetworkEvent`、`EngineGotvSyncPacket`、`OnEngineClientProxiedRedirect` | 无 GC 后端 |
| 排位 / 经验 / 赛后统计 | `clientmode_csnormal.cpp`：`ServerRankUpdate`、`RankRevealAll`、`XpUpdate`、`OnQueuedMatchmakingMatchFinished`；`cs_player_rank_mgr.cpp`；`cs_app_lifetime_gamestats.cpp`；`cs_gamerules.cpp`：`SaveRoundDataInformation`、`ReportRoundEndStatsToGC`、`ReportSinglePlayerScore`、`SendKickBanToGC`（×2）；`econ_game_account_client.cpp` | 无 GC 后端 |
| 匹配 / 地图组 / 白名单 | `cstrike15_gcconstants.h`（3）、`cstrike15_matchmaking_utils.cpp`、`mm_session_online_search.cpp`、`cs_gamerules_survival.cpp` | 无匹配后端 |
| 大厅 / 匹配 UI | `cstrike15basepanel.cpp`：`OnMatchInfoStateChange`、`OnOpenCreateLobbyScreen`、`OnOpenLobbyBrowserScreen`、`UpdateLobbyScreen`、`UpdateLobbyBrowser`、`DoCommunityQuickPlay`、`OnOpenCreateSingleplayerGameDialog` | 替代：Play 菜单走引擎离线会话（问题 16） |
| 物品交易 / 市场接口 | `econ_item_interface.cpp`：`IsTradable`、`IsMarketable`、`GetCacheRefreshDateTime`；`econ_item.cpp`：`OnTransferredOwnership` | 无后端 |
| 任务系统 | `econ_item_schema.cpp`：`PopulateQuestStringTokens`（×2）、`FindForcedEventTimeTravel`、`BInitQuestEvents`；`econ_item_inventory.cpp`：`BGetPlayerQuestIdPointsRemaining`；`econ_item_schema.h`：`EQuestVar_t` | 无 GC 后端 |
| 创意工坊 / UGC | `cs_workshop_manager.cpp`（×2）、`ugc_utils.cpp` | 无工坊 |
| Overwatch / 证据回放 | `cdll_client_int.cpp`：`ValidateSignedEvidenceHeader`、`PrepareSignedEvidenceData`、`ShouldSkipEvidencePlayback`；`overwatchresolution_scaleform.cpp` | 无后端 |
| 遥测 / 订阅广告 / 好友状态 | `cdll_client_int.cpp`：`RecordUIEvent`、`DetermineSubscriptionKvToAdvertise`、`GetRichPresenceStatusString`（×2） | 无意义 |
| 引擎 / 安全底层 | `netmessages.h`（3，CVar 网络字典）、`baseclientstate.cpp`（`SVCMsg_ServerInfo` ×2）、`host.cpp`、`basefilesystem.cpp`、`launcher_main/main.cpp`、`sv_steamauth.cpp`、`net_ws.cpp`（主服务器公钥清零）、`uigamedata.cpp` | 与离线游玩无关 |


## ⏳ 未搞（可修 / 待评估）

| 功能 | 位置 | 备注 |
|---|---|---|
| 玩家透明 / 渲染模式 | `c_cs_player.cpp`：`SetRenderAlpha`、`SetRenderMode` | 可能影响观战 / 死亡视角表现 |
| 客户端逻辑杂项 | `c_cs_player.cpp`：`ClientThink`；`clientmode_csnormal.cpp`：`Update`（L1462） | 需看上下文 |
| C4 罗盘箭头 | `proxyplayer.cpp`：`CC4CompassArrowProxy` | |
| 导播 UI | `clientmode_shared.cpp`：`UpdateCameraManUIState`、`GraphPageChanged` | 单机基本用不到 |
| 竞技 / 工具杂项 | `cs_player.cpp`：`HandleOutOfAmmoKnifeKills`、`GetActiveCSWeapon`；`cs_player_shared.cpp`：`CSWeapon_OwnsThisType`；`cs_gamerules.cpp`：`AllowTaunts` | |
| Bot 武器偏好 | `bot_profile.cpp`：`GetWeaponPreferenceType` | |
| 底层面板刷新 | `counterstrikeviewport.cpp`：`UpdateAllPanels`；`cstrike15basepanel.cpp`：`RunFrame` | |
| 聊天状态查询 | `cdll_client_int.cpp`：`IsChatRaised`、`OnCommandDuringPlayback` | 聊天本体已修，这两个是外围查询 |
| 背景音乐 | `gameui_interface.cpp`：`UpdateBackgroundMusic` | 现状音乐正常 |
| 生存模式购买菜单 | `csgo_survival_buymenu.cpp`：`CreateBuyMenuItems` | 该模式未启用 |

> 说明：同组同类条目已合并；极少数低价值条目未单列。完整原始扫描（文件:行号:函数）在 `%TEMP%\csgo2019_work\removed_classified.txt`（临时文件，会过期，需要可重新扫描）。

## ✅ 2026-10-05 追加恢复（对照官方 client_panorama / server 反编译）

- **`cs_player.cpp` `FindMatchingWeaponsForTeamLoadout`**：按官方 `server.dll sub_10435BB0` 重写（slot 0~2 查默认配装表、2~25 查背包、`strcmp` 比对定义名、`GetUsedByTeam()!=0` 队伍限定、命中即返回）。官方三个 helper 已确认：`sub_1054CBF0`=GetStaticData、`sub_10525570`=队伍归属(0/2/3)、`sub_1060F5D0`=V_stricmp。
- **ItemData 组件（`uicomponent_itemdata.cpp`）**：11/12 个 API 按官方补齐 —— GetItemInventoryImage（数字 id→view→图标名）、GetItemName、GetItemType、GetItemRarity、GetItemRarityColor、GetItemTeam、GetSlot、GetSlotSubPosition、GetItemSelectSound（`mouse_pressed_sound`）、GetItemMoveSound（`drop_sound`）、OpenStoreToItem（转发 store 组件）。`GetItemDescription` 未补：官方实现依赖 `CEconItemDescription`（dump 缺失），保持占位并注明。
- **`csgo_item_image_panel.cpp`**：按官方 `sub_10475810` 补 `item_sub_position == "inv_graphic_art"` 分支（graffiti 用途取图，`k_EEconItemInventoryImagePurpose_Graffiti`）；删除官方没有的两条诊断 Msg。
- **已核验无需改动**：`uicomponent_inventory.cpp` 的 12 个 JS handler（GetItemName/GetItemBaseName/GetItemType/GetWear/GetItemDefinitionIndex/GetSetNameByIndex/GetSlotSubPosition/BuildItemTagsObject/GetItemSet/GetItemInventoryImage 等，官方 bin 里名字/注册形态/实现套路全部一致）；`econ_item_view.cpp` 的 `SetGrayedOutReason`/`GetSOCData`/`GetItemName`（描述缓存类缺失处已注明等效读法）；`uicomponent_inventory.h` 的 `m_nTeamFilter`。

## ⏳ 待办 — 库存过滤器能力维度（2026-10-05 逆向确认）

官方 `CInventoryFilters`（`sub_10527160` 构造 / `sub_105274D0` 判定，1800B）支持六维过滤，我们当前只实现了 team + 命名槽，**capability / flag 位 / has_attribute 等维度全部未实现**（商城筛选因此不生效）：

| 维度 | 官方存储 | token |
|---|---|---|
| flag 位 | `*this`：equipped=0x1、not_equipped=0x2、not_tradeable=0x4、not_base_item=0x8、not_defaultequipped=0x10、recipe=0x20、ingredient=0x40 | 同名 token |
| 队伍 | `+1`（t=2 / ct=3） | `t` / `ct` |
| capability 掩码 | `+2`（22 项表，`1<<i`） | paintable、nameable、decodable、can_delete、can_customize_texture、usable、usable_gc、can_gift_wrap、usable_out_of_game、can_collect、can_craft_count、can_craft_mark、paintable_team_colors、can_be_restored、strange_parts、paintable_unusual、can_increment、uses_essence、autograph、recipe、can_sticker、can_stattrack_swap |
| 64 位 itemid | `+4`/`+5`（-1 = 无效） | `capability:itemid` |
| has_attribute | `+6`（属性迭代器 `CAttributeIterator_HasAttribute`） | `has_attribute:<名>` |
| 字符串表 | `+14`/`+15`（判定另读 `+18`） | all、any_equipment、not_equipment、only_weapons、item_definition:<名>、item_feature:<名> |

判定的收尾分支还有涂鸦特判（`ingamegraffiti` / `item_sub_position2 == "spray0"`）与 recipe/ingredient 位。逆向全文在 `%TEMP%\csgo2019_work\re\filter5.log`（临时文件，随系统清理）。
计划：读完 `sub_105274D0` 尾部 → 按官方重写 `CInventoryFilters`（六维字段 + 解析 + 判定）→ 编译验证。
