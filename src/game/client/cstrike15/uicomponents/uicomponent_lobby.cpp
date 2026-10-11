//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing matchmaking lobby / session state.
// JS global object: LobbyAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_Lobby.md). Methods marked [TODO RE] are placeholders
// pending reverse-engineering of the official implementation.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_lobby.h"
#include "uicomponent_gametypes.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "clientsteamcontext.h"
#include "matchmaking/mm_helpers.h"
#include "cdll_client_int.h"
#include "gametypes/igametypes.h"
#include "game_item_schema.h"
#include "sharedInterface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Lobby )
SF_COMPONENT_API_DEF_END( CUiComponent_Lobby )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Lobby )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Lobby, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Lobby, description )
#include "uicomponent_lobby.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Lobby )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Lobby, Lobby, "Matchmaking lobby and session state." )

#if defined ( PANORAMA_ENABLE )
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_PlayerJoined );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_PlayerRemoved );

// Registered for the JS listeners in chat.js / matchmaking_status.js / party.js /
// popup_accept_match.js. Nothing dispatches them yet (they belong to the missing
// lobby implementation); [TODO RE] parameter lists must match the official build.
// The Play menu's handler takes the session state ("ready" / "updated" / "closed"), so the
// event carries one string parameter.
PANORAMA_COMPONENT_DECLARE_EVENT1( Lobby, MatchmakingSessionUpdate, const char * );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_MatchmakingSessionUpdate );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Lobby_PartyChat );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_PartyChat );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Lobby_PartyLeaderChanged );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_PartyLeaderChanged );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Lobby_PlayerUpdated );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_PlayerUpdated );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Lobby_ReadyUpForMatch );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Lobby_ReadyUpForMatch );
#endif


//////////////////////////////////////////////////////////////////////////
//
// Helpers
//

CUiComponent_Lobby::CUiComponent_Lobby()
{
}

CUiComponent_Lobby::~CUiComponent_Lobby()
{
}

IMatchSession * CUiComponent_Lobby::GetSession() const
{
	return g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
}

//-----------------------------------------------------------------------------
// [CSGO2019] Offline lobby session, driven through the match framework.
//
// Reverse engineered from the official build 730 client_panorama.dll
// (LobbyAPI.StartMatchmaking, sub_10553790):
//
//   * it requires a match session;
//   * for server type "listen" it builds a "StartListenServer" KeyValues
//     (map / gametype / gamemode / skirmishmode / panorama + helper_pSession) and sends it to the
//     session;
//   * CMatchSessionOfflineCustom::Command() (src/matchmaking/mm_session_offline_custom.cpp:115)
//     then calls g_pMatchFramework->GetMatchTitle()->StartServerMap(), which is what actually
//     launches the map WITH the mode (CMatchTitle::StartServerMap, mm_title.cpp:251).
//
// All of that machinery is present in this source, so the offline Play menu is restored by
// using it instead of hand-rolling game_type/game_mode/map (which the client command filter
// mangles and which never reached the server).
//
// A local settings block is kept only as a fallback for the (unlikely) case where the match
// framework is unavailable - the Play menu reads the session back through
// GetSessionSettings().
//-----------------------------------------------------------------------------
static KeyValues *s_pFallbackLobbySettings = NULL;

static KeyValues *Helper_FallbackLobbySettings()
{
	if ( !s_pFallbackLobbySettings )
	{
		s_pFallbackLobbySettings = KeyValues::FromString( "settings",
			" system { network offline host 1 access private } "
			" options { server listen action custommatch } "
			" game { mode casual type classic } " );
	}

	return s_pFallbackLobbySettings;
}

static void Helper_NotifyLobbySessionUpdate( const char *szState )
{
	panorama::UIEngine()->DispatchEvent( PanoramaComponent_Lobby_MatchmakingSessionUpdate::MakeEvent( NULL, szState ) );
}

