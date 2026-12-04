// Local avatar selection and decoding. Included by baseclientstate.cpp.
// EngineAvatar_UploadLocal must be declared before this file is included.

#if !defined( DEDICATED )

#ifdef _WIN32
#include "tier0/memdbgoff.h"
#include "winlite.h"
#include <commdlg.h>
#include <wincodec.h>
#ifdef CreateEvent
#undef CreateEvent
#endif
#include "tier0/memdbgon.h"
#endif

namespace
{
const int LOCAL_AVATAR_SIDE = 64;
const int LOCAL_AVATAR_RGB_BYTES = LOCAL_AVATAR_SIDE * LOCAL_AVATAR_SIDE * 3;
const int LOCAL_AVATAR_MAX_FILE_BYTES = 8 * 1024 * 1024;
const unsigned int LOCAL_AVATAR_MAX_SIDE = 4096;

CUtlString s_LocalAvatarCachedPath;
CUtlVector< byte > s_LocalAvatarCachedRGB;
bool s_bLocalAvatarCacheAttempted = false;
bool s_bLocalAvatarCacheValid = false;

void LocalAvatar_InvalidateCache()
{
	s_LocalAvatarCachedPath = "";
	s_LocalAvatarCachedRGB.RemoveAll();
	s_bLocalAvatarCacheAttempted = false;
	s_bLocalAvatarCacheValid = false;
}

#ifdef _WIN32
template <typename T> class CLocalAvatarComPtr
{
public:
	CLocalAvatarComPtr() : m_pObject( NULL ) {}
	~CLocalAvatarComPtr() { if ( m_pObject ) m_pObject->Release(); }
	T *Get() const { return m_pObject; }
	T *operator->() const { return m_pObject; }
	T **Receive() { return &m_pObject; }
private:
	CLocalAvatarComPtr( const CLocalAvatarComPtr & );
	CLocalAvatarComPtr &operator=( const CLocalAvatarComPtr & );
	T *m_pObject;
};

const char *LocalAvatar_ResolveRelativePath( const char *pszPath, char *pszFullPath, int nFullPathSize )
{
	if ( !g_pFullFileSystem )
		return NULL;

	if ( g_pFullFileSystem->RelativePathToFullPath( pszPath, "MOD", pszFullPath, nFullPathSize, FILTER_CULLPACK ) )
		return pszFullPath;

	return g_pFullFileSystem->RelativePathToFullPath( pszPath, "USRLOCAL", pszFullPath, nFullPathSize, FILTER_CULLPACK );
}

bool LocalAvatar_MakeProfileRelative( const char *pszSource, char *pszRelative, int nRelativeSize )
{
	if ( !V_IsAbsolutePath( pszSource ) || !g_pFullFileSystem ||
		!g_pFullFileSystem->FullPathToRelativePathEx( pszSource, "USRLOCAL", pszRelative, nRelativeSize ) ||
		!*pszRelative || V_IsAbsolutePath( pszRelative ) )
		return false;

	// Keep the absolute path if a MOD file would shadow the selected image.
	char source[MAX_PATH * 4];
	char resolved[MAX_PATH * 4];
	V_strncpy( source, pszSource, sizeof( source ) );
	V_FixSlashes( source );
	if ( !LocalAvatar_ResolveRelativePath( pszRelative, resolved, sizeof( resolved ) ) )
		return false;
	V_FixSlashes( resolved );
	if ( V_stricmp( source, resolved ) )
		return false;

	V_FixSlashes( pszRelative, '/' );
	return true;
}

bool LocalAvatar_ReadFile( const char *pszPath, CUtlVector< byte > &encoded )
{
	encoded.RemoveAll();
	if ( !pszPath || !*pszPath || V_strstr( pszPath, "://" ) ||
		( ( pszPath[0] == '\\' || pszPath[0] == '/' ) &&
		  ( pszPath[1] == '\\' || pszPath[1] == '/' ) ) )
	{
		Warning( "[avatar] Select a local image file.\n" );
		return false;
	}

	const char *pszExtension = V_GetFileExtension( pszPath );
	if ( !pszExtension || ( V_stricmp( pszExtension, "png" ) &&
		V_stricmp( pszExtension, "jpg" ) && V_stricmp( pszExtension, "jpeg" ) &&
		V_stricmp( pszExtension, "bmp" ) ) )
	{
		Warning( "[avatar] Supported image types: PNG, JPG and BMP.\n" );
		return false;
	}

	char fullPath[MAX_PATH * 4];
	const char *pszFullPath = pszPath;
	if ( !V_IsAbsolutePath( pszPath ) )
	{
		if ( !LocalAvatar_ResolveRelativePath( pszPath, fullPath, sizeof( fullPath ) ) )
		{
			Warning( "[avatar] Image file was not found: %s\n", pszPath );
			return false;
		}
		pszFullPath = fullPath;
	}

	wchar_t widePath[MAX_PATH * 4];
	if ( !MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, pszFullPath, -1,
		widePath, ARRAYSIZE( widePath ) ) )
	{
		// Older Windows configurations can still expose ANSI filesystem paths.
		if ( !MultiByteToWideChar( CP_ACP, 0, pszFullPath, -1,
			widePath, ARRAYSIZE( widePath ) ) )
		{
			Warning( "[avatar] Image path is too long or invalid.\n" );
			return false;
		}
	}

