//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_EmbeddedStream -- generated from _official_api_730/api_spec.json.
// JS global object: EmbeddedStreamAPI
//
// Local audio settings are restored; feed/player transport remains to be restored.
// See _official_api_730/SPEC_EmbeddedStream.md for API signatures.
//
//=============================================================================//

#ifndef UICOMPONENT_EMBEDDEDSTREAM_H
#define UICOMPONENT_EMBEDDEDSTREAM_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_EmbeddedStream : public CUiComponentGlobalInstanceHelper< CUiComponent_EmbeddedStream >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_EmbeddedStream );

public:
	virtual void Tick() OVERRIDE;
	void IsVideoPlaying( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamEventVenueID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamExternalLinkTypes( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OpenStreamInExternalBrowser( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAudioVolume( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetAudioVolume( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStreamFeedSourceURL( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PanoramaFinishRequest( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PanoramaJSAlert( const v8::FunctionCallbackInfo< v8::Value > &args );
private:
	int GetAudioVolumeValue() const;
	int m_nLastAudioVolume;
	double m_flConfigWriteTime;
};

#endif // UICOMPONENT_EMBEDDEDSTREAM_H
