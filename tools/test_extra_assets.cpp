// Native VPK integration check. All fixture files and writes live in TEMP.
#include <windows.h>
#include <wincrypt.h>
#include <stdio.h>
#include <string.h>

#include "filesystem_init.h"
#include "tier0/icommandline.h"
#include "tier1/strtools.h"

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
	if ( !condition ) { ++g_Failures; printf( "FAIL: %s\n", description ); }
}

static bool SamePath( const char *left, const char *right )
{
	char a[MAX_PATH], b[MAX_PATH];
	if ( !GetFullPathNameA( left, sizeof( a ), a, NULL ) ||
		!GetFullPathNameA( right, sizeof( b ), b, NULL ) ) return false;
	for ( char *p = a; *p; ++p ) if ( *p == '/' ) *p = '\\';
	for ( char *p = b; *p; ++p ) if ( *p == '/' ) *p = '\\';
	size_t na = strlen( a ), nb = strlen( b );
	while ( na > 3 && a[na - 1] == '\\' ) a[--na] = 0;
	while ( nb > 3 && b[nb - 1] == '\\' ) b[--nb] = 0;
	return _stricmp( a, b ) == 0;
}

static bool ReadHash( const char *file, const char *pathID, char output[65] )
{
	FileHandle_t handle = g_FS->Open( file, "rb", pathID );
	if ( !handle ) return false;
	HCRYPTPROV provider = 0;
	HCRYPTHASH hash = 0;
	bool good = CryptAcquireContextA( &provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT ) != FALSE;
	if ( good ) good = CryptCreateHash( provider, CALG_SHA_256, 0, 0, &hash ) != FALSE;
	unsigned int total = 0, size = g_FS->Size( handle );
	unsigned char buffer[65536];
	while ( good && total < size )
	{
		unsigned int remaining = size - total;
		int count = g_FS->Read( buffer, remaining < sizeof( buffer ) ? remaining : sizeof( buffer ), handle );
		good = count > 0 && CryptHashData( hash, buffer, count, 0 ) != FALSE;
		if ( count > 0 ) total += count;
	}
	BYTE digest[32];
	DWORD length = sizeof( digest );
	if ( good ) good = total == size && CryptGetHashParam( hash, HP_HASHVAL, digest, &length, 0 ) != FALSE && length == 32;
	if ( good )
	{
		for ( unsigned int i = 0; i < 32; ++i ) sprintf( output + i * 2, "%02x", digest[i] );
		output[64] = 0;
	}
	if ( hash ) CryptDestroyHash( hash );
	if ( provider ) CryptReleaseContext( provider, 0 );
	g_FS->Close( handle );
	return good;
}

static void TestFile( const char *file, const char *expected, const char *root, bool packed )
{
	const char *ids[] = { "GAME", "MOD", NULL };
	for ( int i = 0; i < 3; ++i )
	{
		char digest[65] = {}, label[1024];
		snprintf( label, sizeof( label ), "SHA256 %s [%s]", file, ids[i] ? ids[i] : "NULL" );
		Check( ReadHash( file, ids[i], digest ) && _stricmp( digest, expected ) == 0, label );
		if ( ids[i] )
		{
			char full[MAX_PATH];
			const char *resolved = g_FS->RelativePathToFullPath( file, ids[i], full, sizeof( full ) );
			if ( resolved ) { V_FixSlashes( full, '/' ); V_strlower( full ); }
			if ( packed )
			{
				snprintf( label, sizeof( label ), "VPK source %s [%s]", file, ids[i] );
				Check( resolved && strstr( full, "/csgo2019_extra.vpk/" ) != NULL, label );
			}
			else
			{
				char physical[MAX_PATH];
				snprintf( physical, sizeof( physical ), "%s/%s", root, file );
				snprintf( label, sizeof( label ), "loose source %s [%s]", file, ids[i] );
				Check( resolved && SamePath( full, physical ), label );
			}
		}
	}
}

