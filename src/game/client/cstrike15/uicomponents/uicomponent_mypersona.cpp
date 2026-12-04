//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the local player's persona / GC state.
// JS global object: MyPersonaAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_MyPersona.md and impl/MyPersonaAPI.c).
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_mypersona.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "panorama/uievent.h"

#include "localpersona.h"
#include "bannedwords.h"
#include "tier0/icommandline.h"
#include "tier1/checksum_md5.h"
#include "matchmaking/imatchframework.h"
#include "cstrike15_item_inventory.h"
#include "offline_inventory.h"
#include "econ_item_view.h"

#include "steam/steam_api.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// [CSGO2019] The event object is declared (DECLARE) and defined in uicomponent_uievents.cpp;
// this TU only needs the class declaration to dispatch it.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_MyPersona_InventoryUpdated );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_MyPersona_NameChanged );
DECLARE_PANORAMA_EVENT1( PanoramaComponent_FriendsList_ProfileUpdated, const char * );

// Official Legacy client registrations: 106361A0 / 10636860, both zero arguments.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_MyPersona_GameMustExitNowForAntiAddiction );
DEFINE_PANORAMA_EVENT( PanoramaComponent_MyPersona_GameMustExitNowForAntiAddiction );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_MyPersona_BetaEnrollmentStatusChange );
DEFINE_PANORAMA_EVENT( PanoramaComponent_MyPersona_BetaEnrollmentStatusChange );

//-----------------------------------------------------------------------------
// [CSGO2019] The main menu's local playercard only refreshes its name when it receives
// PanoramaComponent_MyPersona_NameChanged (playercard.js -> playerCard.UpdateName). The
// official client dispatches that from the GC/Steam persona callback; this offline build
// has none, so watch the "name" convar instead and dispatch it ourselves.
//-----------------------------------------------------------------------------
static void CL_LocalPersonaNameChanged( IConVar *pConVar, const char *pOldValue, float flOldValue )
{
	// Only when the name actually differs - the convar callback also fires for identical rewrites.
	if ( pOldValue && V_strcmp( pOldValue, LocalPersona_GetName() ) == 0 )
		return;

	// The name can change while Panorama has no UI engine (startup config, or a match without
	// the main menu); dispatch would dereference it. The menu re-reads the name when it is
	// created, so losing the event there is fine.
	if ( !panorama::UIEngine() )
		return;

	panorama::DispatchEvent( PanoramaComponent_MyPersona_NameChanged(), NULL );
}

static void EnsureLocalPersonaNameWatch( void )
{
	static bool s_bInstalled = false;
	if ( s_bInstalled )
		return;

	ConVar *pNameVar = g_pCVar ? g_pCVar->FindVar( "name" ) : NULL;
	if ( pNameVar )
	{
		pNameVar->InstallChangeCallback( &CL_LocalPersonaNameChanged, false );
		s_bInstalled = true;
	}
}

static void CL_LocalProfileLevelChanged( IConVar *pConVar, const char *, float flOldLevel )
{
	if ( !panorama::UIEngine() || ConVarRef( pConVar ).GetFloat() == flOldLevel )
		return;

	const char *pXuid = CUiComponent_MyPersona::GetInstance()->GetXuid();
	if ( *pXuid )
		panorama::DispatchEvent( PanoramaComponent_FriendsList_ProfileUpdated(), NULL, pXuid );
}

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_MyPersona )
SF_COMPONENT_API_DEF_END( CUiComponent_MyPersona )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_MyPersona )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_MyPersona, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_MyPersona, description )
#include "uicomponent_mypersona.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_MyPersona )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_MyPersona, MyPersona, "Local player persona and GC state." )


//////////////////////////////////////////////////////////////////////////
//
// Construction
//

