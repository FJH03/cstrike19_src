//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Streams -- generated from _official_api_730/api_spec.json.
// JS global object: StreamsAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_streams.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Streams )
SF_COMPONENT_API_DEF_END( CUiComponent_Streams )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Streams )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Streams, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Streams, description )
#include "uicomponent_streams.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Streams )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Streams, Streams, "Streams (generated placeholders)" )

CUiComponent_Streams::CUiComponent_Streams()
{
}

CUiComponent_Streams::~CUiComponent_Streams()
{
}

void CUiComponent_Streams::GetStreamCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Streams::GetStreamNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamViewersByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x105BB750 returns a number only for a cached stream.
	// No stream cache is available yet; an unknown name returns undefined.
}
void CUiComponent_Streams::GetStreamUpdateStampByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x105BB800 leaves unknown stream names undefined.
}
void CUiComponent_Streams::GetStreamDisplayNameByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamTextDescriptionByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamPreviewImageByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamScaleformPreviewImageByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamLanguageByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamCountryByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetStreamVideoFeedByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Streams::GetMyTwitchTvState( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x105BBBF0 uses string states; no account query has started.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "none" ) );
}
void CUiComponent_Streams::UpdateMyTwitchTvState( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Streams::GetMyTwitchTvChannel( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x105BBE20 starts with an empty cached channel string.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}
