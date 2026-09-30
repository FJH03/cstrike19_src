//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Blog -- generated from _official_api_730/api_spec.json.
// JS global object: BlogAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_blog.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Blog )
SF_COMPONENT_API_DEF_END( CUiComponent_Blog )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Blog )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Blog, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Blog, description )
#include "uicomponent_blog.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Blog )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Blog, Blog, "Blog (generated placeholders)" )

CUiComponent_Blog::CUiComponent_Blog()
{
}

CUiComponent_Blog::~CUiComponent_Blog()
{
}

// [TODO RE]
void CUiComponent_Blog::RequestRSSFeed(  )
{
	// [TODO RE] placeholder body
}