//-----------------------------------------------------------------------------
// [CSGO2019] The Play menu's player context menu reads the party through
//   LobbyAPI.GetSessionSettings().members.{numPlayers,machineN.playerN.xuid}
// (context_menu_playercard.js, "join" / "kick_from_lobby" / "leave_lobby" entries).
// The offline session has no GC/Steam lobby behind it, so seed the member block with the
// local player. Without it the JS reads `members` as undefined and the whole context menu
// script aborts ("Cannot read property 'numPlayers' of undefined").
//-----------------------------------------------------------------------------
static void Helper_EnsureSessionMembers( KeyValues *pSettings )
{
	if ( !pSettings )
		return;

	// Never overwrite a member list that is already populated (real lobby / echoed session).
	KeyValues *pMembers = pSettings->FindKey( "members" );
	if ( pMembers && pMembers->GetInt( "numPlayers" ) > 0 )
		return;

	if ( !pMembers )
		pMembers = pSettings->FindKey( "members", true );
	if ( !pMembers )
		return;

	char szLocalXuid[ 32 ] = { 0 };
	V_sprintf_safe( szLocalXuid, "%llu", ClientSteamContext().GetLocalPlayerSteamID().ConvertToUint64() );

	pMembers->SetInt( "numPlayers", 1 );
	pMembers->SetInt( "numMachines", 1 );

	KeyValues *pMachine = pMembers->FindKey( "machine0", true );
	pMachine->SetInt( "numPlayers", 1 );
	pMachine->SetString( "player0/xuid", szLocalXuid );
}

static void Helper_RememberLobbySettings( KeyValues *pSettings )
{
	if ( !pSettings || pSettings == s_pFallbackLobbySettings )
		return;
	// The Panorama launch closes its match session. Keep the menu selection,
	// including the UI's official/listen selector, independently of launch settings.
	KeyValues *pCopy = pSettings->MakeCopy();
	if ( s_pFallbackLobbySettings )
		s_pFallbackLobbySettings->deleteThis();
	s_pFallbackLobbySettings = pCopy;
}

static KeyValues *Helper_GetModeSettings( KeyValues *pConfig, KeyValues *pSettings )
{
	if ( !pSettings || !*pSettings->GetString( "game/type" ) || !*pSettings->GetString( "game/mode" ) )
		return NULL;
	KeyValues *pTypes = pConfig ? pConfig->FindKey( "gameTypes" ) : NULL;
	KeyValues *pType = pTypes ? pTypes->FindKey( pSettings->GetString( "game/type" ) ) : NULL;
	KeyValues *pModes = pType ? pType->FindKey( "gameModes" ) : NULL;
	return pModes ? pModes->FindKey( pSettings->GetString( "game/mode" ) ) : NULL;
}

// The Play menu does `settings.game.mapgroupname.split(',')` unconditionally
// (mainmenu_play.js:645). A missing selection uses the first group from the same
// MP/SP list that the UI is displaying; an unknown mode still gets a string.
static void Helper_EnsureMapGroupName( KeyValues *pSettings )
{
	if ( !pSettings )
		return;

	const char *szCurrent = pSettings->GetString( "game/mapgroupname", "" );
	if ( szCurrent && *szCurrent )
		return;

	KeyValues *pConfig = CUiComponent_GameTypes::GetInstance()->GetGameModesKV();
	KeyValues *pMode = Helper_GetModeSettings( pConfig, pSettings );
	const bool bOfficial = !V_stricmp( pSettings->GetString( "options/server" ), "official" );
	KeyValues *pGroups = pMode ? pMode->FindKey( bOfficial ? "mapgroupsMP" : "mapgroupsSP" ) : NULL;
	if ( !pGroups && pMode )
		pGroups = pMode->FindKey( bOfficial ? "mapgroupsSP" : "mapgroupsMP" );

	if ( pGroups && pGroups->GetFirstSubKey() )
		pSettings->SetString( "game/mapgroupname", pGroups->GetFirstSubKey()->GetName() );
	else
		pSettings->SetString( "game/mapgroupname", "" );
}

