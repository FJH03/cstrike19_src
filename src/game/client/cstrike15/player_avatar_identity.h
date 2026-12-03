// Session-only player handles for Panorama. Never pass these to Steam or econ.
#ifndef PLAYER_AVATAR_IDENTITY_H
#define PLAYER_AVATAR_IDENTITY_H
#ifdef _WIN32
#pragma once
#endif

inline bool PlayerAvatar_IsDisplayXuid( uint64 xuid )
{
	return ( xuid & 0xFFFFFF0000000000ull ) == 0x4156520000000000ull;
}

inline uint64 PlayerAvatar_MakeDisplayXuid( int playerIndex, int userID )
{
	return playerIndex > 0 && playerIndex < 256 && userID > 0
		? 0x4156520000000000ull | ( uint64( uint32( userID ) ) << 8 ) | uint64( playerIndex ) : 0;
}

inline int PlayerAvatar_GetPlayerIndex( uint64 xuid, bool bAllowBots = false )
{
	if ( !PlayerAvatar_IsDisplayXuid( xuid ) || !engine || !engine->IsConnected() )
		return 0;
	const int playerIndex = int( xuid & 0xFF );
	player_info_t info;
	return playerIndex > 0 && playerIndex <= MAX_PLAYERS && engine->GetPlayerInfo( playerIndex, &info )
		&& ( bAllowBots || !info.fakeplayer ) && !info.ishltv && uint32( info.userID ) == uint32( xuid >> 8 ) ? playerIndex : 0;
}

inline uint64 PlayerAvatar_GetDisplayXuid( int playerIndex, bool bAllowBots = false )
{
	player_info_t info;
	return engine && engine->IsConnected() && playerIndex > 0 && playerIndex <= MAX_PLAYERS
		&& engine->GetPlayerInfo( playerIndex, &info ) && ( bAllowBots || !info.fakeplayer ) && !info.ishltv
		? PlayerAvatar_MakeDisplayXuid( playerIndex, info.userID ) : 0;
}

inline uint64 PlayerAvatar_ResolveSteamID( uint64 xuid )
{
	if ( !PlayerAvatar_IsDisplayXuid( xuid ) )
		return xuid;
	const int playerIndex = PlayerAvatar_GetPlayerIndex( xuid );
	player_info_t info;
	return playerIndex && engine->GetPlayerInfo( playerIndex, &info ) ? info.xuid : 0;
}

#endif
