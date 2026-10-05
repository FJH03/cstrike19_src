//=================================================================================================
//
//  Valve patched its pango/fontconfig builds with two extra hooks:
//      pango_ft2_new_face_substitute / fontconfig_ft2_new_face_substitute
//  The x64 DLLs we link (MSYS2 / vcpkg builds) don't export them, so provide no-ops.
//  Only used by panorama_text_pango on x64 (see X64_PORT.md).
//
//=================================================================================================

#include <ft2build.h>
#include FT_FREETYPE_H

typedef FT_Error ( *PangoFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );
typedef FT_Error ( *FontConfigFT2NewFaceOverrideFunc )( FT_Library, const char *, FT_Long, FT_Face * );

extern "C" void pango_ft2_new_face_substitute( PangoFT2NewFaceOverrideFunc func )
{
	(void)func;
}

extern "C" void fontconfig_ft2_new_face_substitute( FontConfigFT2NewFaceOverrideFunc func )
{
	(void)func;
}
