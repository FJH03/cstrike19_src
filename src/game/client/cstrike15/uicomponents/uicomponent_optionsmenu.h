//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_OptionsMenu -- generated from _official_api_730/api_spec.json.
// JS global object: OptionsMenuAPI
//
// NOTE: all bodies are placeholders ([TODO RE]); see tools/gen_uicomponent.py
// and _official_api_730/SPEC_OptionsMenu.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_OPTIONSMENU_H
#define UICOMPONENT_OPTIONSMENU_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_OptionsMenu : public CUiComponentGlobalInstanceHelper< CUiComponent_OptionsMenu >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_OptionsMenu );

public:
	void RestoreKeybdMouseBindingDefaults(  );
	bool ShowSteamControllerBindingsPanel(  );
};

#endif // UICOMPONENT_OPTIONSMENU_H
