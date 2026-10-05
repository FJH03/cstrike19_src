//=============================================================================
// [CSGO2019] x64 link shims for the prebuilt gcsdk_gc.lib.
//
// The partner-depot drop only ships the closed gc variant of the x64 GC SDK
// library.  Three symbols it references live in the closed Steam/GC runtime
// and are never reached by this offline listen server, so provide inert
// definitions here instead of rebuilding the whole GC SDK.
//
//   CRatelimitedSpewController::RegisterSpew()
//   GetValveDatacenterIPToken( unsigned int )
//   GetSDOMemcachedRevisionForType( int, const char * )
//
// (plus psapi.lib for GetProcessMemoryInfo, added in the project fixup)
//
// Build: tools\build_gcsdk_shims_x64.cmd
//=============================================================================
#include <windows.h>

unsigned int GetValveDatacenterIPToken( unsigned int unIP )
{
	(void)unIP;
	return 0;
}

unsigned int GetSDOMemcachedRevisionForType( int nType, const char *pszTypeName )
{
	(void)nType; (void)pszTypeName;
	return 0;
}

class CRatelimitedSpewController
{
public:
	int RegisterSpew( void );
};

int CRatelimitedSpewController::RegisterSpew( void )
{
	return 0;
}
