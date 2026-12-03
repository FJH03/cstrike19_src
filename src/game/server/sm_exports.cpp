//=============================================================================//
//
//  SourceMod gamedata symbol exports - self-built CS:GO x64 server.dll
//
//  SourceMod resolves a gamedata entry whose value starts with '@' through the
//  target module's export table (GetProcAddress), see
//  sourcemod/core/logic/GameConfigs.cpp, PSTATE_GAMEDEFS_SIGNATURES_SIG:
//
//      "Signatures"
//      {
//          "FireOutput"
//          {
//              "library"   "server"
//              "windows64" "@FireOutput"
//          }
//      }
//
//  The exports below replace the byte-pattern signatures that the shipped
//  gamedata needs for the (stripped) official binaries.  Symbol names are
//  stable and do not depend on code generation, so gamedata survives
//  recompiles and optimizer changes.
//
//  The internal (decorated) names are the ones the current toolchain emits.
//  If a link fails here after a source change, refresh them with
//  dumpbin /symbols on the matching .obj, e.g.
//      dumpbin /symbols src\game\server\Release_csgo\x64\cbase.obj
//
//  Nothing in this file needs the precompiled header (VPC marks it
//  "Not Using Precompiled Headers").
//
//=============================================================================//

//--- core.games --------------------------------------------------------------
// "gEntList" - global CGlobalEntityList instance (entitylist.cpp)
#pragma comment(linker, "/export:gEntList=?gEntList@@3VCGlobalEntityList@@A,DATA")

//--- sdkhooks.games ----------------------------------------------------------
// "AddListenerEntity" / "RemoveListenerEntity" - CGlobalEntityList (entitylist.cpp)
#pragma comment(linker, "/export:AddListenerEntity=?AddListenerEntity@CGlobalEntityList@@QEAAXPEAVIEntityListener@@@Z")
#pragma comment(linker, "/export:RemoveListenerEntity=?RemoveListenerEntity@CGlobalEntityList@@QEAAXPEAVIEntityListener@@@Z")

//--- sdktools.games ----------------------------------------------------------
// "CBaseTempEntity" - CBaseTempEntity::CBaseTempEntity(char const *) (basetempentity.cpp)
#pragma comment(linker, "/export:CBaseTempEntity=??0CBaseTempEntity@@QEAA@PEBD@Z")
// "EntityFactory" - EntityFactoryDictionary(void) (util.cpp)
#pragma comment(linker, "/export:EntityFactory=?EntityFactoryDictionary@@YAPEAVIEntityFactoryDictionary@@XZ")
// "FireOutput" - CBaseEntityOutput::FireOutput(variant_t, CBaseEntity*, CBaseEntity*, float) (cbase.cpp)
#pragma comment(linker, "/export:FireOutput=?FireOutput@CBaseEntityOutput@@QEAAXVvariant_t@@PEAVCBaseEntity@@1M@Z")
// "LookupAttachment" - CBaseAnimating::LookupAttachment(char const *) (baseanimating.cpp)
#pragma comment(linker, "/export:LookupAttachment=?LookupAttachment@CBaseAnimating@@QEAAHPEBD@Z")

