# 阉割点盘点 — `Removed for partner depot`

> 全库扫描（2026-10-03，晚）：共 **134 处**标记。
> 状态：✅ 已恢复 / ⏳ 未搞（可修或待评估）/ 🚫 不计划（无后端、有替代、与本项目用途无关）。
> 另有 3 处修复后标记已移除：聊天发送、聊天显示转发、视图模型手臂查找 `FindArmModelForLoadoutPosition`。
> 当天进度：本地库存 / 皮肤系统上线（commit `58aa934`）——皮肤渲染、物品名与图标、按装备发枪（含刀）已打通；手套预览闪退已修。

## ✅ 已恢复

| 功能 | 位置 | 备注 |
|---|---|---|
| 聊天发送（按 Y 发消息） | `csgo_hudchat.cpp` `SendChatMessage` | 按官方 730 DLL 还原；party 分支因无 GC 不走 |
| 聊天 / 击杀 / 无线电显示 | `hud_basechat.cpp` `CS15ForwardStatusMsg` | 还原为转发 `CCSGO_HudVoiceStatus::PushNotice` |
| 武器后坐力 | `weapon_csbase.cpp` `Recoil` | 按官方逻辑表驱动还原 |
| 消音器开关 | `weapon_csbase.h` `HasDetachableSilencer` | 改为读武器数据 |
| killfeed 武器图标 | `cs_gamerules.cpp` 死亡事件 | 按 item 定义名而非实体类 |
| 按装备发枪 | `cs_player.cpp` `FindMatchingWeaponsForTeamLoadout` | 找到玩家实际装备的物品 |
| 刀按装备发放 / 显示 | `cs_player.cpp` `FindMatchingWeaponsForTeamLoadout` / `GiveNamedItem` / `csgo2019_loadout_set` | melee 槽匹配任意刀；换刀走 `DestroyWeapon` 释放槽位；faux def+paint itemID（否则 `Weapon_CanUse` 拒绝捡取） |
| 武器 / 刀皮肤渲染 | `c_basecombatweapon.cpp` `OnDataChanged` + `econ_item_inventory.cpp` | 替代路径：本地库存 def+paint → `m_nLocalPaintKit` 网络字段 → 客户端生成材质；官方 `UpdateCustomMaterial` 未用（仍空桩） |
| 物品本地显示 | `econ_item_view.cpp` | `GetItemName` / `SetGrayedOutReason` / `MarkDescriptionDirty` 还原；`EnsureDescriptionIsBuilt` 依赖的 `CEconItemDescription` 整类缺失，保留空实现（不影响显示） |
| 喷漆签名校验 | `playerdecals_signature.h` `BValidateClientPlayerDecalSignature` | 验证被跳过（直接放行），功能不受影响 |
| 观战按键 | `clientmode_shared.cpp` `HandleSpectatorKeyInput` | 按官方 DLL 还原（数字键选人、左右键切目标、TAB 记分板、空格切模式、F2/F4） |
| 观察者统计面板 | `csgo_hudspecplayer.cpp` `UpdatePlayerStats` | 还原 K/A/D、KDR、ADR、HSP、3k/4k/5k 标签 |
| 武器拥有者显示 | `csgo_hudweaponselection.cpp` `GetOwnerXuid` | 还原（显示武器归属他人） |

## 🚫 不计划 — 依赖 GC / 官方后端（已下线）

