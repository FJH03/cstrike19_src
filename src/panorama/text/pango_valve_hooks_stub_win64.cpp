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
//  3) FcFontSetSort - libpangoft2-1.0-0.dll
//     a) <fontpattern> in panorama/fonts/fonts.conf (a font *file* whitelist) is a Valve fontconfig
//        extension that stock fontconfig only warns about, so system fonts (Microsoft YaHei,
//        Adobe Song, ...) stay in the sets and win over the shipped faces. Filter them out.
//     b) The official fontconfig keeps application fonts ahead of system fonts, so a shipped face
//        wins over an installed font of the same family (the 32-bit build gets that for free - its
//        old freetype cannot read variable-font instances, which is what outranks us). Move the
//        shipped face into every slot a same-family system font would take.
//
//  4) FONTCONFIG_PATH / FONTCONFIG_FILE -> msvcrt, config built early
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
#include <tier1/strtools.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <fontconfig/fontconfig.h>

#include "uifontfileloaderlinux.h"

typedef FT_Error ( *FTNewFaceFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FT_Error ( *PangoFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FT_Error ( *FontConfigFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FcFontSet *( *FcFontSetSortFunc )( FcConfig *, FcFontSet **, int, FcPattern *, FcBool, FcCharSet **, FcResult * );
typedef void ( *PangoFT2RenderTransformedFunc )( void *, const void *, void *, void *, int, int );
typedef void *( *PangoFT2FontGetFaceFunc )( void * );

static FontConfigFT2NewFaceOverrideFunc	s_pfnOverride = NULL;
static FTNewFaceFunc					s_pfnOriginalFTNewFace = NULL;
static FcFontSetSortFunc				s_pfnFcFontSetSortOriginal = NULL;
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
// 3a) <fontpattern> equivalent (font *file* whitelist)
//
// panorama/fonts/fonts.conf only lets fontconfig see Arial / *.vfont / notosans* / notoserif* /
// notomono-regular files. Stock fontconfig only warns about that element, so the system fonts
// would otherwise stay in the font sets and CJK text falls back to Microsoft YaHei / Adobe Song.
//-----------------------------------------------------------------------------
static const char *FontFileBaseName( const char *pszPath )
{
	if ( !pszPath )
		return NULL;

	const char *pszBase = pszPath;
	for ( const char *p = pszPath; *p; ++p )
	{
		if ( *p == '\\' || *p == '/' )
			pszBase = p + 1;
	}
	return pszBase;
}


static bool IsWhitelistedFontFile( const char *pszPath )
{
	const char *pszName = FontFileBaseName( pszPath );
	if ( !pszName || !pszName[0] )
		return true;	// no FC_FILE (in-memory pattern) - do not touch it

	return ContainsNoCase( pszName, "Arial" ) ||
		   ContainsNoCase( pszName, ".vfont" ) ||
		   ContainsNoCase( pszName, "notosans" ) ||
		   ContainsNoCase( pszName, "notoserif" ) ||
		   ContainsNoCase( pszName, "notomono-regular" );
}


static const char *FontSetFile( FcPattern *pFont, FcChar8 **ppszFile )
{
	*ppszFile = NULL;
	if ( pFont )
		FcPatternGetString( pFont, FC_FILE, 0, ppszFile );
	return *ppszFile ? (const char *)*ppszFile : NULL;
}


// True when fontconfig actually loaded the shipped panorama/fonts/fonts.conf. When it did not
// (install without that file) the whitelist must be skipped: filtering would leave almost no
// fonts at all instead of degrading to the system fonts.
static bool IsShippedFontConfigLoaded( FcConfig *pConfig )
{
	FcStrList *pFiles = pConfig ? FcConfigGetConfigFiles( pConfig ) : NULL;
	if ( !pFiles )
		return false;

	bool bFound = false;
	FcStrListFirst( pFiles );
	for ( const FcChar8 *pszFile = FcStrListNext( pFiles ); pszFile && !bFound; pszFile = FcStrListNext( pFiles ) )
	{
		bFound = ContainsNoCase( (const char *)pszFile, "panorama" ) &&
				 ContainsNoCase( (const char *)pszFile, "fonts.conf" );
	}
	FcStrListDone( pFiles );
	return bFound;
}


// Drop non-whitelisted fonts from a set (in place, the set is ours). Never return an empty set -
// the best match survives if nothing is whitelisted.
static void FilterFontSetByFontPatterns( FcFontSet *pSet )
{
	if ( !pSet || pSet->nfont <= 1 )
		return;

	int nKeep = 0;
	for ( int i = 0; i < pSet->nfont; ++i )
	{
		FcChar8 *pszFile = NULL;
		if ( IsWhitelistedFontFile( FontSetFile( pSet->fonts[i], &pszFile ) ) )
			++nKeep;
	}

	if ( nKeep == pSet->nfont || nKeep == 0 )
		return;

	int nOut = 0;
	for ( int i = 0; i < pSet->nfont; ++i )
	{
		FcPattern *pFont = pSet->fonts[i];
		FcChar8 *pszFile = NULL;
		if ( IsWhitelistedFontFile( FontSetFile( pFont, &pszFile ) ) )
			pSet->fonts[nOut++] = pFont;
		else
			FcPatternDestroy( pFont );
	}
	pSet->nfont = nOut;
}


//-----------------------------------------------------------------------------
// 3b) Application fonts first + shipped faces over same-family system fonts
//
// The official fontconfig keeps the application fonts (the game's own .vfont faces) ahead of the
// system ones, so a shipped face wins over an installed font of the same family - e.g.
// notosanssc-regular.vfont over a system NotoSansSC-VF.ttf. The 32-bit build gets that for free
// (its old freetype reads the variable font's weight as 0, while fontconfig 2.15 expands the VF
// into one instance per named weight and matches every weight request exactly). pango 1.54 hands
// FcFontSetSort one merged set with the system fonts first, so rebuild it app-first and move the
// shipped face into every slot a same-family system font would take.
//-----------------------------------------------------------------------------
static FcFontSet *BuildAppFontsFirstSet( FcConfig *pConfig, FcFontSet **ppSets, int nSets )
{
	if ( !pConfig || !ppSets || nSets <= 0 )
		return NULL;

	FcFontSet *pAppFonts = FcConfigGetFonts( pConfig, FcSetApplication );
	if ( !pAppFonts || pAppFonts->nfont <= 0 || pAppFonts == ppSets[0] )
		return NULL;

	FcFontSet *pMerged = FcFontSetCreate();
	if ( !pMerged )
		return NULL;

	for ( int i = 0; i < pAppFonts->nfont; ++i )
	{
		FcPatternReference( pAppFonts->fonts[i] );
		FcFontSetAdd( pMerged, pAppFonts->fonts[i] );
	}

	for ( int iSet = 0; iSet < nSets; ++iSet )
	{
		FcFontSet *pSet = ppSets[iSet];
		if ( !pSet || pSet == pAppFonts )
			continue;

		for ( int i = 0; i < pSet->nfont; ++i )
		{
			FcPattern *pFont = pSet->fonts[i];
			bool bAlreadyAdded = false;
			for ( int j = 0; j < pAppFonts->nfont && !bAlreadyAdded; ++j )
				bAlreadyAdded = ( pAppFonts->fonts[j] == pFont );
			if ( !bAlreadyAdded )
			{
				FcPatternReference( pFont );
				FcFontSetAdd( pMerged, pFont );
			}
		}
	}

	return pMerged;
}


static bool IsAppFontPattern( FcFontSet *pAppFonts, FcPattern *pFont )
{
	if ( !pAppFonts )
		return false;

	for ( int i = 0; i < pAppFonts->nfont; ++i )
	{
		if ( pAppFonts->fonts[i] == pFont )
			return true;
	}
	return false;
}


static int PatternInt( FcPattern *pFont, const char *pszObject )
{
	int nValue = 0;
	FcPatternGetInteger( pFont, pszObject, 0, &nValue );
	return nValue;
}


static void PreferShippedFontsForShippedFamilies( FcConfig *pConfig, FcPattern *pRequest, FcFontSet *pSet )
{
	if ( !pConfig || !pSet || pSet->nfont < 2 )
		return;

	FcFontSet *pAppFonts = FcConfigGetFonts( pConfig, FcSetApplication );
	if ( !pAppFonts || pAppFonts->nfont <= 0 )
		return;

	int nRequestWeight = pRequest ? PatternInt( pRequest, FC_WEIGHT ) : 0;

	for ( int i = 0; i < pSet->nfont; ++i )
	{
		FcPattern *pFont = pSet->fonts[i];
		if ( IsAppFontPattern( pAppFonts, pFont ) )
			continue;

		FcChar8 *pszFamily = NULL;
		if ( FcPatternGetString( pFont, FC_FAMILY, 0, &pszFamily ) || !pszFamily )
			continue;

		int nSlant = PatternInt( pFont, FC_SLANT );
		int nWantedWeight = ( i == 0 && pRequest ) ? nRequestWeight : PatternInt( pFont, FC_WEIGHT );

		// (a) same family already sorted behind this slot? swap it in (pure permutation)
		int iSwap = -1;
		int nSwapDistance = 0;
		for ( int k = i + 1; k < pSet->nfont; ++k )
		{
			FcPattern *pCandidate = pSet->fonts[k];
			if ( !IsAppFontPattern( pAppFonts, pCandidate ) )
				continue;

			FcChar8 *pszCandidateFamily = NULL;
			if ( FcPatternGetString( pCandidate, FC_FAMILY, 0, &pszCandidateFamily ) || !pszCandidateFamily )
				continue;
			if ( _stricmp( (const char *)pszCandidateFamily, (const char *)pszFamily ) != 0 )
				continue;
			if ( PatternInt( pCandidate, FC_SLANT ) != nSlant )
				continue;

			int nDistance = PatternInt( pCandidate, FC_WEIGHT ) - nWantedWeight;
			if ( nDistance < 0 )
				nDistance = -nDistance;
			if ( iSwap < 0 || nDistance < nSwapDistance )
			{
				iSwap = k;
				nSwapDistance = nDistance;
			}
		}
		if ( iSwap >= 0 )
		{
			FcPattern *pShipped = pSet->fonts[iSwap];
			pSet->fonts[iSwap] = pFont;
			pSet->fonts[i] = pShipped;
			continue;
		}

		// (b) the shipped face did not make the sorted list at all: put it in anyway
		FcPattern *pBest = NULL;
		int nBestDistance = 0;
		for ( int j = 0; j < pAppFonts->nfont; ++j )
		{
			FcPattern *pShipped = pAppFonts->fonts[j];

			FcChar8 *pszShippedFamily = NULL;
			if ( FcPatternGetString( pShipped, FC_FAMILY, 0, &pszShippedFamily ) || !pszShippedFamily )
				continue;
			if ( _stricmp( (const char *)pszShippedFamily, (const char *)pszFamily ) != 0 )
				continue;
			if ( PatternInt( pShipped, FC_SLANT ) != nSlant )
				continue;

			bool bAlreadyListed = false;
			for ( int k = 0; k < pSet->nfont && !bAlreadyListed; ++k )
				bAlreadyListed = ( pSet->fonts[k] == pShipped );
			if ( bAlreadyListed )
				continue;

			int nDistance = PatternInt( pShipped, FC_WEIGHT ) - nWantedWeight;
			if ( nDistance < 0 )
				nDistance = -nDistance;
			if ( !pBest || nDistance < nBestDistance )
			{
				pBest = pShipped;
				nBestDistance = nDistance;
			}
		}
		if ( !pBest )
			continue;

		FcPatternReference( pBest );
		FcPatternDestroy( pFont );
		pSet->fonts[i] = pBest;
	}
}


static FcFontSet *Hook_FcFontSetSort( FcConfig *pConfig, FcFontSet **ppSets, int nSets, FcPattern *pPattern,
									  FcBool bTrim, FcCharSet **ppCsp, FcResult *pResult )
{
	FcFontSet *pAppFirstSet = BuildAppFontsFirstSet( pConfig, ppSets, nSets );
	FcFontSet *pAppFirstArray[1];
	FcFontSet **ppSetsToUse = ppSets;
	int nSetsToUse = nSets;
	if ( pAppFirstSet )
	{
		pAppFirstArray[0] = pAppFirstSet;
		ppSetsToUse = pAppFirstArray;
		nSetsToUse = 1;
	}

	FcFontSet *pSorted = s_pfnFcFontSetSortOriginal
		? s_pfnFcFontSetSortOriginal( pConfig, ppSetsToUse, nSetsToUse, pPattern, bTrim, ppCsp, pResult )
		: NULL;

	if ( pAppFirstSet )
		FcFontSetDestroy( pAppFirstSet );

	// Only apply the whitelist while the shipped faces are actually registered - otherwise the
	// page would be left with almost no fonts instead of falling back to the system ones.
	FcFontSet *pAppFonts = pConfig ? FcConfigGetFonts( pConfig, FcSetApplication ) : NULL;
	if ( pAppFonts && pAppFonts->nfont > 0 )
		FilterFontSetByFontPatterns( pSorted );

	PreferShippedFontsForShippedFamilies( pConfig, pPattern, pSorted );

	return pSorted;
}


static bool InstallFcFontSetSortHook( const char *pszModule )
{
	if ( s_pfnFcFontSetSortOriginal )
		return true;

	HMODULE hModule = GetModuleHandleA( pszModule );
	if ( !hModule )
		return false;

	void *pfnOriginal = NULL;
	if ( !InstallImportHookOnModule( hModule, "libfontconfig-1.dll", "FcFontSetSort",
									 (void *)&Hook_FcFontSetSort, &pfnOriginal ) )
		return false;

	s_pfnFcFontSetSortOriginal = (FcFontSetSortFunc)pfnOriginal;
	return true;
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

	// Force a rescan of the shipped font directory. fontconfig's per-directory cache is sticky: a
	// scan that happened while the hooks were not in place (first start of a fresh install, an
	// older build) records the .vfont files as unusable and is reused afterwards, so the shipped
	// faces never show up. Bumping the directory mtime invalidates exactly that one cache entry -
	// the Windows font cache is untouched - and the rescan costs ~50ms once per start.
	char szFontDir[1024];
	if ( GetEnvironmentVariableA( "FONTCONFIG_PATH", szFontDir, sizeof( szFontDir ) ) > 0 )
	{
		HANDLE hFontDir = CreateFileA( szFontDir, FILE_WRITE_ATTRIBUTES,
									   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
									   NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
		if ( hFontDir != INVALID_HANDLE_VALUE )
		{
			FILETIME ftNow;
			GetSystemTimeAsFileTime( &ftNow );
			SetFileTime( hFontDir, NULL, NULL, &ftNow );
			CloseHandle( hFontDir );
		}
	}

	// Build the config here (instead of at the game's first Fc call) so the shipped fonts.conf is
	// in effect for everything that follows, then apply the <fontpattern> whitelist to the sets it
	// just built - the official fontconfig drops those fonts while scanning.
	FcConfig *pConfig = FcConfigGetCurrent();
	if ( !pConfig || !IsShippedFontConfigLoaded( pConfig ) )
		return;

	FilterFontSetByFontPatterns( FcConfigGetFonts( pConfig, FcSetSystem ) );
	FilterFontSetByFontPatterns( FcConfigGetFonts( pConfig, FcSetApplication ) );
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
		InstallFcFontSetSortHook( "libpangoft2-1.0-0.dll" );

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
