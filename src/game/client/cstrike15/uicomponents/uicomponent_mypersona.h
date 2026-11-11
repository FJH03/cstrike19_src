//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the local player's persona / GC state.
// JS global object: MyPersonaAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_MyPersona.md and impl/MyPersonaAPI.c).
// Methods marked [TODO RE] are placeholders pending reverse-engineering.
//
//=============================================================================//

#ifndef UICOMPONENT_MYPERSONA_H
#define UICOMPONENT_MYPERSONA_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

// [CSGO2019] Offline build stand-in for the GC SO-cache "inventory arrived" notification: flips
// IsInventoryValid() and dispatches PanoramaComponent_MyPersona_InventoryUpdated to the UI. Called
// right after the main menu layout has been applied (see csgo_mainmenu.cpp).
void NotifyMyPersonaInventoryUpdatedToUI();

class CUiComponent_MyPersona : public CUiComponentGlobalInstanceHelper< CUiComponent_MyPersona >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_MyPersona );

public:
	const char *GetXuid();											// [RE] local XUID as string
	const char *GetName();											// [RE] local persona name
	const char *GetFriendCode();									// [RE]
	bool IsConnectedToGC();											// route-A: always true (no GC client in this build)
	const char *GetLauncherType();									// [RE] "steam" / "perfectworld"
	const char *GetMyBetaEnrollmentStatus();
	const char *GetLicenseType();									// "purchased" in this (GC-less) build
	void ActionBuyLicense();										// [TODO RE]
	void RequestAccountPrivacySettings();							// [TODO RE]
	bool IsInventoryValid();										// true once the inventory has been delivered to the UI
	int IsVacBanned();												// [TODO RE]
	int GetCompetitiveRank();										// [TODO RE]
	int GetCompetitiveWins();										// [TODO RE]
	const char *GetCompetitiveRankType();							// [RE]
	int GetCommendations( const char *szType );						// [TODO RE]
	void HintLoadPipRanks( const char *szTypes );					// [TODO RE]
	int GetPipRankCount( const char *szType );						// [RE]
	int GetPipRankWins( const char *szType );						// [TODO RE]
	int GetMyMedalRankByType( const char *szType );					// [TODO RE]
	const char *GetMyMedalAdditionalInfo( const char *szType );		// [TODO RE]
	int GetMyDisplayItemDefCount();									// [TODO RE]
	uint16 GetMyDisplayItemDefByIndex( int idx );					// [TODO RE]
	uint16 GetMyDisplayItemDefFeatured();							// [RE]
	int GetMyClanCount();											// [RE]
	uint64 GetMyClanIdByIndex( int idx );							// [RE]
	uint32 GetMyClanId32BitByIndex( int idx );						// [RE]
	const char *GetMyClanTagById( const char *szClanId );			// [RE]
	void GetMyClanTagByIdCensored( const v8::FunctionCallbackInfo< v8::Value > &args );	// [RE]
	const char *GetMyClanNameById( const char *szClanId );			// [RE]
	void GetMyClanUsersById( const v8::FunctionCallbackInfo< v8::Value > &args );		// [TODO RE]
	int GetMyOfficialTeamID();										// [TODO RE]
	const char *GetMyOfficialTeamName();							// [TODO RE]
	const char *GetMyOfficialTeamTag();								// [TODO RE]
	const char *GetMyOfficialTeamFlag();							// [TODO RE]
	const char *GetMyOfficialTournamentName();						// [TODO RE]
	int GetCurrentXp();												// [TODO RE]
	int GetCurrentLevel();											// [TODO RE]
	bool HasPrestige();												// [TODO RE]
	int GetXpPerLevel();											// [RE]
	const char *GetActiveXpBonuses();								// [TODO RE]
	const char *GetClientLogonFatalError();							// [TODO RE]
	int GetTimePlayedTrackingState();								// [TODO RE]
	int GetTimePlayedConsecutively();								// [TODO RE]
	const char *GetMyNotifications();								// [TODO RE]
	void ActionAcknowledgeNotifications();							// [TODO RE]
	const char *GetElevatedState();									// [TODO RE]
	int GetElevatedTime( const char *szParam );						// [TODO RE]
	void ActionElevate( bool bTakeover );							// [TODO RE]
	void ActionClientAuthKeyCode( uint32 nEventId, const char *szAction );	// [TODO RE]
	const char *GetClientAuthKeyCode( uint32 nEventId );					// [TODO RE]
private:
	struct ClanInfo_t
	{
		uint64 m_unID;
		char m_szTag[256];
		int m_nOnline, m_nInGame, m_nChatting;
	};
	void RefreshSteamClans();
	CUtlVector< ClanInfo_t > m_vecClans;
};

#endif // UICOMPONENT_MYPERSONA_H
