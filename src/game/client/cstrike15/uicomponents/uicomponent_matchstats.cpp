//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing end-of-match / scoreboard statistics.
// JS global object: MatchStatsAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// Statistics use the existing player resources and per-round network arrays.
// Recovered from official build-730 client_panorama.dll, 0x1056D3A0..0x1056F910.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_matchstats.h"
#include "uicomponent_gamestate.h"
#include "iclientmode.h"
#include "gametypes/igametypes.h"
#include "inetchannelinfo.h"
#include "networkstringtable_clientdll.h"
#include "networkstringtabledefs.h"
#include "steam/steam_api.h"
#include "tier0/icommandline.h"
#include "tier1/ns_address.h"
#include "panorama/csgo_panorama_script_bindings.h"

#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "player_avatar_identity.h"
#include "cs_gamerules.h"
#include "hud_element_helper.h"
#include "panorama/hud/csgo_hudwinpanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_MatchStats )
SF_COMPONENT_API_DEF_END( CUiComponent_MatchStats )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_MatchStats )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_MatchStats, description )
#include "uicomponent_matchstats.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_MatchStats )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_MatchStats, MatchStats, "Match and scoreboard statistics." )


//////////////////////////////////////////////////////////////////////////
//
// Construction / helpers
//

CUiComponent_MatchStats::CUiComponent_MatchStats()
 : m_bShow( false ), m_nCurrentPage( 0 )
{
}

CUiComponent_MatchStats::~CUiComponent_MatchStats()
{
}

void CUiComponent_MatchStats::ReturnString( const v8::FunctionCallbackInfo< v8::Value > &args, const char *szValue )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szValue ? szValue : "" ) );
}

void CUiComponent_MatchStats::ReturnInt( const v8::FunctionCallbackInfo< v8::Value > &args, int nValue )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nValue ) );
}

void CUiComponent_MatchStats::ReturnBool( const v8::FunctionCallbackInfo< v8::Value > &args, bool bValue )
{
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bValue ) );
}

void CUiComponent_MatchStats::ReturnEmptyObject( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Object::New( args.GetIsolate() ) );
}


//////////////////////////////////////////////////////////////////////////
//
// Statistics definitions and aggregation
//

static ConVar cl_spec_stats( "cl_spec_stats", "1", FCVAR_RELEASE );
ConVar cl_server_graphic1_enable( "cl_server_graphic1_enable", "1", FCVAR_RELEASE,
	"When enabled, 360x60 (<16kb) image file will be displayed to on-server spectators." );
ConVar cl_server_graphic2_enable( "cl_server_graphic2_enable", "1", FCVAR_RELEASE,
	"When enabled, 220x45 (<16kb) image file will be displayed to on-server spectators." );
extern ConVar sv_server_graphic1;
extern ConVar sv_server_graphic2;

namespace
{
// Official build-730 client_panorama.dll: definition table 0x10C92970.
enum MatchStatIndex
{
	STAT_DAMAGE, STAT_KILLS, STAT_ASSISTS, STAT_DEATHS, STAT_ADR, STAT_KDR,
	STAT_3K, STAT_4K, STAT_5K, STAT_HEADSHOTS, STAT_HSP, STAT_WORTH,
	STAT_SAVED, STAT_KILLREWARD, STAT_CASHEARNED, STAT_LIVETIME,
	STAT_OBJECTIVE, STAT_UTILITYDAMAGE, STAT_ENEMIESFLASHED, STAT_COUNT
};

struct MatchStatDefinition
{
	const char *name;
	int step;
	int aggregation; // 0: individual value, 1: cumulative, 2: average
	bool restricted;
	bool chart;
	bool spectator;
	bool total;
};

static const MatchStatDefinition s_matchStats[ STAT_COUNT ] =
{
	{ "damage",         500, 1, false, true,  false, true  },
	{ "kills",            5, 1, false, true,  true,  true  },
	{ "assists",          5, 1, false, false, true,  true  },
	{ "deaths",           5, 1, false, false, true,  true  },
	{ "adr",            500, 2, false, true,  true,  true  },
	{ "kdr",              5, 0, false, false, false, true  },
	{ "3k",               5, 1, false, false, true,  true  },
	{ "4k",               5, 1, false, false, true,  true  },
	{ "5k",               5, 1, false, false, true,  true  },
	{ "headshotkills",    5, 1, false, false, false, true  },
	{ "hsp",            100, 0, false, false, true,  true  },
	{ "worth",        10000, 0, true,  false, false, true  },
	{ "saved",        16000, 0, true,  false, false, false },
	{ "killreward",    5000, 1, true,  false, false, true  },
	{ "cashearned",    5000, 1, true,  false, false, true  },
	{ "livetime",       300, 1, false, true,  false, true  },
	{ "objective",        5, 1, false, false, true,  true  },
	{ "utilitydamage",  500, 1, false, true,  true,  true  },
	{ "enemiesflashed",    5, 1, false, true,  true,  true  }
};

int FindMatchStat( const char *name )
{
	for ( int i = 0; name && i < STAT_COUNT; ++i )
		if ( !V_stricmp( name, s_matchStats[ i ].name ) )
			return i;
	return -1;
}

int MatchStatArgument( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !args.Length() || !args[ 0 ]->IsString() )
		return -1;
	v8::String::Utf8Value name( args[ 0 ] );
	return FindMatchStat( *name );
}

