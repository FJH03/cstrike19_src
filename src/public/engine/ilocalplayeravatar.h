#pragma once

#define LOCAL_PLAYER_AVATAR_INTERFACE_VERSION "LocalPlayerAvatar001"

class ILocalPlayerAvatar
{
public:
	// Opens the local file picker without changing the configured avatar.
	virtual bool PickFile( char *pPath, int nPathSize ) = 0;
	// Validates a local image or selects the built-in avatar source (default or steam).
	virtual bool SetSource( const char *pSource ) = 0;
};

#ifdef CLIENT_DLL
extern ILocalPlayerAvatar *g_pLocalPlayerAvatar;
#endif
