//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_UGC -- generated from _official_api_730/api_spec.json.
// JS global object: UGCAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_UGC.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_UGC_H
#define UICOMPONENT_UGC_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_UGC : public CUiComponentGlobalInstanceHelper< CUiComponent_UGC >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_UGC );

public:
	void IsDownloading( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapNiceName( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_UGC_H