int CurrentMatchStatRound()
{
	if ( !CSGameRules() )
		return 0;
	return engine->GetEngineBuildNumber() < 13652 ? CSGameRules()->GetTotalRoundsPlayed() :
		CSGameRules()->GetCurrentRoundIndexForMatchStats();
}

int MatchStatRoundValue( int stat, C_CSPlayer *player, int round );

// Official 0x1056E460: the current round has not yet contributed to cumulative stats.
int MatchStatCumulativeValue( int stat, C_CSPlayer *player, int round )
{
	int last = round == CurrentMatchStatRound() ? round - 1 : round;
	last = MIN( last, MAX_MATCH_STATS_ROUNDS - 1 );
	int value = 0;
	for ( int i = 0; i <= last; ++i )
		value += MatchStatRoundValue( stat, player, i );
	return value;
}

// Official 0x1056E540: direct round values and ratios scaled by 100.
int MatchStatRoundValue( int stat, C_CSPlayer *player, int round )
{
	if ( !player || round < 0 || round >= MAX_MATCH_STATS_ROUNDS )
		return 0;
	int value = 0;
	switch ( stat )
	{
	case STAT_DAMAGE: case STAT_ADR: value = player->m_iMatchStats_Damage[ round ]; break;
	case STAT_KILLS: value = player->m_iMatchStats_Kills[ round ]; break;
	case STAT_ASSISTS: value = player->m_iMatchStats_Assists[ round ]; break;
	case STAT_DEATHS: value = player->m_iMatchStats_Deaths[ round ]; break;
	case STAT_KDR:
	{
		const int kills = MatchStatCumulativeValue( STAT_KILLS, player, round );
		const int deaths = MatchStatCumulativeValue( STAT_DEATHS, player, round );
		value = kills * 100 / MAX( deaths, 1 );
		break;
	}
	case STAT_3K: value = player->m_iMatchStats_Kills[ round ] == 3; break;
	case STAT_4K: value = player->m_iMatchStats_Kills[ round ] == 4; break;
	case STAT_5K: value = player->m_iMatchStats_Kills[ round ] >= 5; break;
	case STAT_HEADSHOTS: value = player->m_iMatchStats_HeadShotKills[ round ]; break;
	case STAT_HSP:
	{
		const int headshots = MatchStatCumulativeValue( STAT_HEADSHOTS, player, round );
		const int kills = MatchStatCumulativeValue( STAT_KILLS, player, round );
		value = kills > 0 ? headshots * 100 / kills : 0;
		break;
	}
	case STAT_WORTH: value = player->m_iMatchStats_EquipmentValue[ round ]; break;
	case STAT_SAVED: value = player->m_iMatchStats_MoneySaved[ round ]; break;
	case STAT_KILLREWARD: value = player->m_iMatchStats_KillReward[ round ]; break;
	case STAT_CASHEARNED: value = player->m_iMatchStats_CashEarned[ round ]; break;
	case STAT_LIVETIME: value = player->m_iMatchStats_LiveTime[ round ]; break;
	case STAT_OBJECTIVE: value = player->m_iMatchStats_Objective[ round ]; break;
	case STAT_UTILITYDAMAGE: value = player->m_iMatchStats_UtilityDamage[ round ]; break;
	case STAT_ENEMIESFLASHED: value = player->m_iMatchStats_EnemiesFlashed[ round ]; break;
	}
	return MAX( value, 0 );
}

// Official 0x1056DE40 / 0x1056E4D0.
int MatchStatPoint( int stat, int playerIndex, int round )
{
	if ( stat < 0 || stat >= STAT_COUNT || round < 0 || round >= MAX_MATCH_STATS_ROUNDS ||
		playerIndex < 1 || playerIndex > MAX_PLAYERS )
		return -1;
	C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( playerIndex ) );
	if ( !player )
		return -1;
	switch ( s_matchStats[ stat ].aggregation )
	{
	case 1: return MatchStatCumulativeValue( stat, player, round );
	case 2:
	{
		const int last = round == CurrentMatchStatRound() ? round - 1 : round;
		return last >= 0 ? MatchStatCumulativeValue( stat, player, last ) / ( last + 1 ) : 0;
	}
	default: return MatchStatRoundValue( stat, player, round );
	}
}

