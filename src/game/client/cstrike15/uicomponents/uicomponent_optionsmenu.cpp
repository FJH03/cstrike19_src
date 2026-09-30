//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_OptionsMenu -- generated from _official_api_730/api_spec.json.
// JS global object: OptionsMenuAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_optionsmenu.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_OptionsMenu )
SF_COMPONENT_API_DEF_END( CUiComponent_OptionsMenu )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_OptionsMenu )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_OptionsMenu, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_OptionsMenu, description )
#include "uicomponent_optionsmenu.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_OptionsMenu )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_OptionsMenu, OptionsMenu, "OptionsMenu (generated placeholders)" )

CUiComponent_OptionsMenu::CUiComponent_OptionsMenu()
{
}

CUiComponent_OptionsMenu::~CUiComponent_OptionsMenu()
{
}

// [TODO RE]
void CUiComponent_OptionsMenu::RestoreKeybdMouseBindingDefaults(  )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
bool CUiComponent_OptionsMenu::ShowSteamControllerBindingsPanel(  )
{
	return false; // [TODO RE]
}

