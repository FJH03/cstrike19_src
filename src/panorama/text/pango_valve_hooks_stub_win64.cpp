//=================================================================================================
//  x64 equivalent of Valve's private pango/fontconfig hooks (pure IAT redirects, no third-party
//  DLL file is modified).
//
//  1) FT_New_Face - libpangoft2-1.0-0.dll / libfontconfig-1.dll / cairo.dll
//     The official DLLs export pango_ft2_new_face_substitute / fontconfig_ft2_new_face_substitute,
//     which CUIFontLoaderLinux uses to register UI_Font_New_Face_Override (feeds the decrypted
//     .vfont data). The MSYS2 builds export neither, so point the FT_New_Face import slot at a
//     wrapper that forwards to the override the game registered.
//
//  2) hb_blob_create_from_file - libpangoft2-1.0-0.dll
//     pango 1.54 maps glyphs with HarfBuzz, and the hb_face comes from
//     pango_fc_font_map_get_hb_face() -> hb_blob_create_from_file(FC_FILE), i.e. from the encrypted
//     container. HarfBuzz finds no usable cmap, every glyph gets PANGO_GLYPH_UNKNOWN_FLAG and the
//     HUD numbers/money/timers render blank. Feed it the buffer the loader already decrypted.
//
//  3) FcFontSetMatch / FcFontSetSort - libpangoft2-1.0-0.dll
//     Filter candidates before matching/charset trimming, preserving their input order.
//     Suppress modern variable faces only when a shipped static face supplies the same family.
//     This is compatibility with the old font stack, not an official app-font priority rule.
//
//  4) FT_Set_Char_Size / hb_font_set_scale - libpangoft2-1.0-0.dll only
//     Official x86 Pango rounds to 26.6 units, subtracts 64, then requests a nominal size.
//     Modern Pango measures with HarfBuzz independently of FT; apply the same size there,
//     otherwise advances and baselines describe a larger font than the one being drawn.
//
//  5) FONTCONFIG_PATH / FONTCONFIG_FILE -> msvcrt, config built early
//     The game sets those with SDL_setenv (SetEnvironmentVariable), but the MSYS2 fontconfig links
//     msvcrt.dll and its getenv() cannot see that change: <include>conf.d</include> then fails to
//     resolve, the whole fonts.conf is rejected and fontconfig falls back to its built-in default.
//     Push the variables into msvcrt as well and build the config here.
//
//  x64 only; background and measurements in X64_PORT.md 14.3.
//=================================================================================================

#include <windows.h>
#include <string.h>

#include <tier0/dbg.h>
#include <tier0/platform.h>
#include <tier0/icommandline.h>
#include <tier1/strtools.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <fontconfig/fontconfig.h>

#include "uifontfileloaderlinux.h"

