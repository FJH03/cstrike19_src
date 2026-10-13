//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_MatchInfo -- generated from _official_api_730/api_spec.json.
// JS global object: MatchInfoAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_MatchInfo.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_MATCHINFO_H
#define UICOMPONENT_MATCHINFO_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_MatchInfo : public CUiComponentGlobalInstanceHelper< CUiComponent_MatchInfo >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_MatchInfo );

public:
	void GetMatchState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTimestamp( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchMap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchDuration( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchSpectators( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchSkillGroup( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchOutcome( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchRoundScoreForTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchPlayerXuidByIndexForTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchShareToken( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchMetadataFullState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamsAreSwitchedFromStart( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentStageName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentTeamName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentTeamTag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchTournamentTeamFlag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void RequestMatchTournamentSouvenir( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchPlayerStat( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMatchPlayerRoundStats( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsLive( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanWatch( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanWatchHighlights( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanDownload( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanDelete( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Watch( const v8::FunctionCallbackInfo< v8::Value > &args );
	void WatchHighlights( const v8::FunctionCallbackInfo< v8::Value > &args );
	void WatchLowlights( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Download( const v8::FunctionCallbackInfo< v8::Value > &args );
	void Delete( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DownloadWithShareToken( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CancelDownloadingMatchAutoPlay( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_MATCHINFO_H
