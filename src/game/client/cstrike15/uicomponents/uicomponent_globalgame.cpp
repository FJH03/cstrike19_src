//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_GlobalGame -- generated from _official_api_730/api_spec.json.
// JS global object: GlobalGameAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_globalgame.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_GlobalGame )
SF_COMPONENT_API_DEF_END( CUiComponent_GlobalGame )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_GlobalGame )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_GlobalGame, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_GlobalGame, description )
#include "uicomponent_globalgame.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_GlobalGame )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_GlobalGame, GlobalGame, "GlobalGame (generated placeholders)" )

CUiComponent_GlobalGame::CUiComponent_GlobalGame()
{
}

CUiComponent_GlobalGame::~CUiComponent_GlobalGame()
{
}

void CUiComponent_GlobalGame::GetState( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_GlobalGame::GetGlobalPoints( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_GlobalGame::Commit( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