CUiComponent_MyPersona::CUiComponent_MyPersona()
{
	// [CSGO2019] Install the "name" watch here, not lazily in GetName(): no shipped script
	// ever calls MyPersonaAPI.GetName() (playercard.js reads FriendsListAPI.GetFriendName),
	// so the lazy install never ran and a rename never reached the player card.
	EnsureLocalPersonaNameWatch();
	ConVar *pLevel = g_pCVar ? g_pCVar->FindVar( "cl_profile_level" ) : NULL;
	if ( pLevel )
		pLevel->InstallChangeCallback( &CL_LocalProfileLevelChanged, false );
}

CUiComponent_MyPersona::~CUiComponent_MyPersona()
{
	if ( g_pCVar )
	{
		if ( ConVar *pLevel = g_pCVar->FindVar( "cl_profile_level" ) )
			pLevel->RemoveChangeCallback( &CL_LocalProfileLevelChanged );
	}
}

//////////////////////////////////////////////////////////////////////////
//
// Real implementations (ported from impl/MyPersonaAPI.c)
//

const char *CUiComponent_MyPersona::GetXuid()
{
	static char s_szXuid[ 32 ] = { 0 };
	s_szXuid[ 0 ] = 0;

	if ( steamapicontext && steamapicontext->SteamUser() )
	{
		V_sprintf_safe( s_szXuid, "%llu", steamapicontext->SteamUser()->GetSteamID().ConvertToUint64() );
	}

	return s_szXuid;
}

const char *CUiComponent_MyPersona::GetName()
{
	EnsureLocalPersonaNameWatch();

	// [CSGO2019] Offline build: the local name lives in the "name" cvar / userinfo, not in
	// Steam. Prefer it so a renamed player shows up immediately, Steam is only the fallback.
	const char *szLocalName = LocalPersona_GetName();
	if ( szLocalName && szLocalName[ 0 ] )
		return szLocalName;

	if ( steamapicontext && steamapicontext->SteamFriends() )
		return steamapicontext->SteamFriends()->GetPersonaName();

	return "";
}

// Official build 730: 10578170 -> 10577410 -> 105772B0. No GC profile is needed.
const char *CUiComponent_MyPersona::GetFriendCode()
{
	static char s_szCode[16];
	s_szCode[0] = 0;
	if ( !steamapicontext || !steamapicontext->SteamUser() )
		return s_szCode;
	const CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();
	if ( !steamID.IsValid() || !steamID.BIndividualAccount() )
		return s_szCode;

	const uint32 unAccountID = steamID.GetAccountID();
	const uint32 payload[2] = { unAccountID, 0x4353474F };
	unsigned char digest[MD5_DIGEST_LENGTH];
	MD5Context_t context;
	MD5Init( &context );
	MD5Update( &context, reinterpret_cast<const unsigned char *>( payload ), sizeof( payload ) );
	MD5Final( digest, &context );

	uint64 unCode = 0;
	for ( int i = 0; i < 8; ++i )
	{
		unCode = ( unCode << 4 ) | ( ( unAccountID >> ( 4 * i ) ) & 0xF );
		unCode = ( unCode << 1 ) | ( ( digest[0] >> i ) & 1 );
	}
	uint64 unReversed = 0;
	for ( int i = 0; i < 8; ++i )
		unReversed = ( unReversed << 8 ) | ( ( unCode >> ( 8 * i ) ) & 0xFF );

	const char *szAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
	char szFullCode[16];
	int nWritten = 0;
	for ( int i = 0; i < 13; ++i )
	{
		if ( i == 4 || i == 9 )
			szFullCode[nWritten++] = '-';
		szFullCode[nWritten++] = szAlphabet[unReversed & 31];
		unReversed >>= 5;
	}
	szFullCode[nWritten] = 0;
	if ( !V_strncmp( szFullCode, "AAAA-", 5 ) )
		V_strcpy_safe( s_szCode, szFullCode + 5 );
	return s_szCode;
}