	HANDLE hFile = CreateFileW( widePath, GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
	if ( hFile == INVALID_HANDLE_VALUE )
	{
		Warning( "[avatar] Cannot open image file: %s\n", pszPath );
		return false;
	}

	LARGE_INTEGER size;
	const bool bHaveSize = GetFileSizeEx( hFile, &size ) != FALSE;
	if ( !bHaveSize || size.QuadPart <= 0 || size.QuadPart > LOCAL_AVATAR_MAX_FILE_BYTES )
	{
		CloseHandle( hFile );
		Warning( "[avatar] Image file must be nonempty and no larger than 8 MiB.\n" );
		return false;
	}

	encoded.SetCount( static_cast<int>( size.QuadPart ) );
	DWORD bytesRead = 0;
	const bool bRead = ::ReadFile( hFile, encoded.Base(), encoded.Count(), &bytesRead, NULL ) != FALSE;
	CloseHandle( hFile );
	if ( !bRead || bytesRead != static_cast<DWORD>( encoded.Count() ) )
	{
		encoded.RemoveAll();
		Warning( "[avatar] Cannot read image file: %s\n", pszPath );
		return false;
	}
	return true;
}

bool LocalAvatar_DecodeRGB( const char *pszPath, CUtlVector< byte > &rgb )
{
	rgb.RemoveAll();
	CUtlVector< byte > encoded;
	if ( !LocalAvatar_ReadFile( pszPath, encoded ) )
		return false;

	const HRESULT hrInit = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
	if ( FAILED( hrInit ) && hrInit != RPC_E_CHANGED_MODE )
	{
		Warning( "[avatar] Windows image decoder initialization failed.\n" );
		return false;
	}

	bool bDecoded = false;
	HRESULT hr = E_FAIL;
	{
		CLocalAvatarComPtr< IWICImagingFactory > factory;
		CLocalAvatarComPtr< IWICStream > stream;
		CLocalAvatarComPtr< IWICBitmapDecoder > decoder;
		CLocalAvatarComPtr< IWICBitmapFrameDecode > frame;
		CLocalAvatarComPtr< IWICBitmapScaler > scaler;
		CLocalAvatarComPtr< IWICFormatConverter > converter;
		// Local GUID values avoid adding a windowscodecs.lib dependency.
		static const GUID factoryClass =
			{ 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
		static const GUID rgbaFormat =
			{ 0xf5c7ad2d, 0x6a8d, 0x43dd, { 0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9 } };
		do
		{
			hr = CoCreateInstance( factoryClass, NULL, CLSCTX_INPROC_SERVER,
				__uuidof( IWICImagingFactory ), reinterpret_cast<void **>( factory.Receive() ) );
			if ( FAILED( hr ) ) break;
			hr = factory->CreateStream( stream.Receive() );
			if ( FAILED( hr ) ) break;
			hr = stream->InitializeFromMemory( encoded.Base(), encoded.Count() );
			if ( FAILED( hr ) ) break;
			hr = factory->CreateDecoderFromStream( stream.Get(), NULL,
				WICDecodeMetadataCacheOnDemand, decoder.Receive() );
			if ( FAILED( hr ) ) break;
			hr = decoder->GetFrame( 0, frame.Receive() );
			if ( FAILED( hr ) ) break;
			UINT width = 0, height = 0;
			hr = frame->GetSize( &width, &height );
			if ( FAILED( hr ) ) break;
			if ( !width || !height || width > LOCAL_AVATAR_MAX_SIDE || height > LOCAL_AVATAR_MAX_SIDE )
			{
				Warning( "[avatar] Image dimensions must be between 1 and 4096 pixels per side.\n" );
				hr = E_INVALIDARG;
				break;
			}
			hr = factory->CreateBitmapScaler( scaler.Receive() );
			if ( FAILED( hr ) ) break;
			hr = scaler->Initialize( frame.Get(), LOCAL_AVATAR_SIDE, LOCAL_AVATAR_SIDE,
				WICBitmapInterpolationModeFant );
			if ( FAILED( hr ) ) break;
			hr = factory->CreateFormatConverter( converter.Receive() );
			if ( FAILED( hr ) ) break;
			hr = converter->Initialize( scaler.Get(), rgbaFormat, WICBitmapDitherTypeNone,
				NULL, 0.0, WICBitmapPaletteTypeCustom );
			if ( FAILED( hr ) ) break;
			byte rgba[LOCAL_AVATAR_SIDE * LOCAL_AVATAR_SIDE * 4];
			hr = converter->CopyPixels( NULL, LOCAL_AVATAR_SIDE * 4, sizeof( rgba ), rgba );
			if ( FAILED( hr ) ) break;
			rgb.SetCount( LOCAL_AVATAR_RGB_BYTES );
			for ( int i = 0; i < LOCAL_AVATAR_SIDE * LOCAL_AVATAR_SIDE; ++i )
				V_memcpy( rgb.Base() + i * 3, rgba + i * 4, 3 );
			bDecoded = true;
		} while ( false );
	}
	if ( SUCCEEDED( hrInit ) )
		CoUninitialize();
	if ( !bDecoded )
	{
		rgb.RemoveAll();
		Warning( "[avatar] Cannot decode image '%s' (0x%08x); using the Steam avatar.\n",
			pszPath, static_cast<unsigned int>( hr ) );
	}
	return bDecoded;
}

bool LocalAvatar_PickFile( char *pszPath, int pathSize )
{
	wchar_t path[MAX_PATH] = { 0 };
	OPENFILENAMEW dialog = { 0 };
	dialog.lStructSize = sizeof( dialog );
	dialog.hwndOwner = GetActiveWindow();
	dialog.lpstrFilter = L"Images (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0\0";
	dialog.lpstrFile = path;
	dialog.nMaxFile = ARRAYSIZE( path );
	dialog.lpstrTitle = L"Select player avatar";
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER |
		OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
	if ( !GetOpenFileNameW( &dialog ) )
	{
		if ( CommDlgExtendedError() )
			Warning( "[avatar] Image selection dialog failed.\n" );
		return false;
	}
	return WideCharToMultiByte( CP_UTF8, 0, path, -1, pszPath, pathSize, NULL, NULL ) != 0;
}
#else
bool LocalAvatar_DecodeRGB( const char *, CUtlVector< byte > &rgb )
{
	rgb.RemoveAll();
	Warning( "[avatar] Local image loading is available on Windows only.\n" );
	return false;
}
#endif
}

static void LocalAvatar_FileChanged( IConVar *pVar, const char *pszOldValue, float flOldValue );
static ConVar cl_avatarfile( "cl_avatarfile", "", FCVAR_ARCHIVE,
	"Local avatar (PNG/JPG/BMP). Relative paths search the game and user directories. Empty uses Steam, default clears the avatar.",
	LocalAvatar_FileChanged );

bool LocalAvatar_LoadRGB( CUtlVector< byte > &rgb, bool &bOverride )
{
	rgb.RemoveAll();
	bOverride = false;
	const char *pszPath = cl_avatarfile.GetString();
	if ( !pszPath || !*pszPath || !V_stricmp( pszPath, "steam" ) )
		return false;
	if ( !V_stricmp( pszPath, "default" ) )
	{
		bOverride = true;
		return true;
	}
	if ( !s_bLocalAvatarCacheAttempted || V_strcmp( s_LocalAvatarCachedPath.String(), pszPath ) )
	{
		s_LocalAvatarCachedPath = pszPath;
		s_bLocalAvatarCacheAttempted = true;
		s_bLocalAvatarCacheValid = LocalAvatar_DecodeRGB( pszPath, s_LocalAvatarCachedRGB );
	}
	if ( !s_bLocalAvatarCacheValid )
		return false;
	rgb.SetCount( s_LocalAvatarCachedRGB.Count() );
	V_memcpy( rgb.Base(), s_LocalAvatarCachedRGB.Base(), rgb.Count() );
	bOverride = true;
	return true;
}

static void LocalAvatar_FileChanged( IConVar *, const char *, float )
{
	LocalAvatar_InvalidateCache();
	EngineAvatar_UploadLocal();
}

class CLocalPlayerAvatar : public ILocalPlayerAvatar
{
	bool PickFile( char *pPath, int nPathSize ) OVERRIDE
	{
		if ( GetBaseLocalClient().IsConnected() )
		{
			Warning( "[avatar] Return to the main menu before choosing an image, or specify an image path.\n" );
			return false;
		}
#ifdef _WIN32
		return LocalAvatar_PickFile( pPath, nPathSize );
#else
		return false;
#endif
	}