static void Helper_ApplySkirmishMode( KeyValues *pSettings )
{
	// Official build-730 client_panorama.dll 105527C0: a positive explicit ID
	// wins; otherwise the mg_skirmish_ suffix names the schema definition.
	const CSkirmishModeDefinition *pSkirmish = NULL;
	const int nSkirmish = pSettings->GetInt( "game/skirmishmode" );
	if ( nSkirmish > 0 )
		pSkirmish = GetItemSchema()->GetSkirmishModeDefinition( nSkirmish );
	else if ( const char *szName = StringAfterPrefix( pSettings->GetString( "game/mapgroupname" ), "mg_skirmish_" ) )
	{
		pSkirmish = GetItemSchema()->GetSkirmishModeDefinitionByName( szName );
		if ( pSkirmish )
			pSettings->SetInt( "game/skirmishmode", pSkirmish->GetID() );
	}
	if ( !pSkirmish )
		return;

	const char *szGameType = NULL;
	if ( g_pGameTypes->GetGameTypeFromMode( pSkirmish->GetGameMode(), szGameType ) )
	{
		pSettings->SetString( "game/type", szGameType );
		pSettings->SetString( "game/mode", pSkirmish->GetGameMode() );
	}
}

KeyValues * CUiComponent_Lobby::GetSessionSettingsKV() const
{
	// Prefer the real match session (the Play menu reads it back; the title settings manager
	// fills in game/map from the selected map group while the session is alive).
	IMatchSession *pSession = GetSession();
	KeyValues *pSettings = ( pSession && pSession->GetSessionSettings() ) ? pSession->GetSessionSettings() : Helper_FallbackLobbySettings();
	Helper_EnsureSessionMembers( pSettings );
	Helper_EnsureMapGroupName( pSettings );
	return pSettings;
}


//////////////////////////////////////////////////////////////////////////
//
// Session lifecycle
//

// [CSGO2019] Create the offline session the official Play menu path expects
// ("system/network" "offline" => CMatchSessionOfflineCustom, see mm_framework.cpp:697).
void CUiComponent_Lobby::CreateSession()
{
	if ( !g_pMatchFramework )
	{
		Helper_FallbackLobbySettings();
		return;
	}

	if ( IMatchSession *pSession = GetSession() )
	{
		if ( !V_stricmp( pSession->GetSessionSettings()->GetString( "system/network" ), "offline" ) )
			return;
		Helper_RememberLobbySettings( pSession->GetSessionSettings() );
	}

	KeyValues *pSettings = Helper_FallbackLobbySettings()->MakeCopy();
	pSettings->SetString( "system/network", "offline" );
	pSettings->SetInt( "system/host", 1 );
	Helper_EnsureMapGroupName( pSettings );

	g_pMatchFramework->CreateSession( pSettings );
	pSettings->deleteThis();			// the session keeps its own copy

	Helper_NotifyLobbySessionUpdate( "ready" );
}

