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
#include "uicomponent_lobby.h"
#include "cstrike15/gameui/gameui_interface.h"
#include "c_cs_playerresource.h"
#include "cs_gamerules.h"
#include "voice_status.h"
#include "bannedwords.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/iplayermanager.h"
#include "matchmaking/iplayer.h"
#include "matchmaking/mm_helpers.h"

#include "clientsteamcontext.h"
#include "localpersona.h"
#include "cstrike15/player_avatar_identity.h"
#include "cstrike15_item_inventory.h"

#include "steam/steam_api.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

DECLARE_PANORAMA_EVENT0( PanoramaComponent_FriendsList_RebuildFriendsList );
DEFINE_PANORAMA_EVENT( PanoramaComponent_FriendsList_RebuildFriendsList );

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

static XUID IndividualXuidFromString( const char *szXuid )
{
	CSteamID steamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) );
	return steamID.IsValid() && steamID.BIndividualAccount() ? steamID.ConvertToUint64() : 0;
}

static IPlayerManager *GetFriendsPlayerManager()
{
	return g_pMatchFramework && g_pMatchFramework->GetMatchSystem() ?
		g_pMatchFramework->GetMatchSystem()->GetPlayerManager() : NULL;
}

static IPlayerFriend *FindPlayerFriend( const char *szXuid )
{
	XUID xuid = IndividualXuidFromString( szXuid );
	IPlayerManager *pManager = GetFriendsPlayerManager();
	return xuid && pManager ? pManager->GetFriendByXUID( xuid ) : NULL;
}

// Official build 730: sub_104F8550 orders requests, current-title players,
// other titles, offline players, then outgoing requests; names break ties.
static int __cdecl CompareFriends( IPlayerFriend * const *pLeft, IPlayerFriend * const *pRight )
{
	uint64 nLeftTitle = ( *pLeft )->GetTitleID();
	uint64 nRightTitle = ( *pRight )->GetTitleID();
	uint64 nOwnTitle = g_pMatchFramework->GetMatchTitle()->GetTitleID();
	if ( nLeftTitle != nRightTitle )
	{
		if ( nLeftTitle == uint64( -3 ) ) return -1;
		if ( nRightTitle == uint64( -3 ) ) return 1;
		if ( nLeftTitle == nOwnTitle ) return -1;
		if ( nRightTitle == nOwnTitle || nLeftTitle == uint64( -2 ) ) return 1;
		if ( nRightTitle == uint64( -2 ) ) return -1;
		if ( nLeftTitle == uint64( -1 ) ) return 1;
		if ( nRightTitle == uint64( -1 ) ) return -1;
	}
	return V_stricmp( ( *pLeft )->GetName(), ( *pRight )->GetName() );
}

CUiComponent_FriendsList::CUiComponent_FriendsList() :
	m_nRequestNotifications( 0 ),
	m_bFriendsListInitialized( false ),
	m_bSubscribed( false ),
	m_xuidPendingJoin( 0 )
{
	EnsureFriendsListInitialized( false );
}

CUiComponent_FriendsList::~CUiComponent_FriendsList()
{
	if ( m_bSubscribed && g_pMatchFramework && g_pMatchFramework->GetEventsSubscription() )
		g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );
}

void CUiComponent_FriendsList::EnsureFriendsListInitialized( bool bBroadcast )
{
	if ( !g_pMatchFramework )
		return;
	if ( !m_bSubscribed && g_pMatchFramework->GetEventsSubscription() )
	{
		g_pMatchFramework->GetEventsSubscription()->Subscribe( this );
		m_bSubscribed = true;
	}
	if ( !m_bFriendsListInitialized )
		RebuildFriendsList( bBroadcast );
}