// Official 0x1056DEE0: modern demos and live matches use networked whole-match totals.
int MatchStatTotal( int stat, int playerIndex )
{
	C_CS_PlayerResource *resources = GetCSResources();
	if ( !resources || playerIndex < 1 || playerIndex > MAX_PLAYERS )
		return -1;
	int value = 0;
	switch ( stat )
	{
	case STAT_DAMAGE: value = resources->m_iMatchStats_Damage_Total[ playerIndex ]; break;
	case STAT_KILLS: value = resources->m_iMatchStats_Kills_Total[ playerIndex ]; break;
	case STAT_ASSISTS: value = resources->m_iMatchStats_Assists_Total[ playerIndex ]; break;
	case STAT_DEATHS: value = resources->m_iMatchStats_Deaths_Total[ playerIndex ]; break;
	case STAT_ADR:
		value = resources->m_iMatchStats_Damage_Total[ playerIndex ];
		if ( CSGameRules() && CSGameRules()->GetTotalRoundsPlayed() > 0 )
			value /= CSGameRules()->GetTotalRoundsPlayed();
		break;
	case STAT_KDR:
		value = resources->m_iMatchStats_Kills_Total[ playerIndex ] * 100 /
			MAX( resources->m_iMatchStats_Deaths_Total[ playerIndex ], 1 );
		break;
	case STAT_3K: value = resources->m_iMatchStats_3k_Total[ playerIndex ]; break;
	case STAT_4K: value = resources->m_iMatchStats_4k_Total[ playerIndex ]; break;
	case STAT_5K: value = resources->m_iMatchStats_5k_Total[ playerIndex ]; break;
	case STAT_HEADSHOTS: value = resources->m_iMatchStats_HeadShotKills_Total[ playerIndex ]; break;
	case STAT_HSP:
		if ( resources->m_iMatchStats_Kills_Total[ playerIndex ] > 0 )
			value = resources->m_iMatchStats_HeadShotKills_Total[ playerIndex ] * 100 /
				resources->m_iMatchStats_Kills_Total[ playerIndex ];
		break;
	case STAT_WORTH: value = resources->m_iMatchStats_EquipmentValue_Total[ playerIndex ]; break;
	case STAT_KILLREWARD: value = resources->m_iMatchStats_KillReward_Total[ playerIndex ]; break;
	case STAT_CASHEARNED: value = resources->m_iMatchStats_CashEarned_Total[ playerIndex ]; break;
	case STAT_LIVETIME: value = resources->m_iMatchStats_LiveTime_Total[ playerIndex ]; break;
	case STAT_OBJECTIVE: value = resources->m_iMatchStats_Objective_Total[ playerIndex ]; break;
	case STAT_UTILITYDAMAGE: value = resources->m_iMatchStats_UtilityDamage_Total[ playerIndex ]; break;
	case STAT_ENEMIESFLASHED: value = resources->m_iMatchStats_EnemiesFlashed_Total[ playerIndex ]; break;
	}
	return MAX( value, 0 );
}

bool CanReadMatchStatTeam( int stat, int team )
{
	C_CSPlayer *local = C_CSPlayer::GetLocalCSPlayer();
	return local && stat >= 0 && stat < STAT_COUNT &&
		( !s_matchStats[ stat ].restricted || local->IsSpectator() || local->IsHLTV() ||
			engine->IsPlayingDemo() || local->GetAssociatedTeamNumber() == team );
}

int MatchStatSelectionCount( bool spectator )
{
	int count = 0;
	for ( int i = 0; i < STAT_COUNT; ++i )
		if ( spectator ? s_matchStats[ i ].spectator : s_matchStats[ i ].chart )
			++count;
	return count;
}

const char *MatchStatSelectionName( int ordinal, bool spectator )
{
	for ( int i = 0; ordinal >= 0 && i < STAT_COUNT; ++i )
		if ( ( spectator ? s_matchStats[ i ].spectator : s_matchStats[ i ].chart ) && ordinal-- == 0 )
			return s_matchStats[ i ].name;
	return NULL;
}

