//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Overwatch -- generated from _official_api_730/api_spec.json.
// JS global object: OverwatchAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_overwatch.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Overwatch )
SF_COMPONENT_API_DEF_END( CUiComponent_Overwatch )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Overwatch )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Overwatch, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Overwatch, description )
#include "uicomponent_overwatch.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Overwatch )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Overwatch, Overwatch, "Overwatch (generated placeholders)" )

CUiComponent_Overwatch::CUiComponent_Overwatch()
{
}

CUiComponent_Overwatch::~CUiComponent_Overwatch()
{
}

void CUiComponent_Overwatch::GetAssignedCaseDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Overwatch::GetEvidencePreparationPercentage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Overwatch::StartDownloadingCaseEvidence( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Overwatch::GetEvidencePreparationError( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Overwatch::PlaybackEvidence( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Overwatch::SubmitCaseVerdict( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

