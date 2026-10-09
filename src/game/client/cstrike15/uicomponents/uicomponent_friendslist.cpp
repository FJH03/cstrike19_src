//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the Steam friends list.
// JS global object: FriendsListAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_FriendsList.md). Methods marked [TODO RE] are
// placeholders pending reverse-engineering of the official implementation.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_friendslist.h"
#include "uicomponent_mypersona.h"
#include "c_cs_playerresource.h"
#include "bannedwords.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/iplayermanager.h"
#include "matchmaking/iplayer.h"

#include "clientsteamcontext.h"
#include "localpersona.h"

#include "steam/steam_api.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_FriendsList )
SF_COMPONENT_API_DEF_END( CUiComponent_FriendsList )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_FriendsList )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_FriendsList, argNames, description )
#include "uicomponent_friendslist.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_FriendsList )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_FriendsList, FriendsList, "Steam friends list access." )


//////////////////////////////////////////////////////////////////////////
//
// Helpers
//

static XUID XuidFromString( const char *szXuid )
{
	return ( szXuid && *szXuid ) ? ( XUID )V_atoui64( szXuid ) : 0;
}

CUiComponent_FriendsList::CUiComponent_FriendsList()
{
}

CUiComponent_FriendsList::~CUiComponent_FriendsList()
{
}


//////////////////////////////////////////////////////////////////////////
//
// Player name lookup (also used by csgo_chat.cpp)
//

const char *CUiComponent_FriendsList::GetPlayerNameInternal( XUID xuid )
{
	const char *szName = NULL;

	// [CSGO2019] The main menu playercard reads the local name through FriendsListAPI
	// (friendslist.js -> FriendsListAPI.GetFriendName(localXuid)), so the offline persona
	// has to win over both the in-game player resource entry and the Steam emulator.
	// Note: the local xuid comes from the engine userinfo (slot 1), not ClientSteamContext -
	// that one still holds a zero/invalid id while the main menu is being built.
	// The engine's userinfo table still carries the emulator's "Player" for the local slot
	// until a map is joined, so xuid comparison alone is not enough: the caller may be the
	// main menu playercard with MyPersonaAPI's xuid. Match on xuid first, then on the name the
	// engine reports for our own slot.
	player_info_t localInfo;
	const bool bHaveLocalInfo = engine->GetPlayerInfo( 1, &localInfo );
	const uint64 nLocalXuid = bHaveLocalInfo ? localInfo.xuid : 0;
	const bool bQueriedLocal = xuid && ( xuid == nLocalXuid ||
										 xuid == ClientSteamContext().GetLocalPlayerSteamID().ConvertToUint64() );
	ConVarRef varLocalName( "name" );
	const char *szLocalNameCvar = varLocalName.IsValid() ? varLocalName.GetString() : "";
	const bool bQueriedOwnUserInfoName = bHaveLocalInfo && localInfo.name[ 0 ] &&
										 ( !Q_stricmp( szName ? szName : "", localInfo.name ) ||
										   !Q_stricmp( szLocalNameCvar, localInfo.name ) );

	if ( bQueriedLocal || bQueriedOwnUserInfoName )
	{
		const char *szLocalName = LocalPersona_GetName();
		if ( szLocalName[ 0 ] )
			szName = szLocalName;
	}

	if ( !szName && engine->IsConnected() && g_PR )
	{
		for ( int iPlayer = 1; iPlayer <= MAX_PLAYERS; ++iPlayer )
		{
			if ( !g_PR->IsConnected( iPlayer ) || g_PR->GetXuid( iPlayer ) != xuid )
				continue;

			szName = g_PR->IsFakePlayer( iPlayer ) ? "BOT" : g_PR->GetPlayerName( iPlayer );
			break;
		}
	}

	if ( !szName && g_pMatchFramework && g_pMatchFramework->GetMatchSystem() )
	{
		IPlayerManager *pPlayerManager = g_pMatchFramework->GetMatchSystem()->GetPlayerManager();
		if ( pPlayerManager )
		{
			IPlayerFriend *pFriend = pPlayerManager->GetFriendByXUID( xuid );
			if ( pFriend )
				szName = pFriend->GetName();
		}
	}

	if ( !szName && steamapicontext && steamapicontext->SteamFriends() )
	{
		if ( !steamapicontext->SteamFriends()->RequestUserInformation( xuid, true ) )
			szName = steamapicontext->SteamFriends()->GetFriendPersonaName( xuid );
	}

	return g_BannedWords.CensorExternalString( xuid, szName ? szName : "" );
}

