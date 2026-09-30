//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing game types / modes / map groups.
// JS global object: GameTypesAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_GameTypes.md); data comes from GameModes.txt.
//
//=============================================================================//

#ifndef UICOMPONENT_GAMETYPES_H
#define UICOMPONENT_GAMETYPES_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_GameTypes : public CUiComponentGlobalInstanceHelper< CUiComponent_GameTypes >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_GameTypes );

public:
	// C++ entry point used by csgo_chat.cpp (attribute of a map group)
	const char *GetMapGroupAttribute( const char *szMapGroup, const char *szAttribute );

	// JS API (all raw; the official build 730 registers these as v8 functions)
	void GetGameModeFromInts( const v8::FunctionCallbackInfo< v8::Value > &args );					// [TODO RE]
	void GetGameTypeAttribute( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGameModeType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGameModeAttribute( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapGroupsCountByGameTypeModePlay( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapGroupByGameTypeModePlayIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapGroupAttribute( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapGroupAttributeSubKeys( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapsCountByMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapByMapGroupAndIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMapAttribute( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFriendlyMapName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveSeasionIndexValue( const v8::FunctionCallbackInfo< v8::Value > &args );			// [TODO RE]
	void GetActiveSeasionCodeName( const v8::FunctionCallbackInfo< v8::Value > &args );				// [TODO RE]
	void GetRankTypeFromGameMode( const v8::FunctionCallbackInfo< v8::Value > &args );				// [TODO RE]
	void GetSkirmishIdFromInternalName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCurrentSkirmishId( const v8::FunctionCallbackInfo< v8::Value > &args );					// [TODO RE]
	void GetSkirmishInternalName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSkirmishGameMode( const v8::FunctionCallbackInfo< v8::Value > &args );					// [TODO RE]
	void GetSkirmishName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSkirmishRules( const v8::FunctionCallbackInfo< v8::Value > &args );						// [TODO RE]
	void GetSkirmishDesc( const v8::FunctionCallbackInfo< v8::Value > &args );						// [TODO RE]
	void GetSkirmishDetails( const v8::FunctionCallbackInfo< v8::Value > &args );					// [TODO RE]
	void GetSkrimishIcon( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCustomBotDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetCustomBotDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetConfig( const v8::FunctionCallbackInfo< v8::Value > &args );

private:
	KeyValues * GetGameModesKV();

	const char *GetGameModeTypeInternal( const char *szGameMode );
	const char *GetGameModeAttributeInternal( const char *szGameType, const char *szGameMode, const char *szAttribute );
	const char *GetMapGroupAttributeSubKeysInternal( const char *szMapGroup, const char *szAttribute );
	KeyValues *FindSkirmishMapGroupById( int nSkirmishId );

	KeyValues *m_pGameModesKV;
};

#endif // UICOMPONENT_GAMETYPES_H
