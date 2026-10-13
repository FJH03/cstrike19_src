//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Streams -- generated from _official_api_730/api_spec.json.
// JS global object: StreamsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Streams.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_STREAMS_H
#define UICOMPONENT_STREAMS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Streams : public CUiComponentGlobalInstanceHelper< CUiComponent_Streams >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Streams );

public:
	void GetStreamCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamViewersByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamUpdateStampByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamDisplayNameByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamTextDescriptionByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamPreviewImageByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamScaleformPreviewImageByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamLanguageByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamCountryByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamVideoFeedByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyTwitchTvState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void UpdateMyTwitchTvState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyTwitchTvChannel( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_STREAMS_H
