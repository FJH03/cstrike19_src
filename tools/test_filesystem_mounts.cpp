// Integration tests for the real gameinfo loader and filesystem_stdio module.
// Run through test_filesystem_mounts.ps1; all fixtures and writes stay in TEMP.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "filesystem_init.h"
#include "tier0/icommandline.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"
#include "tier1/utlbuffer.h"
#include "../src/engine/download.h"

static IFileSystem *g_FS;
static CreateInterfaceFn g_FSFactory, g_StdFactory;
static int g_Checks, g_Failures;

static void *Factory( const char *name, int *result )
{
	void *value = g_FSFactory ? g_FSFactory( name, result ) : NULL;
	return value ? value : ( g_StdFactory ? g_StdFactory( name, result ) : NULL );
}

static void Check( bool condition, const char *description )
{
	++g_Checks;
	if ( !condition )
	{
		++g_Failures;
		printf( "FAIL: %s\n", description );
	}
}

static void Join( char *out, size_t length, const char *root, const char *relative )
{
	snprintf( out, length, "%s/%s", root, relative );
}

static bool SamePath( const char *left, const char *right )
{
	char a[MAX_PATH], b[MAX_PATH];
	if ( !GetFullPathNameA( left, sizeof( a ), a, NULL ) ||
		!GetFullPathNameA( right, sizeof( b ), b, NULL ) )
		return false;
	for ( char *p = a; *p; ++p ) if ( *p == '/' ) *p = '\\';
	for ( char *p = b; *p; ++p ) if ( *p == '/' ) *p = '\\';
	size_t na = strlen( a ), nb = strlen( b );
	while ( na > 3 && a[na - 1] == '\\' ) a[--na] = 0;
	while ( nb > 3 && b[nb - 1] == '\\' ) b[--nb] = 0;
	return _stricmp( a, b ) == 0;
}

static void ExpectRead( const char *file, const char *pathID, const char *expected )
{
	char label[512], actual[256] = {};
	snprintf( label, sizeof( label ), "read %s [%s] == %s", file, pathID ? pathID : "NULL", expected );
	FileHandle_t handle = g_FS->Open( file, "rb", pathID );
	if ( handle )
	{
		int count = g_FS->Read( actual, sizeof( actual ) - 1, handle );
		if ( count >= 0 && count < sizeof( actual ) ) actual[count] = 0;
		g_FS->Close( handle );
	}
	Check( handle && strcmp( actual, expected ) == 0, label );
	if ( !handle || strcmp( actual, expected ) != 0 ) printf( "  got: %s\n", handle ? actual : "<missing>" );
	snprintf( label, sizeof( label ), "FileExists %s [%s]", file, pathID ? pathID : "NULL" );
	Check( g_FS->FileExists( file, pathID ), label );
	snprintf( label, sizeof( label ), "Size %s [%s]", file, pathID ? pathID : "NULL" );
	Check( g_FS->Size( file, pathID ) == strlen( expected ), label );
}

static void ExpectMissing( const char *file, const char *pathID )
{
	char label[512], full[MAX_PATH];
	FileHandle_t handle = g_FS->Open( file, "rb", pathID );
	if ( handle ) g_FS->Close( handle );
	snprintf( label, sizeof( label ), "Open excludes %s [%s]", file, pathID );
	Check( !handle, label );
	snprintf( label, sizeof( label ), "FileExists excludes %s [%s]", file, pathID );
	Check( !g_FS->FileExists( file, pathID ), label );
	// The existing fast path returns uint(-1) after searching nonempty paths;
	// the empty-path and whitelist branches return 0. Both mean absent here.
	unsigned size = g_FS->Size( file, pathID );
	snprintf( label, sizeof( label ), "Size reports missing %s [%s] (got %u)", file, pathID, size );
	Check( size == 0 || size == (unsigned)-1, label );
	long time = g_FS->GetFileTime( file, pathID );
	snprintf( label, sizeof( label ), "GetFileTime excludes %s [%s] (got %ld)", file, pathID, time );
	Check( time == 0, label );
	const char *resolved = g_FS->RelativePathToFullPath( file, pathID, full, sizeof( full ) );
	snprintf( label, sizeof( label ), "RelativePathToFullPath excludes %s [%s]", file, pathID );
	Check( resolved == NULL, label );
	if ( resolved ) printf( "  resolved: %s\n", resolved );
}

