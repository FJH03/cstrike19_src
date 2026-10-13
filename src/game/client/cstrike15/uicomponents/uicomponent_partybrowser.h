//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_PartyBrowser -- generated from _official_api_730/api_spec.json.
// JS global object: PartyBrowserAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_PartyBrowser.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_PARTYBROWSER_H
#define UICOMPONENT_PARTYBROWSER_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_PartyBrowser : public CUiComponentGlobalInstanceHelper< CUiComponent_PartyBrowser >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_PartyBrowser );

public:
	void Refresh( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetSearchFilter( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetProgress( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSecondsAgoFinished( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetResultsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetXuidByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPartyType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPartySessionSetting( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPartyMembersCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPartyMemberXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ActionJoinParty( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetInvitesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetInviteXuidByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ClearInvite( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_PARTYBROWSER_H
