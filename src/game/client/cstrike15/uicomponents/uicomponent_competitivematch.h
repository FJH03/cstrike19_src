//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing competitive matchmaking state.
// JS global object: CompetitiveMatchAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_CompetitiveMatch.md and impl/CompetitiveMatchAPI.c).
//
//=============================================================================//

#ifndef UICOMPONENT_COMPETITIVEMATCH_H
#define UICOMPONENT_COMPETITIVEMATCH_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_CompetitiveMatch : public CUiComponentGlobalInstanceHelper< CUiComponent_CompetitiveMatch >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_CompetitiveMatch );

public:
	void HasOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRotatingOfficialMapGroupCurrentState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ActionReconnectToOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args );	// [TODO RE]
	void ActionAbandonOngoingMatch( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void ActionMatchmaking( const v8::FunctionCallbackInfo< v8::Value > &args );				// [TODO RE]
	void GetCooldownSecondsRemaining( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetCooldownType( const v8::FunctionCallbackInfo< v8::Value > &args );					// [TODO RE]
	void GetCooldownReason( const v8::FunctionCallbackInfo< v8::Value > &args );				// [TODO RE]
	void ActionAcknowledgePenalty( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
	void GetTournamentTeamCount( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
	void GetTournamentTeamNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetTournamentTeamTagByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetTournamentTeamFlagByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetTournamentTeamNameByID( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetTournamentTeamTagByID( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
	void GetTournamentTeamFlagByID( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	void GetTournamentStageCount( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
	void GetTournamentStageNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );	// [TODO RE]
	void GetScrimmageRankFromPips( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
};

#endif // UICOMPONENT_COMPETITIVEMATCH_H
