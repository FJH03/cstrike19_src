//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing end-of-match / scoreboard statistics.
// JS global object: MatchStatsAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// Statistics and graph state recovered from the official build.
//
//=============================================================================//

#ifndef UICOMPONENT_MATCHSTATS_H
#define UICOMPONENT_MATCHSTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_MatchStats : public CUiComponentGlobalInstanceHelper< CUiComponent_MatchStats >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_MatchStats );

public:
	void SetShow( bool show ) { m_bShow = show; }
	bool IsShown() const { return m_bShow; }
	void SetCurrentPageIndex( int page ) { m_nCurrentPage = page; }
	int GetCurrentPageIndex() const { return m_nCurrentPage; }
	void ShouldShow( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDesiredPage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetCurrentPage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DoesSupportOvertimeStats( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ShouldShowSpecStats( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRangeCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRangeNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRangeMin( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRangeMax( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDomainMax( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetHumanPlayerCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMVPXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerIndexForXUID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDataSeriesPointCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamDataSeriesPointByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRoundPlayersAlive_T( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRoundPlayersAlive_CT( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRoundWinResult( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRoundsInFirstHalf( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPlayerStatsJSO( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSpecStatCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSpecStatNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSpecStatValueForCurrentTarget( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTotalStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAverageStatValueForCoopTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSeasonMapCategory( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGameMode( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCoopQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsServerQuestEligible( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsTournamentMatch( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsServerWhitelistedValveOfficial( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsConnectedToCommunityServer( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetUiExperienceType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetServerGraphic1Name( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetServerGraphic2Name( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetServerWebsiteURL( const v8::FunctionCallbackInfo< v8::Value > &args );

private:
	bool m_bShow;
	int m_nCurrentPage;
	// Raw JavaScript return helpers.
	void ReturnString( const v8::FunctionCallbackInfo< v8::Value > &args, const char *szValue );
	void ReturnInt( const v8::FunctionCallbackInfo< v8::Value > &args, int nValue );
	void ReturnBool( const v8::FunctionCallbackInfo< v8::Value > &args, bool bValue );
	void ReturnEmptyObject( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_MATCHSTATS_H