static void ExpectOptimalRead( const char *file, const char *expected )
{
	FileHandle_t handle = g_FS->Open( file, "rb", "GAME" );
	char label[512];
	snprintf( label, sizeof( label ), "optimal read opens %s", file );
	Check( handle != FILESYSTEM_INVALID_HANDLE, label );
	if ( !handle ) return;
	unsigned offsetAlign = 0, sizeAlign = 0, bufferAlign = 0;
	bool optimal = g_FS->GetOptimalIOConstraints( handle, &offsetAlign, &sizeAlign, &bufferAlign );
	bool valid = offsetAlign && sizeAlign && bufferAlign &&
		!( offsetAlign & ( offsetAlign - 1 ) ) && !( sizeAlign & ( sizeAlign - 1 ) ) &&
		!( bufferAlign & ( bufferAlign - 1 ) );
	snprintf( label, sizeof( label ), "optimal read initializes constraints for %s", file );
	Check( valid, label );
	if ( valid )
	{
		Check( optimal || ( offsetAlign == 1 && sizeAlign == 1 && bufferAlign == 1 ),
			"non-optimal files have byte alignment" );
		unsigned bytes = ( (unsigned)strlen( expected ) + sizeAlign - 1 ) & ~( sizeAlign - 1 );
		void *buffer = g_FS->AllocOptimalReadBuffer( handle, bytes, 0 );
		snprintf( label, sizeof( label ), "optimal allocation and read match %s", file );
		bool matched = buffer && g_FS->Read( buffer, bytes, handle ) == (int)strlen( expected ) &&
			memcmp( buffer, expected, strlen( expected ) ) == 0;
		Check( matched, label );
		if ( buffer ) g_FS->FreeOptimalReadBuffer( buffer );
	}
	g_FS->Close( handle );
	CUtlBuffer wholeFile;
	snprintf( label, sizeof( label ), "binary ReadFile preserves every byte of %s", file );
	Check( g_FS->ReadFile( file, "GAME", wholeFile ) &&
		wholeFile.TellPut() - wholeFile.TellGet() == (int)strlen( expected ) &&
		memcmp( wholeFile.PeekGet(), expected, strlen( expected ) ) == 0, label );
}

static void ExpectResolved( const char *file, const char *pathID, const char *expected,
	const char *physicalFile, const char *expectedText )
{
	char actual[MAX_PATH], label[512];
	const char *resolved = g_FS->RelativePathToFullPath( file, pathID, actual, sizeof( actual ) );
	snprintf( label, sizeof( label ), "RelativePathToFullPath %s [%s]", file, pathID );
	Check( resolved && SamePath( actual, expected ), label );
	if ( resolved ) ExpectRead( actual, NULL, expectedText );
	struct _stat info;
	snprintf( label, sizeof( label ), "GetFileTime follows selected source %s [%s]", file, pathID );
	Check( _stat( physicalFile, &info ) == 0 && g_FS->GetFileTime( file, pathID ) == info.st_mtime, label );
}

