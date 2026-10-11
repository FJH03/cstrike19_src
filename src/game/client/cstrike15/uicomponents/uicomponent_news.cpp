//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_News -- generated from _official_api_730/api_spec.json.
// JS global object: NewsAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_news.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_News )
SF_COMPONENT_API_DEF_END( CUiComponent_News )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_News )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_News, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_News, description )
#include "uicomponent_news.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_News )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_News, News, "News (generated placeholders)" )

CUiComponent_News::CUiComponent_News()
{
}

CUiComponent_News::~CUiComponent_News()
{
}

void CUiComponent_News::GetBlogTitle( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_News::GetBlogText( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x1058A300 leaves the return value undefined without a blog cache.
	// [TODO RE] restore cached blog text when the feed provider is available.
}
void CUiComponent_News::GetPlayersOnline( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::GetServersOnline( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::GetPlayersSearching( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::GetActiveTournamentEventID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::IsNewClientAvailable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_News::GetCurrentActiveSurveyID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::GetMySurveyVote( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::SubmitMySurveyVote( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_News::GetCurrentActiveAlertForUser( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official DLL 0x1058A680 returns an empty string without a GC or ping alert.
	// The JS matchmaking warning checks this string against empty/undefined.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}