KeyValues *CUiComponent_Lobby::BuildOfflineLaunchSettings( int *pCandidateCount )
{
	if ( pCandidateCount )
		*pCandidateCount = 0;
	KeyValues *pSettings = GetSessionSettingsKV();
	KeyValues *pConfig = CUiComponent_GameTypes::GetInstance()->GetGameModesKV();
	KeyValues *pMode = Helper_GetModeSettings( pConfig, pSettings );
	if ( !pMode || !g_pGameTypes )
	{
		Warning( "[lobby] invalid local game type/mode: %s/%s\n", pSettings->GetString( "game/type" ), pSettings->GetString( "game/mode" ) );
		return NULL;
	}

	KeyValues *pLaunch = pSettings->MakeCopy();
	if ( !V_stricmp( pSettings->GetString( "options/server" ), "official" ) )
	{
		// Offline adaptation: official matchmaking also takes the listen path.
		// GameTypes resolves comma lists through their first group. Select that
		// same group explicitly so the skirmish-name lookup receives one name.
		CUtlVector< CUtlString > groups;
		V_SplitString( pSettings->GetString( "game/mapgroupname" ), ",", groups );
		if ( groups.Count() )
			pLaunch->SetString( "game/mapgroupname", groups[0].String() );
	}
	const char *szGroup = pLaunch->GetString( "game/mapgroupname" );
	// Official 10553640 preserves an existing valid map, and only substitutes
	// GetRandomMap when needed. For random_* the official JS supplies game/map;
	// its empty mapgroup produces NULL here, leaving that explicit choice intact.
	if ( *szGroup && !g_pGameTypes->IsValidMapInMapGroup( szGroup, pLaunch->GetString( "game/map" ) ) )
	{
		if ( const char *szMap = g_pGameTypes->GetRandomMap( szGroup ) )
			pLaunch->SetString( "game/map", szMap );
	}
	const char *szMap = pLaunch->GetString( "game/map" );
	if ( !*szMap || !g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", szMap ), "GAME" ) )
	{
		Warning( "[lobby] selected local map is not installed: group=%s map=%s\n", szGroup, szMap );
		pLaunch->deleteThis();
		return NULL;
	}
	const CUtlStringList *pMaps = g_pGameTypes->GetMapGroupMapList( szGroup );
	const int nCandidates = pMaps && pMaps->Count() ? pMaps->Count() : 1;
	if ( pCandidateCount )
		*pCandidateCount = nCandidates;
	Helper_ApplySkirmishMode( pLaunch );

	pLaunch->SetString( "system/network", "offline" );
	pLaunch->SetInt( "system/host", 1 );
	pLaunch->SetString( "system/access", "private" );
	pLaunch->SetString( "options/server", "listen" );
	pLaunch->SetString( "options/action", "custommatch" );
	DevMsg( "[lobby] local selection: source=%s type=%s mode=%s selected=%s candidates=%d group=%s map=%s skirmish=%d\n",
		pSettings->GetString( "options/server" ), pLaunch->GetString( "game/type" ), pLaunch->GetString( "game/mode" ),
		pSettings->GetString( "game/mapgroupname" ), nCandidates, pLaunch->GetString( "game/mapgroupname" ),
		pLaunch->GetString( "game/map" ), pLaunch->GetInt( "game/skirmishmode" ) );
	return pLaunch;
}

//-----------------------------------------------------------------------------
// [CSGO2019] Official listen-server start (see the header comment above).
//
// The official build sends a "StartListenServer" KeyValues to the session;
// CMatchSessionOfflineCustom turns it into g_pMatchFramework->GetMatchTitle()->StartServerMap(),
// which loads the map with the mode (that is what actually sets game_type/game_mode server-side).
//-----------------------------------------------------------------------------
bool CUiComponent_Lobby::StartMatchmaking( const char *szTournament, const char *szMyTeam, const char *szOpponentTeam, const char *szStage )
{
	if ( !g_pMatchFramework )
	{
		Warning( "[lobby] start failed: no match session (match framework unavailable?)\n" );
		return false;
	}
	int nCandidates = 0;
	KeyValues *pSettings = BuildOfflineLaunchSettings( &nCandidates );
	if ( !pSettings )
		return false;
	KeyValues::AutoDelete deleteSettings( pSettings );
	Helper_RememberLobbySettings( GetSessionSettingsKV() );

	// Both Play selectors launch through a fresh OfflineCustom session. Changing
	// network keys on an existing online/running session would not change its class/state.
	g_pMatchFramework->CreateSession( pSettings );
	IMatchSession *pSession = GetSession();
	if ( !pSession )
		return false;

	Msg( "[lobby] starting local listen server: type=%s mode=%s mapgroup=%s map=%s candidates=%d\n",
		 pSettings->GetString( "game/type", "?" ),
		 pSettings->GetString( "game/mode", "?" ),
		 pSettings->GetString( "game/mapgroupname", "?" ),
		 pSettings->GetString( "game/map", "?" ), nCandidates );

	// Official payload (sub_10553790): the command name is what CMatchSessionOfflineCustom
	// reacts to, "panorama" makes it close the session once the map is loading.
	KeyValues *pCommand = new KeyValues( "StartListenServer" );
	pCommand->SetBool( "panorama", true );
	pCommand->SetString( "map", pSettings->GetString( "game/map", "" ) );
	pCommand->SetString( "gametype", pSettings->GetString( "game/type", "" ) );
	pCommand->SetString( "gamemode", pSettings->GetString( "game/mode", "" ) );
	pCommand->SetInt( "skirmishmode", pSettings->GetInt( "game/skirmishmode", 0 ) );

	pSession->Command( pCommand );
	pCommand->deleteThis();
	return true;
}

void CUiComponent_Lobby::CloseSession()
{
	if ( g_pMatchFramework && g_pMatchFramework->GetMatchSession() )
	{
		Helper_RememberLobbySettings( GetSessionSettingsKV() );
		g_pMatchFramework->CloseSession();
	}
}

bool CUiComponent_Lobby::IsSessionActive()
{
	// [CSGO2019] The offline session is created on demand (see CreateSession()), so from the Play
	// menu's point of view a session is always available.
	return true;
}

// [TODO RE] Official implementation checks the matchmaking queue state.
bool CUiComponent_Lobby::BInMatchmakingQueue()
{
	return false;
}

void CUiComponent_Lobby::UpdateSessionSettings( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 1 || !args[ 0 ]->IsObject() )
		return;

	JSObjectAsKeyValues jsSettings;
	V8ParamToPanoramaType( args[ 0 ], &jsSettings );

	KeyValues *pPackage = jsSettings;
	if ( !pPackage )
		return;
	// The official JS sends an update/delete package. Retain its typed values.
	KeyValues *pUpdate = pPackage->FindKey( "update", true );
	KeyValues *pGameUpdate = pUpdate->FindKey( "game" );
	if ( pGameUpdate )
	{
		KeyValues *pPrevious = GetSessionSettingsKV();
		const bool bModeChanged =
			( pGameUpdate->FindKey( "mode" ) && V_stricmp( pGameUpdate->GetString( "mode" ), pPrevious->GetString( "game/mode" ) ) ) ||
			( pGameUpdate->FindKey( "type" ) && V_stricmp( pGameUpdate->GetString( "type" ), pPrevious->GetString( "game/type" ) ) );
		const bool bGroupChanged = pGameUpdate->FindKey( "mapgroupname" ) &&
			V_stricmp( pGameUpdate->GetString( "mapgroupname" ), pPrevious->GetString( "game/mapgroupname" ) );
		if ( ( bModeChanged || bGroupChanged ) && !pGameUpdate->FindKey( "map" ) )
			pPackage->SetString( "delete/game/map", "" );
		if ( ( bModeChanged || bGroupChanged ) && !pGameUpdate->FindKey( "skirmishmode" ) )
			pPackage->SetString( "delete/game/skirmishmode", "" );
	}
	pUpdate->SetString( "system/network", "offline" );
	pUpdate->SetInt( "system/host", 1 );

	// CreateSession dispatches ready, which re-enters PlayMenu.Init. Seed the
	// requested selection first so that callback cannot initialize from old defaults.
	if ( !GetSession() )
		Helper_FallbackLobbySettings()->MergeFrom( pPackage );
	CreateSession();

	// Official build-730 client_panorama.dll 10553C00 forwards the complete
	// update to the session, including system keys, deletions and typed values.
	if ( IMatchSession *pSession = GetSession() )
		pSession->UpdateSessionSettings( pPackage );
	else
		Helper_FallbackLobbySettings()->MergeFrom( pPackage );
	KeyValues *pSettings = GetSessionSettingsKV();
	Helper_EnsureMapGroupName( pSettings );
	Helper_RememberLobbySettings( pSettings );

	DevMsg( "[lobby] session update: server=%s mode=%s type=%s maps=%s\n",
			pSettings->GetString( "options/server", "?" ),
			pSettings->GetString( "game/mode", "?" ),
			pSettings->GetString( "game/type", "?" ),
			pSettings->GetString( "game/mapgroupname", "?" ) );

	Helper_NotifyLobbySessionUpdate( "updated" );
}