static void ExpectWrite( const char *root, const char *pathID, const char *name, bool directName = false )
{
	char file[MAX_PATH], full[MAX_PATH], label[256];
	if ( directName ) snprintf( file, sizeof( file ), "%s", name );
	else Join( file, sizeof( file ), "written", name );
	char directory[MAX_PATH];
	snprintf( directory, sizeof( directory ), "%s", file );
	for ( char *p = directory; *p; ++p ) if ( *p == '\\' ) *p = '/';
	char *slash = strrchr( directory, '/' );
	if ( slash )
	{
		*slash = 0;
		g_FS->CreateDirHierarchy( directory, pathID );
	}
	FileHandle_t handle = g_FS->Open( file, "wb", pathID );
	bool written = false;
	if ( handle )
	{
		written = g_FS->Write( "write-ok", 8, handle ) == 8;
		g_FS->Close( handle );
	}
	Join( full, sizeof( full ), root, file );
	FILE *native = fopen( full, "rb" );
	char text[9] = {};
	if ( native )
	{
		fread( text, 1, 8, native );
		fclose( native );
	}
	snprintf( label, sizeof( label ), "actual write destination %s [%s]", name, pathID ? pathID : "NULL" );
	Check( written && native && strcmp( text, "write-ok" ) == 0, label );
}

static void TestDownloadRouting( const char *root, const char *download )
{
	struct RouteCase { const char *file; const char *pathID; };
	const RouteCase cases[] = {
		{ "materials/route_material.vmt", "DOWNLOAD" },
		{ "maps/route_map.bsp", "DOWNLOAD" },
		{ "models/route_model.mdl", "DOWNLOAD" },
		{ "cache/route_http.dat", "DEFAULT_WRITE_PATH" },
		{ "CaChE\\route_http_mixed.dat", "DEFAULT_WRITE_PATH" },
		{ "downloads/01234567.dat", "DEFAULT_WRITE_PATH" },
		{ "DoWnLoAdS\\89ABCDEF.dat", "DEFAULT_WRITE_PATH" },
		{ "download/route_regular.dat", "DOWNLOAD" }
	};
	for ( int i = 0; i < sizeof( cases ) / sizeof( cases[0] ); ++i )
	{
		const char *actualID = GetDownloadWritePathID( cases[i].file );
		char label[256];
		snprintf( label, sizeof( label ), "download route %s -> %s", cases[i].file, cases[i].pathID );
		Check( actualID && strcmp( actualID, cases[i].pathID ) == 0, label );
		const char *expectedRoot = strcmp( cases[i].pathID, "DOWNLOAD" ) == 0 ? download : root;
		ExpectWrite( expectedRoot, actualID, cases[i].file, true );
	}
}

static void TestCommon( const char *root, CFSSearchPathsInit &init )
{
	Check( SamePath( init.m_ModPath, root ), "m_ModPath remains the main game directory" );
	ExpectRead( "probe/base_only.txt", "GAME", "base-only" );
	ExpectOptimalRead( "probe/base_only.txt", "base-only" );
	ExpectRead( "probe/root_vs_download.txt", "GAME", "root-wins" );
	ExpectRead( "probe/download_only.txt", "GAME", "download-only" );
	ExpectRead( "probe/download_only.txt", "DOWNLOAD", "download-only" );
	ExpectRead( "module.txt", "GAMEBIN", "main-bin" );
	char paths[8192];
	g_FS->GetSearchPath( "GAMEBIN", false, paths, sizeof( paths ) );
	for ( char *p = paths; *p; ++p ) if ( *p == '\\' ) *p = '/';
	Check( strstr( paths, "/custom/" ) == NULL, "GAMEBIN does not use custom package bins" );
	ExpectWrite( root, NULL, "default.txt" );
	ExpectWrite( root, "DEFAULT_WRITE_PATH", "default_explicit.txt" );
	ExpectWrite( root, "GAME", "game.txt" );
	ExpectWrite( root, "MOD", "mod.txt" );
	ExpectWrite( root, "GAME_WRITE", "game_write.txt" );
	ExpectWrite( root, "MOD_WRITE", "mod_write.txt" );
	char download[MAX_PATH];
	Join( download, sizeof( download ), root, "download" );
	ExpectWrite( download, "DOWNLOAD", "download.txt" );
	TestDownloadRouting( root, download );
}

