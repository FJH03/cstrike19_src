//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing competitive matchmaking state.
// JS global object: CompetitiveMatchAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_CompetitiveMatch.md).
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_competitivematch.h"
#include "panorama/csgo_panorama_script_bindings.h"

#include "matchmaking/imatchframework.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_CompetitiveMatch )
SF_COMPONENT_API_DEF_END( CUiComponent_CompetitiveMatch )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_CompetitiveMatch )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_CompetitiveMatch, description )
#include "uicomponent_competitivematch.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_CompetitiveMatch )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_CompetitiveMatch, CompetitiveMatch, "Competitive matchmaking state." )


//////////////////////////////////////////////////////////////////////////
//
// Construction
//

CUiComponent_CompetitiveMatch::CUiComponent_CompetitiveMatch()
{
}

CUiComponent_CompetitiveMatch::~CUiComponent_CompetitiveMatch()
{
}

//////////////////////////////////////////////////////////////////////////
//
// JS API
//

// [TODO RE] Official implementation queries the GC for an ongoing match and
// returns an object describing it; JS only needs a falsy value when there is none.
void CUiComponent_CompetitiveMatch::HasOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_CompetitiveMatch::GetRotatingOfficialMapGroupCurrentState( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Offline sessions have no rotation schedule. Panorama hides the timer for undefined.
}

// The remaining tournament / cooldown API is not needed for the main menu; return
// safe defaults until the official behaviour is reverse-engineered.
void CUiComponent_CompetitiveMatch::ActionReconnectToOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args )	{}
void CUiComponent_CompetitiveMatch::ActionAbandonOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args )		{}
void CUiComponent_CompetitiveMatch::ActionMatchmaking( const v8::FunctionCallbackInfo< v8::Value > &args )				{}
void CUiComponent_CompetitiveMatch::ActionAcknowledgePenalty( const v8::FunctionCallbackInfo< v8::Value > &args )		{}

void CUiComponent_CompetitiveMatch::GetCooldownSecondsRemaining( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_CompetitiveMatch::GetCooldownType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_CompetitiveMatch::GetCooldownReason( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_CompetitiveMatch::GetTournamentTeamCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_CompetitiveMatch::GetTournamentStageCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_CompetitiveMatch::GetScrimmageRankFromPips( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_CompetitiveMatch::GetTournamentTeamNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )	{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentTeamTagByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )	{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentTeamFlagByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )	{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentTeamNameByID( const v8::FunctionCallbackInfo< v8::Value > &args )		{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentTeamTagByID( const v8::FunctionCallbackInfo< v8::Value > &args )		{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentTeamFlagByID( const v8::FunctionCallbackInfo< v8::Value > &args )		{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
void CUiComponent_CompetitiveMatch::GetTournamentStageNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )	{ args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) ); }
