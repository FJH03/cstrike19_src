//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Workshop -- generated from _official_api_730/api_spec.json.
// JS global object: WorkshopAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_workshop.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Workshop )
SF_COMPONENT_API_DEF_END( CUiComponent_Workshop )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Workshop )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Workshop, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Workshop, description )
#include "uicomponent_workshop.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Workshop )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Workshop, Workshop, "Workshop (generated placeholders)" )

CUiComponent_Workshop::CUiComponent_Workshop()
{
}

CUiComponent_Workshop::~CUiComponent_Workshop()
{
}

// [TODO RE]
int CUiComponent_Workshop::GetNumSubscribedMaps(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Workshop::GetSubscribedMapID( int arg0 )
{
	return ""; // [TODO RE]
}

void CUiComponent_Workshop::GetWorkshopMapInfo( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

