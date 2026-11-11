//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_MatchDraft -- generated from _official_api_730/api_spec.json.
// JS global object: MatchDraftAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_matchdraft.h"
#include "cliententitylist.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "panorama/uievent.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// Official Legacy client 10609D70: no arguments, emitted by the live
// CMapVetoPickController when its received draft state changes.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_IngameDraft_DraftUpdate );
DEFINE_PANORAMA_EVENT( PanoramaComponent_IngameDraft_DraftUpdate );

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_MatchDraft )
SF_COMPONENT_API_DEF_END( CUiComponent_MatchDraft )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_MatchDraft )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_MatchDraft, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_MatchDraft, description )
#include "uicomponent_matchdraft.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_MatchDraft )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_MatchDraft, MatchDraft, "Match drafting state." )

CUiComponent_MatchDraft::CUiComponent_MatchDraft()
{
}

CUiComponent_MatchDraft::~CUiComponent_MatchDraft()
{
}

static void CheckIngameDraftAvailability( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official Legacy 1025CB40 searches active CMapVetoPickController entities.
	// GetDraft 10608B10 and all GetIngame* functions leave their JS result
	// undefined when none exists. The 2019 client/server have no such entity;
	// do not replace the absent draft with a synthetic phase, map, or vote.
	if ( !engine || !engine->IsInGame() || !cl_entitylist ) return;
	for ( int i = 0; i <= cl_entitylist->GetHighestEntityIndex(); ++i )
	{
		C_BaseEntity *entity = cl_entitylist->GetBaseEntity( i );
		ClientClass *type = entity ? entity->GetClientClass() : NULL;
		if ( type && !entity->IsDormant() && !V_strcmp( type->m_pNetworkName, "CMapVetoPickController" ) )
		{
			// A future controller port must implement its received state and action
			// protocol before advertising an active draft to these scripts.
			args.GetIsolate()->ThrowException( v8::Exception::Error( v8::String::NewFromUtf8(
				args.GetIsolate(), "Ingame map drafting is unavailable in this client." ) ) );
			return;
		}
	}
}

void CUiComponent_MatchDraft::GetDraft( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// No GC tournament draft record is present in this offline client either.
	CheckIngameDraftAvailability( args );
}

// These are the real no-controller branches of Legacy 10609490..10609C95.
// The current protocol cannot provide the newer controller's received arrays.
#define MATCHDRAFT_NO_CONTROLLER_API( name ) \
	void CUiComponent_MatchDraft::name( const v8::FunctionCallbackInfo< v8::Value > &args ) \
	{ CheckIngameDraftAvailability( args ); }
MATCHDRAFT_NO_CONTROLLER_API( GetIngamePhase )
MATCHDRAFT_NO_CONTROLLER_API( GetIngamePhaseSecondsRemaining )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameTeamToActNow )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameTeamWithFirstChoice )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameTeamStartingCT )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameMapIdsList )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameMapIdState )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameMyVoteInSlot )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameXuidsForVote )
MATCHDRAFT_NO_CONTROLLER_API( GetIngameWinningVotes )
MATCHDRAFT_NO_CONTROLLER_API( ActionIngameCastMyVote )
#undef MATCHDRAFT_NO_CONTROLLER_API

void CUiComponent_MatchDraft::GetEventID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetStageID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetMapsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetMapCurIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetFirstVetoTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntryActiveIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntriesCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntryType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_MatchDraft::GetDraftEntryMap( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntryMapChoiceTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntryCTTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::GetDraftEntryCTChoiceTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::UploadFirstVetoTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::UploadDraftEntryMap( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_MatchDraft::UploadDraftEntryCTTeamID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