static void TestMountLifecycle( const char *root )
{
	Check( g_FS->IsDirectory( "altpack_only", "ALTPACK" ), "IsDirectory sees the ALTPACK-only directory" );
	Check( !g_FS->IsDirectory( "altpack_only", "DOWNLOAD" ), "IsDirectory isolates ALTPACK from DOWNLOAD" );
	Check( !g_FS->IsDirectory( "altpack_only", "GAME" ), "IsDirectory isolates ALTPACK from GAME" );
	char split[MAX_PATH], splitDirectory[MAX_PATH];
	Join( split, sizeof( split ), root, "custom/d_split.vpk" );
	Join( splitDirectory, sizeof( splitDirectory ), root, "custom/d_split_dir.vpk" );
	Check( g_FS->RemoveSearchPath( splitDirectory, "GAME" ), "remove _dir VPK alias from GAME" );
	ExpectMissing( "probe/split_chunk.txt", "GAME" );
	ExpectRead( "probe/split_chunk.txt", "MOD", "split-chunk" );

	g_FS->AddSearchPath( split, "GAME" );
	g_FS->RemoveVPKFile( splitDirectory );
	ExpectMissing( "probe/split_chunk.txt", "GAME" );
	ExpectMissing( "probe/split_chunk.txt", "MOD" );
	CUtlVector<CUtlString> packages;
	g_FS->GetVPKFileNames( packages );
	Check( packages.Count() == 4, "RemoveVPKFile removes the shared store" );

	g_FS->AddSearchPath( split, "GAME" );
	g_FS->AddSearchPath( splitDirectory, "MOD" );
	ExpectRead( "probe/split_chunk.txt", "GAME", "split-chunk" );
	ExpectOptimalRead( "probe/split_chunk.txt", "split-chunk" );
	ExpectOptimalRead( "probe/vpk_vs_download.txt", "main-vpk" );
	ExpectRead( "probe/split_chunk.txt", "MOD", "split-chunk" );
	packages.RemoveAll();
	g_FS->GetVPKFileNames( packages );
	Check( packages.Count() == 5, "AddSearchPath restores one shared VPK store" );

	g_FS->RemoveVPKFile( split );
	g_FS->AddVPKFile( splitDirectory, PATH_ADD_TO_HEAD );
	ExpectRead( "probe/split_chunk.txt", "GAME", "split-chunk" );
	ExpectMissing( "probe/split_chunk.txt", "MOD" );
}

static void TestRepeatedLoad( const char *root )
{
	CUtlVector<CUtlString> before, after;
	g_FS->GetVPKFileNames( before );
	char addon[MAX_PATH], download[MAX_PATH];
	Join( addon, sizeof( addon ), root, "addons/test_addon" );
	Join( download, sizeof( download ), root, "download" );
	g_FS->AddSearchPath( addon, "GAME", PATH_ADD_TO_TAIL );
	ExpectRead( "probe/reload_priority.txt", "GAME", "download-reload" );
	CFSSearchPathsInit init;
	init.m_pFileSystem = g_FS;
	init.m_pDirectoryName = root;
	Check( FileSystem_LoadSearchPaths( init ) == FS_OK, "second FileSystem_LoadSearchPaths succeeds" );
	ExpectRead( "probe/reload_priority.txt", "GAME", "addon-reload" );
	ExpectRead( "probe/reload_priority.txt", "DOWNLOAD", "download-reload" );
	Check( SamePath( init.m_ModPath, root ), "second load preserves the main mod directory" );
	g_FS->GetVPKFileNames( after );
	Check( after.Count() == before.Count(), "second load does not duplicate VPK stores" );

	char paths[8192], *last = paths;
	g_FS->GetSearchPath( "GAME", true, paths, sizeof( paths ) );
	for ( char *part = paths; *part; )
	{
		char *separator = strchr( part, ';' );
		if ( separator ) *separator = 0;
		if ( *part ) last = part;
		if ( !separator ) break;
		part = separator + 1;
	}
	Check( SamePath( last, download ), "second load places DOWNLOAD last in GAME" );
	const char *writeIDs[] = { "DEFAULT_WRITE_PATH", "GAME_WRITE", "MOD_WRITE" };
	for ( int i = 0; i < sizeof( writeIDs ) / sizeof( writeIDs[0] ); ++i )
	{
		g_FS->GetSearchPath( writeIDs[i], false, paths, sizeof( paths ) );
		size_t length = strlen( paths );
		if ( length && paths[length - 1] == ';' ) paths[length - 1] = 0;
		char label[256];
		snprintf( label, sizeof( label ), "second load preserves only the main root for %s", writeIDs[i] );
		Check( SamePath( paths, root ), label );
	}
	ExpectWrite( root, NULL, "reload_default.txt" );
	ExpectWrite( root, "GAME", "reload_game.txt" );
	ExpectWrite( root, "MOD", "reload_mod.txt" );
	ExpectWrite( download, "DOWNLOAD", "reload_download.txt" );
}