//--- botstuff.games ----------------------------------------------------------
#pragma comment(linker, "/export:TheBots=?TheBots@@3PEAVCBotManager@@EA,DATA")
#pragma comment(linker, "/export:SetCrosshairCode=?SetCrosshairCode@CCSPlayerResource@@QEAA_NHPEBD@Z")
#pragma comment(linker, "/export:AttackState_OnUpdate=?OnUpdate@AttackState@@UEAAXPEAVCCSBot@@@Z")
#pragma comment(linker, "/export:BotBombStatusMeme_Interpret=?Interpret@BotBombStatusMeme@@UEBAXPEAVCCSBot@@0@Z")
#pragma comment(linker, "/export:BotChatterInterface_GoingToPlantTheBomb=?GoingToPlantTheBomb@BotChatterInterface@@QEAAXI@Z")
#pragma comment(linker, "/export:BotFollowMeme_Interpret=?Interpret@BotFollowMeme@@UEBAXPEAVCCSBot@@0@Z")
#pragma comment(linker, "/export:CBaseAnimating_GetBonePosition=?GetBonePosition@CBaseAnimating@@QEAAXHAEAVVector@@AEAVQAngle@@@Z")
#pragma comment(linker, "/export:CBaseAnimating_LookupBone=?LookupBone@CBaseAnimating@@QEAAHPEBD@Z")
#pragma comment(linker, "/export:CBotManager_IsLineBlockedBySmoke=?IsLineBlockedBySmoke@CBotManager@@QEAA_NAEBVVector@@0M@Z")
#pragma comment(linker, "/export:CCSBot_ApplyViewDrift=?ApplyViewDrift@CCSBot@@AEAAXXZ")
#pragma comment(linker, "/export:CCSBot_Blind=?Blind@CCSBot@@UEAAXMMM@Z")
#pragma comment(linker, "/export:CCSBot_CanSeeLooseBomb=?CanSeeLooseBomb@CCSBot@@QEBA_NXZ")
#pragma comment(linker, "/export:CCSBot_EquipBestWeapon=?EquipBestWeapon@CCSBot@@QEAAX_N@Z")
#pragma comment(linker, "/export:CCSBot_EscapeFromBomb=?EscapeFromBomb@CCSBot@@QEAAXXZ")
#pragma comment(linker, "/export:CCSBot_FindMostDangerousThreat=?FindMostDangerousThreat@CCSBot@@AEAAPEAVCCSPlayer@@XZ")
#pragma comment(linker, "/export:CCSBot_GetPartPosition=?GetPartPosition@CCSBot@@QEBAAEBVVector@@PEAVCCSPlayer@@W4VisiblePartType@1@@Z")
#pragma comment(linker, "/export:CCSBot_Hide=?Hide@CCSBot@@QEAAXAEBVVector@@M_N@Z")
#pragma comment(linker, "/export:CCSBot_IsAtHidingSpot=?IsAtHidingSpot@CCSBot@@QEBA_NXZ")
#pragma comment(linker, "/export:CCSBot_IsVisiblePlayer=?IsVisible@CCSBot@@QEBA_NPEAVCCSPlayer@@_NPEAE@Z")
#pragma comment(linker, "/export:CCSBot_IsVisiblePos=?IsVisible@CCSBot@@QEBA_NAEBVVector@@_NPEBVCBaseEntity@@@Z")
#pragma comment(linker, "/export:CCSBot_MoveTo=?MoveTo@CCSBot@@QEAAXAEBVVector@@W4RouteType@@@Z")
#pragma comment(linker, "/export:CCSBot_OnAudibleEvent=?OnAudibleEvent@CCSBot@@QEAAXPEAVIGameEvent@@PEAVCBasePlayer@@MW4PriorityType@@_N3PEBVVector@@@Z")
#pragma comment(linker, "/export:CCSBot_PickNewAimSpot=?PickNewAimSpot@CCSBot@@AEAAXXZ")
#pragma comment(linker, "/export:CCSBot_SetLookAt=?SetLookAt@CCSBot@@QEAAXPEBDAEBVVector@@W4PriorityType@@M_NM3@Z")
#pragma comment(linker, "/export:CCSBot_ThrowGrenade=?ThrowGrenade@CCSBot@@QEAAXAEBVVector@@@Z")
#pragma comment(linker, "/export:CCSBot_TryToRetreat=?TryToRetreat@CCSBot@@QEAA_NMM@Z")
#pragma comment(linker, "/export:CCSBot_Update=?Update@CCSBot@@UEAAXXZ")
#pragma comment(linker, "/export:CCSBot_Upkeep=?Upkeep@CCSBot@@UEAAXXZ")
#pragma comment(linker, "/export:CCSBot_Wiggle=?Wiggle@CCSBot@@QEAAXXZ")
#pragma comment(linker, "/export:CCSPlayer_AddAccount=?AddAccount@CCSPlayer@@QEAAXH_NPEBD@Z")
#pragma comment(linker, "/export:CSGameState_OnBombPlanted=?OnBombPlanted@CSGameState@@QEAAXPEAVIGameEvent@@@Z")
#pragma comment(linker, "/export:GrenadeResponse_Apply=??RGrenadeResponse@@QEBA_NPEAVActiveGrenade@@@Z")
#pragma comment(linker, "/export:MoveToState_OnUpdate=?OnUpdate@MoveToState@@UEAAXPEAVCCSBot@@@Z")
#pragma comment(linker, "/export:PickupHostageState_OnEnter=?OnEnter@PickupHostageState@@UEAAXPEAVCCSBot@@@Z")