bool IsWhitelistedValveServer()
{
	// Official 0x1056F120: build-730 IPv4 ranges and Steam Datagram servers.
	if ( !engine->IsConnected() || engine->IsPlayingDemo() )
		return false;
	INetChannelInfo *channel = engine->GetNetChannelInfo();
	if ( !channel || channel->IsLoopback() )
		return false;
	ns_address address;
	if ( !address.SetFromString( channel->GetAddress() ) )
		return false;
	if ( address.GetAddressType() == NSAT_PROXIED_GAMESERVER )
		return true;
	if ( address.GetAddressType() != NSAT_NETADR )
		return false;
	struct ServerRange { uint32 mask; uint32 prefix; };
	static const ServerRange ranges[] =
	{
		{ 0xFFFFFE00u, 0xD04EA400u },
		{ 0xFFFFFE00u, 0x92429800u },
		{ 0xFFFFFE00u, 0x92429E00u },
		{ 0xFFFFFE00u, 0x9B85F000u },
		{ 0xFFFFFE00u, 0x9B85E400u },
		{ 0xFFFFFE00u, 0x9B85F600u },
		{ 0xFFFFFE00u, 0xB919B400u },
		{ 0xFFFFFE00u, 0x92429C00u },
		{ 0xFFFFFE00u, 0x9B85F200u },
		{ 0xFFFFFE00u, 0x671C3600u },
		{ 0xFFFFFE00u, 0x2D79B800u },
		{ 0xFFFFFE00u, 0x9B85E000u },
		{ 0xFFFFFE00u, 0x2D79BA00u },
		{ 0xFFFFFE00u, 0x9B85E600u },
		{ 0xFFFFFF00u, 0xD04EA600u },
		{ 0xFFFFFF00u, 0xD040C900u },
		{ 0xFFFFFF00u, 0xA2FEC200u },
		{ 0xFFFFFF00u, 0xD04EA700u },
		{ 0xFFFFFF00u, 0x92429A00u },
		{ 0xFFFFFF00u, 0x92429B00u },
		{ 0xFFFFFF00u, 0xB919B600u },
		{ 0xFFFFFF00u, 0x670A7C00u },
		{ 0xFFFFFF00u, 0x670A7D00u },
		{ 0xFFFFFF00u, 0x9B85E300u },
		{ 0xFFFFFF00u, 0x9B85EA00u },
		{ 0xFFFFFF00u, 0x8F899200u },
		{ 0xFFFFFF00u, 0xBED87900u },
		{ 0xFFFFFF00u, 0x9B85F900u },
		{ 0xFFFFFF00u, 0x9B85EE00u },
		{ 0xFFFFFF00u, 0xB919B700u },
		{ 0xFFFFFF00u, 0x9B85F400u },
		{ 0xFFFFFF00u, 0x9B85E900u },
		{ 0xFFFFFF00u, 0x9B85E800u },
		{ 0xFFFFFF00u, 0x792EE100u },
		{ 0xFFFFFF00u, 0x7D58AE00u },
		{ 0xFFFFFC00u, 0xC0456000u },
		{ 0xFFFFFF80u, 0xA2FEC700u },
		{ 0xFFFFFF80u, 0x7D27B500u },
		{ 0xFFFFFFFFu, 0xD040CBA6u },
		{ 0xFFFFFFFFu, 0x7D27B540u }
	};
	const uint32 ip = address.m_adr.GetIPHostByteOrder();
	for ( int i = 0; i < ARRAYSIZE( ranges ); ++i )
		if ( ( ip & ranges[ i ].mask ) == ranges[ i ].prefix )
			return true;
	return false;
}

bool ShouldShowServerGraphic()
{
	// Official 0x1056D000, including the historical broadcast restrictions.
	C_CSPlayer *local = C_CSPlayer::GetLocalCSPlayer();
	if ( !local )
		return false;
	const bool demo = engine->IsPlayingDemo();
	const CDemoPlaybackParameters_t *parameters = demo ? engine->GetDemoPlaybackParameters() : NULL;
	if ( !engine->IsHLTV() || ( demo && !( parameters && parameters->m_bPlayingLiveRemoteBroadcast ) ) )
		return local->GetTeamNumber() != TEAM_SPECTATOR;
	if ( !demo )
	{
		INetChannelInfo *channel = engine->GetNetChannelInfo();
		netadr_t address;
		return !channel || !address.SetFromString( channel->GetAddress(), false ) || !address.IsReservedAdr();
	}
	const uint32 broadcastTime = uint32( parameters->m_uiLiveMatchID >> 31 );
	if ( broadcastTime - 1550021934u <= 0x192D93u )
	{
		const uint32 account = steamapicontext && steamapicontext->SteamUser() ?
			steamapicontext->SteamUser()->GetSteamID().GetAccountID() : 0;
		static const uint32 restrictedAccounts[] =
		{
			208477, 24715681, 101899732, 103424599, 103578852, 105489049,
			121363461, 254223959, 0x1096A3EA, 0x1507F342, 356030554
		};
		for ( int i = 0; i < ARRAYSIZE( restrictedAccounts ); ++i )
			if ( account == restrictedAccounts[ i ] )
				return false;
	}
	return true;
}

} // namespace


