//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_News -- generated from _official_api_730/api_spec.json.
// JS global object: NewsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_News.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_NEWS_H
#define UICOMPONENT_NEWS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_News : public CUiComponentGlobalInstanceHelper< CUiComponent_News >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_News );

public:
	void GetBlogTitle( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetBlogText( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayersOnline( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetServersOnline( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayersSearching( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveTournamentEventID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsNewClientAvailable( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCurrentActiveSurveyID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMySurveyVote( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SubmitMySurveyVote( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCurrentActiveAlertForUser( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_NEWS_H
