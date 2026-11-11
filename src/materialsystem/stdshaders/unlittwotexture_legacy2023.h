// Official Legacy stdshader_dx9.dll x86: combo table RVA 0xD2EFC;
// mode selection RVA 0x7B52A..0x7B60E. CUSTOM_MODE grows from 0..2 to 0..5.
#ifndef UNLITTWOTEXTURE_LEGACY2023_H
#define UNLITTWOTEXTURE_LEGACY2023_H
namespace UnlitTwoTextureLegacy2023
{
inline int CustomMode( bool crosshair, bool beachFoam, bool moonDome, bool texturePreview, bool playerData )
{
	int mode = crosshair ? 1 : 0;
	if ( beachFoam ) mode = 2;
	if ( moonDome ) mode = 3;
	if ( texturePreview ) mode = 4;
	if ( playerData ) mode = 5;
	return mode;
}
inline int PixelStatic( bool translucent, int lightingPreview, int customMode )
{
	return 4 * int(translucent) + 8 * lightingPreview + 24 * customMode;
}
}
#endif