void CUiComponent_MatchStats::ShouldShow( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1056D3A0.
	ReturnBool( args, CSGameRules() && CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() &&
		m_bShow && CCSGameRules::GetMaxPlayers() <= 10 );
}
void CUiComponent_MatchStats::GetDesiredPage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, m_nCurrentPage );
}
void CUiComponent_MatchStats::SetCurrentPage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !args.Length() || !args[ 0 ]->IsString() )
		return;
	v8::String::Utf8Value name( args[ 0 ] );
	m_nCurrentPage = 0;
	for ( int i = 0; i < STAT_COUNT; ++i )
	{
		if ( !s_matchStats[ i ].chart )
			continue;
		if ( *name && !V_strcmp( *name, s_matchStats[ i ].name ) )
			break;
		++m_nCurrentPage;
	}
	if ( GetClientMode() )
		GetClientMode()->GraphPageChanged();
	ReturnInt( args, m_nCurrentPage );
}
void CUiComponent_MatchStats::DoesSupportOvertimeStats( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnBool( args, engine->GetEngineBuildNumber() >= 13652 );
}
void CUiComponent_MatchStats::ShouldShowSpecStats( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnBool( args, cl_spec_stats.GetBool() && CSGameRules() &&
		CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() );
}
void CUiComponent_MatchStats::GetRangeCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, MatchStatSelectionCount( false ) );
}
void CUiComponent_MatchStats::GetRangeNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const char *name = MatchStatSelectionName( args.Length() ? args[ 0 ]->Int32Value() : -1, false );
	if ( name )
		ReturnString( args, name );
}
void CUiComponent_MatchStats::GetRangeMin( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, MatchStatArgument( args ) >= 0 ? 0 : -1 );
}
void CUiComponent_MatchStats::GetRangeMax( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const int stat = MatchStatArgument( args );
	if ( stat < 0 )
		return;
	int largest = 0;
	for ( int i = 1; g_PR && i <= MAX_PLAYERS; ++i )
	{
		if ( !g_PR->IsConnected( i ) || g_PR->GetTeam( i ) <= TEAM_SPECTATOR )
			continue;
		for ( int round = 0; round < MAX_MATCH_STATS_ROUNDS; ++round )
			largest = MAX( largest, MatchStatPoint( stat, i, round ) );
	}
	const int step = s_matchStats[ stat ].step;
	ReturnInt( args, largest > 0 ? ( ( largest - 1 ) / step + 1 ) * step : 0 );
}
void CUiComponent_MatchStats::GetDomainMax( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, MAX_MATCH_STATS_ROUNDS );
}
void CUiComponent_MatchStats::GetDataSeriesPointCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !C_CSPlayer::GetLocalCSPlayer() || !CSGameRules() )
		return;
	const int stat = MatchStatArgument( args );
	const int player = args.Length() > 1 ? args[ 1 ]->Int32Value() : 0;
	ReturnInt( args, CanReadMatchStatTeam( stat, g_PR ? g_PR->GetTeam( player ) : TEAM_UNASSIGNED ) ?
		MIN( CurrentMatchStatRound(), MAX_MATCH_STATS_ROUNDS ) : 0 );
}
void CUiComponent_MatchStats::GetDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !C_CSPlayer::GetLocalCSPlayer() )
		return;
	const int stat = MatchStatArgument( args );
	const int player = args.Length() > 1 ? args[ 1 ]->Int32Value() : 0;
	const int round = args.Length() > 2 ? args[ 2 ]->Int32Value() : -1;
	ReturnInt( args, CanReadMatchStatTeam( stat, g_PR ? g_PR->GetTeam( player ) : TEAM_UNASSIGNED ) ?
		MatchStatPoint( stat, player, round ) : -1 );
}
void CUiComponent_MatchStats::GetTeamDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const int stat = MatchStatArgument( args );
	const int team = args.Length() > 1 ? args[ 1 ]->Int32Value() : TEAM_UNASSIGNED;
	const int round = args.Length() > 2 ? args[ 2 ]->Int32Value() : -1;
	if ( !C_CSPlayer::GetLocalCSPlayer() || ( team != TEAM_TERRORIST && team != TEAM_CT ) || round < 0 )
		return;
	int value = 0, count = 0;
	if ( CanReadMatchStatTeam( stat, team ) )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
			if ( player && player->GetTeamNumber() == team )
			{
				value += MatchStatPoint( stat, i, round );
				++count;
			}
		}
	}
	// Official 0x1056E130 returns the integer per-player average.
	ReturnInt( args, count ? value / count : 0 );
}
void CUiComponent_MatchStats::GetRoundsInFirstHalf( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ConVarRef maxRounds( "mp_maxrounds" );
	ConVarRef halftime( "mp_halftime" );
	const int rounds = maxRounds.IsValid() ? maxRounds.GetInt() : 0;
	ReturnInt( args, CSGameRules() && halftime.GetBool() ? rounds / 2 : rounds );
}
void CUiComponent_MatchStats::GetSpecStatCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, cl_spec_stats.GetBool() ? MatchStatSelectionCount( true ) : 0 );
}
void CUiComponent_MatchStats::GetSpecStatNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !cl_spec_stats.GetBool() )
	{
		ReturnInt( args, 0 );
		return;
	}
	const char *name = MatchStatSelectionName( args.Length() ? args[ 0 ]->Int32Value() : -1, true );
	if ( name )
		ReturnString( args, name );
}
void CUiComponent_MatchStats::GetSpecStatValueForCurrentTarget( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1056EB00.
	if ( !cl_spec_stats.GetBool() )
	{
		ReturnInt( args, 0 );
		return;
	}
	C_CSPlayer *local = C_CSPlayer::GetLocalCSPlayer();
	C_CSPlayer *target = local ? ToCSPlayer( local->GetObserverTarget() ) : NULL;
	if ( !target )
		return;
	const int round = args.Length() > 1 ? args[ 1 ]->Int32Value() : -1;
	ReturnInt( args, MatchStatPoint( MatchStatArgument( args ), target->entindex(), round ) );
}
void CUiComponent_MatchStats::GetTotalStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !CSGameRules() || !CSGameRules()->IsPlayingCoopMission() )
		return;
	const int stat = MatchStatArgument( args );
	const int round = args.Length() > 1 ? args[ 1 ]->Int32Value() : -1;
	int value = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( player && player->GetTeamNumber() == TEAM_CT )
			value += MatchStatPoint( stat, i, round );
	}
	ReturnInt( args, value );
}
void CUiComponent_MatchStats::GetAverageStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !CSGameRules() || !CSGameRules()->IsPlayingCoopMission() )
		return;
	const int stat = MatchStatArgument( args );
	const int round = args.Length() > 1 ? args[ 1 ]->Int32Value() : -1;
	int value = 0, count = 0;
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( player && player->GetTeamNumber() == TEAM_CT )
		{
			value += MatchStatPoint( stat, i, round );
			++count;
		}
	}
	args.GetReturnValue().Set( v8::Number::New( args.GetIsolate(), count ? double( value ) / count : 0.0 ) );
}
void CUiComponent_MatchStats::GetSeasonMapCategory( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1056EE10. These are the build-730 season categories.
	if ( !CSGameRules() || !CSGameRules()->IsValveDS() )
		return;
	const char *map = engine->GetLevelNameShort();
	struct SeasonMap { const char *name; unsigned int bit; };
	static const SeasonMap maps[] =
	{
		{ "de_dust2", 2 }, { "de_mirage", 128 }, { "de_inferno", 16 },
		{ "de_cache", 4096 }, { "de_cbble", 0x200000 }, { "de_austria", 0x2000 },
		{ "de_subzero", 0x8000 }, { "de_biome", 0x4000 }, { "de_zoo", 0x20000 },
		{ "de_abbey", 0x10000 }, { "de_train", 4 }, { "de_overpass", 0x100000 },
		{ "de_nuke", 32 }, { "de_canals", 0x400000 }, { "cs_agency", 0x80000 },
		{ "cs_office", 256 }, { "cs_italy", 512 }, { "cs_assault", 1024 }, { "cs_militia", 2048 }
	};
	for ( int i = 0; map && *map && i < ARRAYSIZE( maps ); ++i )
	{
		if ( V_stricmp( map, maps[ i ].name ) )
			continue;
		if ( maps[ i ].bit & 0x1010B6 )
			ReturnString( args, "competitive" );
		else if ( maps[ i ].bit & 0x4A049 )
			ReturnString( args, "operation" );
		return;
	}
}
void CUiComponent_MatchStats::GetCoopQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, CSGameRules() && CSGameRules()->IsPlayingCooperativeGametype() ?
		CSGameRules()->GetActiveServerQuestID() : 0 );
}
void CUiComponent_MatchStats::IsServerQuestEligible( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnBool( args, CSGameRules() && CSGameRules()->IsQuestEligible() && !engine->IsHLTV() );
}
void CUiComponent_MatchStats::IsTournamentMatch( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const char *name = CSGameRules() ? CSGameRules()->GetTournamentEventName() : NULL;
	ReturnBool( args, name && *name );
}
void CUiComponent_MatchStats::IsServerWhitelistedValveOfficial( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnBool( args, IsWhitelistedValveServer() );
}
void CUiComponent_MatchStats::IsConnectedToCommunityServer( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnBool( args, engine->IsConnected() && !engine->IsHLTV() && !engine->IsPlayingDemo() &&
		!engine->IsClientLocalToActiveServer() && !IsWhitelistedValveServer() );
}
void CUiComponent_MatchStats::GetUiExperienceType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( engine->IsHLTV() )
	{
		const CDemoPlaybackParameters_t *parameters = engine->GetDemoPlaybackParameters();
		ReturnString( args, !engine->IsPlayingDemo() ||
			( parameters && parameters->m_bPlayingLiveRemoteBroadcast ) ? "GOTV" : "demo" );
	}
	else
	{
		ReturnString( args, engine->IsInGame() ? "ingame" : "" );
	}
}
void CUiComponent_MatchStats::GetServerGraphic1Name( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( C_CSPlayer::GetLocalCSPlayer() )
		ReturnString( args, cl_server_graphic1_enable.GetBool() || ShouldShowServerGraphic() ?
			sv_server_graphic1.GetString() : "" );
}
void CUiComponent_MatchStats::GetServerGraphic2Name( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( C_CSPlayer::GetLocalCSPlayer() )
		ReturnString( args, cl_server_graphic2_enable.GetBool() || ShouldShowServerGraphic() ?
			sv_server_graphic2.GetString() : "" );
}
void CUiComponent_MatchStats::GetServerWebsiteURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1056F6D0: MOTD URL, optionally opened through Steam's link filter.
	const char *url = "";
	if ( engine->IsConnected() && !engine->IsPlayingDemo() &&
		C_CSPlayer::GetLocalCSPlayer() && g_pStringTableInfoPanel )
	{
		const int index = g_pStringTableInfoPanel->FindStringIndex( "motd" );
		if ( index != INVALID_STRING_INDEX )
		{
			int length = 0;
			const char *data = ( const char * )g_pStringTableInfoPanel->GetStringUserData( index, &length );
			if ( data && length >= 9 && length <= 2047 && data[ 0 ] && data[ length - 1 ] == '\0' &&
				( !V_strnicmp( data, "http://", 7 ) || !V_strnicmp( data, "https://", 8 ) ) )
				url = data;
		}
	}
	if ( *url && args.Length() && args[ 0 ]->IsBoolean() && args[ 0 ]->BooleanValue() &&
		steamapicontext && steamapicontext->SteamFriends() )
	{
		char filteredURL[ 2304 ];
		const char *host = CommandLine()->FindParm( "-perfectworld" ) ?
			"community.csgo.com.cn" : "steamcommunity.com";
		V_snprintf( filteredURL, sizeof( filteredURL ), "https://%s/linkfilter/?url=%s", host, url );
		steamapicontext->SteamFriends()->ActivateGameOverlayToWebPage( filteredURL );
	}
	ReturnString( args, url );
}
void CUiComponent_MatchStats::GetMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnString( args, engine->GetMapGroupName() );
}
void CUiComponent_MatchStats::GetMap( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnString( args, engine->GetLevelName() );
}
void CUiComponent_MatchStats::GetGameMode( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnString( args, g_pGameTypes ? g_pGameTypes->GetGameModeFromInt(
		g_pGameTypes->GetCurrentGameType(), g_pGameTypes->GetCurrentGameMode() ) : "" );
}
void CUiComponent_MatchStats::GetPlayerStatsJSO( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !args.Length() || !args[ 0 ]->IsString() )
		return;
	v8::String::Utf8Value xuid( args[ 0 ] );
	const int player = CUiComponent_GameState::GetInstance()->GetPlayerIndex( *xuid ? *xuid : "" );
	v8::Local< v8::Object > result = v8::Object::New( args.GetIsolate() );
	const bool totals = engine->GetEngineBuildNumber() >= 13659;
	const int round = MAX( CurrentMatchStatRound() - 1, 0 );
	for ( int i = 0; i < STAT_COUNT; ++i )
	{
		if ( totals && !s_matchStats[ i ].total )
			continue;
		const int value = totals ? MatchStatTotal( i, player ) : MatchStatPoint( i, player, round );
		result->Set( v8::String::NewFromUtf8( args.GetIsolate(), s_matchStats[ i ].name ),
			v8::Number::New( args.GetIsolate(), value ) );
	}
	args.GetReturnValue().Set( result );
}

