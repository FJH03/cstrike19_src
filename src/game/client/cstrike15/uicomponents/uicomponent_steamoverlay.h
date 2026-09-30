//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_SteamOverlay -- generated from _official_api_730/api_spec.json.
// JS global object: SteamOverlayAPI
//
// NOTE: all bodies are placeholders ([TODO RE]); see tools/gen_uicomponent.py
// and _official_api_730/SPEC_SteamOverlay.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_STEAMOVERLAY_H
#define UICOMPONENT_STEAMOVERLAY_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_SteamOverlay : public CUiComponentGlobalInstanceHelper< CUiComponent_SteamOverlay >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_SteamOverlay );

public:
	void IsEnabled( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OpenURL( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OpenInviteFriends( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OpenExternalBrowserURL( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ShowUserProfilePage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StartChatWithUser( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StartTradeWithUser( const v8::FunctionCallbackInfo< v8::Value > &args );
	void InteractWithUser( const v8::FunctionCallbackInfo< v8::Value > &args );
	void BPublic( const v8::FunctionCallbackInfo< v8::Value > &args );
	void BSignedInToFriends( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAppID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSteamCommunityURL( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSteamStoreURL( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CopyTextToClipboard( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_STEAMOVERLAY_H