bool CUiComponent_MyPersona::IsConnectedToGC()
{
	// [CSGO2019] Route-A (offline) answer. This build has no GC client implementation at all:
	// the partner depot removed gc_clientsystem.cpp and the whole gcsdk client (source only
	// ships gc_clientsystem.h; the official 730 client_panorama.dll has CGCClientSystem /
	// CMsgClientWelcome / SO cache, ours has none - see AGENTS 6.14). The real state would
	// therefore be "never connected", which makes the main menu sit in its
	// "Connecting to the CS:GO network..." state (mainmenu.js) and pops
	// '#SFUI_Steam_Error_LinkUnexpected' when the inventory tab is opened.
	//
	// Report connected so those offline nags disappear; the inventory side answers from the
	// local item schema / base loadout instead of a GC push. Swap this for a real query once a
	// local GC backend (csgo_gc style) is available.
	return true;
}

// [RE] Official implementation reads the launcher type; Steam builds report "steam".
const char *CUiComponent_MyPersona::GetLauncherType()
{
	return CommandLine()->FindParm( "-perfectworld" ) ? "perfectworld" : "steam";
}

const char *CUiComponent_MyPersona::GetMyBetaEnrollmentStatus()
{
	// Official Legacy client 10635550 returns empty when the GC enrollment field
	// is absent. This offline client has no GC enrollment record; it must not
	// advertise eligibility or enrollment in the retired CS2 limited test.
	return "";
}


//////////////////////////////////////////////////////////////////////////
//
// Remaining JS API -- placeholders until reverse-engineered
//

const char *CUiComponent_MyPersona::GetLicenseType()
{
	// [CSGO2019] This build has no GC, so there is no game-account object to read the license
	// from. LicenseUtil::GetCurrentLicenseRestrictions() (licenseutil.js) treats anything that
	// is not one of the Perfect World variants as "no license" and pops the "acquire a CS:GO
	// license" dialog, so report the normal owned license instead.
	// (Same token the commented-out check in loadingscreen_scaleform.cpp used.)
	return "purchased";
}
void CUiComponent_MyPersona::ActionBuyLicense()							{}
void CUiComponent_MyPersona::RequestAccountPrivacySettings()			{}
static bool s_bMyPersonaInventoryUILayoutReady = false;
static bool s_bMyPersonaInventoryValid = false;
static bool s_bMyPersonaInventoryUpdatePending = false;

bool CUiComponent_MyPersona::IsInventoryValid()
{
	// Keep mainmenu.js out of InitVanity until all layout includes and the real
	// loadout are ready. Its first animation caches the selected weapon.
	return s_bMyPersonaInventoryUILayoutReady && s_bMyPersonaInventoryValid
		&& OfflineInventoryReadyForLoadout();
}

void DispatchPendingMyPersonaInventoryUpdate()
{
	if ( !s_bMyPersonaInventoryUpdatePending || !s_bMyPersonaInventoryUILayoutReady
		|| !OfflineInventoryReadyForLoadout() || !panorama::UIEngine() )
		return;

	s_bMyPersonaInventoryUpdatePending = false;
	s_bMyPersonaInventoryValid = true;
	panorama::DispatchEvent( PanoramaComponent_MyPersona_InventoryUpdated(), NULL );
}

void NotifyMyPersonaInventoryUpdatedToUI()
{
	s_bMyPersonaInventoryUpdatePending = true;
	DispatchPendingMyPersonaInventoryUpdate();
}