const char *CUiComponent_FriendsList::GetFriendName( const char *szXuid )
{
	return GetPlayerNameInternal( XuidFromString( szXuid ) );
}


//////////////////////////////////////////////////////////////////////////
//
// Remaining JS API -- placeholders until reverse-engineered
//

const char *CUiComponent_FriendsList::GetXuidFromFriendCode( const char *szCode )		{ return ""; }

//-----------------------------------------------------------------------------
// [CSGO2019] Steam-backed friends list (friendslist.js / friendtile.js expect these):
//   GetFriendStatusBucket -> "PlayingCSGO" / "Online" / "Offline"   (friendtile.js:32)
//   GetFriendRelationship -> "friend" for actual Steam friends      (friendtile.js:33,39)
//   GetFriendStatus       -> rich presence text, else a loc token   (friendtile.js:75 + $.Localize)
//-----------------------------------------------------------------------------
static bool Helper_IsFriendPlayingCSGO( CSteamID steamID, FriendGameInfo_t *pGameInfo = NULL )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() || !steamID.IsValid() )
		return false;

	FriendGameInfo_t info;
	if ( !steamapicontext->SteamFriends()->GetFriendGamePlayed( steamID, &info ) )
		return false;

	if ( pGameInfo )
		*pGameInfo = info;

	return info.m_gameID.AppID() == 730;		// CS:GO
}

const char *CUiComponent_FriendsList::GetFriendStatusBucket( const char *szXuid )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return "Offline";

	CSteamID steamID( XuidFromString( szXuid ) );
	if ( !steamID.IsValid() )
		return "Offline";

	if ( Helper_IsFriendPlayingCSGO( steamID ) )
		return "PlayingCSGO";

	return ( steamapicontext->SteamFriends()->GetFriendPersonaState( steamID ) == k_EPersonaStateOffline ) ? "Offline" : "Online";
}

const char *CUiComponent_FriendsList::GetFriendRelationship( const char *szXuid )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return "none";

	CSteamID steamID( XuidFromString( szXuid ) );
	if ( !steamID.IsValid() )
		return "none";

	switch ( steamapicontext->SteamFriends()->GetFriendRelationship( steamID ) )
	{
	case k_EFriendRelationshipFriend:				return "friend";
	case k_EFriendRelationshipRequestRecipient:		return "requestrecipient";
	case k_EFriendRelationshipRequestInitiator:		return "requestinitiator";
	case k_EFriendRelationshipIgnored:				return "ignored";
	case k_EFriendRelationshipIgnoredFriend:		return "ignoredfriend";
	case k_EFriendRelationshipSuggested:			return "suggested";
	default:										return "none";
	}
}

const char *CUiComponent_FriendsList::GetFriendStatus( const char *szXuid )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return "";

	CSteamID steamID( XuidFromString( szXuid ) );
	if ( !steamID.IsValid() )
		return "";

	// CS:GO players publish a rich presence "status" string; that is what the official list
	// shows ("Playing CS:GO - Competitive - de_dust2" style).
	const char *szRichPresence = steamapicontext->SteamFriends()->GetFriendRichPresence( steamID, "status" );
	if ( szRichPresence && *szRichPresence )
		return szRichPresence;

	if ( Helper_IsFriendPlayingCSGO( steamID ) )
		return "#FriendsList_Ingame_Label";

	return ( steamapicontext->SteamFriends()->GetFriendPersonaState( steamID ) == k_EPersonaStateOffline )
			   ? "#FriendsList_Offline_Label"
			   : "#FriendsList_Online_Label";
}

