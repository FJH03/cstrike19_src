//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_EmbeddedStream -- generated from _official_api_730/api_spec.json.
// JS global object: EmbeddedStreamAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_embeddedstream.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_EmbeddedStream )
SF_COMPONENT_API_DEF_END( CUiComponent_EmbeddedStream )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_EmbeddedStream )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_EmbeddedStream, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_EmbeddedStream, description )
#include "uicomponent_embeddedstream.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_EmbeddedStream )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_EmbeddedStream, EmbeddedStream, "EmbeddedStream (generated placeholders)" )

CUiComponent_EmbeddedStream::CUiComponent_EmbeddedStream()
{
}

CUiComponent_EmbeddedStream::~CUiComponent_EmbeddedStream()
{
}

void CUiComponent_EmbeddedStream::IsVideoPlaying( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_EmbeddedStream::GetStreamEventVenueID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_EmbeddedStream::GetStreamExternalLinkTypes( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_EmbeddedStream::OpenStreamInExternalBrowser( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_EmbeddedStream::GetAudioVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_EmbeddedStream::SetAudioVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_EmbeddedStream::GetStreamFeedSourceURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_EmbeddedStream::PanoramaFinishRequest( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_EmbeddedStream::PanoramaJSAlert( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

