//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the party (lobby) member list.
// JS global object: PartyListAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_PartyList.md). GetFriendName reuses the real
// FriendsList lookup; the rest return safe defaults for now.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_partylist.h"
#include "uicomponent_friendslist.h"
#include "panorama/csgo_panorama_script_bindings.h"

#include "matchmaking/imatchframework.h"
#include "matchmaking/mm_helpers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_PartyList )
SF_COMPONENT_API_DEF_END( CUiComponent_PartyList )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_PartyList )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_PartyList, argNames, description )
#include "uicomponent_partylist.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_PartyList )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_PartyList, PartyList, "Party member list and session settings." )


//////////////////////////////////////////////////////////////////////////
//
// Construction
//

CUiComponent_PartyList::CUiComponent_PartyList()
{
}

CUiComponent_PartyList::~CUiComponent_PartyList()
{
}

static XUID PartyXuidFromString( const char *szXuid )
{
	return ( szXuid && *szXuid ) ? ( XUID )V_atoui64( szXuid ) : 0;
}

static KeyValues *PartySessionSettings()
{
	IMatchSession *pSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	return pSession ? pSession->GetSessionSettings() : NULL;
}


//////////////////////////////////////////////////////////////////////////
//
// JS API
//

const char *CUiComponent_PartyList::GetFriendName( const char *szXuid )
{
	return CUiComponent_FriendsList::GetInstance()->GetPlayerNameInternal( PartyXuidFromString( szXuid ) );
}

bool CUiComponent_PartyList::IsPartySessionActive()
{
	return PartySessionSettings() != NULL;
}

const char *CUiComponent_PartyList::GetPartyMemberSetting( const char *szXuid, const char *szKey )
{
	KeyValues *pSettings = PartySessionSettings();
	if ( !pSettings || !szKey || !*szKey )
		return "";

	KeyValues *pPlayer = SessionMembersFindPlayer( pSettings, PartyXuidFromString( szXuid ) );
	return pPlayer ? pPlayer->GetString( szKey ) : "";
}

const char *CUiComponent_PartyList::GetPartySessionSetting( const char *szKey )
{
	KeyValues *pSettings = PartySessionSettings();
	if ( !pSettings || !szKey || !*szKey )
		return "";

	return pSettings->GetString( szKey );
}

const char *CUiComponent_PartyList::GetPartySystemSetting( const char *szKey )
{
	KeyValues *pSettings = PartySessionSettings();
	if ( !pSettings || !szKey || !*szKey )
		return "";

	return pSettings->GetString( szKey, "" );
}

