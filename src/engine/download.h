//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
//--------------------------------------------------------------------------------------------------------------
// download.h
// 
// Header file for optional HTTP asset downloading
// Author: Matthew D. Campbell (matt@turtlerockstudios.com), 2004
//--------------------------------------------------------------------------------------------------------------

#ifndef DOWNLOAD_H
#define DOWNLOAD_H

#include "tier1/strtools.h"

inline const char *GetDownloadWritePathID( const char *filename )
{
	// Keep the legacy customization and partial-download caches in the mod directory.
	if ( ( !Q_strnicmp( filename, "downloads", 9 ) && ( filename[9] == '/' || filename[9] == '\\' ) ) ||
		 ( !Q_strnicmp( filename, "cache", 5 ) && ( filename[5] == '/' || filename[5] == '\\' ) ) )
	{
		return "DEFAULT_WRITE_PATH";
	}

	return "DOWNLOAD";
}

//--------------------------------------------------------------------------------------------------------------
// Function Prototypes
//--------------------------------------------------------------------------------------------------------------
void	CL_HTTPStop_f(void);
bool	CL_DownloadUpdate(void);
void	CL_QueueDownload( const char *filename );
bool	CL_FileReceived( const char *filename, unsigned int requestID, bool isReplayDemoFile );
bool	CL_FileDenied( const char *filename, unsigned int requestID, bool isReplayDemoFile );
int		CL_GetDownloadQueueSize(void);
int		CL_CanUseHTTPDownload(void);
void	CL_MarkMapAsUsingHTTPDownload(void);
bool	CL_ShouldRedownloadFile( const char *filename );

#endif // DOWNLOAD_H