bool CUiComponent_Lobby::BIsHost()
{
	// Official 10553B20: single-slot sessions are local; otherwise compare the
	// system owner with the local player rather than trusting system/host.
	if ( IMatchSession *pSession = GetSession() )
	{
		KeyValues *pSessionSettings = pSession->GetSessionSettings();
		KeyValues *pMembers = pSessionSettings ? pSessionSettings->FindKey( "members" ) : NULL;
		if ( pMembers && pMembers->GetInt( "numSlots", 1 ) == 1 )
			return true;
		if ( KeyValues *pSystemData = pSession->GetSessionSystemData() )
		{
			const uint64 xuid = ClientSteamContext().GetLocalPlayerSteamID().ConvertToUint64();
			return xuid && pSystemData->GetUint64( "xuidHost" ) == xuid;
		}
	}
	// Preserve ownership of this build's offline Play-menu session/fallback.
	KeyValues *pSettings = GetSessionSettingsKV();
	if ( !pSettings )
		return false;

	return pSettings->GetBool( "system/host", false );
}

void CUiComponent_Lobby::GetSessionSettings( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	KeyValues *pSettings = GetSessionSettingsKV();
	v8::Local< v8::Object > pObject = pSettings ? JSObjectFromKeyValues( pIsolate, pSettings ) : v8::Object::New( pIsolate );

	// JS contract: GetSessionSettings().game.<field> must always be reachable.
	v8::Local< v8::String > pGameKey = v8::String::NewFromUtf8( pIsolate, "game" );
	if ( pObject->Get( pGameKey )->IsUndefined() )
	{
		pObject->Set( pGameKey, v8::Object::New( pIsolate ) );
	}

	args.GetReturnValue().Set( pObject );
}

