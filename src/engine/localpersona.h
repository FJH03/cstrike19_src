//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// [CSGO2019] Local (Steam-free) player identity.
//
// The offline build has no real Steam backend, so the persona name and the
// clan tag are stored in archived convars and relayed by the engine itself:
//   name        - FCVAR_ARCHIVE | FCVAR_USERINFO (engine convar, unchanged)
//   cl_clantag  - FCVAR_ARCHIVE | FCVAR_USERINFO, the tag text
//   cl_clanname - FCVAR_ARCHIVE, the full clan name (shown on win panel etc.)
//
// cl_clantag is mirrored to the game server with the official "ClanTagChanged"
// KeyValues command (see CCSGameRules::ClientCommandKeyValues).
//
//=============================================================================//

#ifndef LOCALPERSONA_H
#define LOCALPERSONA_H
#ifdef _WIN32
#pragma once
#endif

#include "convar.h"

// [CSGO2019] Offline clan tag: cl_clantag is the live value that reaches the server (userinfo
// + ClanTagChanged KeyValues). cl_clanid is *not* a tag store - the engine rewrites it from
// userinfo ("0") on every connect, so never derive the tag from it.

// All access is by convar name through the shared cvar registry, so the same header is
// usable from both engine.dll and client.dll without cross-DLL symbol imports.

inline const char *Persona_GetCvarString( const char *szName )
{
	ConVarRef var( szName, true );
	return var.IsValid() ? var.GetString() : "";
}

// Current local player name ("" when unset). Never returns NULL.
inline const char *LocalPersona_GetName( void )
{
	const char *pszName = Persona_GetCvarString( "name" );
	if ( !pszName || !pszName[ 0 ] || !Q_stricmp( pszName, "#empty" ) )
		return "";

	return pszName;
}

// Current clan tag / clan name. Never return NULL.
inline const char *LocalPersona_GetClanTag( void )
{
	return Persona_GetCvarString( "cl_clantag" );
}

inline const char *LocalPersona_GetClanName( void )
{
	return LocalPersona_GetClanTag();
}

#endif // LOCALPERSONA_H
