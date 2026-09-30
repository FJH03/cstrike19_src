//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_UGC -- generated from _official_api_730/api_spec.json.
// JS global object: UGCAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_ugc.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_UGC )
SF_COMPONENT_API_DEF_END( CUiComponent_UGC )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_UGC )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_UGC, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_UGC, description )
#include "uicomponent_ugc.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_UGC )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_UGC, UGC, "UGC (generated placeholders)" )

CUiComponent_UGC::CUiComponent_UGC()
{
}

CUiComponent_UGC::~CUiComponent_UGC()
{
}

void CUiComponent_UGC::IsDownloading( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_UGC::GetMapNiceName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