void SetMyPersonaInventoryUILayoutReady( bool bReady )
{
	// A rebuilt layout must also start invalid, even if the inventory arrived
	// earlier. Deliver its initial event only after every script has run.
	s_bMyPersonaInventoryUILayoutReady = bReady;
	s_bMyPersonaInventoryValid = false;
	s_bMyPersonaInventoryUpdatePending = bReady;
	DispatchPendingMyPersonaInventoryUpdate();
}
int CUiComponent_MyPersona::IsVacBanned()								{ return 0; }
int CUiComponent_MyPersona::GetCompetitiveRank()						{ return 0; }
int CUiComponent_MyPersona::GetCompetitiveWins()						{ return 0; }
// Official 10578AD0: missing profile uses the primary competitive rank type.
const char *CUiComponent_MyPersona::GetCompetitiveRankType()			{ return "Competitive"; }
int CUiComponent_MyPersona::GetCommendations( const char *szType )		{ return 0; }
void CUiComponent_MyPersona::HintLoadPipRanks( const char *szTypes )	{}
// Official 10578EE0, just like GetPipRankWins: -1 means no rank record.
int CUiComponent_MyPersona::GetPipRankCount( const char *szType )		{ return -1; }
int CUiComponent_MyPersona::GetPipRankWins( const char *szType )
{
	// [CSGO2019] Official sub_10578F20 returns -1 when the requested rank type is unknown, and
	// playercard.js uses `GetPipRankWins("Competitive") >= 0` to decide whether to show the skill
	// group block. The wins themselves come from the GC profile (SO cache), which this build does
	// not have, so report "unknown" exactly like the official client does without a profile.
	return -1;
}
int CUiComponent_MyPersona::GetMyMedalRankByType( const char *szType )	{ return 0; }
const char *CUiComponent_MyPersona::GetMyMedalAdditionalInfo( const char *szType )	{ return ""; }
int CUiComponent_MyPersona::GetMyDisplayItemDefCount()					{ return 0; }
uint16 CUiComponent_MyPersona::GetMyDisplayItemDefByIndex( int idx )	{ return 0; }
// Official 105796E0: the equipped no-team flair definition is featured.
uint16 CUiComponent_MyPersona::GetMyDisplayItemDefFeatured()
{
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const CEconItemView *pItem = pInventory ? pInventory->GetItemInLoadout( 0, LOADOUT_POSITION_FLAIR0 ) : NULL;
	const GameItemDefinition_t *pDef = pItem && pItem->IsValid() ? pItem->GetStaticData() : NULL;
	return pDef ? pDef->GetDefinitionIndex() : 0;
}
// Official 10578200 refreshes tagged Steam groups before the indexed getters.
// Keep the existing local clan ID 1 available alongside real Steam groups.
static void LocalPersona_SyncClanSelection()
{
	ConVarRef varClanId( "cl_clanid" );
	if ( !varClanId.IsValid() )
		return;
	const char *szWanted = LocalPersona_GetClanTag()[0] ? "1" : "0";
	if ( V_stricmp( varClanId.GetString(), szWanted ) )
		varClanId.SetValue( szWanted );
}

void CUiComponent_MyPersona::RefreshSteamClans()
{
	m_vecClans.RemoveAll();
	ISteamFriends *pFriends = steamapicontext ? steamapicontext->SteamFriends() : NULL;
	if ( !pFriends )
		return;
	for ( int i = 0; i < pFriends->GetClanCount(); ++i )
	{
		CSteamID clanID = pFriends->GetClanByIndex( i );
		const char *szTag = pFriends->GetClanTag( clanID );
		if ( !szTag || !szTag[0] )
			continue;
		ClanInfo_t clan;
		clan.m_unID = clanID.ConvertToUint64();
		V_strcpy_safe( clan.m_szTag, szTag );
		clan.m_nOnline = clan.m_nInGame = clan.m_nChatting = 0;
		if ( !pFriends->GetClanActivityCounts( clanID, &clan.m_nOnline, &clan.m_nInGame, &clan.m_nChatting ) )
			pFriends->DownloadClanActivityCounts( &clanID, 1 );
		m_vecClans.AddToTail( clan );
	}
}

int CUiComponent_MyPersona::GetMyClanCount()
{
	RefreshSteamClans();
	if ( !m_vecClans.Count() )
		LocalPersona_SyncClanSelection();
	return m_vecClans.Count() + ( LocalPersona_GetClanTag()[0] ? 1 : 0 );
}

uint64 CUiComponent_MyPersona::GetMyClanIdByIndex( int idx )
{
	if ( idx < 0 )
		return 0;
	if ( LocalPersona_GetClanTag()[0] )
	{
		if ( idx == 0 )
			return 1;
		--idx;
	}
	return m_vecClans.IsValidIndex( idx ) ? m_vecClans[idx].m_unID : 0;
}

