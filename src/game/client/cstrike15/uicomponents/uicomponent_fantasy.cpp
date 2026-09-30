//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Fantasy -- generated from _official_api_730/api_spec.json.
// JS global object: FantasyAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_fantasy.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Fantasy )
SF_COMPONENT_API_DEF_END( CUiComponent_Fantasy )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Fantasy )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Fantasy, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Fantasy, description )
#include "uicomponent_fantasy.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Fantasy )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Fantasy, Fantasy, "Fantasy (generated placeholders)" )

CUiComponent_Fantasy::CUiComponent_Fantasy()
{
}

CUiComponent_Fantasy::~CUiComponent_Fantasy()
{
}

void CUiComponent_Fantasy::GetMyFantasyTeamsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::GetMyFantasyTeamAtIndexSectionID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::GetMyFantasyTeamIndexForSectionID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::ComputeProPlayerMatchFantasyScore( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::GetMyFantasyTeamAtIndexPicks( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::SetMyFantasyTeamPicksForSectionID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Fantasy::GetMyFantasyTeamTrophyItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