//--- botmimic.games ----------------------------------------------------------
#pragma comment(linker, "/export:CBaseEntity_SetAbsVelocity=?SetAbsVelocity@CBaseEntity@@QEAAXAEBVVector@@@Z")
#pragma comment(linker, "/export:CBaseEntity_SetLocalOrigin=?SetLocalOrigin@CBaseEntity@@QEAAXAEBVVector@@@Z")

//--- sm-cstrike.games --------------------------------------------------------
// "CheckWinLimit" - CCSGameRules::CheckRestartRound(void) (cs_gamerules.cpp)
#pragma comment(linker, "/export:CheckWinLimit=?CheckRestartRound@CCSGameRules@@QEAAXXZ")
// "GetCCSWeaponData" - GetWeaponInfoFromItem(CEconItemView const *) (cs_weapon_parse.cpp)
#pragma comment(linker, "/export:GetCCSWeaponData=?GetWeaponInfoFromItem@@YAPEBVCCSWeaponData@@PEBVCEconItemView@@@Z")
// "GetItemSchema" - ItemSystem(void) (econ_item_system.cpp)
#pragma comment(linker, "/export:GetItemSchema=?ItemSystem@@YAPEAVCEconItemSystem@@XZ")
// "HandleCommand_Buy_Internal" - CCSPlayer::HandleCommand_Buy_Internal(loadout_positions_t, CEconItemView const **, bool) (cs_player.cpp)
#pragma comment(linker, "/export:HandleCommand_Buy_Internal=?HandleCommand_Buy_Internal@CCSPlayer@@QEAA?AW4BuyResult_e@@W4loadout_positions_t@@PEAPEBVCEconItemView@@_N@Z")
// "RoundRespawn" - CCSPlayer::RoundRespawn(void) (cs_player.cpp)
#pragma comment(linker, "/export:RoundRespawn=?RoundRespawn@CCSPlayer@@QEAAXXZ")
// "SetModelFromClass" - CCSPlayer::SetModelFromClass(void) (cs_player.cpp)
#pragma comment(linker, "/export:SetModelFromClass=?SetModelFromClass@CCSPlayer@@IEAAXXZ")
// "SwitchTeam" - CCSPlayer::SwitchTeam(int) (cs_player.cpp)
#pragma comment(linker, "/export:SwitchTeam=?SwitchTeam@CCSPlayer@@QEAAXH@Z")
// "CSWeaponDropBB" - CCSPlayer::CSWeaponDrop(CBaseCombatWeapon *, bool, bool) (cs_player.cpp)
#pragma comment(linker, "/export:CSWeaponDropBB=?CSWeaponDrop@CCSPlayer@@QEAA_NPEAVCBaseCombatWeapon@@_N1@Z")
// "TerminateRound" - CCSGameRules::TerminateRound(float, int, ...) (cs_gamerules.cpp)
#pragma comment(linker, "/export:TerminateRound=?TerminateRound@CCSGameRules@@QEAAXMHPEAUTerminateRoundDelayedTeamCashAwards_t@1@H@Z")
