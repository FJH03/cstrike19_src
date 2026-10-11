//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing matchmaking lobby / session state.
// JS global object: LobbyAPI
//
// API surface reconstructed from the official build 730 client_panorama.dll
// (see _official_api_730/SPEC_Lobby.md). Methods marked [TODO RE] still need the
// official implementation reverse-engineered; they return safe defaults.
//
//=============================================================================//

#ifndef UICOMPONENT_LOBBY_H
#define UICOMPONENT_LOBBY_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"
#include "matchmaking/imatchframework.h"

#if defined ( PANORAMA_ENABLE )
// Events referenced by CCSGO_Chat and Panorama JS (see _official_api_730/SPEC_Lobby.md).
DECLARE_PANORAMA_EVENT1( PanoramaComponent_Lobby_PlayerJoined, const char * );
DECLARE_PANORAMA_EVENT1( PanoramaComponent_Lobby_PlayerRemoved, const char * );
#endif

class CUiComponent_Lobby : public CUiComponentGlobalInstanceHelper< CUiComponent_Lobby >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Lobby );

public:
	// Session lifecycle
	void CreateSession();														// [TODO RE]
	bool StartMatchmaking( const char *szTournament, const char *szMyTeam, const char *szOpponentTeam, const char *szStage );	// [TODO RE]
	void CloseSession();

	bool IsSessionActive();
	bool BInMatchmakingQueue();

	void UpdateSessionSettings( const v8::FunctionCallbackInfo< v8::Value > &args );
	bool BIsHost();
	void GetSessionSettings( const v8::FunctionCallbackInfo< v8::Value > &args );
	// Returns a validated copy for local play; caller owns it. Does not start a session.
	KeyValues *BuildOfflineLaunchSettings( int *pCandidateCount = NULL );

	// Maps
	void LaunchTrainingMap();
	void LaunchWarmupMap();
	uint32 GetMapWaitTimeInSeconds( const char *szGameMode, const char *szMapGroup );	// [TODO RE]
	uint32 GetPlayersInQueueForMap( const char *szGameMode, const char *szMapGroup );	// [TODO RE]

	// Party / players
	bool IsPartyMember( uint64 xuidSteamID );									// [TODO RE]
	void KickPlayer( const char *szSteamID );
	bool SetLocalPlayerReady( const char *szReason );							// [TODO RE]
	void StopMatchmaking();														// [TODO RE]
	uint32 GetTimeSpentMatchmaking();											// [TODO RE]
	void GetMatchmakingStatistics( const v8::FunctionCallbackInfo< v8::Value > &args );	// [TODO RE]
	const char *GetMatchmakingStatusString();
	uint32 GetReadyTimeRemainingSeconds();										// [TODO RE]
	uint64 GetHostSteamID();
	void ChangeTeammateColor();

private:
	IMatchSession * GetSession() const;
	KeyValues * GetSessionSettingsKV() const;
};

#endif // UICOMPONENT_LOBBY_H
