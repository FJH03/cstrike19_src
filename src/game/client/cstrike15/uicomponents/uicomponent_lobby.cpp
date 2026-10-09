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
#include "panorama/csgo_panorama_script_bindings.h"
#include "clientsteamcontext.h"
#include "matchmaking/mm_helpers.h"
#include "cdll_client_int.h"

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

static void Helper_CopyKeyValues( KeyValues *pDst, KeyValues *pSrc )
{
	if ( !pDst || !pSrc )
		return;

	for ( KeyValues *pEntry = pSrc->GetFirstSubKey(); pEntry; pEntry = pEntry->GetNextKey() )
	{
		if ( pEntry->GetDataType() == KeyValues::TYPE_NONE )
			Helper_CopyKeyValues( pDst->FindKey( pEntry->GetName(), true ), pEntry );
		else
			pDst->SetString( pEntry->GetName(), pEntry->GetString() );
	}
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

static KeyValues *Helper_LoadGameModesKV()
{
	KeyValues *pKV = new KeyValues( "gamemodes" );
	if ( pKV->LoadFromFile( g_pFullFileSystem, "gamemodes.txt" ) )
		return pKV;

	pKV->deleteThis();
	return NULL;
}

// The Play menu does `settings.game.mapgroupname.split(',')` unconditionally
// (mainmenu_play.js:645), so the session must always expose at least one map group - default to
// the first group of the current mode's offline ("SP") map group list.
static void Helper_EnsureMapGroupName( KeyValues *pSettings )
{
	if ( !pSettings )
		return;

	const char *szCurrent = pSettings->GetString( "game/mapgroupname", "" );
	if ( szCurrent && *szCurrent )
		return;

	KeyValues *pGameModes = Helper_LoadGameModesKV();
	if ( !pGameModes )
		return;

	KeyValues *pGameTypes = pGameModes->FindKey( "gameTypes" );
	const char *szType = pSettings->GetString( "game/type", "" );

	KeyValues *pGameType = NULL;
	if ( pGameTypes )
	{
		if ( szType && *szType )
			pGameType = pGameTypes->FindKey( szType );
		else
			pGameType = pGameTypes->GetFirstSubKey();
	}

	KeyValues *pModes = pGameType ? pGameType->FindKey( "gameModes" ) : NULL;
	KeyValues *pMode = pModes ? pModes->FindKey( pSettings->GetString( "game/mode", "casual" ) ) : NULL;

	KeyValues *pGroups = pMode ? pMode->FindKey( "mapgroupsSP" ) : NULL;
	if ( !pGroups )
		pGroups = pGameModes->FindKey( "mapgroups" );

	if ( pGroups && pGroups->GetFirstSubKey() )
		pSettings->SetString( "game/mapgroupname", pGroups->GetFirstSubKey()->GetName() );

	pGameModes->deleteThis();
}

// Same job as CMatchTitleGameSettingsMgr::SetBspnameFromMapgroup() (mm_title_gamesettingsmgr.cpp:987):
// turn the selected map group into a concrete map. Uses the group's own map list and picks one at
// random, like the official implementation does.
static bool Helper_ResolveMapFromMapGroup( const char *szMapGroupList, char *pOut, int nOutLen )
{
	if ( !szMapGroupList || !*szMapGroupList || !pOut || nOutLen <= 0 )
		return false;

	// The Play menu may hand over several groups ("a,b"); take the first one.
	char szMapGroup[ 128 ] = { 0 };
	const char *szComma = strchr( szMapGroupList, ',' );
	const int nLen = szComma ? ( int )( szComma - szMapGroupList ) : ( int )V_strlen( szMapGroupList );
	V_strncpy( szMapGroup, szMapGroupList, Min( nLen + 1, ( int )sizeof( szMapGroup ) ) );

	KeyValues *pGameModes = Helper_LoadGameModesKV();
	if ( !pGameModes )
		return false;

	bool bResolved = false;
	KeyValues *pMapGroups = pGameModes->FindKey( "mapgroups" );
	KeyValues *pGroup = pMapGroups ? pMapGroups->FindKey( szMapGroup ) : NULL;
	KeyValues *pMaps = pGroup ? pGroup->FindKey( "maps" ) : NULL;
	if ( pMaps )
	{
		int nMapCount = 0;
		for ( KeyValues *pMap = pMaps->GetFirstSubKey(); pMap; pMap = pMap->GetNextKey() )
			++nMapCount;

		if ( nMapCount > 0 )
		{
			int nPick = RandomInt( 0, nMapCount - 1 );
			for ( KeyValues *pMap = pMaps->GetFirstSubKey(); pMap; pMap = pMap->GetNextKey() )
			{
				if ( nPick-- == 0 )
				{
					V_strncpy( pOut, pMap->GetName(), nOutLen );
					bResolved = true;
					break;
				}
			}
		}
	}

	pGameModes->deleteThis();
	return bResolved;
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

	if ( g_pMatchFramework->GetMatchSession() )
		return;

	KeyValues *pSettings = new KeyValues( "settings" );
	pSettings->SetString( "system/network", "offline" );
	pSettings->SetInt( "system/host", 1 );
	pSettings->SetString( "system/access", "private" );
	pSettings->SetString( "options/server", "listen" );
	pSettings->SetString( "options/action", "custommatch" );
	pSettings->SetString( "game/mode", "casual" );
	pSettings->SetString( "game/type", "classic" );

	// Carry over anything the Play menu already pushed into the fallback block (it may have
	// updated the mode/map group before the session existed).
	if ( KeyValues *pFallback = Helper_FallbackLobbySettings() )
	{
		Helper_CopyKeyValues( pSettings->FindKey( "game", true ), pFallback->FindKey( "game" ) );
		Helper_CopyKeyValues( pSettings->FindKey( "options", true ), pFallback->FindKey( "options" ) );
	}
	Helper_EnsureMapGroupName( pSettings );

	g_pMatchFramework->CreateSession( pSettings );
	pSettings->deleteThis();			// the session keeps its own copy

	Helper_NotifyLobbySessionUpdate( "ready" );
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
	if ( !GetSession() )
		CreateSession();

	IMatchSession *pSession = GetSession();
	if ( !pSession )
	{
		Warning( "[lobby] start failed: no match session (match framework unavailable?)\n" );
		return false;
	}

	KeyValues *pSettings = pSession->GetSessionSettings();
	if ( !pSettings )
		return false;

	Helper_EnsureMapGroupName( pSettings );

	// CMatchTitle::StartServerMap() requires a concrete "game/map". Always re-resolve it from the
	// *currently selected* map group: the session was created with the default group, so its
	// "game/map" may still point at a map that belonged to that earlier group.
	char szResolvedMap[ 128 ] = { 0 };
	if ( Helper_ResolveMapFromMapGroup( pSettings->GetString( "game/mapgroupname", "" ), szResolvedMap, sizeof( szResolvedMap ) ) )
		pSettings->SetString( "game/map", szResolvedMap );

	Msg( "[lobby] starting listen server: type=%s mode=%s mapgroup=%s map=%s\n",
		 pSettings->GetString( "game/type", "?" ),
		 pSettings->GetString( "game/mode", "?" ),
		 pSettings->GetString( "game/mapgroupname", "?" ),
		 pSettings->GetString( "game/map", "?" ) );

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

	// [CSGO2019] The Play menu sends { update { Options { ... } Game { ... } } }. Merge the
	// contents straight into the session settings (KeyValues is case insensitive, so "Game"
	// lands in the session's "game" node) and tell the menu - that is what makes it rebuild the
	// mode/map list.
	KeyValues *pUpdate = jsSettings;
	if ( !pUpdate )
		return;

	if ( KeyValues *pNested = pUpdate->FindKey( "update" ) )
		pUpdate = pNested;

	// Make sure the session exists first: the Play menu updates the lobby before the user ever
	// starts a map, and a session created later would silently drop those settings.
	if ( !GetSession() )
		CreateSession();

	KeyValues *pSettings = GetSessionSettingsKV();
	if ( !pSettings )
		return;

	Helper_CopyKeyValues( pSettings->FindKey( "options", true ), pUpdate->FindKey( "Options" ) );
	Helper_CopyKeyValues( pSettings->FindKey( "game", true ), pUpdate->FindKey( "Game" ) );
	Helper_EnsureMapGroupName( pSettings );

	DevMsg( "[lobby] session update: server=%s mode=%s type=%s maps=%s\n",
			pSettings->GetString( "options/server", "?" ),
			pSettings->GetString( "game/mode", "?" ),
			pSettings->GetString( "game/type", "?" ),
			pSettings->GetString( "game/mapgroupname", "?" ) );

	Helper_NotifyLobbySessionUpdate( "updated" );
}

// [TODO RE] Official implementation asks the session who owns it.
bool CUiComponent_Lobby::BIsHost()
{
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

// [TODO RE]
void CUiComponent_Lobby::LaunchTrainingMap()
{
}

// [TODO RE]
void CUiComponent_Lobby::LaunchWarmupMap()
{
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

// [TODO RE]
void CUiComponent_Lobby::KickPlayer( const char *szSteamID )
{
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

// [TODO RE] Official implementation reads the lobby owner from the session.
uint64 CUiComponent_Lobby::GetHostSteamID()
{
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

// [TODO RE]
void CUiComponent_Lobby::ChangeTeammateColor()
{
}
