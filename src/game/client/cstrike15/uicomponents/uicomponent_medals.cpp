//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Medals -- generated from _official_api_730/api_spec.json.
// JS global object: MedalsAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_medals.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Medals )
SF_COMPONENT_API_DEF_END( CUiComponent_Medals )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Medals )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Medals, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Medals, description )
#include "uicomponent_medals.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Medals )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Medals, Medals, "Medals (generated placeholders)" )

CUiComponent_Medals::CUiComponent_Medals()
{
}

CUiComponent_Medals::~CUiComponent_Medals()
{
}

void CUiComponent_Medals::GetAchievementMedalTypesCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Medals::GetMedalTypesCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Medals::GetMedalTypeByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Medals::GetMedalDescriptionByType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