// Official build 730: sub_104F8610. The player manager marks incoming requests
// with title -3 and outgoing requests with -2 (playermanager.cpp).
void CUiComponent_FriendsList::RebuildFriendsList( bool bBroadcast )
{
	IPlayerManager *pManager = GetFriendsPlayerManager();
	if ( !pManager || !g_pMatchFramework->GetMatchTitle() )
		return;

	CUtlVector< IPlayerFriend * > vecFriends, vecRequests;
	m_vecFriends.RemoveAll();
	m_vecFriendRequests.RemoveAll();
	m_nRequestNotifications = 0;
	IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
	for ( int i = 0; i < pManager->GetNumFriends(); ++i )
	{
		IPlayerFriend *pFriend = pManager->GetFriendByIndex( i );
		if ( !pFriend || !pFriend->GetXUID() )
			continue;
		if ( pFriend->GetTitleID() == uint64( -3 ) )
		{
			++m_nRequestNotifications;
			vecRequests.AddToTail( pFriend );
		}
		else if ( pSession && SessionMembersFindPlayer( pSession->GetSessionSettings(), pFriend->GetXUID() ) )
		{
			continue;
		}
		else if ( pFriend->GetTitleID() == uint64( -2 ) )
		{
			vecRequests.AddToTail( pFriend );
		}
		else
		{
			vecFriends.AddToTail( pFriend );
		}
	}
	vecFriends.Sort( CompareFriends );
	vecRequests.Sort( CompareFriends );
	FOR_EACH_VEC( vecFriends, i )
		m_vecFriends.AddToTail( vecFriends[i]->GetXUID() );
	FOR_EACH_VEC( vecRequests, i )
		m_vecFriendRequests.AddToTail( vecRequests[i]->GetXUID() );
	m_bFriendsListInitialized = true;
	if ( bBroadcast && panorama::UIEngine() )
		panorama::DispatchEvent( PanoramaComponent_FriendsList_RebuildFriendsList(), NULL );
}

// Official build 730: sub_104F8190.
void CUiComponent_FriendsList::OnEvent( KeyValues *pEvent )
{
	if ( !pEvent )
		return;
	const char *szEvent = pEvent->GetName();
	if ( ( !V_stricmp( szEvent, "OnMatchPlayerMgrUpdate" ) && !V_stricmp( pEvent->GetString( "update" ), "searchfinished" ) ) ||
		( !V_stricmp( szEvent, "OnPlayerUpdated" ) && !V_stricmp( pEvent->GetString( "state" ), "joined" ) ) ||
		!V_stricmp( szEvent, "OnPlayerRemoved" ) )
	{
		RebuildFriendsList();
	}
	else if ( !V_stricmp( szEvent, "OnMatchSessionUpdate" ) )
	{
		const char *szState = pEvent->GetString( "state" );
		if ( !V_stricmp( szState, "closed" ) )
		{
			m_mapInvitedFriends.RemoveAll();
			RebuildFriendsList();
		}
		else if ( !V_stricmp( szState, "created" ) || !V_stricmp( szState, "ready" ) )
		{
			RebuildFriendsList();
		}
		else if ( !V_stricmp( szState, "makeonline" ) && !V_stricmp( pEvent->GetString( "makeonlinestate" ), "ok" ) )
		{
			IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
			if ( pSession && pSession->GetSessionSystemData() && pSession->GetSessionID() )
			{
				ResendRecentInvites();
				RebuildFriendsList();
			}
		}
	}
}


//////////////////////////////////////////////////////////////////////////
//
// Player name lookup (also used by csgo_chat.cpp)
//

const char *CUiComponent_FriendsList::GetPlayerNameInternal( XUID xuid )
{
	if ( PlayerAvatar_IsDisplayXuid( xuid ) )
	{
		const int playerIndex = PlayerAvatar_GetPlayerIndex( xuid );
		return playerIndex && GetCSResources() ? GetCSResources()->GetPlayerName( playerIndex ) : "";
	}
	const char *szName = NULL;

	// Preserve the offline local persona only for an explicit local XUID.
	// Slot 1 is the offline userinfo fallback; connected clients use their own slot.
	int nLocalPlayer = engine->GetLocalPlayer();
	if ( nLocalPlayer <= 0 && !engine->IsConnected() )
		nLocalPlayer = 1;
	player_info_t localInfo;
	const bool bHaveLocalInfo = nLocalPlayer > 0 && engine->GetPlayerInfo( nLocalPlayer, &localInfo );
	const uint64 nLocalXuid = bHaveLocalInfo ? localInfo.xuid : 0;
	const bool bQueriedLocal = xuid && ( xuid == nLocalXuid ||
		xuid == ClientSteamContext().GetLocalPlayerSteamID().ConvertToUint64() ||
		xuid == XuidFromString( CUiComponent_MyPersona::GetInstance()->GetXuid() ) );

	if ( bQueriedLocal )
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

	CSteamID steamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) );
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

	CSteamID steamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) );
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

	CSteamID steamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) );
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

