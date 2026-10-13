//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Leaderboards -- generated from _official_api_730/api_spec.json.
// JS global object: LeaderboardsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Leaderboards.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_LEADERBOARDS_H
#define UICOMPONENT_LEADERBOARDS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Leaderboards : public CUiComponentGlobalInstanceHelper< CUiComponent_Leaderboards >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Leaderboards );

public:
	void GetState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void HowManyMinutesAgoCached( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Refresh( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryXuidByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryScoreByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryGlobalPctByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryDetailsHandleByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryScoreByXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryGlobalPctByXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEntryDetailsHandleByXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsScore( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchEntryStat( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsAccountEntriesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsAccountEntryByIndexSteamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsAccountEntryByIndexStat( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchScoreboardStatsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchScoreboardStatNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchScoreboardStatValueByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchScoreboardStatScoreByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDetailsMatchScoreboardStatScoreTotal( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_LEADERBOARDS_H