static void TestCustom( const char *root )
{
	ExpectRead( "probe/loose_order.txt", "GAME", "a-loose" );
	ExpectRead( "probe/loose_first.txt", "GAME", "a-loose" );
	ExpectRead( "probe/vpk_first.txt", "GAME", "b-pack" );
	ExpectRead( "probe/vpk_order.txt", "GAME", "b-pack" );
	ExpectRead( "probe/shadow.txt", "GAME", "custom-shadow" );
	ExpectRead( "probe/shadow.txt", "MOD", "custom-shadow" );
	ExpectRead( "probe/vpk_vs_download.txt", "GAME", "main-vpk" );
	ExpectRead( "probe/split_chunk.txt", "GAME", "split-chunk" );
	ExpectRead( "probe/alt_only.txt", "ALT", "alt-loose" );
	ExpectRead( "altpack_only/alt_pack_only.txt", "ALTPACK", "alt-pack" );
	ExpectMissing( "altpack_only/alt_pack_only.txt", "GAME" );
	ExpectMissing( "altpack_only/alt_pack_only.txt", "DOWNLOAD" );
	ExpectMissing( "probe/alt_only.txt", "GAME" );
	ExpectMissing( "probe/vpk_order.txt", "ALTPACK" );

	char expected[MAX_PATH], physical[MAX_PATH];
	Join( expected, sizeof( expected ), root, "custom/a_loose/probe/loose_first.txt" );
	ExpectResolved( "probe/loose_first.txt", "GAME", expected, expected, "a-loose" );
	Join( expected, sizeof( expected ), root, "custom/b_pack.vpk/probe/vpk_first.txt" );
	Join( physical, sizeof( physical ), root, "custom/b_pack.vpk" );
	ExpectResolved( "probe/vpk_first.txt", "GAME", expected, physical, "b-pack" );
	Join( expected, sizeof( expected ), root, "altpack.vpk/altpack_only/alt_pack_only.txt" );
	Join( physical, sizeof( physical ), root, "altpack.vpk" );
	ExpectResolved( "altpack_only/alt_pack_only.txt", "ALTPACK", expected, physical, "alt-pack" );
	Join( expected, sizeof( expected ), root, "custom/d_split.vpk/probe/split_chunk.txt" );
	Join( physical, sizeof( physical ), root, "custom/d_split_000.vpk" );
	ExpectResolved( "probe/split_chunk.txt", "GAME", expected, physical, "split-chunk" );

	FileFindHandle_t find = FILESYSTEM_INVALID_FIND_HANDLE;
	const char *name = g_FS->FindFirstEx( "altpack_only/*.txt", "ALTPACK", &find );
	int count = 0;
	for ( ; name; name = g_FS->FindNext( find ) )
	{
		Check( strcmp( name, "alt_pack_only.txt" ) == 0, "FindFirstEx respects ALTPACK" );
		++count;
	}
	if ( find != FILESYSTEM_INVALID_FIND_HANDLE ) g_FS->FindClose( find );
	Check( count == 1, "FindFirstEx returns the VPK entry exactly once" );
	name = g_FS->FindFirstEx( "probe/*.txt", "GAME", &find );
	int orderCount = 0, splitCount = 0;
	for ( ; name; name = g_FS->FindNext( find ) )
	{
		Check( strcmp( name, "alt_pack_only.txt" ) != 0 && strcmp( name, "alt_only.txt" ) != 0,
			"GAME enumeration excludes other path IDs" );
		if ( strcmp( name, "vpk_order.txt" ) == 0 ) ++orderCount;
		if ( strcmp( name, "split_chunk.txt" ) == 0 ) ++splitCount;
	}
	if ( find != FILESYSTEM_INVALID_FIND_HANDLE ) g_FS->FindClose( find );
	Check( orderCount == 1 && splitCount == 1, "GAME enumeration deduplicates overlapping VPK entries" );

	CUtlVector<CUtlString> packages;
	g_FS->GetVPKFileNames( packages );
	Check( packages.Count() == 5, "five VPK stores; compound IDs and _dir aliases do not duplicate packages" );
	for ( int i = 0; i < packages.Count(); ++i )
		Check( strstr( packages[i].String(), "_000" ) == NULL, "split VPK chunk is not mounted as a package" );
	TestMountLifecycle( root );
}

