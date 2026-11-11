//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the party (lobby) member list.
// JS global object: PartyListAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_PartyList.md).
//
//=============================================================================//

#ifndef UICOMPONENT_PARTYLIST_H
#define UICOMPONENT_PARTYLIST_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"
#include "tier1/utlstring.h"

class CUiComponent_PartyList : public CUiComponentGlobalInstanceHelper< CUiComponent_PartyList >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_PartyList );

public:
	void Tick() OVERRIDE;
	void SetLocalPlayerVanityPresence( const char *szTeam, const char *szCharacterItemID,
		const char *szGlovesItemID, const char *szLoadoutSlot, const char *szWeaponItemID );
	const char *GetFriendName( const char *szXuid );
	int GetFriendIsVacBanned( const char *szXuid );					// [TODO RE]
	int GetFriendCompetitiveRank( const char *szXuid );				// [TODO RE]
	int GetFriendCompetitiveWins( const char *szXuid );				// [TODO RE]
	const char *GetFriendCompetitiveRankType( const char *szXuid );	// [TODO RE]
	int GetFriendCommendations( const char *szXuid, const char *szParam );	// [TODO RE]
	int GetFriendMedalRankByType( const char *szXuid, const char *szParam );	// [TODO RE]
	int GetFriendLevel( const char *szXuid );						// [TODO RE]
	bool GetFriendPrimeEligible( const char *szXuid );				// [TODO RE]
	int GetFriendXp( const char *szXuid );							// [TODO RE]
	bool GetFriendIsTalking( const char *szXuid );					// [TODO RE]
	int GetFriendClanId( const char *szXuid );						// [TODO RE]
	const char *GetFriendClanTag( const char *szXuid );				// [TODO RE]
	const char *GetFriendClanName( const char *szXuid );			// [TODO RE]
	int GetFriendDisplayItemDefCount( const char *szXuid );			// [TODO RE]
	uint16 GetFriendDisplayItemDefByIndex( const char *szXuid, int idx );	// [TODO RE]
	uint16 GetFriendDisplayItemDefFeatured( const char *szXuid );	// [TODO RE]
	const char *GetFriendOfficialTeamName( const char *szXuid );	// [TODO RE]
	const char *GetFriendOfficialTeamTag( const char *szXuid );		// [TODO RE]
	const char *GetFriendOfficialTeamFlag( const char *szXuid );	// [TODO RE]
	const char *GetPartyClanTag();									// [TODO RE]
	void UpdateSessionSettings( const char *szKV );					// [TODO RE]
	void SessionCommand( const char *szName, const char *szCmd );	// [TODO RE]
	bool IsPartySessionActive();
	int GetPartySessionUiThreshold();								// [TODO RE]
	const char *GetPartyMemberSetting( const char *szXuid, const char *szKey );
	const char *GetPartySessionSetting( const char *szKey );
	const char *GetPartySystemSetting( const char *szKey );
	const char *GetLocalPlayerForHireAdvertising();
	bool IsPlayerForHireAdvertisingEnabledForGameMode( const char *szGameMode );
	int GetCount();													// [TODO RE]
	const char *GetXuidByIndex( int idx );							// [TODO RE]

private:
	void UpdateLocalPlayerVanityPresence();
	CUtlString m_strLocalVanityPresence[5];
	bool m_bLocalVanityPresenceSet;
};

#endif // UICOMPONENT_PARTYLIST_H
