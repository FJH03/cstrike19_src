//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Overwatch -- generated from _official_api_730/api_spec.json.
// JS global object: OverwatchAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Overwatch.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_OVERWATCH_H
#define UICOMPONENT_OVERWATCH_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Overwatch : public CUiComponentGlobalInstanceHelper< CUiComponent_Overwatch >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Overwatch );

public:
	void GetAssignedCaseDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEvidencePreparationPercentage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StartDownloadingCaseEvidence( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetEvidencePreparationError( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PlaybackEvidence( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SubmitCaseVerdict( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_OVERWATCH_H