//////////////////////////////////////////////////////////////////////////
//
// Maps
//

void CUiComponent_Lobby::LaunchTrainingMap()
{
	// Official 10553CB0 -> 103C6970, settings string at 10B0C850.
	if ( !g_pMatchFramework )
		return;
	KeyValues *pSettings = KeyValues::FromString( "settings",
		"system { network offline } "
		"game { type training mode training mapgroupname mg_training1 } "
		"options { action create } contexts {} properties {}" );
	g_pMatchFramework->CreateSession( pSettings );
	pSettings->deleteThis();
	if ( IMatchSession *pSession = GetSession() )
	{
		KeyValues *pCommand = new KeyValues( "Start" );
		pCommand->SetBool( "panorama", true );
		pSession->Command( pCommand );
		pCommand->deleteThis();
	}
}

void CUiComponent_Lobby::LaunchWarmupMap()
{
	// Official 10553CC0 permits only a single map-name token.
	static ConVarRef warmupMap( "ui_playsettings_warmup_map_name" );
	if ( !warmupMap.IsValid() || !engine )
		return;
	const char *pszMap = warmupMap.GetString();
	const int nLength = V_strlen( pszMap );
	if ( !nLength || nLength > 128 )
		return;
	for ( int i = 0; i < nLength; ++i )
	{
		const unsigned char ch = ( unsigned char )pszMap[ i ];
		if ( !V_isalnum( ch ) && ch != '-' && ch != '_' && ch != '~' )
			return;
	}
	char szCommand[ 192 ];
	V_snprintf( szCommand, sizeof( szCommand ), "map %s dontmodifylocalsession deathmatch", pszMap );
	engine->ClientCmd_Unrestricted( szCommand );
}

// [TODO RE]
uint32 CUiComponent_Lobby::GetMapWaitTimeInSeconds( const char *szGameMode, const char *szMapGroup )
{
	return 0;
}

// [TODO RE]
uint32 CUiComponent_Lobby::GetPlayersInQueueForMap( const char *szGameMode, const char *szMapGroup )
{
	return 0;
}

//////////////////////////////////////////////////////////////////////////
//
// Party / players
//

