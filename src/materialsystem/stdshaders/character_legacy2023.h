// Character SM3 ABI from the local official Legacy 1.38.8.1 stdshader_dx9.dll.
// ShaderComboSemantics_t: PS RVA 0xBE358, VS RVA 0xBE154 (x86).
// These are complete named combo layouts, not translations of individual IDs.
#ifndef CHARACTER_LEGACY2023_H
#define CHARACTER_LEGACY2023_H

#include "shaderlib/ShaderDLL.h"

namespace CharacterLegacy2023
{
struct PixelStatic
{
	int CSM_MODE, FRESNELRANGESTEXTURE, PHONGWARPTEXTURE, ENVMAP;
	int AMBIENTREFLECTION, USEBOUNCECOLOR, ANISOTROPY, BASEALPHAPHONGMASK;
	int BASEALPHAENVMASK, BUMPALPHAENVMASK, SHADOWSATURATION;
	int BASEALPHASELFILLUMMASK, FAKERIM, CASCADED_SHADOW_MAPPING;
	int FLASHLIGHT, FLASHLIGHTDEPTHFILTERMODE;

	int GetIndex() const
	{
		return 40 * ( CSM_MODE + 4 * FRESNELRANGESTEXTURE + 8 * PHONGWARPTEXTURE
			+ 16 * ENVMAP + 32 * AMBIENTREFLECTION + 64 * USEBOUNCECOLOR
			+ 128 * ANISOTROPY + 256 * BASEALPHAPHONGMASK + 512 * BASEALPHAENVMASK
			+ 1024 * BUMPALPHAENVMASK + 2048 * SHADOWSATURATION
			+ 4096 * BASEALPHASELFILLUMMASK + 8192 * FAKERIM
			+ 16384 * CASCADED_SHADOW_MAPPING + 32768 * FLASHLIGHT
			+ 65536 * FLASHLIGHTDEPTHFILTERMODE );
	}
};

inline int VertexStatic( bool bounce, bool flashlight, bool flatten, bool pixelFog )
{
	return 24 * ( int(bounce) + 2 * int(flashlight) + 4 * int(flatten) + 8 * int(pixelFog) );
}

inline int VertexDynamic( int compressedVerts, bool skinning, int lights, bool waterFog )
{
	return compressedVerts + 2 * int(skinning) + 4 * lights + 12 * int(waterFog);
}

inline int PixelDynamic( int lights, bool csmEnabled, bool writeWaterFog, bool pixelFog )
{
	return lights + 5 * int(csmEnabled) + 10 * int(writeWaterFog) + 20 * int(pixelFog);
}

// Keep shader-combo diagnostics on the same ABI as the runtime indices above.
// Official x86 tables: VS dynamic RVA BE36C, static BE198;
// PS dynamic BE314, static BE1D8. Legacy has no WRITE_DEPTH_TO_DESTALPHA combo.
static const ShaderComboInformation_t s_VertexDynamic[] = {
	{ "COMPRESSED_VERTS", 0, 1 }, { "SKINNING", 0, 1 },
	{ "NUM_LIGHTS", 0, 2 }, { "DOWATERFOG", 0, 1 }
};
static const ShaderComboInformation_t s_VertexStatic[] = {
	{ "USEBOUNCECOLOR", 0, 1 }, { "FLASHLIGHT", 0, 1 },
	{ "FLATTEN_STATIC_CONTROL_FLOW", 0, 1 }, { "DOPIXELFOG", 0, 1 },
	{ "HARDWAREFOGBLEND", 0, 0 }
};
static const ShaderComboInformation_t s_PixelDynamic[] = {
	{ "NUM_LIGHTS", 0, 4 }, { "DYN_CSM_ENABLED", 0, 1 },
	{ "WRITEWATERFOGTODESTALPHA", 0, 1 }, { "PIXELFOGTYPE", 0, 1 }
};
static const ShaderComboInformation_t s_PixelStatic[] = {
	{ "CSM_MODE", 0, 3 }, { "FRESNELRANGESTEXTURE", 0, 1 },
	{ "PHONGWARPTEXTURE", 0, 1 }, { "ENVMAP", 0, 1 },
	{ "AMBIENTREFLECTION", 0, 1 }, { "USEBOUNCECOLOR", 0, 1 },
	{ "ANISOTROPY", 0, 1 }, { "BASEALPHAPHONGMASK", 0, 1 },
	{ "BASEALPHAENVMASK", 0, 1 }, { "BUMPALPHAENVMASK", 0, 1 },
	{ "SHADOWSATURATION", 0, 1 }, { "BASEALPHASELFILLUMMASK", 0, 1 },
	{ "FAKERIM", 0, 1 }, { "CASCADED_SHADOW_MAPPING", 0, 1 },
	{ "FLASHLIGHT", 0, 1 }, { "FLASHLIGHTDEPTHFILTERMODE", 0, 3 }
};
static const ShaderComboSemantics_t s_VertexSemantics = {
	"character_vs30", s_VertexDynamic, 4, s_VertexStatic, 5
};
static const ShaderComboSemantics_t s_PixelSemantics = {
	"character_ps30", s_PixelDynamic, 4, s_PixelStatic, 16
};

static const ShaderComboInformation_t s_UberPixelStatic[] = {
	{ "CSM_MODE", 0, 3 }
};
static const ShaderComboSemantics_t s_UberPixelSemantics = {
	"character_uber_ps30", NULL, 0, s_UberPixelStatic, 1
};

class CRegisterSemantics
{
public:
	CRegisterSemantics()
	{
		GetShaderDLL()->AddShaderComboInformation( &s_VertexSemantics );
		GetShaderDLL()->AddShaderComboInformation( &s_PixelSemantics );
		GetShaderDLL()->AddShaderComboInformation( &s_UberPixelSemantics );
	}
};
static CRegisterSemantics s_RegisterSemantics;
}
#endif
