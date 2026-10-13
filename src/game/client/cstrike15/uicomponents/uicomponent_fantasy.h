//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Fantasy -- generated from _official_api_730/api_spec.json.
// JS global object: FantasyAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Fantasy.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_FANTASY_H
#define UICOMPONENT_FANTASY_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Fantasy : public CUiComponentGlobalInstanceHelper< CUiComponent_Fantasy >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Fantasy );

public:
	void GetMyFantasyTeamsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyFantasyTeamAtIndexSectionID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyFantasyTeamIndexForSectionID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ComputeProPlayerMatchFantasyScore( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyFantasyTeamAtIndexPicks( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetMyFantasyTeamPicksForSectionID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyFantasyTeamTrophyItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_FANTASY_H