| 功能 | 位置 | 备注 |
|---|---|---|
| 服务器 GC 上报 / 验证（9 处） | `cs_gameinterface.cpp`：`UpdateGCInformation`、`ReportGCQueuedMatchStart`、`NetworkIDValidated`、`ShouldHoldGameServerReservation`、`OnPureServerFileValidationFailure`、`ClientConnectionValidatePreNetChan`、`OnEngineClientNetworkEvent`、`EngineGotvSyncPacket`、`OnEngineClientProxiedRedirect` | 无 GC 后端 |
| 排位 / 经验 / 赛后统计 | `clientmode_csnormal.cpp`：`ServerRankUpdate`、`RankRevealAll`、`XpUpdate`、`OnQueuedMatchmakingMatchFinished`；`cs_player_rank_mgr.cpp`；`cs_app_lifetime_gamestats.cpp`；`cs_gamerules.cpp`：`SaveRoundDataInformation`、`ReportRoundEndStatsToGC`、`ReportSinglePlayerScore`、`SendKickBanToGC`（×2）；`econ_game_account_client.cpp` | 无 GC 后端 |
| 匹配 / 地图组 / 白名单 | `cstrike15_gcconstants.h`（3）、`cstrike15_matchmaking_utils.cpp`、`mm_session_online_search.cpp`、`cs_gamerules_survival.cpp` | 无匹配后端 |
| 大厅 / 匹配 UI | `cstrike15basepanel.cpp`：`OnMatchInfoStateChange`、`OnOpenCreateLobbyScreen`、`OnOpenLobbyBrowserScreen`、`UpdateLobbyScreen`、`UpdateLobbyBrowser`、`DoCommunityQuickPlay`、`OnOpenCreateSingleplayerGameDialog` | 替代：Play 菜单走引擎离线会话（问题 16） |
| 库存操作 | `econ_item_inventory.cpp`：`DeleteItem`、`SortBackpackBy`、`EndBackpackPositionTransaction`、`UpdateInventoryPosition`、`ShowItemsPickedUp`、`CheckForRoomAndForceDiscard`、`CraftIngredients`、`ClearItemCustomName`、`WearItemSticker`、`SOCacheSubscribed` | 替代：本地只读库存 |
| 物品交易 / 市场接口 | `econ_item_interface.cpp`：`IsTradable`、`IsMarketable`、`GetCacheRefreshDateTime`；`econ_item.cpp`：`OnTransferredOwnership` | 无后端 |
| 任务系统 | `econ_item_schema.cpp`：`PopulateQuestStringTokens`（×2）、`FindForcedEventTimeTravel`、`BInitQuestEvents`；`econ_item_inventory.cpp`：`BGetPlayerQuestIdPointsRemaining`；`econ_item_schema.h`：`EQuestVar_t` | 无 GC 后端 |
| 物品制作 / 装备槽管理 | `cstrike15_item_inventory.cpp`：`ShowItemsCrafted`、`CheckForRoomAndForceDiscard`、`Helper_NotifyMyPersonaInventoryUpdated`、`GetItemInLoadoutFilteredByProhibition`、`ClearLoadoutSlot`；`cs_player.cpp`：`VerifySOCache`；`item_selection_criteria.cpp` | 替代：发枪走本地兜底路径 |
| 创意工坊 / UGC | `cs_workshop_manager.cpp`（×2）、`ugc_utils.cpp` | 无工坊 |
| Overwatch / 证据回放 | `cdll_client_int.cpp`：`ValidateSignedEvidenceHeader`、`PrepareSignedEvidenceData`、`ShouldSkipEvidencePlayback`；`overwatchresolution_scaleform.cpp` | 无后端 |
| 遥测 / 订阅广告 / 好友状态 | `cdll_client_int.cpp`：`RecordUIEvent`、`DetermineSubscriptionKvToAdvertise`、`GetRichPresenceStatusString`（×2） | 无意义 |
| 引擎 / 安全底层 | `netmessages.h`（3，CVar 网络字典）、`baseclientstate.cpp`（`SVCMsg_ServerInfo` ×2）、`host.cpp`、`basefilesystem.cpp`、`launcher_main/main.cpp`、`sv_steamauth.cpp`、`net_ws.cpp`（主服务器公钥清零）、`uigamedata.cpp` | 与离线游玩无关 |

## 🚫 不计划 — Scaleform 体系（本构建不走 SF）

| 功能 | 位置 |
|---|---|
| SF 面板 / 设置 | `options_scaleform.cpp`（×2）、`sfhud_teamcounter.cpp`、`sfhud_rosettaselector.cpp`、`sfhudfreezepanel.cpp`（×2）、`html_base_scaleform.cpp`、`createmainmenuscreen_scaleform.cpp`（×2） |
| SF 暂停菜单 | `cstrike15basepanel.cpp`：`DismissPauseMenu`、`RestorePauseMenu`、`ShowScaleformPauseMenu`、`IsScaleformPauseMenuActive`、`IsScaleformPauseMenuVisible` |

## ⏳ / 🚫 物品外观（皮肤与刀已由本地库存覆盖）

| 功能 | 位置 | 状态 |
|---|---|---|
| 官方皮肤材质接口 | `weapon_csbase.cpp`：`UpdateCustomMaterial`、`CheckCustomMaterial` | 🚫 仍空桩；渲染走替代路径（见上方"武器 / 刀皮肤渲染"） |
| 视图模型手臂查找 | `c_baseviewmodel.cpp`：`FindArmModelForLoadoutPosition` | ✅ 已按官方还原（2026-10-03） |
| 手套（econ glove）显示 | `c_baseviewmodel.cpp`、`cs_player.cpp`：`GiveWearableFromSlot`、`ValidateWearables` | ⏳ 待做：源码缺 `CEconWearable` 整类，计划用 `CBaseAttributableItem` 挂 `wearable_item` 补实体后走官方流程 |
| 挂件 / 布娃娃饰件 | `c_cs_player.cpp`：`AttachWearableGibsFromPlayer`、`DestroyAttachedWearableGibs`、`SetRagdollClientSideAddon`、`CreateAddonModel` | 🚫 同样依赖 wearable 实体；无物品来源 |
| 贴纸 / StatTrak / 武器标签 | `c_baseviewmodel.cpp`：`AddViewmodelStickers`；`proxyplayer.cpp`：`CStatTrakDigitProxy`、`CWeaponLabelTextProxy` | 🚫 本地库存无贴纸 / StatTrak 数据 |
| 音乐盒 | `csgo_hudwinpanel.cpp`：`ShowMusicKit` | ⏳ 本地库存已有音乐盒数据，游戏内播放链路未接 |
| 玩家喷漆 | `c_cs_player.cpp`：`AddDecal` | 🚫 未做 |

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
