//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_MatchDraft -- generated from _official_api_730/api_spec.json.
// JS global object: MatchDraftAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_MatchDraft.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_MATCHDRAFT_H
#define UICOMPONENT_MATCHDRAFT_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_MatchDraft : public CUiComponentGlobalInstanceHelper< CUiComponent_MatchDraft >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_MatchDraft );

public:
	void GetDraft( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngamePhase( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngamePhaseSecondsRemaining( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameTeamToActNow( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameTeamWithFirstChoice( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameTeamStartingCT( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameMapIdsList( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameMapIdState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameMyVoteInSlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameXuidsForVote( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetIngameWinningVotes( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ActionIngameCastMyVote( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEventID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStageID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapCurIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFirstVetoTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryActiveIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntriesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryMap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryMapChoiceTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryCTTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDraftEntryCTChoiceTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void UploadFirstVetoTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void UploadDraftEntryMap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void UploadDraftEntryCTTeamID( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_MATCHDRAFT_H