bool CUiComponent_FriendsList::IsFriendPlayingCSGO( const char *szXuid )					{ return Helper_IsFriendPlayingCSGO( CSteamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) ) ); }
bool CUiComponent_FriendsList::IsFriendJoinable( const char *szXuid )
{
	IPlayerFriend *pFriend = FindPlayerFriend( szXuid );
	return pFriend && pFriend->IsJoinable();
}
bool CUiComponent_FriendsList::IsFriendWatchable( const char *szXuid )
{
	IPlayerFriend *pFriend = FindPlayerFriend( szXuid );
	if ( !pFriend || !g_pMatchFramework->GetMatchTitle() || pFriend->GetTitleID() != g_pMatchFramework->GetMatchTitle()->GetTitleID() )
		return false;
	KeyValues *pPresence = pFriend->GetPublishedPresence();
	return pPresence && pPresence->GetInt( "watch" ) != 0;
}
bool CUiComponent_FriendsList::IsFriendInvited( const char *szXuid )
{
	XUID xuid = IndividualXuidFromString( szXuid );
	return xuid && m_mapInvitedFriends.Find( xuid ) != m_mapInvitedFriends.InvalidIndex();
}
bool CUiComponent_FriendsList::GetFriendIsVacBanned( const char *szXuid )				{ return false; }
bool CUiComponent_FriendsList::GetFriendPrimeEligible( const char *szXuid )
{
	// Official Legacy 1059BF10 / 10659490: self uses the account SO;
	// friends use published game/prime, then a GC profile if one is cached.
	const XUID xuid = IndividualXuidFromString( szXuid );
	if ( !xuid ) return false;
	if ( steamapicontext && steamapicontext->SteamUser()
		&& xuid == steamapicontext->SteamUser()->GetSteamID().ConvertToUint64() )
	{
		const CCSPlayerInventory *inventory = CSInventoryManager() ? CSInventoryManager()->GetLocalCSInventory() : NULL;
		return inventory && inventory->IsPrimeAccount();
	}

	IPlayerFriend *player = FindPlayerFriend( szXuid );
	KeyValues *details = player ? player->GetGameDetails() : NULL;
	if ( details && details->FindKey( "game/prime" ) )
		return details->GetInt( "game/prime" ) != 0;
	IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	KeyValues *settings = session ? session->GetSessionSettings() : NULL;
	KeyValues *member = settings ? SessionMembersFindPlayer( settings, xuid ) : NULL;
	// No friend/party record or GC profile in the offline client means false.
	return member && member->GetInt( "game/prime" ) != 0;
}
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
		return CUiComponent_MyPersona::GetInstance()->GetCurrentLevel();

	return 0;
}

int CUiComponent_FriendsList::GetFriendXp( const char *szXuid )							{ return 0; }
int CUiComponent_FriendsList::GetFriendClanId( const char *szXuid )						{ return 0; }
const char *CUiComponent_FriendsList::GetFriendClanTag( const char *szXuid )				{ return ""; }
const char *CUiComponent_FriendsList::GetFriendClanName( const char *szXuid )			{ return ""; }
// Official build 730: sub_104FAFF0 / sub_104FB1E0 / sub_104FB2C0.
void CUiComponent_FriendsList::InviteFriend( XUID xuid )
{
	int iInvite = m_mapInvitedFriends.Find( xuid );
	if ( iInvite == m_mapInvitedFriends.InvalidIndex() )
		m_mapInvitedFriends.Insert( xuid, Plat_FloatTime() );
	else
		m_mapInvitedFriends.Element( iInvite ) = Plat_FloatTime();

	IMatchSession *pSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	if ( !pSession || !pSession->GetSessionID() || !steamapicontext || !steamapicontext->SteamMatchmaking() )
		return;
	steamapicontext->SteamMatchmaking()->InviteUserToLobby( CSteamID( pSession->GetSessionID() ), CSteamID( xuid ) );
	if ( steamapicontext->SteamUser() && steamapicontext->SteamFriends() )
	{
		KeyValues *pCommand = new KeyValues( "Game::ChatInviteMessage" );
		pCommand->SetString( "run", "all" );
		pCommand->SetUint64( "xuid", steamapicontext->SteamUser()->GetSteamID().ConvertToUint64() );
		pCommand->SetUint64( "friend", xuid );
		pCommand->SetString( "friendName", steamapicontext->SteamFriends()->GetFriendPersonaName( CSteamID( xuid ) ) );
		pSession->Command( pCommand );
		pCommand->deleteThis();
	}
}

void CUiComponent_FriendsList::ResendRecentInvites()
{
	FOR_EACH_MAP( m_mapInvitedFriends, i )
	{
		if ( Plat_FloatTime() - m_mapInvitedFriends.Element( i ) < 15.0 )
			InviteFriend( m_mapInvitedFriends.Key( i ) );
	}
}