static void TestWrites( const char *root )
{
	const char *ids[] = { NULL, "DEFAULT_WRITE_PATH", "GAME_WRITE", "MOD_WRITE" };
	for ( int i = 0; i < 4; ++i )
	{
		char relative[128], physical[MAX_PATH], label[256];
		snprintf( relative, sizeof( relative ), "cfg/__extra_assets_probe_%d.tmp", i );
		g_FS->CreateDirHierarchy( "cfg", ids[i] );
		FileHandle_t handle = g_FS->Open( relative, "wb", ids[i] );
		bool written = handle && g_FS->Write( "probe", 5, handle ) == 5;
		if ( handle ) g_FS->Close( handle );
		snprintf( physical, sizeof( physical ), "%s/%s", root, relative );
		FILE *native = fopen( physical, "rb" );
		char contents[6] = {};
		if ( native ) { fread( contents, 1, 5, native ); fclose( native ); }
		snprintf( label, sizeof( label ), "write stays in main csgo [%s]", ids[i] ? ids[i] : "NULL" );
		Check( written && native && strcmp( contents, "probe" ) == 0, label );
		if ( ids[i] )
		{
			char paths[4096];
			g_FS->GetSearchPath( ids[i], false, paths, sizeof( paths ) );
			size_t length = strlen( paths );
			if ( length && paths[length - 1] == ';' ) paths[length - 1] = 0;
			snprintf( label, sizeof( label ), "only main csgo is a write root [%s]", ids[i] );
			Check( SamePath( paths, root ), label );
		}
	}
}

int main( int argc, char **argv )
{
	if ( argc != 4 )
	{
		printf( "usage: test_extra_assets.exe <bin/x64> <fixture-csgo> <manifest.tsv>\n" );
		return 2;
	}
	SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
	CommandLine()->CreateCmdLine( argc, argv );
	SetDllDirectoryA( argv[1] );
	char path[MAX_PATH];
	snprintf( path, sizeof( path ), "%s/vstdlib.dll", argv[1] );
	HMODULE standard = LoadLibraryA( path );
	snprintf( path, sizeof( path ), "%s/filesystem_stdio.dll", argv[1] );
	HMODULE module = LoadLibraryA( path );
	if ( !standard || !module ) { printf( "FAIL: LoadLibrary, error %lu\n", GetLastError() ); return 2; }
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
	Check( result == FS_OK, "FileSystem_LoadSearchPaths using shipped gameinfo" );
	int files = 0, looseFiles = 0;
	if ( result == FS_OK )
	{
		Check( SamePath( init.m_ModPath, argv[2] ), "mod root remains main csgo" );
		FILE *manifest = fopen( argv[3], "rb" );
		Check( manifest != NULL, "open manifest TSV" );
		char line[1024];
		while ( manifest && fgets( line, sizeof( line ), manifest ) )
		{
			line[strcspn( line, "\r\n" )] = 0;
			char *tab = strchr( line, '\t' );
			char *kind = tab ? strchr( tab + 1, '\t' ) : NULL;
			if ( kind ) *kind++ = 0;
			bool valid = tab && tab != line && strlen( tab + 1 ) == 64;
			Check( valid, "manifest TSV record" );
			if ( !valid ) continue;
			*tab = 0;
			bool packed = !kind || strcmp( kind, "loose" ) != 0;
			TestFile( line, tab + 1, argv[2], packed );
			if ( !_stricmp( line, "resource/csgo_english.txt" ) || !_stricmp( line, "resource/csgo_schinese.txt" ) )
			{
				// Match Panorama's legacy localization prefix and its named base path.
				char requested[MAX_PATH], alias[MAX_PATH], digest[65] = {}, label[512];
				snprintf( requested, sizeof( requested ), "panorama/localization/../../../csgo/%s", line );
				V_FixupPathName( alias, sizeof( alias ), requested );
				snprintf( label, sizeof( label ), "Panorama localization alias %s", alias );
				Check( ReadHash( alias, NULL, digest ) && _stricmp( digest, tab + 1 ) == 0, label );
			}
			if ( packed ) ++files;
			else ++looseFiles;
		}
		if ( manifest ) fclose( manifest );
		Check( files > 0, "nonempty manifest" );
		Check( looseFiles == 4, "schema, VMT cache and both localization files remain loose" );
		TestWrites( argv[2] );
	}
	else printf( "  %s\n", FileSystem_GetLastErrorString() );
	if ( g_Failures ) g_FS->PrintSearchPaths();
	g_FS->Shutdown();
	g_FS->Disconnect();
	printf( "extra assets: %d packed + %d loose files, %d checks, %d failures\n", files, looseFiles, g_Checks, g_Failures );
	return g_Failures ? 1 : 0;
}