uint32 CUiComponent_MyPersona::GetMyClanId32BitByIndex( int idx )
{
	if ( !m_vecClans.Count() )
		LocalPersona_SyncClanSelection();
	return static_cast<uint32>( GetMyClanIdByIndex( idx ) );
}

const char *CUiComponent_MyPersona::GetMyClanTagById( const char *szClanId )
{
	const uint64 unID = szClanId ? V_atoui64( szClanId ) : 0;
	if ( unID == 1 )
		return LocalPersona_GetClanTag();
	FOR_EACH_VEC( m_vecClans, i )
	{
		if ( m_vecClans[i].m_unID == unID )
			return m_vecClans[i].m_szTag;
	}
	IMatchSession *pSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	KeyValues *pSettings = pSession ? pSession->GetSessionSettings() : NULL;
	if ( unID && pSettings && unID == V_atoui64( pSettings->GetString( "game/clanid", "0" ) ) )
		return pSettings->GetString( "game/clantag", "" );
	return "";
}

const char *CUiComponent_MyPersona::GetMyClanNameById( const char *szClanId )
{
	const CSteamID clanID( szClanId ? V_atoui64( szClanId ) : 0 );
	if ( clanID.ConvertToUint64() == 1 )
		return LocalPersona_GetClanName();
	ISteamFriends *pFriends = steamapicontext ? steamapicontext->SteamFriends() : NULL;
	const char *szName = pFriends && clanID.IsValid() && clanID.BClanAccount() ? pFriends->GetClanName( clanID ) : NULL;
	return szName ? szName : "";
}
int CUiComponent_MyPersona::GetMyOfficialTeamID()						{ return 0; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamName()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamTag()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamFlag()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTournamentName()		{ return ""; }
int CUiComponent_MyPersona::GetCurrentXp()								{ return 0; }
int CUiComponent_MyPersona::GetCurrentLevel()
{
	ConVarRef level( "cl_profile_level", true );
	return level.IsValid() ? level.GetInt() : 0;
}
bool CUiComponent_MyPersona::HasPrestige()								{ return false; }
int CUiComponent_MyPersona::GetXpPerLevel()
{
	// Official build 730, 10579A20: this is a constant, independent of the GC profile.
	return 5000;
}
const char *CUiComponent_MyPersona::GetActiveXpBonuses()				{ return ""; }
const char *CUiComponent_MyPersona::GetClientLogonFatalError()			{ return ""; }
int CUiComponent_MyPersona::GetTimePlayedTrackingState()				{ return 0; }
int CUiComponent_MyPersona::GetTimePlayedConsecutively()				{ return 0; }
const char *CUiComponent_MyPersona::GetMyNotifications()				{ return ""; }
void CUiComponent_MyPersona::ActionAcknowledgeNotifications()			{}
const char *CUiComponent_MyPersona::GetElevatedState()
{
	// [CSGO2019] Official sub_10579E90 reads the GC profile's elevated state and maps enum 0 to
	// "none"; without a GC client the lookup short-circuits to 0, so "none" is the faithful answer.
	return "none";
}
int CUiComponent_MyPersona::GetElevatedTime( const char *szParam )		{ return 0; }
void CUiComponent_MyPersona::ActionElevate( bool bTakeover )			{}
void CUiComponent_MyPersona::ActionClientAuthKeyCode( uint32 nEventId, const char *szAction )	{}
const char *CUiComponent_MyPersona::GetClientAuthKeyCode( uint32 nEventId )	{ return ""; }

void CUiComponent_MyPersona::GetMyClanTagByIdCensored( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 1 || !args[0]->IsString() )
		return;
	v8::String::Utf8Value clanID( args[0] );
	const char *szTag = GetMyClanTagById( *clanID );
	const uint64 unID = *clanID ? V_atoui64( *clanID ) : 0;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), g_BannedWords.CensorExternalString( unID, szTag ) ) );
}

void CUiComponent_MyPersona::GetMyClanUsersById( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}