void CUiComponent_FriendsList::ActionInviteFriend( const char *szXuid, const char *szAdditionalFlag )
{
	XUID xuid = IndividualXuidFromString( szXuid );
	if ( !xuid || !g_pMatchFramework )
		return;
	EnsureFriendsListInitialized();
	int iInvite = m_mapInvitedFriends.Find( xuid );
	if ( iInvite != m_mapInvitedFriends.InvalidIndex() && Plat_FloatTime() - m_mapInvitedFriends.Element( iInvite ) < 15.0 )
	{
		DevMsg( "Rate-limiting invites to friend %s\n", szXuid );
		return;
	}
	InviteFriend( xuid );
	IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
	if ( !pSession && !( szAdditionalFlag && strstr( szAdditionalFlag, "delayedlobby" ) ) )
	{
		CUiComponent_Lobby::GetInstance()->CreateSession();
		pSession = g_pMatchFramework->GetMatchSession();
	}
	if ( pSession && pSession->GetSessionSettings() && !V_stricmp( pSession->GetSessionSettings()->GetString( "system/network" ), "offline" ) )
	{
		KeyValues *pCommand = new KeyValues( "MakeOnline" );
		pSession->Command( pCommand );
		pCommand->deleteThis();
	}
}
// Official build 730: wrapper sub_10503100 calls nullsub_2 (0x1018A530).
void CUiComponent_FriendsList::ActionShowCSGOProfile( const char *szXuid, const char *szPanel ) {}
// Official build 730: sub_104FBE30 / sub_104FBDB0.
void CUiComponent_FriendsList::ActionJoinFriendSession( const char *szXuid )
{
	m_xuidPendingJoin = IndividualXuidFromString( szXuid );
	if ( !m_xuidPendingJoin )
		return;
	if ( !engine->IsInGame() )
	{
		ConfirmJoinFriendSession();
		return;
	}
	GameUI().CreateCommandMsgBoxInSlot( CMB_SLOT_FULL_SCREEN,
		"#SFUI_Confirm_JoinAnotherGameTitle", "#SFUI_Confirm_JoinAnotherGameText",
		true, true, "confirm_join_friend_session_exit_current\n", NULL, NULL, NULL );
}

void CUiComponent_FriendsList::ConfirmJoinFriendSession()
{
	XUID xuid = m_xuidPendingJoin;
	m_xuidPendingJoin = 0;
	IPlayerManager *pManager = GetFriendsPlayerManager();
	IPlayerFriend *pFriend = xuid && pManager ? pManager->GetFriendByXUID( xuid ) : NULL;
	if ( !pFriend || !pFriend->IsJoinable() )
		return;
	KeyValues *pPresence = pFriend->GetPublishedPresence();
	if ( pPresence && strstr( pPresence->GetString( "connect" ), "+gcconnect" ) )
	{
		// sub_104FBAC0 requires the missing CS GC JoinFriendData/cookie handler.
		DevMsg( "Join friend requires CS GC connection-cookie support\n" );
		return;
	}
	// The preserved PlayerFriend::Join dereferences GameDetails, even when
	// IsJoinable succeeded solely because rich presence contains a connect string.
	if ( !pFriend->GetGameDetails() )
	{
		DevMsg( "Join friend requires available session details\n" );
		return;
	}
	pFriend->Join();
}

