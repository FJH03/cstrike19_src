//========= Copyright (C) Valve Corporation, All rights reserved. ============//
#include "cbase.h"
#include "uicomponent_tournaments.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "panorama/uievent.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"

#include <tier0/memdbgon.h>

// Official Legacy client 106849E0: one string containing the JSON event list.
DECLARE_PANORAMA_EVENT1( Tournaments_EventsReceived, const char * );
DEFINE_PANORAMA_EVENT( Tournaments_EventsReceived );
// Official Legacy registration 0x106842D0 / formatter 0x10682740:
// two strings, json_favorites and json_featured from the actual GC response.
DECLARE_PANORAMA_EVENT2( Tournaments_FavoritesReceived, const char *, const char * );
DEFINE_PANORAMA_EVENT( Tournaments_FavoritesReceived );

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Tournaments )
SF_COMPONENT_API_DEF_END( CUiComponent_Tournaments )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Tournaments )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Tournaments, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Tournaments, description )
#include "uicomponent_tournaments.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Tournaments )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Tournaments, Tournaments, "Locally cached tournament event feed." )

CUiComponent_Tournaments::CUiComponent_Tournaments()
	: m_eRequestState( REQUEST_IDLE ), m_bEventsRequested( false ), m_bFavoritesRequested( false ), m_bAllFavoriteEvents( false )
{
}

CUiComponent_Tournaments::~CUiComponent_Tournaments()
{
}

void CUiComponent_Tournaments::RequestTournaments()
{
	// Official 10682C80 queues the request and preserves an in-flight operation.
	m_bEventsRequested = true;
	if ( m_eRequestState != REQUEST_LOADING )
		m_eRequestState = REQUEST_PENDING;
}

void CUiComponent_Tournaments::RequestFavorites( const v8::FunctionCallbackInfo<v8::Value> &args )
{
	m_bAllFavoriteEvents = args.Length()>0 && args[0]->BooleanValue();
	m_bFavoritesRequested = true;
	// The official success producer is the GetEventFavorites_Response handler,
	// not the request itself. With no cached response and no offline GC provider,
	// retain the request without fabricating two successful JSON payloads.
}

void CUiComponent_Tournaments::Tick()
{
	if ( m_eRequestState != REQUEST_PENDING || !panorama::UIEngine()
		|| ( engine && engine->IsInGame() ) )
		return;
	m_eRequestState = REQUEST_LOADING;

	// Official 10683160 fetches resource/hltv/event_feed.json over SteamHTTP.
	// The offline client reads that same feed from its local game search paths.
	// Missing/invalid data follows the official 10683475 failure path: state 4,
	// empty cache, and no successful Tournaments_EventsReceived notification.
	CUtlBuffer buf;
	if ( !g_pFullFileSystem || !g_pFullFileSystem->ReadFile( "resource/hltv/event_feed.json", "GAME", buf )
		|| buf.TellPut() - buf.TellGet() <= 13 || V_strncmp( ( const char * ) buf.PeekGet(), "[{\"event_id\":", 13 ) )
	{
		m_strEvents = "";
		m_eRequestState = REQUEST_FAILED;
		return;
	}
	buf.PutChar( 0 );
	m_strEvents = ( const char * ) buf.PeekGet();
	m_eRequestState = REQUEST_READY;
	if ( m_bEventsRequested )
	{
		m_bEventsRequested = false;
		panorama::UIEngine()->DispatchEvent( Tournaments_EventsReceived::MakeEvent( NULL, m_strEvents.Get() ) );
	}
}
