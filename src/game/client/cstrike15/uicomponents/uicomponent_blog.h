//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Blog -- generated from _official_api_730/api_spec.json.
// JS global object: BlogAPI
//
// NOTE: all bodies are placeholders ([TODO RE]); see tools/gen_uicomponent.py
// and _official_api_730/SPEC_Blog.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_BLOG_H
#define UICOMPONENT_BLOG_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Blog : public CUiComponentGlobalInstanceHelper< CUiComponent_Blog >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Blog );

public:
	void RequestRSSFeed(  );
};

#endif // UICOMPONENT_BLOG_H
