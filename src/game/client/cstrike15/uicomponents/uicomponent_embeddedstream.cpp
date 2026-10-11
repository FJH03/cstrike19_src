//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_EmbeddedStream -- generated from _official_api_730/api_spec.json.
// JS global object: EmbeddedStreamAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_embeddedstream.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "panorama/uievent.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// Official DLL constructors 0x1004DF30/0x1004DF80: archived, released audio settings.
static ConVar cl_embedded_stream_audio_volume( "cl_embedded_stream_audio_volume", "60", FCVAR_ARCHIVE | FCVAR_RELEASE, "Embedded stream audio volume.", true, 0, true, 100 );
static ConVar cl_embedded_stream_audio_volume_xmaster( "cl_embedded_stream_audio_volume_xmaster", "1", FCVAR_ARCHIVE | FCVAR_RELEASE, "Scale embedded stream audio by the master volume." );

// The event is defined once by uicomponent_uievents.cpp.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_EmbeddedStream_VolumeChanged );

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_EmbeddedStream )
SF_COMPONENT_API_DEF_END( CUiComponent_EmbeddedStream )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_EmbeddedStream )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_EmbeddedStream, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_EmbeddedStream, description )
#include "uicomponent_embeddedstream.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_EmbeddedStream )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_EmbeddedStream, EmbeddedStream, "EmbeddedStream (generated placeholders)" )

CUiComponent_EmbeddedStream::CUiComponent_EmbeddedStream()
	: m_nLastAudioVolume( -1 ), m_flConfigWriteTime( 0 )
{
}

CUiComponent_EmbeddedStream::~CUiComponent_EmbeddedStream()
{
}

// Official DLL 0x104F37B0: master scaling is used until the user sets stream volume.
int CUiComponent_EmbeddedStream::GetAudioVolumeValue() const
{
	float flMasterVolume = 1.0f;
	if ( cl_embedded_stream_audio_volume_xmaster.GetBool() )
	{
		ConVarRef masterVolume( "volume", true );
		if ( masterVolume.IsValid() )
			flMasterVolume = masterVolume.GetFloat();
	}
	return clamp( int( flMasterVolume * cl_embedded_stream_audio_volume.GetFloat() ), 0, 100 );
}

void CUiComponent_EmbeddedStream::Tick()
{
	const int nVolume = GetAudioVolumeValue();
	if ( nVolume != m_nLastAudioVolume )
	{
		m_nLastAudioVolume = nVolume;
		panorama::DispatchEvent( PanoramaComponent_EmbeddedStream_VolumeChanged(), NULL );
	}

	// Official DLL 0x104F3000 coalesces stream audio edits before writing config.
	if ( m_flConfigWriteTime != 0 && Plat_FloatTime() - m_flConfigWriteTime > 5.0 && engine )
	{
		m_flConfigWriteTime = 0;
		engine->ClientCmd_Unrestricted( "host_writeconfig" );
	}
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
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), GetAudioVolumeValue() ) );
}
void CUiComponent_EmbeddedStream::SetAudioVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x104F38A0 clamps the numeric argument and switches to absolute audio.
	if ( args.Length() < 1 || !args[0]->IsNumber() )
		return;
	const double flVolume = args[0]->NumberValue();
	if ( flVolume != flVolume )
		return;
	const int nVolume = flVolume <= 0 ? 0 : flVolume >= 100 ? 100 : int( flVolume );
	if ( nVolume == GetAudioVolumeValue() )
		return;
	cl_embedded_stream_audio_volume_xmaster.SetValue( 0 );
	cl_embedded_stream_audio_volume.SetValue( nVolume );
	m_flConfigWriteTime = Plat_FloatTime();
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

