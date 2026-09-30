//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Teammates -- generated from _official_api_730/api_spec.json.
// JS global object: TeammatesAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_teammates.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Teammates )
SF_COMPONENT_API_DEF_END( CUiComponent_Teammates )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Teammates )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Teammates, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Teammates, description )
#include "uicomponent_teammates.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Teammates )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Teammates, Teammates, "Teammates (generated placeholders)" )

CUiComponent_Teammates::CUiComponent_Teammates()
{
}

CUiComponent_Teammates::~CUiComponent_Teammates()
{
}

// [TODO RE]
void CUiComponent_Teammates::Refresh(  )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
int CUiComponent_Teammates::GetSecondsAgoFinished(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Teammates::GetCoPlayerTime( const char * arg0 )
{
	return ""; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Teammates::GetCoPlayerInCSGO( const char * arg0 )
{
	return false; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Teammates::GetCount(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Teammates::GetXuidByIndex( int arg0 )
{
	return ""; // [TODO RE]
}

