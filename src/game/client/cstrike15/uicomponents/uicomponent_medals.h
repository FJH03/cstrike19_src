//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Medals -- generated from _official_api_730/api_spec.json.
// JS global object: MedalsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Medals.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_MEDALS_H
#define UICOMPONENT_MEDALS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Medals : public CUiComponentGlobalInstanceHelper< CUiComponent_Medals >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Medals );

public:
	void GetAchievementMedalTypesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMedalTypesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMedalTypeByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMedalDescriptionByType( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_MEDALS_H
