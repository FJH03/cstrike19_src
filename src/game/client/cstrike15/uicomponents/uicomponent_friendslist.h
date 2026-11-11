//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing the Steam friends list.
// JS global object: FriendsListAPI
//
// API surface reconstructed from official build 730 client_panorama.dll
// (see _official_api_730/SPEC_FriendsList.md). GetPlayerNameInternal() is also
// used directly by csgo_chat.cpp, so it must stay public.
//
//=============================================================================//

#ifndef UICOMPONENT_FRIENDSLIST_H
#define UICOMPONENT_FRIENDSLIST_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"
#include "matchmaking/imatchevents.h"
#include "tier1/utlmap.h"
#include "tier1/utlvector.h"

class CUiComponent_FriendsList : public CUiComponentGlobalInstanceHelper< CUiComponent_FriendsList >, public IMatchEventsSink
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_FriendsList );

public:
	virtual void OnEvent( KeyValues *pEvent ) OVERRIDE;
	void ConfirmJoinFriendSession();

	// C++ entry point (csgo_chat.cpp) -- censors/returns the player name for a XUID.
	const char *GetPlayerNameInternal( XUID xuid );

	// JS API
	const char *GetXuidFromFriendCode( const char *szCode );					// [TODO RE]
	const char *GetFriendName( const char *szXuid );
	const char *GetFriendStatus( const char *szXuid );							// [TODO RE]
	const char *GetFriendStatusBucket( const char *szXuid );					// [TODO RE]
	const char *GetFriendRelationship( const char *szXuid );					// [TODO RE]
	bool IsFriendPlayingCSGO( const char *szXuid );								// [TODO RE]
	bool IsFriendJoinable( const char *szXuid );
	bool IsFriendWatchable( const char *szXuid );
	bool IsFriendInvited( const char *szXuid );
	bool GetFriendIsVacBanned( const char *szXuid );							// [TODO RE]
	int GetFriendCompetitiveRank( const char *szXuid, const char *szArg1 );		// [TODO RE]
	int GetFriendCompetitiveWins( const char *szXuid, const char *szArg1 );		// [TODO RE]
	const char *GetFriendCompetitiveRankType( const char *szXuid );				// [TODO RE]
	int GetFriendCommendations( const char *szXuid, const char *szType );		// [TODO RE]
	int GetFriendMedalRankByType( const char *szXuid, const char *szType );		// [TODO RE]
	int GetFriendLevel( const char *szXuid );									// [TODO RE]
	bool GetFriendPrimeEligible( const char *szXuid );
	int GetFriendXp( const char *szXuid );										// [TODO RE]
	int GetFriendClanId( const char *szXuid );									// [TODO RE]
	const char *GetFriendClanTag( const char *szXuid );							// [TODO RE]
	const char *GetFriendClanName( const char *szXuid );						// [TODO RE]
	void ActionInviteFriend( const char *szXuid, const char *szAdditionalFlag );
	void ActionShowCSGOProfile( const char *szXuid, const char *szPanel );
	void ActionJoinFriendSession( const char *szXuid );
	void ActionWatchFriendSession( const char *szXuid );									// [TODO RE]
	int GetFriendDisplayItemDefCount( const char *szXuid );									// [TODO RE]
	uint16 GetFriendDisplayItemDefByIndex( const char *szXuid, int idx );					// [TODO RE]
	uint16 GetFriendDisplayItemDefFeatured( const char *szXuid );							// [TODO RE]
	const char *GetFriendOfficialTeamName( const char *szXuid );							// [TODO RE]
	const char *GetFriendOfficialTeamTag( const char *szXuid );								// [TODO RE]
	const char *GetFriendOfficialTeamFlag( const char *szXuid );							// [TODO RE]
	void RequestFriendProfileUpdateFromScript( const char *szXuid );						// [TODO RE]
	int GetFriendRequestsCount();
	const char *GetFriendRequestsXuidByIdx( int idx );
	int GetFriendRequestsNotificationNumber();
	void ToggleMute( const char *szXuid );
	bool IsSelectedPlayerMuted( const char *szXuid );
	bool IsLocalPlayerPlayingMatch();														// [TODO RE]
	int GetPlayerCount( const char *szTeam );
	bool IsGameInWarmup();
	bool IsGamePaused();
	int GetCount();
	const char *GetXuidByIndex( int idx );
private:
	void EnsureFriendsListInitialized( bool bBroadcast = true );
	void RebuildFriendsList( bool bBroadcast = true );
	void InviteFriend( XUID xuid );
	void ResendRecentInvites();

	int m_nRequestNotifications;
	bool m_bFriendsListInitialized;
	bool m_bSubscribed;
	XUID m_xuidPendingJoin;
	CUtlVector< XUID > m_vecFriends;
	CUtlVector< XUID > m_vecFriendRequests;
	CUtlMap< XUID, double, int, CDefLess< XUID > > m_mapInvitedFriends;
};

#endif // UICOMPONENT_FRIENDSLIST_H