void CUiComponent_MatchStats::GetPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D750; spectators are excluded.
	int nCount = 0;
	if ( g_PR )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
			if ( g_PR->IsConnected( i ) && g_PR->GetTeam( i ) > TEAM_SPECTATOR )
				++nCount;
	}
	ReturnInt( args, nCount );
}

void CUiComponent_MatchStats::GetHumanPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D7C0.
	int nCount = 0;
	if ( g_PR )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
			if ( g_PR->IsConnected( i ) && g_PR->GetTeam( i ) > TEAM_SPECTATOR && !g_PR->IsFakePlayer( i ) )
				++nCount;
	}
	ReturnInt( args, nCount );
}

void CUiComponent_MatchStats::GetPlayerByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D850; dense ordinal to entity index.
	int nOrdinal = args.Length() ? args[ 0 ]->Int32Value() : -1;
	if ( g_PR && nOrdinal >= 0 )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			if ( g_PR->IsConnected( i ) && g_PR->GetTeam( i ) > TEAM_SPECTATOR && nOrdinal-- == 0 )
			{
				ReturnInt( args, i );
				return;
			}
		}
	}
	ReturnInt( args, -1 );
}

void CUiComponent_MatchStats::GetPlayerXuid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D8F0.
	const int nPlayer = args.Length() ? args[ 0 ]->Int32Value() : 0;
	char szXuid[ 32 ];
	const uint64 nDisplayXuid = PlayerAvatar_GetDisplayXuid( nPlayer );
	V_snprintf( szXuid, sizeof( szXuid ), "%llu", nDisplayXuid ? nDisplayXuid : ( g_PR ? g_PR->GetXuid( nPlayer ) : 0ULL ) );
	ReturnString( args, szXuid );
}

