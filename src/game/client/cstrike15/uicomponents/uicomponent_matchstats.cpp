//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing end-of-match / scoreboard statistics.
// JS global object: MatchStatsAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_MatchStats.md). The official implementation is a
// large stats aggregator; for now every method returns a safe default so the
// scoreboard JS stops throwing. Each body is tagged with the expected JS type.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_matchstats.h"
#include "panorama/csgo_panorama_script_bindings.h"

#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "cs_gamerules.h"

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
// JS API -- placeholders (see SPEC_MatchStats.md for the official semantics)
//

void CUiComponent_MatchStats::ShouldShow( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::GetDesiredPage( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::SetCurrentPage( const v8::FunctionCallbackInfo< v8::Value > &args )				{}									// void (page)
void CUiComponent_MatchStats::DoesSupportOvertimeStats( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::ShouldShowSpecStats( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::GetRangeCount( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetRangeNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetRangeMin( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetRangeMax( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetDomainMax( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetHumanPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetMVPXuid( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetPlayerIndexForXUID( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnInt( args, -1 ); }			// int
void CUiComponent_MatchStats::GetPlayerTeam( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetDataSeriesPointCount( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnInt( args, 0 ); }			// number
void CUiComponent_MatchStats::GetTeamDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnInt( args, 0 ); }			// number
void CUiComponent_MatchStats::GetRoundPlayersAlive_T( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetRoundPlayersAlive_CT( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetRoundWinResult( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetRoundsInFirstHalf( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetSpecStatCount( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetSpecStatNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )		{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetSpecStatValueForCurrentTarget( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnInt( args, 0 ); }			// number
void CUiComponent_MatchStats::GetTotalStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnInt( args, 0 ); }			// number
void CUiComponent_MatchStats::GetAverageStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnInt( args, 0 ); }			// number
void CUiComponent_MatchStats::GetSeasonMapCategory( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetCoopQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::IsServerQuestEligible( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::IsTournamentMatch( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::IsServerWhitelistedValveOfficial( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::IsConnectedToCommunityServer( const v8::FunctionCallbackInfo< v8::Value > &args )	{ ReturnBool( args, false ); }		// bool
void CUiComponent_MatchStats::GetUiExperienceType( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnInt( args, 0 ); }			// int
void CUiComponent_MatchStats::GetServerGraphic1Name( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetServerGraphic2Name( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetServerWebsiteURL( const v8::FunctionCallbackInfo< v8::Value > &args )			{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetMap( const v8::FunctionCallbackInfo< v8::Value > &args )						{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetGameMode( const v8::FunctionCallbackInfo< v8::Value > &args )					{ ReturnString( args, "" ); }		// string
void CUiComponent_MatchStats::GetPlayerStatsJSO( const v8::FunctionCallbackInfo< v8::Value > &args )				{ ReturnEmptyObject( args ); }		// object

// Player enumeration: prefer the live player resource when available so the
// scoreboard shows real names/teams while the full stats aggregator is pending.
void CUiComponent_MatchStats::GetPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnInt( args, g_PR ? MAX_PLAYERS : 0 );
}

void CUiComponent_MatchStats::GetPlayerByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnString( args, "" );
}

void CUiComponent_MatchStats::GetPlayerXuid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	ReturnString( args, "" );
}
