//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Workshop -- generated from _official_api_730/api_spec.json.
// JS global object: WorkshopAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Workshop.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_WORKSHOP_H
#define UICOMPONENT_WORKSHOP_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Workshop : public CUiComponentGlobalInstanceHelper< CUiComponent_Workshop >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Workshop );

public:
	int GetNumSubscribedMaps(  );
	const char * GetSubscribedMapID( int arg0 );
	void GetWorkshopMapInfo( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_WORKSHOP_H
