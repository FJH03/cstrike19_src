//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Teammates -- generated from _official_api_730/api_spec.json.
// JS global object: TeammatesAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Teammates.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_TEAMMATES_H
#define UICOMPONENT_TEAMMATES_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Teammates : public CUiComponentGlobalInstanceHelper< CUiComponent_Teammates >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Teammates );

public:
	void Refresh(  );
	int GetSecondsAgoFinished(  );
	const char * GetCoPlayerTime( const char * arg0 );
	bool GetCoPlayerInCSGO( const char * arg0 );
	int GetCount(  );
	const char * GetXuidByIndex( int arg0 );
};

#endif // UICOMPONENT_TEAMMATES_H
