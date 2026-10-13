//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_MatchList -- generated from _official_api_730/api_spec.json.
// JS global object: MatchListAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_MatchList.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_MATCHLIST_H
#define UICOMPONENT_MATCHLIST_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_MatchList : public CUiComponentGlobalInstanceHelper< CUiComponent_MatchList >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_MatchList );

public:
	void GetState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void HowManyMinutesAgoCached( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Refresh( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamHost( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamFlag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamChannel( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StartGOTVTheater( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_MATCHLIST_H
