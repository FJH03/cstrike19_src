//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_DataGraph -- generated from _official_api_730/api_spec.json.
// JS global object: DataGraphAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_DataGraph.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_DATAGRAPH_H
#define UICOMPONENT_DATAGRAPH_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_DataGraph : public CUiComponentGlobalInstanceHelper< CUiComponent_DataGraph >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_DataGraph );

public:
	void GetGraphsVersion( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ActionSwitchGraphAtIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphColor( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphMin( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphMax( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphPointsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGraphPointValue( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_DATAGRAPH_H