CON_COMMAND_F( confirm_join_friend_session_exit_current,
	"Confirm joining a friend session while leaving the current game", FCVAR_CLIENTCMD_CAN_EXECUTE | FCVAR_HIDDEN )
{
	CUiComponent_FriendsList::GetInstance()->ConfirmJoinFriendSession();
}
void CUiComponent_FriendsList::ActionWatchFriendSession( const char *szXuid )							{}
int CUiComponent_FriendsList::GetFriendDisplayItemDefCount( const char *szXuid )						{ return 0; }
uint16 CUiComponent_FriendsList::GetFriendDisplayItemDefByIndex( const char *szXuid, int idx )			{ return 0; }
uint16 CUiComponent_FriendsList::GetFriendDisplayItemDefFeatured( const char *szXuid )					{ return 0; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamName( const char *szXuid )					{ return ""; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamTag( const char *szXuid )						{ return ""; }
const char *CUiComponent_FriendsList::GetFriendOfficialTeamFlag( const char *szXuid )					{ return ""; }
void CUiComponent_FriendsList::RequestFriendProfileUpdateFromScript( const char *szXuid )				{}
int CUiComponent_FriendsList::GetFriendRequestsCount()
{
	EnsureFriendsListInitialized();
	return m_vecFriendRequests.Count();
}
const char *CUiComponent_FriendsList::GetFriendRequestsXuidByIdx( int idx )
{
	EnsureFriendsListInitialized();
	if ( idx < 0 || idx >= m_vecFriendRequests.Count() )
		return "";
	static char s_szRequestXuid[32];
	V_sprintf_safe( s_szRequestXuid, "%llu", m_vecFriendRequests[idx] );
	return s_szRequestXuid;
}
int CUiComponent_FriendsList::GetFriendRequestsNotificationNumber()
{
	EnsureFriendsListInitialized();
	return m_nRequestNotifications;
}
// Official build 730: sub_104FC3E0 / sub_104FC560 use live player resources.
static int FindLiveOverlayPlayer( const char *szXuid )
{
	if ( !engine->IsInGame() || !GetCSResources() )
		return 0;
	const uint64 displayXuid = XuidFromString( szXuid );
	if ( PlayerAvatar_IsDisplayXuid( displayXuid ) )
		return PlayerAvatar_GetPlayerIndex( displayXuid );

	CSteamID steamID( PlayerAvatar_ResolveSteamID( XuidFromString( szXuid ) ) );
	XUID xuid = steamID.IsValid() && steamID.BIndividualAccount() ? steamID.ConvertToUint64() : 0;
	for ( int iPlayer = 1; iPlayer <= MAX_PLAYERS; ++iPlayer )
	{
		if ( GetCSResources()->IsConnected( iPlayer ) && GetCSResources()->GetXuid( iPlayer ) == xuid )
			return iPlayer;
	}
	return 0;
}

void CUiComponent_FriendsList::ToggleMute( const char *szXuid )
{
	int iPlayer = FindLiveOverlayPlayer( szXuid );
	if ( iPlayer && GetClientVoiceMgr() && !GetCSResources()->IsFakePlayer( iPlayer ) && iPlayer != engine->GetLocalPlayer() )
		GetClientVoiceMgr()->SetPlayerBlockedState( iPlayer );
}
bool CUiComponent_FriendsList::IsSelectedPlayerMuted( const char *szXuid )
{
	int iPlayer = FindLiveOverlayPlayer( szXuid );
	return iPlayer && GetClientVoiceMgr() && GetClientVoiceMgr()->IsPlayerBlocked( iPlayer );
}
bool CUiComponent_FriendsList::IsLocalPlayerPlayingMatch()								{ return engine->IsConnected(); }
// Official build 730: sub_104FC6C0 accepts only "ct" / "t".
int CUiComponent_FriendsList::GetPlayerCount( const char *szTeam )
{
	int nTeam = szTeam && !V_stricmp( szTeam, "ct" ) ? TEAM_CT :
		( szTeam && !V_stricmp( szTeam, "t" ) ? TEAM_TERRORIST : TEAM_UNASSIGNED );
	if ( nTeam == TEAM_UNASSIGNED || !engine->IsInGame() || !GetCSResources() )
		return 0;

	int nPlayers = 0;
	for ( int iPlayer = 1; iPlayer <= MAX_PLAYERS; ++iPlayer )
	{
		if ( GetCSResources()->IsConnected( iPlayer ) && GetCSResources()->GetTeam( iPlayer ) == nTeam )
			++nPlayers;
	}
	return nPlayers;
}
// Official build 730: sub_104FC760 / sub_104FC7B0.
bool CUiComponent_FriendsList::IsGameInWarmup()
{
	return CSGameRules() && CSGameRules()->IsWarmupPeriod();
}
bool CUiComponent_FriendsList::IsGamePaused()
{
	if ( !CSGameRules() )
		return false;

	if ( CSGameRules()->IsWarmupPeriod() )
		return CSGameRules()->IsWarmupPeriodPaused();

	return CSGameRules()->IsMatchWaitingForResume();
}
// Normal friends use the same sorted snapshot as requests (official sub_104F8610).
int CUiComponent_FriendsList::GetCount()
{
	EnsureFriendsListInitialized();
	return m_vecFriends.Count();
}

const char *CUiComponent_FriendsList::GetXuidByIndex( int idx )
{
	EnsureFriendsListInitialized();
	if ( idx < 0 || idx >= m_vecFriends.Count() )
		return "";
	static char s_szXuid[32];
	V_sprintf_safe( s_szXuid, "%llu", m_vecFriends[idx] );
	return s_szXuid;
}