bool CUiComponent_FriendsList::IsFriendPlayingCSGO( const char *szXuid )					{ return Helper_IsFriendPlayingCSGO( CSteamID( XuidFromString( szXuid ) ) ); }
bool CUiComponent_FriendsList::IsFriendJoinable( const char *szXuid )					{ return false; }
bool CUiComponent_FriendsList::IsFriendWatchable( const char *szXuid )					{ return false; }
bool CUiComponent_FriendsList::IsFriendInvited( const char *szXuid )						{ return false; }
bool CUiComponent_FriendsList::GetFriendIsVacBanned( const char *szXuid )				{ return false; }
int CUiComponent_FriendsList::GetFriendCompetitiveRank( const char *szXuid, const char *szArg1 )	{ return 0; }
int CUiComponent_FriendsList::GetFriendCompetitiveWins( const char *szXuid, const char *szArg1 )	{ return 0; }
const char *CUiComponent_FriendsList::GetFriendCompetitiveRankType( const char *szXuid )			{ return ""; }
int CUiComponent_FriendsList::GetFriendCommendations( const char *szXuid, const char *szType )		{ return 0; }
int CUiComponent_FriendsList::GetFriendMedalRankByType( const char *szXuid, const char *szType )		{ return 0; }
// [CSGO2019] Route-A: player levels / XP live in the GC (CCSPlayerProfile), which this build has
// no client for (AGENTS 6.14). playercard.js hides the whole XP block when the level is 0
// (`if ( !_m_currentLvl ) elRank.AddClass('hidden')`), so report the first level for the local
// player and keep 0 XP - that renders the card the same way the official client does for a
// fresh account. Swap in real values once a GC client exists.
int CUiComponent_FriendsList::GetFriendLevel( const char *szXuid )
{
	// Only claim a level for the local player; other players' profiles need the GC.
	if ( szXuid && !V_stricmp( szXuid, CUiComponent_MyPersona::GetInstance()->GetXuid() ) )
		return 1;

	return 0;
}

int CUiComponent_FriendsList::GetFriendXp( const char *szXuid )							{ return 0; }
int CUiComponent_FriendsList::GetFriendClanId( const char *szXuid )						{ return 0; }
const char *CUiComponent_FriendsList::GetFriendClanTag( const char *szXuid )				{ return ""; }
const char *CUiComponent_FriendsList::GetFriendClanName( const char *szXuid )			{ return ""; }
void CUiComponent_FriendsList::ActionInviteFriend( const char *szXuid, const char *szAdditionalFlag )	{}
void CUiComponent_FriendsList::ActionShowCSGOProfile( const char *szXuid, const char *szPanel )			{}
void CUiComponent_FriendsList::ActionJoinFriendSession( const char *szXuid )								{}
void CUiComponent_FriendsList::ActionWatchFriendSession( const char *szXuid )							{}
int CUiComponent_FriendsList::GetFriendDisplayItemDefCount( const char *szXuid )						{ return 0; }
uint16 CUiComponent_FriendsList::GetFriendDisplayItemDefByIndex( const char *szXuid, int idx )			{ return 0; }
uint16 CUiComponent_FriendsList::GetFriendDisplayItemDefFeatured( const char *szXuid )					{ return 0; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamName( const char *szXuid )					{ return ""; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamTag( const char *szXuid )						{ return ""; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamFlag( const char *szXuid )					{ return ""; }
void CUiComponent_FriendsList::RequestFriendProfileUpdateFromScript( const char *szXuid )				{}
int CUiComponent_FriendsList::GetFriendRequestsCount()									{ return 0; }
const char *CUiComponent_FriendsList::GetFriendRequestsXuidByIdx( int idx )				{ return ""; }
int CUiComponent_FriendsList::GetFriendRequestsNotificationNumber()						{ return 0; }
void CUiComponent_FriendsList::ToggleMute( const char *szXuid )							{}
bool CUiComponent_FriendsList::IsSelectedPlayerMuted( const char *szXuid )				{ return false; }
bool CUiComponent_FriendsList::IsLocalPlayerPlayingMatch()								{ return engine->IsConnected(); }
int CUiComponent_FriendsList::GetPlayerCount( const char *szTeam )						{ return 0; }
bool CUiComponent_FriendsList::IsGameInWarmup()											{ return false; }
bool CUiComponent_FriendsList::IsGamePaused()											{ return false; }
// The list itself: friendslist.js enumerates GetCount()/GetXuidByIndex() and builds a friendtile
// per entry, so these two have to come from Steam (they used to be hard-coded 0 / "").
int CUiComponent_FriendsList::GetCount()
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return 0;

	return steamapicontext->SteamFriends()->GetFriendCount( k_EFriendFlagImmediate );
}

const char *CUiComponent_FriendsList::GetXuidByIndex( int idx )
{
	static char s_szXuid[ 32 ];

	if ( !steamapicontext || !steamapicontext->SteamFriends() || idx < 0 )
		return "";

	CSteamID steamID = steamapicontext->SteamFriends()->GetFriendByIndex( idx, k_EFriendFlagImmediate );
	if ( !steamID.IsValid() )
		return "";

	V_sprintf_safe( s_szXuid, "%llu", steamID.ConvertToUint64() );
	return s_szXuid;
}
