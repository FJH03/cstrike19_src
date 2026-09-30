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

class CUiComponent_FriendsList : public CUiComponentGlobalInstanceHelper< CUiComponent_FriendsList >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_FriendsList );

public:
	// C++ entry point (csgo_chat.cpp) -- censors/returns the player name for a XUID.
	const char *GetPlayerNameInternal( XUID xuid );

	// JS API
	const char *GetXuidFromFriendCode( const char *szCode );					// [TODO RE]
	const char *GetFriendName( const char *szXuid );
	const char *GetFriendStatus( const char *szXuid );							// [TODO RE]
	const char *GetFriendStatusBucket( const char *szXuid );					// [TODO RE]
	const char *GetFriendRelationship( const char *szXuid );					// [TODO RE]
	bool IsFriendPlayingCSGO( const char *szXuid );								// [TODO RE]
	bool IsFriendJoinable( const char *szXuid );								// [TODO RE]
	bool IsFriendWatchable( const char *szXuid );								// [TODO RE]
	bool IsFriendInvited( const char *szXuid );									// [TODO RE]
	bool GetFriendIsVacBanned( const char *szXuid );							// [TODO RE]
	int GetFriendCompetitiveRank( const char *szXuid, const char *szArg1 );		// [TODO RE]
	int GetFriendCompetitiveWins( const char *szXuid, const char *szArg1 );		// [TODO RE]
	const char *GetFriendCompetitiveRankType( const char *szXuid );				// [TODO RE]
	int GetFriendCommendations( const char *szXuid, const char *szType );		// [TODO RE]
	int GetFriendMedalRankByType( const char *szXuid, const char *szType );		// [TODO RE]
	int GetFriendLevel( const char *szXuid );									// [TODO RE]
	int GetFriendXp( const char *szXuid );										// [TODO RE]
	int GetFriendClanId( const char *szXuid );									// [TODO RE]
	const char *GetFriendClanTag( const char *szXuid );							// [TODO RE]
	const char *GetFriendClanName( const char *szXuid );						// [TODO RE]
	void ActionInviteFriend( const char *szXuid, const char *szAdditionalFlag );			// [TODO RE]
	void ActionShowCSGOProfile( const char *szXuid, const char *szPanel );					// [TODO RE]
	void ActionJoinFriendSession( const char *szXuid );										// [TODO RE]
	void ActionWatchFriendSession( const char *szXuid );									// [TODO RE]
	int GetFriendDisplayItemDefCount( const char *szXuid );									// [TODO RE]
	uint16 GetFriendDisplayItemDefByIndex( const char *szXuid, int idx );					// [TODO RE]
	uint16 GetFriendDisplayItemDefFeatured( const char *szXuid );							// [TODO RE]
	const char *GetFriendOfficialTeamName( const char *szXuid );							// [TODO RE]
	const char *GetFriendOfficialTeamTag( const char *szXuid );								// [TODO RE]
	const char *GetFriendOfficialTeamFlag( const char *szXuid );							// [TODO RE]
	void RequestFriendProfileUpdateFromScript( const char *szXuid );						// [TODO RE]
	int GetFriendRequestsCount();															// [TODO RE]
	const char *GetFriendRequestsXuidByIdx( int idx );										// [TODO RE]
	int GetFriendRequestsNotificationNumber();												// [TODO RE]
	void ToggleMute( const char *szXuid );													// [TODO RE]
	bool IsSelectedPlayerMuted( const char *szXuid );										// [TODO RE]
	bool IsLocalPlayerPlayingMatch();														// [TODO RE]
	int GetPlayerCount( const char *szTeam );												// [TODO RE]
	bool IsGameInWarmup();																	// [TODO RE]
	bool IsGamePaused();																	// [TODO RE]
	int GetCount();																			// [TODO RE]
	const char *GetXuidByIndex( int idx );													// [TODO RE]
};

#endif // UICOMPONENT_FRIENDSLIST_H
