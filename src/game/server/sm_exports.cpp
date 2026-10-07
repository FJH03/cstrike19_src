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
