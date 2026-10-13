//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_GlobalGame -- generated from _official_api_730/api_spec.json.
// JS global object: GlobalGameAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_GlobalGame.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_GLOBALGAME_H
#define UICOMPONENT_GLOBALGAME_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_GlobalGame : public CUiComponentGlobalInstanceHelper< CUiComponent_GlobalGame >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_GlobalGame );

public:
	void GetState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGlobalPoints( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Commit( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_GLOBALGAME_H
