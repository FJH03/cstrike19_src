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

#include "steam/steam_api.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// [CSGO2019] The event object is declared (DECLARE) and defined in uicomponent_uievents.cpp;
// this TU only needs the class declaration to dispatch it.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_MyPersona_InventoryUpdated );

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
}

CUiComponent_MyPersona::~CUiComponent_MyPersona()
{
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
	if ( steamapicontext && steamapicontext->SteamFriends() )
		return steamapicontext->SteamFriends()->GetPersonaName();

	return "";
}

// [TODO RE] Official implementation formats the friend code from the GC hello message.
const char *CUiComponent_MyPersona::GetFriendCode()
{
	return "";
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
	return "steam";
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
static bool s_bMyPersonaInventoryValid = false;

bool CUiComponent_MyPersona::IsInventoryValid()
{
	// [CSGO2019] Official semantics = "has the inventory actually been delivered to the client UI yet".
	// The GC SO cache announces that through Helper_NotifyMyPersonaInventoryUpdated (see
	// cstrike15_item_inventory.cpp). The offline build has no GC, so
	// NotifyMyPersonaInventoryUpdatedToUI() (called once the main menu layout has been applied) plays
	// that role. Staying false while mainmenu.js is being evaluated is what lets its top-level IIFE
	// finish: MainMenu.InitVanity() early-outs at mainmenu.js:648 before touching the CharacterAnims
	// global that only exists after the later common/characteranims.js include.
	return s_bMyPersonaInventoryValid;
}

void NotifyMyPersonaInventoryUpdatedToUI()
{
	s_bMyPersonaInventoryValid = true;
	panorama::DispatchEvent( PanoramaComponent_MyPersona_InventoryUpdated(), NULL );
}
int CUiComponent_MyPersona::IsVacBanned()								{ return 0; }
int CUiComponent_MyPersona::GetCompetitiveRank()						{ return 0; }
int CUiComponent_MyPersona::GetCompetitiveWins()						{ return 0; }
const char *CUiComponent_MyPersona::GetCompetitiveRankType()			{ return ""; }
int CUiComponent_MyPersona::GetCommendations( const char *szType )		{ return 0; }
void CUiComponent_MyPersona::HintLoadPipRanks( const char *szTypes )	{}
int CUiComponent_MyPersona::GetPipRankCount( const char *szType )		{ return 0; }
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
uint16 CUiComponent_MyPersona::GetMyDisplayItemDefFeatured()			{ return 0; }
int CUiComponent_MyPersona::GetMyClanCount()							{ return 0; }
uint64 CUiComponent_MyPersona::GetMyClanIdByIndex( int idx )			{ return 0; }
uint32 CUiComponent_MyPersona::GetMyClanId32BitByIndex( int idx )		{ return 0; }
const char *CUiComponent_MyPersona::GetMyClanTagById( const char *szClanId )	{ return ""; }
const char *CUiComponent_MyPersona::GetMyClanNameById( const char *szClanId )	{ return ""; }
int CUiComponent_MyPersona::GetMyOfficialTeamID()						{ return 0; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamName()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamTag()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTeamFlag()				{ return ""; }
const char *CUiComponent_MyPersona::GetMyOfficialTournamentName()		{ return ""; }
int CUiComponent_MyPersona::GetCurrentXp()								{ return 0; }
int CUiComponent_MyPersona::GetCurrentLevel()							{ return 0; }
bool CUiComponent_MyPersona::HasPrestige()								{ return false; }
int CUiComponent_MyPersona::GetXpPerLevel()
{
	// [CSGO2019] Route-A: the real value comes from the GC profile; playercard.js divides the XP by
	// this to size the level bar, and divides by zero / hides the block when it is 0. Use the
	// classic CS:GO constant so a fresh (GC-less) profile renders like a level-1 account.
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
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_MyPersona::GetMyClanUsersById( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}
