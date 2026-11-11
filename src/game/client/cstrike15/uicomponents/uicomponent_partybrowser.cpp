//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_PartyBrowser -- generated from _official_api_730/api_spec.json.
// JS global object: PartyBrowserAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_partybrowser.h"
#include "panorama/uievent.h"

// Official Legacy client.dll RVA 6510D0 registers this with zero parameters.
// No advertising producer exists in the offline party browser, so it is not
// dispatched as if a backend operation had succeeded.
DECLARE_PANORAMA_EVENT0( PanoramaComponent_PartyBrowser_LocalPlayerForHireAdvertisingChanged );
DEFINE_PANORAMA_EVENT( PanoramaComponent_PartyBrowser_LocalPlayerForHireAdvertisingChanged );
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_PartyBrowser )
SF_COMPONENT_API_DEF_END( CUiComponent_PartyBrowser )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_PartyBrowser )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_PartyBrowser, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_PartyBrowser, description )
#include "uicomponent_partybrowser.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_PartyBrowser )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_PartyBrowser, PartyBrowser, "PartyBrowser (generated placeholders)" )

CUiComponent_PartyBrowser::CUiComponent_PartyBrowser()
{
}

CUiComponent_PartyBrowser::~CUiComponent_PartyBrowser()
{
}

void CUiComponent_PartyBrowser::Refresh( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::SetSearchFilter( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetProgress( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetSecondsAgoFinished( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetResultsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetXuidByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetPartyType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_PartyBrowser::GetPartySessionSetting( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetPartyMembersCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetPartyMemberXuid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::ActionJoinParty( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetInvitesCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::GetInviteXuidByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_PartyBrowser::ClearInvite( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

