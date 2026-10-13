//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Predictions -- generated from _official_api_730/api_spec.json.
// JS global object: PredictionsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Predictions.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_PREDICTIONS_H
#define UICOMPONENT_PREDICTIONS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Predictions : public CUiComponentGlobalInstanceHelper< CUiComponent_Predictions >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Predictions );

public:
	void GetEventSectionsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEventSectionIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionDesc( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionIsActive( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionCanPick( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionGroupsLockedCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionTeamStatus( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionGroupsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionGroupIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupDesc( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupPicksCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupPickTypeByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupCanPick( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupPickWorth( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupRemainingPredictionSeconds( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupTeamsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupTeamsPickableCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupTeamIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupTeamScoreByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupTeamIsCorrectPickByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupCorrectPicksByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamFlag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamTag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayersCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexSteamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexNick( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexFlag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexLocation( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexDesc( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamPlayerByIndexAge( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionMatchesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSectionMatchByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupMatchesLiveCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyPredictionsLoaded( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyPredictionTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFakeItemIDToRepresentTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFakeItemIDToRepresentPlayerID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyPredictionItemIDForTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyPredictionItemIDEventSectionIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetMyPredictionUsingItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyPredictionsTotalPoints( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRequiredPredictionsPointsBronze( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRequiredPredictionsPointsSilver( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRequiredPredictionsPointsGold( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerNick( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerCode( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerDOB( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerAge( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerGeo( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerTeamIDForEventID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayerStatForEventID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayersForEventIDTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayersSortedStatsListerCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProPlayersSortedStatsListerAccount( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_PREDICTIONS_H