int CUiComponent_PartyList::GetFriendIsVacBanned( const char *szXuid )					{ return 0; }
int CUiComponent_PartyList::GetFriendCompetitiveRank( const char *szXuid )				{ return 0; }
int CUiComponent_PartyList::GetFriendCompetitiveWins( const char *szXuid )				{ return 0; }
const char *CUiComponent_PartyList::GetFriendCompetitiveRankType( const char *szXuid )	{ return ""; }
int CUiComponent_PartyList::GetFriendCommendations( const char *szXuid, const char *szParam )	{ return 0; }
int CUiComponent_PartyList::GetFriendMedalRankByType( const char *szXuid, const char *szParam )	{ return 0; }
int CUiComponent_PartyList::GetFriendLevel( const char *szXuid )							{ return 0; }
bool CUiComponent_PartyList::GetFriendPrimeEligible( const char *szXuid )				{ return false; }
int CUiComponent_PartyList::GetFriendXp( const char *szXuid )							{ return 0; }
bool CUiComponent_PartyList::GetFriendIsTalking( const char *szXuid )					{ return false; }
int CUiComponent_PartyList::GetFriendClanId( const char *szXuid )						{ return 0; }
const char *CUiComponent_PartyList::GetFriendClanTag( const char *szXuid )				{ return ""; }
const char *CUiComponent_PartyList::GetFriendClanName( const char *szXuid )				{ return ""; }
int CUiComponent_PartyList::GetFriendDisplayItemDefCount( const char *szXuid )			{ return 0; }
uint16 CUiComponent_PartyList::GetFriendDisplayItemDefByIndex( const char *szXuid, int idx )	{ return 0; }
uint16 CUiComponent_PartyList::GetFriendDisplayItemDefFeatured( const char *szXuid )		{ return 0; }
const char *CUiComponent_PartyList::GetFriendOfficialTeamName( const char *szXuid )		{ return ""; }
const char *CUiComponent_PartyList::GetFriendOfficialTeamTag( const char *szXuid )		{ return ""; }
const char *CUiComponent_PartyList::GetFriendOfficialTeamFlag( const char *szXuid )		{ return ""; }
const char *CUiComponent_PartyList::GetPartyClanTag()									{ return ""; }
void CUiComponent_PartyList::UpdateSessionSettings( const char *szKV )					{}
void CUiComponent_PartyList::SessionCommand( const char *szName, const char *szCmd )		{}
//-----------------------------------------------------------------------------
// [CSGO2019] Party size / member list (官方 build 730 逆向)
//
//   PartyListAPI.GetPartySessionUiThreshold -> sub_1059FEE0 -> sub_105A0580 -> sub_10298010
//        (0x10298010) 就是 `mov eax,2; retn` —— 阈值恒为 2。
//   PartyListAPI.GetCount                   -> sub_10504DA0 -> sub_102FCC2D，虚调用取成员数。
//   PartyListAPI.GetXuidByIndex             -> sub_10504BE0 -> sub_105CF1D0(idx)：
//        成员对象 count=[+0x10]、数组=[+4]，元素是 {lo,hi} 组成的 64 位 xuid，按 "%llu" 返回。
//
// 成员列表数据源用本组件其它函数（IsPartySessionActive / GetPartyMemberSetting）已经在用的
// match session settings：
//   Members { numMachines, machineN { numPlayers, playerN { xuid } } }
//
// party.js:76 用阈值决定侧栏显示"队友列表"还是"本人的 player card"：
//   numPlayersActuallyInParty >= GetPartySessionUiThreshold() || bIsSearching
// 桩返回 0 时 `0 >= 0` 恒真 —— 于是侧栏永远显示队伍列表并把 JsLocalPlayercard 加 hidden 类
// （正是"好友列表回来了、本人卡片却不见"的原因）。真实阈值 2 让单人时走 else 分支显示卡片。
//-----------------------------------------------------------------------------
static int Helper_PartyMemberCount()
{
	KeyValues *pSettings = PartySessionSettings();
	KeyValues *pMembers = pSettings ? pSettings->FindKey( "Members" ) : NULL;
	if ( !pMembers )
		return 0;

	int nCount = 0;
	const int nMachines = pMembers->GetInt( "numMachines" );
	for ( int i = 0; i < nMachines; ++i )
	{
		KeyValues *pMachine = pMembers->FindKey( CFmtStr( "machine%d", i ) );
		if ( pMachine )
			nCount += pMachine->GetInt( "numPlayers" );
	}

	return nCount;
}

int CUiComponent_PartyList::GetPartySessionUiThreshold()
{
	// 官方 sub_10298010: return 2;
	return 2;
}

int CUiComponent_PartyList::GetCount()
{
	return Helper_PartyMemberCount();
}

const char *CUiComponent_PartyList::GetXuidByIndex( int idx )
{
	static char s_szXuid[ 32 ];
	s_szXuid[ 0 ] = 0;

	if ( idx < 0 )
		return s_szXuid;

	KeyValues *pSettings = PartySessionSettings();
	KeyValues *pMembers = pSettings ? pSettings->FindKey( "Members" ) : NULL;
	if ( !pMembers )
		return s_szXuid;

	int iMember = 0;
	const int nMachines = pMembers->GetInt( "numMachines" );
	for ( int i = 0; i < nMachines; ++i )
	{
		KeyValues *pMachine = pMembers->FindKey( CFmtStr( "machine%d", i ) );
		if ( !pMachine )
			continue;

		const int nPlayers = pMachine->GetInt( "numPlayers" );
		for ( int j = 0; j < nPlayers; ++j )
		{
			KeyValues *pPlayer = pMachine->FindKey( CFmtStr( "player%d", j ) );
			if ( !pPlayer )
				continue;

			if ( iMember == idx )
			{
				V_sprintf_safe( s_szXuid, "%llu", pPlayer->GetUint64( "xuid" ) );
				return s_szXuid;
			}

			++iMember;
		}
	}

	return s_szXuid;
}