// [TODO RE]
bool CUiComponent_Lobby::IsPartyMember( uint64 xuidSteamID )
{
	return SessionMembersFindPlayer( GetSessionSettingsKV(), xuidSteamID ) != NULL;
}

void CUiComponent_Lobby::KickPlayer( const char *szSteamID )
{
	// Official 10553EF0: the host forwards a Kick command to its session.
	IMatchSession *pSession = GetSession();
	if ( !pSession || !BIsHost() || !szSteamID || !*szSteamID )
		return;
	KeyValues *pCommand = new KeyValues( "Kick", "xuid", szSteamID );
	pSession->Command( pCommand );
	pCommand->deleteThis();
}

// [TODO RE]
bool CUiComponent_Lobby::SetLocalPlayerReady( const char *szReason )
{
	return false;
}

// [TODO RE]
void CUiComponent_Lobby::StopMatchmaking()
{
	IMatchSession *pSession = GetSession();
	if ( !pSession )
		return;

	KeyValues *pCommand = new KeyValues( "MatchmakingCommand" );
	pCommand->SetString( "command", "stop" );
	pSession->Command( pCommand );
	pCommand->deleteThis();
}

// [TODO RE]
uint32 CUiComponent_Lobby::GetTimeSpentMatchmaking()
{
	return 0;
}

// [TODO RE]
void CUiComponent_Lobby::GetMatchmakingStatistics( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );
	args.GetReturnValue().Set( v8::Object::New( pIsolate ) );
}

const char *CUiComponent_Lobby::GetMatchmakingStatusString()
{
	return "";
}

// [TODO RE]
uint32 CUiComponent_Lobby::GetReadyTimeRemainingSeconds()
{
	return 0;
}

uint64 CUiComponent_Lobby::GetHostSteamID()
{
	// Official 10554260 uses the session's owner, not its first listed member.
	if ( IMatchSession *pSession = GetSession() )
	{
		if ( KeyValues *pSystemData = pSession->GetSessionSystemData() )
			return pSystemData->GetUint64( "xuidHost" );
	}
	// Offline sessions have no system data; retain the local Play-menu owner.
	KeyValues *pSettings = GetSessionSettingsKV();
	if ( !pSettings )
		return 0;

	KeyValues *pMembers = pSettings->FindKey( "Members" );
	if ( !pMembers )
		return 0;

	KeyValues *pMachine = pMembers->FindKey( "machine0" );
	if ( !pMachine )
		return 0;

	KeyValues *pPlayer = pMachine->FindKey( "player0" );
	return pPlayer ? pPlayer->GetUint64( "xuid" ) : 0;
}

void CUiComponent_Lobby::ChangeTeammateColor()
{
	// Official 105542D0 cycles cl_color and refreshes the local party member.
	static ConVarRef color( "cl_color" );
	if ( !color.IsValid() )
		return;
	const int nColor = ( color.GetInt() + 1 ) % 5;
	color.SetValue( nColor );
	IMatchSession *pSession = GetSession();
	if ( !pSession )
		return;
	const uint64 xuid = ClientSteamContext().GetLocalPlayerSteamID().ConvertToUint64();
	KeyValues *pPlayer = SessionMembersFindPlayer( GetSessionSettingsKV(), xuid );
	if ( !pPlayer )
		return;
	if ( pSession->GetSessionSystemData() )
	{
		// Official PartyList refresh (10599920) uses this existing session
		// command. Only update the color; other persona fields retain their data.
		KeyValues *pCommand = new KeyValues( "Game::SetPlayerRanking" );
		pCommand->SetString( "run", "host" );
		pCommand->SetUint64( "xuid", xuid );
		pCommand->SetInt( "game/teamcolor", nColor );
		pSession->Command( pCommand );
		pCommand->deleteThis();
	}
	else
	{
		// The offline session has no system block for the ranking command.
		pPlayer->SetInt( "game/teamcolor", nColor );
		Helper_NotifyLobbySessionUpdate( "updated" );
	}
}