void CUiComponent_MatchStats::GetMVPXuid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D970.
	static char s_szXuid[ 32 ] = "";
	CCSGO_HudWinPanel *pWinPanel = GET_HUDELEMENT( CCSGO_HudWinPanel );
	if ( pWinPanel && g_PR )
	{
		const uint64 nDisplayXuid = PlayerAvatar_GetDisplayXuid( pWinPanel->m_iMVP );
		V_snprintf( s_szXuid, sizeof( s_szXuid ), "%llu", nDisplayXuid ? nDisplayXuid : g_PR->GetXuid( pWinPanel->m_iMVP ) );
	}
	ReturnString( args, s_szXuid );
}

void CUiComponent_MatchStats::GetPlayerIndexForXUID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056D9F0.
	if ( !args.Length() || !args[ 0 ]->IsString() )
		return;
	v8::String::Utf8Value szXuid( args[ 0 ] );
	const uint64 nRequestedXuid = ( uint64 )Q_atoi64( *szXuid ? *szXuid : "" );
	if ( PlayerAvatar_IsDisplayXuid( nRequestedXuid ) )
	{
		ReturnInt( args, PlayerAvatar_GetPlayerIndex( nRequestedXuid ) );
		return;
	}
	CSteamID steamID( nRequestedXuid );
	const XUID nXuid = steamID.IsValid() && steamID.BIndividualAccount() ? steamID.ConvertToUint64() : 0;
	if ( g_PR && engine->IsConnected() )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			if ( g_PR->IsConnected( i ) && g_PR->GetXuid( i ) == nXuid )
			{
				ReturnInt( args, i );
				return;
			}
		}
	}
	ReturnInt( args, 0 );
}