typedef FT_Error ( *FTNewFaceFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FT_Error ( *PangoFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FT_Error ( *FontConfigFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FcFontSet *( *FcFontSetSortFunc )( FcConfig *, FcFontSet **, int, FcPattern *, FcBool, FcCharSet **, FcResult * );
typedef FcPattern *( *FcFontSetMatchFunc )( FcConfig *, FcFontSet **, int, FcPattern *, FcResult * );
typedef FT_Error ( *FTRequestSizeFunc )( FT_Face, FT_Size_Request );
typedef void ( *HBFontSetScaleFunc )( void *, int, int );
typedef void ( *PangoFT2RenderTransformedFunc )( void *, const void *, void *, void *, int, int );
typedef void *( *PangoFT2FontGetFaceFunc )( void * );

static FontConfigFT2NewFaceOverrideFunc	s_pfnOverride = NULL;
static FTNewFaceFunc					s_pfnOriginalFTNewFace = NULL;
static FcFontSetSortFunc				s_pfnFcFontSetSortOriginal = NULL;
static FcFontSetMatchFunc s_pfnFcFontSetMatchOriginal = NULL;
static FTRequestSizeFunc s_pfnFTRequestSize = NULL;
static bool s_bSizeHookInstalled = false;
static HBFontSetScaleFunc s_pfnHBFontSetScale = NULL;
static PangoFT2RenderTransformedFunc	s_pfnPangoFT2RenderTransformed = NULL;
static PangoFT2FontGetFaceFunc			s_pfnPangoFT2FontGetFace = NULL;

struct HookedSlot_t
{
	const char *	pszModule;
	void **			ppSlot;
	FTNewFaceFunc	pfnOriginal;
};

static HookedSlot_t	s_HookedSlots[4];
static int			s_nHookedSlots = 0;

static void **FindImportSlot( HMODULE hModule, const char *pszDll, const char *pszFunc );
static bool ContainsNoCase( const char *pszStr, const char *pszSub );


//-----------------------------------------------------------------------------
// Generic IAT hook installer
//-----------------------------------------------------------------------------
static bool InstallImportHookOnModule( HMODULE hModule, const char *pszDll, const char *pszFunc,
									   void *pfnHook, void **ppOriginal )
{
	if ( !hModule )
		return false;

	void **ppSlot = FindImportSlot( hModule, pszDll, pszFunc );
	if ( !ppSlot )
	{
		Msg( "[font-hook] %s!%s import slot not found\n", pszDll, pszFunc );
		return false;
	}

	DWORD flOldProtect = 0;
	if ( !VirtualProtect( ppSlot, sizeof( void * ), PAGE_READWRITE, &flOldProtect ) )
		return false;

	if ( ppOriginal )
		*ppOriginal = *ppSlot;
	*ppSlot = pfnHook;

	DWORD flTmp = 0;
	VirtualProtect( ppSlot, sizeof( void * ), flOldProtect, &flTmp );
	return true;
}


static bool InstallImportHook( const char *pszModule, const char *pszDll, const char *pszFunc,
							   void *pfnHook, void **ppOriginal )
{
	return InstallImportHookOnModule( GetModuleHandleA( pszModule ), pszDll, pszFunc, pfnHook, ppOriginal );
}


//-----------------------------------------------------------------------------
// Find the IAT slot of <pszDll>!<pszFunc> inside hModule
//-----------------------------------------------------------------------------
static void **FindImportSlot( HMODULE hModule, const char *pszDll, const char *pszFunc )
{
	BYTE *pBase = (BYTE *)hModule;
	if ( !pBase )
		return NULL;

	IMAGE_DOS_HEADER *pDos = (IMAGE_DOS_HEADER *)pBase;
	if ( pDos->e_magic != IMAGE_DOS_SIGNATURE )
		return NULL;

	IMAGE_NT_HEADERS *pNt = (IMAGE_NT_HEADERS *)( pBase + pDos->e_lfanew );
	if ( pNt->Signature != IMAGE_NT_SIGNATURE )
		return NULL;

	const IMAGE_DATA_DIRECTORY &importDir = pNt->OptionalHeader.DataDirectory[ IMAGE_DIRECTORY_ENTRY_IMPORT ];
	if ( importDir.VirtualAddress == 0 )
		return NULL;

	for ( IMAGE_IMPORT_DESCRIPTOR *pDesc = (IMAGE_IMPORT_DESCRIPTOR *)( pBase + importDir.VirtualAddress );
		  pDesc->Name != 0; ++pDesc )
	{
		if ( _stricmp( (const char *)( pBase + pDesc->Name ), pszDll ) != 0 )
			continue;

		IMAGE_THUNK_DATA *pNameThunk = (IMAGE_THUNK_DATA *)( pBase + ( pDesc->OriginalFirstThunk ? pDesc->OriginalFirstThunk : pDesc->FirstThunk ) );
		IMAGE_THUNK_DATA *pIatThunk = (IMAGE_THUNK_DATA *)( pBase + pDesc->FirstThunk );
		for ( ; pNameThunk->u1.AddressOfData != 0; ++pNameThunk, ++pIatThunk )
		{
			if ( IMAGE_SNAP_BY_ORDINAL( pNameThunk->u1.Ordinal ) )
				continue;

			IMAGE_IMPORT_BY_NAME *pByName = (IMAGE_IMPORT_BY_NAME *)( pBase + pNameThunk->u1.AddressOfData );
			if ( strcmp( (const char *)pByName->Name, pszFunc ) == 0 )
				return (void **)&pIatThunk->u1.Function;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Case-insensitive substring test
//-----------------------------------------------------------------------------
static bool ContainsNoCase( const char *pszStr, const char *pszSub )
{
	if ( !pszStr || !pszSub )
		return false;

	size_t nSub = strlen( pszSub );
	if ( nSub == 0 )
		return true;

	for ( const char *p = pszStr; *p; ++p )
	{
		if ( _strnicmp( p, pszSub, nSub ) == 0 )
			return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// 1) FT_New_Face: route through the override the game registered (it loads the decrypted
//    .vfont data itself and falls back to the original loader for ordinary files).
//-----------------------------------------------------------------------------
static FT_Error Hook_FT_New_Face( FT_Library library, const char *pszFilePathname, FT_Long iFace, FT_Face *pFace )
{
	FontConfigFT2NewFaceOverrideFunc pfnOverride = s_pfnOverride;

	if ( pfnOverride )
		return pfnOverride( library, pszFilePathname, iFace, pFace );

	if ( s_pfnOriginalFTNewFace )
		return s_pfnOriginalFTNewFace( library, pszFilePathname, iFace, pFace );

	return FT_Err_Invalid_Argument;
}


static bool InstallFTNewFaceHook( const char *pszModule )
{
	HMODULE hModule = GetModuleHandleA( pszModule );
	if ( !hModule )
		return false;	// not loaded (cairo may be absent)

	for ( int i = 0; i < s_nHookedSlots; ++i )
	{
		if ( _stricmp( s_HookedSlots[i].pszModule, pszModule ) == 0 )
			return true;	// already hooked
	}

	if ( s_nHookedSlots >= (int)ARRAYSIZE( s_HookedSlots ) )
	{
		Msg( "[font-hook] too many hooked modules\n" );
		return false;
	}

	void **ppSlot = FindImportSlot( hModule, "libfreetype-6.dll", "FT_New_Face" );
	if ( !ppSlot )
	{
		Msg( "[font-hook] FT_New_Face import slot not found in %s\n", pszModule );
		return false;
	}

	DWORD flOldProtect = 0;
	if ( !VirtualProtect( ppSlot, sizeof( void * ), PAGE_READWRITE, &flOldProtect ) )
		return false;

	FTNewFaceFunc pfnOriginal = (FTNewFaceFunc)*ppSlot;
	*ppSlot = (void *)&Hook_FT_New_Face;

	DWORD flTmp = 0;
	VirtualProtect( ppSlot, sizeof( void * ), flOldProtect, &flTmp );
	FlushInstructionCache( GetCurrentProcess(), ppSlot, sizeof( void * ) );

	if ( !s_pfnOriginalFTNewFace )
		s_pfnOriginalFTNewFace = pfnOriginal;

	HookedSlot_t &slot = s_HookedSlots[ s_nHookedSlots++ ];
	slot.pszModule = pszModule;
	slot.ppSlot = ppSlot;
	slot.pfnOriginal = pfnOriginal;
	return true;
}


//-----------------------------------------------------------------------------
// 2) HarfBuzz face data: hand the shaper the decrypted font instead of the raw .vfont.
//-----------------------------------------------------------------------------
typedef struct hb_blob_t hb_blob_t;
typedef hb_blob_t *( *HbBlobCreateFromFileFunc )( const char *pszFileName );
typedef hb_blob_t *( *HbBlobCreateFunc )( const char *pData, unsigned int nLength, int eMode,
										  void *pUserData, void ( *pfnDestroy )( void * ) );

// hb_memory_mode_t: DUPLICATE=0, READONLY=1, WRITABLE=2, READONLY_MAY_MAKE_WRITABLE=3.
// DUPLICATE makes HarfBuzz own a copy, so the blob does not alias the loader's buffer.
#define HB_MEMORY_MODE_DUPLICATE 0

static HbBlobCreateFromFileFunc	s_pfnHbBlobCreateFromFile = NULL;
static HbBlobCreateFunc			s_pfnHbBlobCreate = NULL;
static bool						s_bHbBlobHookInstalled = false;


static hb_blob_t *Hook_hb_blob_create_from_file( const char *pszFileName )
{
	if ( pszFileName && pszFileName[0] && s_pfnHbBlobCreate )
	{
		const CUtlBuffer *pBuf = panorama::CUIFontLoaderLinux::GetInstance().FindFontData( pszFileName );
		if ( pBuf && pBuf->TellPut() > 0 )
		{
			return s_pfnHbBlobCreate( (const char *)pBuf->Base(), (unsigned int)pBuf->TellPut(),
									  HB_MEMORY_MODE_DUPLICATE, NULL, NULL );
		}
	}

	if ( s_pfnHbBlobCreateFromFile )
		return s_pfnHbBlobCreateFromFile( pszFileName );
	return NULL;
}


static bool InstallHbBlobCreateFromFileHook( const char *pszModule )
{
	if ( s_bHbBlobHookInstalled )
		return true;

	HMODULE hHarfbuzz = GetModuleHandleA( "libharfbuzz-0.dll" );
	if ( !hHarfbuzz )
		return false;

	s_pfnHbBlobCreate = (HbBlobCreateFunc)GetProcAddress( hHarfbuzz, "hb_blob_create" );
	if ( !s_pfnHbBlobCreate )
	{
		Msg( "[font-hook] hb_blob_create not exported by libharfbuzz-0.dll\n" );
		return false;
	}

	void *pfnOriginal = NULL;
	if ( !InstallImportHook( pszModule, "libharfbuzz-0.dll", "hb_blob_create_from_file",
							 (void *)&Hook_hb_blob_create_from_file, &pfnOriginal ) )
		return false;

	s_pfnHbBlobCreateFromFile = (HbBlobCreateFromFileFunc)pfnOriginal;
	s_bHbBlobHookInstalled = true;
	return true;
}


//-----------------------------------------------------------------------------
// Shared candidate policy. Official fontconfig filters before matching and trimming;
// never delete entries from a sorted set (that can discard the only remaining fallback).
//-----------------------------------------------------------------------------
static const char *FontSetFile( FcPattern *pFont, FcChar8 **ppszFile )
{
    *ppszFile = NULL;
    if ( pFont )
        FcPatternGetString( pFont, FC_FILE, 0, ppszFile );
    return (const char *)*ppszFile;
}

static bool IsWhitelistedFontFile( const char *pszPath )
{
    // Official fontconfig 730: case-insensitive substring of the complete path.
    return !pszPath || ContainsNoCase( pszPath, "Arial" ) || ContainsNoCase( pszPath, ".vfont" ) ||
        ContainsNoCase( pszPath, "notosans" ) || ContainsNoCase( pszPath, "notoserif" ) ||
        ContainsNoCase( pszPath, "notomono-regular" );
}

static bool IsShippedFontConfigLoaded( FcConfig *pConfig )
{
    FcStrList *pFiles = pConfig ? FcConfigGetConfigFiles( pConfig ) : NULL;
    if ( !pFiles )
        return false;
    bool bFound = false;
    FcStrListFirst( pFiles );
    for ( const FcChar8 *p = FcStrListNext( pFiles ); p && !bFound; p = FcStrListNext( pFiles ) )
        bFound = ContainsNoCase( (const char *)p, "panorama" ) && ContainsNoCase( (const char *)p, "fonts.conf" );
    FcStrListDone( pFiles );
    return bFound;
}

static int PatternInt( FcPattern *pFont, const char *pszObject )
{
    int nValue = 0;
    FcPatternGetInteger( pFont, pszObject, 0, &nValue );
    return nValue;
}

static bool IsVariableFace( FcPattern *pFont )
{
    FcBool bVariable = FcFalse;
    FcPatternGetBool( pFont, "variable", 0, &bVariable );
    return bVariable || ( PatternInt( pFont, FC_INDEX ) & 0x7fff0000 ) != 0;
}

static bool IsShippedFace( FcPattern *pFont )
{
    FcChar8 *pszFile;
    return ContainsNoCase( FontSetFile( pFont, &pszFile ), ".vfont" ) && !IsVariableFace( pFont );
}

static bool HasShippedFamily( FcFontSet *pAppFonts, FcPattern *pFont )
{
    FcChar8 *pszFamily = NULL;
    if ( FcPatternGetString( pFont, FC_FAMILY, 0, &pszFamily ) != FcResultMatch )
        return false;
    for ( int i = 0; i < pAppFonts->nfont; ++i )
    {
        FcPattern *pApp = pAppFonts->fonts[i];
        FcChar8 *pszAppFamily = NULL;
        if ( IsShippedFace( pApp ) && PatternInt( pApp, FC_SLANT ) == PatternInt( pFont, FC_SLANT ) &&
            FcPatternGetString( pApp, FC_FAMILY, 0, &pszAppFamily ) == FcResultMatch &&
            _stricmp( (const char *)pszFamily, (const char *)pszAppFamily ) == 0 )
            return true;
    }
    return false;
}

static FcFontSet *BuildFontCandidates( FcConfig *pConfig, FcFontSet **ppSets, int nSets )
{
    if ( !pConfig )
        pConfig = FcConfigGetCurrent();
    if ( !ppSets || nSets <= 0 || !IsShippedFontConfigLoaded( pConfig ) )
        return NULL;
    FcFontSet *pAppFonts = FcConfigGetFonts( pConfig, FcSetApplication );
    bool bHasShipped = false;
    for ( int i = 0; pAppFonts && i < pAppFonts->nfont; ++i )
        bHasShipped = bHasShipped || IsShippedFace( pAppFonts->fonts[i] );
    // Broken/missing game data must still be able to fall back to system fonts.
    if ( !bHasShipped )
        return NULL;
    FcFontSet *pFiltered = FcFontSetCreate();
    if ( !pFiltered )
        return NULL;
    for ( int i = 0; i < nSets; ++i )
    {
        FcFontSet *pSet = ppSets[i];
        for ( int j = 0; pSet && j < pSet->nfont; ++j )
        {
            FcPattern *pFont = pSet->fonts[j];
            FcChar8 *pszFile;
            if ( !IsWhitelistedFontFile( FontSetFile( pFont, &pszFile ) ) ||
                ( IsVariableFace( pFont ) && HasShippedFamily( pAppFonts, pFont ) ) )
                continue;
            FcPatternReference( pFont );
            if ( !FcFontSetAdd( pFiltered, pFont ) )
            {
                FcPatternDestroy( pFont );
                FcFontSetDestroy( pFiltered );
                return NULL;
            }
        }
    }
    if ( !pFiltered->nfont )
    {
        FcFontSetDestroy( pFiltered );
        return NULL;
    }
    return pFiltered;
}

static void LogFontMatch( const char *pszOperation, FcPattern *pRequest, FcPattern *pFont )
{
    if ( !pFont || !CommandLine()->HasParm( "-panorama_font_logging" ) )
        return;
    FcChar8 *pszFamily = NULL, *pszFile = NULL;
    FcPatternGetString( pRequest, FC_FAMILY, 0, &pszFamily );
    Msg( "[font-hook] %s family=%s request-weight=%d selected-weight=%d file=%s\n",
        pszOperation, pszFamily ? (const char *)pszFamily : "?", PatternInt( pRequest, FC_WEIGHT ),
        PatternInt( pFont, FC_WEIGHT ), FontSetFile( pFont, &pszFile ) ? (const char *)pszFile : "?" );
}

static FcPattern *Hook_FcFontSetMatch( FcConfig *pConfig, FcFontSet **ppSets, int nSets,
                                      FcPattern *pPattern, FcResult *pResult )
{
    FcFontSet *pFiltered = BuildFontCandidates( pConfig, ppSets, nSets );
    FcPattern *pMatch = s_pfnFcFontSetMatchOriginal( pConfig, pFiltered ? &pFiltered : ppSets,
        pFiltered ? 1 : nSets, pPattern, pResult );
    if ( pFiltered )
        FcFontSetDestroy( pFiltered );
    LogFontMatch( "match", pPattern, pMatch );
    return pMatch;
}

static FcFontSet *Hook_FcFontSetSort( FcConfig *pConfig, FcFontSet **ppSets, int nSets,
                                    FcPattern *pPattern, FcBool bTrim, FcCharSet **ppCsp, FcResult *pResult )
{
    FcFontSet *pFiltered = BuildFontCandidates( pConfig, ppSets, nSets );
    FcFontSet *pSorted = s_pfnFcFontSetSortOriginal( pConfig, pFiltered ? &pFiltered : ppSets,
        pFiltered ? 1 : nSets, pPattern, bTrim, ppCsp, pResult );
    if ( pFiltered )
        FcFontSetDestroy( pFiltered );
    if ( pSorted && pSorted->nfont )
        LogFontMatch( "sort", pPattern, pSorted->fonts[0] );
    return pSorted;
}

static void InstallFontMatchHooks( const char *pszModule )
{
    if ( !s_pfnFcFontSetMatchOriginal )
        InstallImportHook( pszModule, "libfontconfig-1.dll", "FcFontSetMatch",
            (void *)&Hook_FcFontSetMatch, (void **)&s_pfnFcFontSetMatchOriginal );
    if ( !s_pfnFcFontSetSortOriginal )
        InstallImportHook( pszModule, "libfontconfig-1.dll", "FcFontSetSort",
            (void *)&Hook_FcFontSetSort, (void **)&s_pfnFcFontSetSortOriginal );
}

// Official x86 Pango VA 0x10006846/0x10006870: subtract one pixel in 26.6 units.
// Redirect only Pango FT2's import, leaving fontconfig/cairo/other FreeType users alone.
static FT_Error Hook_FT_Set_Char_Size( FT_Face face, FT_F26Dot6 width, FT_F26Dot6 height,
                                      FT_UInt, FT_UInt )
{
    FT_Size_RequestRec request;
    request.type = FT_SIZE_REQUEST_TYPE_NOMINAL;
    request.width = width > 128 ? width - 64 : 64;
    request.height = height > 128 ? height - 64 : 64;
    request.horiResolution = 72;
    request.vertResolution = 72;
    return s_pfnFTRequestSize( face, &request );
}

// Official Pango derives metrics from the resized FT face (x86 VA 0x100021B0).
// Pango 1.54 instead creates an independent HB font (x64 VA 0x31D4F1880).
// Keep its scale in step with the FT request, including 26.6 rounding and the 1px floor.
static int AdjustHarfBuzzScale( int scale )
{
    const __int64 magnitude = scale < 0 ? -(__int64)scale : scale;
    const __int64 rounded = ( ( magnitude + 8 ) / 16 ) * 16;
    const int adjusted = (int)( rounded > 2048 ? rounded - 1024 : 1024 );
    return scale < 0 ? -adjusted : adjusted;
}

static void Hook_hb_font_set_scale( void *font, int xScale, int yScale )
{
    s_pfnHBFontSetScale( font, AdjustHarfBuzzScale( xScale ), AdjustHarfBuzzScale( yScale ) );
}

static void InstallFontSizeHook( const char *pszModule )
{
    if ( s_bSizeHookInstalled )
        return;
    HMODULE hFreeType = GetModuleHandleA( "libfreetype-6.dll" );
    s_pfnFTRequestSize = hFreeType ? (FTRequestSizeFunc)GetProcAddress( hFreeType, "FT_Request_Size" ) : NULL;
    if ( !s_pfnFTRequestSize )
    {
        Msg( "[font-hook] FT_Request_Size not found\n" );
        return;
    }
    s_bSizeHookInstalled = InstallImportHook( pszModule, "libfreetype-6.dll", "FT_Set_Char_Size",
        (void *)&Hook_FT_Set_Char_Size, NULL );
    if ( s_bSizeHookInstalled && !s_pfnHBFontSetScale )
        InstallImportHook( pszModule, "libharfbuzz-0.dll", "hb_font_set_scale",
            (void *)&Hook_hb_font_set_scale, (void **)&s_pfnHBFontSetScale );
}


//-----------------------------------------------------------------------------
// pango 1.54's FT2 renderer does not lazily create ft2font->face itself (upstream pango used to
// do that inside the render path, which is where Valve's private hook fed the .vfont data).
// Without this call the face stays NULL for fonts reachable only through our FT_New_Face hook and
// every glyph renders blank, so force the lazy creation before rendering.
//-----------------------------------------------------------------------------
static void Hook_pango_ft2_render_transformed( void *pBitmap, const void *pMatrix, void *pFont,
												void *pGlyphs, int x, int y )
{
	if ( s_pfnPangoFT2FontGetFace && pFont )
		s_pfnPangoFT2FontGetFace( pFont );

	if ( s_pfnPangoFT2RenderTransformed )
		s_pfnPangoFT2RenderTransformed( pBitmap, pMatrix, pFont, pGlyphs, x, y );
}


static bool InstallRenderTransformHook( HMODULE hSelf )
{
	HMODULE hPangoFT2 = GetModuleHandleA( "libpangoft2-1.0-0.dll" );
	if ( !hSelf || !hPangoFT2 )
		return false;

	s_pfnPangoFT2RenderTransformed = (PangoFT2RenderTransformedFunc)GetProcAddress( hPangoFT2, "pango_ft2_render_transformed" );
	s_pfnPangoFT2FontGetFace = (PangoFT2FontGetFaceFunc)GetProcAddress( hPangoFT2, "pango_ft2_font_get_face" );
	if ( !s_pfnPangoFT2RenderTransformed )
		return false;

	void *pfnOriginal = NULL;
	return InstallImportHookOnModule( hSelf, "libpangoft2-1.0-0.dll", "pango_ft2_render_transformed",
									  (void *)&Hook_pango_ft2_render_transformed, &pfnOriginal );
}


//-----------------------------------------------------------------------------
// 4) FONTCONFIG_PATH / FONTCONFIG_FILE -> msvcrt
//
// The game sets FONTCONFIG_PATH with SDL_setenv() = SetEnvironmentVariable(), but the MSYS2
// fontconfig is linked against msvcrt.dll and reads the variable with msvcrt's getenv(), which
// keeps its own copy of the environment and never sees that change. Without it fontconfig cannot
// resolve <include>conf.d</include> relative to panorama/fonts, fails to load fonts.conf as a
// whole and falls back to its built-in default (system fonts only, no conf.d rendering rules).
// This must happen before fontconfig's first Fc* call, which is why it runs from the substitute
// registration (CUIFontLoaderLinux::Initialize, ahead of the font map creation and of any
// FcConfigAppFontAddDir).
//-----------------------------------------------------------------------------
typedef int ( *MsvcrtPutEnvFunc )( const char *pszAssignment );

static void SyncEnvVarToMsvcrt( const char *pszName )
{
	char szValue[1024];
	DWORD cbValue = GetEnvironmentVariableA( pszName, szValue, sizeof( szValue ) );
	if ( cbValue == 0 || cbValue >= sizeof( szValue ) )
		return;

	static MsvcrtPutEnvFunc s_pfnPutEnv = NULL;
	static bool s_bLookedUp = false;
	if ( !s_bLookedUp )
	{
		s_bLookedUp = true;
		HMODULE hMsvcrt = GetModuleHandleA( "msvcrt.dll" );
		if ( hMsvcrt )
			s_pfnPutEnv = (MsvcrtPutEnvFunc)GetProcAddress( hMsvcrt, "_putenv" );
	}
	if ( !s_pfnPutEnv )
	{
		Msg( "[font-hook] msvcrt.dll!_putenv not found, %s not visible to fontconfig\n", pszName );
		return;
	}

	char szAssignment[1200];
	V_snprintf( szAssignment, sizeof( szAssignment ), "%s=%s", pszName, szValue );
	s_pfnPutEnv( szAssignment );
}


static void SyncFontConfigEnv()
{
	static bool s_bSynced = false;
	if ( s_bSynced )
		return;
	s_bSynced = true;

	SyncEnvVarToMsvcrt( "FONTCONFIG_PATH" );
	SyncEnvVarToMsvcrt( "FONTCONFIG_FILE" );

    // RegisterDir registers each decoded font directly on Win64; it does not consume stale
    // directory caches and does not need write access to the game's font directory.
    FcConfigGetCurrent();
}


//-----------------------------------------------------------------------------
// Valve private hook entry points (x64 equivalent)
//
// Note: passing NULL must NOT unhook. The official DLLs keep using their
// internal pointer and just point it back at the real FT_New_Face, i.e. the
// redirection stays installed for the whole process lifetime. Unhooking here
// would break every later face creation (map load / UI re-init) - the game
// calls Shutdown() when the panorama engine is torn down and later recreated.
//-----------------------------------------------------------------------------
extern "C" void pango_ft2_new_face_substitute( PangoFT2NewFaceOverrideFunc func )
{
	SyncFontConfigEnv();

	if ( func )
	{
		s_pfnOverride = func;
		InstallFTNewFaceHook( "libpangoft2-1.0-0.dll" );
		InstallHbBlobCreateFromFileHook( "libpangoft2-1.0-0.dll" );
		InstallFontMatchHooks( "libpangoft2-1.0-0.dll" );
		InstallFontSizeHook( "libpangoft2-1.0-0.dll" );

		HMODULE hSelf = NULL;
		if ( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
								 (LPCSTR)&Hook_FT_New_Face, &hSelf ) )
		{
			InstallRenderTransformHook( hSelf );
		}

		// pangocairo / canvas text pulls faces straight from cairo-ft
		InstallFTNewFaceHook( "cairo.dll" );
		InstallFTNewFaceHook( "libcairo-2.dll" );
	}
	else
	{
		s_pfnOverride = NULL;
	}
}

extern "C" void fontconfig_ft2_new_face_substitute( FontConfigFT2NewFaceOverrideFunc func )
{
	SyncFontConfigEnv();

	if ( func )
	{
		s_pfnOverride = func;
		InstallFTNewFaceHook( "libfontconfig-1.dll" );
	}
	else
	{
		s_pfnOverride = NULL;
	}
}