	bool SetSource( const char *pszSource ) OVERRIDE
	{
		if ( !pszSource || !*pszSource || !V_stricmp( pszSource, "steam" ) )
			pszSource = "";
		const bool bImageFile = *pszSource && V_stricmp( pszSource, "default" );

#ifdef _WIN32
		char profileRelative[MAX_PATH * 4];
		if ( bImageFile && LocalAvatar_MakeProfileRelative( pszSource, profileRelative, sizeof( profileRelative ) ) )
			pszSource = profileRelative;
#endif
		// This archived value must round-trip through a quoted command in config.cfg.
		if ( V_strlen( pszSource ) > CCommand::MaxCommandLength() - sizeof( "cl_avatarfile \"\"" ) ||
			strpbrk( pszSource, "\"\r\n" ) )
		{
			Warning( "[avatar] Image path cannot be saved in the user config.\n" );
			return false;
		}

		if ( bImageFile )
		{
			CUtlVector< byte > rgb;
			if ( !LocalAvatar_DecodeRGB( pszSource, rgb ) )
				return false;
		}

		if ( !V_strcmp( cl_avatarfile.GetString(), pszSource ) )
		{
			LocalAvatar_InvalidateCache();
			EngineAvatar_UploadLocal();
		}
		else
		{
			cl_avatarfile.SetValue( pszSource );
		}
		return true;
	}
};

static CLocalPlayerAvatar s_LocalPlayerAvatar;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CLocalPlayerAvatar, ILocalPlayerAvatar, LOCAL_PLAYER_AVATAR_INTERFACE_VERSION, s_LocalPlayerAvatar );

CON_COMMAND( csgo2019_avatar, "Select a local player avatar: [image path|default|steam|reload]." )
{
	ILocalPlayerAvatar &avatar = s_LocalPlayerAvatar;
	char selectedPath[MAX_PATH * 4];
	const char *pszSource = args.ArgC() == 2 ? args[1] : args.ArgS();
	if ( args.ArgC() < 2 )
	{
		if ( !avatar.PickFile( selectedPath, sizeof( selectedPath ) ) )
			return;
		pszSource = selectedPath;
	}

	if ( !V_stricmp( pszSource, "reload" ) )
	{
		LocalAvatar_InvalidateCache();
		EngineAvatar_UploadLocal();
		return;
	}

	avatar.SetSource( pszSource );
}

#endif // !DEDICATED