void CUiComponent_MatchStats::GetPlayerTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056DB40.
	const int nPlayer = args.Length() ? args[ 0 ]->Int32Value() : 0;
	ReturnInt( args, g_PR ? g_PR->GetTeam( nPlayer ) : TEAM_UNASSIGNED );
}

void CUiComponent_MatchStats::GetRoundPlayersAlive_T( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056E2B0; one-based completed round.
	const int nRound = args.Length() ? args[ 0 ]->Int32Value() : 0;
	if ( !CSGameRules() || nRound < 1 || nRound >= MAX_MATCH_STATS_ROUNDS )
		return;
	const int nAlive = CSGameRules()->m_iMatchStats_PlayersAlive_T.Get( nRound - 1 );
	ReturnInt( args, nAlive == 63 ? -1 : nAlive );
}

void CUiComponent_MatchStats::GetRoundPlayersAlive_CT( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056E300.
	const int nRound = args.Length() ? args[ 0 ]->Int32Value() : 0;
	if ( !CSGameRules() || nRound < 1 || nRound >= MAX_MATCH_STATS_ROUNDS )
		return;
	const int nAlive = CSGameRules()->m_iMatchStats_PlayersAlive_CT.Get( nRound - 1 );
	ReturnInt( args, nAlive == 63 ? -1 : nAlive );
}

void CUiComponent_MatchStats::GetRoundWinResult( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1056E350 / result table 0x10C92AEC.
	const int nRound = args.Length() ? args[ 0 ]->Int32Value() : 0;
	if ( !CSGameRules() || nRound < 1 || nRound >= MAX_MATCH_STATS_ROUNDS )
		return;
	static const char *s_pszResults[] = { "", "ct_win_elimination", "ct_win_rescue", "ct_win_defuse", "ct_win_time", "t_win_elimination", "t_win_bomb", "t_win_time" };
	const int nResult = CSGameRules()->m_iMatchStats_RoundResults.Get( nRound - 1 );
	ReturnString( args, nResult > 0 && nResult < ARRAYSIZE( s_pszResults ) ? s_pszResults[ nResult ] : "" );
}