int main( int argc, char **argv )
{
	if ( argc < 4 || argc > 5 )
	{
		printf( "usage: test_filesystem_mounts.exe <bin/x64> <fixture-root> <custom|legacy>\n" );
		return 2;
	}
	SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
	CommandLine()->CreateCmdLine( argc, argv );
	SetDllDirectoryA( argv[1] );
	char path[MAX_PATH];
	Join( path, sizeof( path ), argv[1], "vstdlib.dll" );
	HMODULE standard = LoadLibraryA( path );
	Join( path, sizeof( path ), argv[1], "filesystem_stdio.dll" );
	HMODULE module = LoadLibraryA( path );
	if ( !standard || !module )
	{
		printf( "FAIL: LoadLibrary, Windows error %lu\n", GetLastError() );
		return 2;
	}
	g_StdFactory = (CreateInterfaceFn)GetProcAddress( standard, "CreateInterface" );
	g_FSFactory = (CreateInterfaceFn)GetProcAddress( module, "CreateInterface" );
	g_FS = g_FSFactory ? (IFileSystem *)g_FSFactory( FILESYSTEM_INTERFACE_VERSION, NULL ) : NULL;
	if ( !g_FS || !g_FS->Connect( Factory ) || g_FS->Init() != INIT_OK )
	{
		printf( "FAIL: filesystem initialization\n" );
		return 2;
	}
	FileSystem_SetErrorMode( FS_ERRORMODE_NONE );
	CFSSearchPathsInit init;
	init.m_pFileSystem = g_FS;
	init.m_pDirectoryName = argv[2];
	FSReturnCode_t result = FileSystem_LoadSearchPaths( init );
	Check( result == FS_OK, "FileSystem_LoadSearchPaths" );
	if ( result == FS_OK )
	{
		TestCommon( argv[2], init );
		TestRepeatedLoad( argv[2] );
		if ( strcmp( argv[3], "custom" ) == 0 ) TestCustom( argv[2] );
	}
	else printf( "  %s\n", FileSystem_GetLastErrorString() );
	if ( g_Failures ) g_FS->PrintSearchPaths();
	g_FS->Shutdown();
	g_FS->Disconnect();
	printf( "%s: %d checks, %d failures\n", argv[3], g_Checks, g_Failures );
	return g_Failures ? 1 : 0;
}
