//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_SteamOverlay -- generated from _official_api_730/api_spec.json.
// JS global object: SteamOverlayAPI
//
//=============================================================================//

#include "cbase.h"
#include "steam/steam_api.h"
#include "tier0/icommandline.h"
#include "matchmaking/imatchframework.h"
#include "vgui/ISystem.h"
#include "vgui_controls/Controls.h"

#include "uicomponent_steamoverlay.h"
#include "player_avatar_identity.h"
#include "panorama/csgo_popup_manager.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_SteamOverlay )
SF_COMPONENT_API_DEF_END( CUiComponent_SteamOverlay )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_SteamOverlay )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_SteamOverlay, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_SteamOverlay, description )
#include "uicomponent_steamoverlay.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_SteamOverlay )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_SteamOverlay, SteamOverlay, "Steam overlay access." )

CUiComponent_SteamOverlay::CUiComponent_SteamOverlay()
{
}

CUiComponent_SteamOverlay::~CUiComponent_SteamOverlay()
{
}

// Official build 730: sub_105AF8A0..sub_105AFF10 and sub_104EBD90.
static bool IsPublicSteamUniverse()
{
	return steamapicontext && steamapicontext->SteamUtils() &&
		steamapicontext->SteamUtils()->GetConnectedUniverse() == k_EUniversePublic;
}

static const char *GetSteamCommunityDomain()
{
	static const bool s_bPerfectWorld = CommandLine()->FindParm( "-perfectworld" ) != 0;
	return IsPublicSteamUniverse() ?
		( s_bPerfectWorld ? "community.csgo.com.cn" : "steamcommunity.com" ) : "beta.steamcommunity.com";
}

static bool GetOverlayUser( const v8::FunctionCallbackInfo< v8::Value > &args, const char *szFunction, CSteamID &steamID )
{
	if ( args.Length() < 1 || !args[0]->IsString() )
	{
		DevMsg( " error: Passed non-string param to %s for param %d.\n", szFunction, 0 );
		return false;
	}

	v8::String::Utf8Value xuid( args[0] );
	steamID = CSteamID( PlayerAvatar_ResolveSteamID( *xuid ? V_atoui64( *xuid ) : 0 ) );
	return steamID.IsValid() && steamID.BIndividualAccount() && steamID.ConvertToUint64() != 0;
}

static void OpenOverlayToUser( const v8::FunctionCallbackInfo< v8::Value > &args, const char *szFunction, const char *szDialog )
{
	CSteamID steamID;
	if ( GetOverlayUser( args, szFunction, steamID ) && steamapicontext && steamapicontext->SteamFriends() )
		steamapicontext->SteamFriends()->ActivateGameOverlayToUser( szDialog, steamID );
}

void CUiComponent_SteamOverlay::IsEnabled( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const bool bEnabled = steamapicontext && steamapicontext->SteamFriends() &&
		steamapicontext->SteamUtils() && steamapicontext->SteamUtils()->IsOverlayEnabled();
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bEnabled ) );
}

void CUiComponent_SteamOverlay::OpenURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 1 || !steamapicontext )
		return;

	v8::String::Utf8Value url( args[0] );
	if ( !*url || !**url )
		return;

	// The official player-card pencil sends the local user's Steam edit URL.
	if ( steamapicontext->SteamUser() )
	{
		const uint64 xuid = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
		const CFmtStr editURL( "%s/profiles/%llu/minimaledit", GetSteamCommunityDomain(), xuid );
		if ( xuid && url.length() == V_strlen( editURL.String() ) && !V_strcmp( *url, editURL.String() ) )
		{
			v8::Local< v8::Context > context = args.GetIsolate()->GetCallingContext();
			panorama::IUIPanel *pContext = context.IsEmpty() ? nullptr :
				panorama::UIEngine()->GetPanelForJavaScriptContext( *context );
			CSGO_ShowProfileEditor( panorama::ToPanel2D( pContext ) );
			return;
		}
	}

	if ( steamapicontext->SteamFriends() )
		steamapicontext->SteamFriends()->ActivateGameOverlayToWebPage( *url );
}

void CUiComponent_SteamOverlay::OpenInviteFriends( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	IMatchSession *pSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	if ( !pSession || !steamapicontext || !steamapicontext->SteamFriends() )
		return;

	KeyValues *pSettings = pSession->GetSessionSettings();
	KeyValues *pSystemData = pSession->GetSessionSystemData();
	if ( pSettings && pSystemData && !V_stricmp( pSettings->GetString( "system/network", "" ), "LIVE" ) )
	{
		uint64 xuidReserve = pSystemData->GetUint64( "xuidReserve" );
		if ( xuidReserve )
			steamapicontext->SteamFriends()->ActivateGameOverlayInviteDialog( CSteamID( xuidReserve ) );
	}
}

void CUiComponent_SteamOverlay::OpenExternalBrowserURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 1 )
		return;

	v8::String::Utf8Value url( args[0] );
	if ( !*url || !**url )
		return;

	// The partner build omits the optional app-lifetime telemetry implementation.
	const char *szURL = *url;
	CFmtStrN<8192> twitchURL;
	if ( V_strstr( szURL, "twitch.tv" ) && !strchr( szURL, '?' ) )
	{
		uint64 xuid = steamapicontext && steamapicontext->SteamUser() ?
			steamapicontext->SteamUser()->GetSteamID().ConvertToUint64() : 0;
		twitchURL.Format( "%s?referer=csgo_client&steamID=%llu", szURL, xuid );
		szURL = twitchURL.String();
	}
	vgui::system()->ShellExecute( "open", szURL );
}

void CUiComponent_SteamOverlay::ShowUserProfilePage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	OpenOverlayToUser( args, "CUiComponent_SteamOverlay::UiComponentFunction_ShowUserProfilePage", "steamid" );
}

void CUiComponent_SteamOverlay::StartChatWithUser( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	OpenOverlayToUser( args, "CUiComponent_SteamOverlay::UiComponentFunction_StartChatWithUser", "chat" );
}

void CUiComponent_SteamOverlay::StartTradeWithUser( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	OpenOverlayToUser( args, "CUiComponent_SteamOverlay::UiComponentFunction_StartTradeWithUser", "tradeinvite" );
}

void CUiComponent_SteamOverlay::InteractWithUser( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	CSteamID steamID;
	if ( !GetOverlayUser( args, "CUiComponent_SteamOverlay::UiComponentFunction_InteractWithUser", steamID ) ||
		args.Length() < 2 || !args[1]->IsString() || !steamapicontext || !steamapicontext->SteamFriends() )
		return;

	v8::String::Utf8Value dialog( args[1] );
	if ( *dialog && **dialog )
		steamapicontext->SteamFriends()->ActivateGameOverlayToUser( *dialog, steamID );
}

void CUiComponent_SteamOverlay::BPublic( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), IsPublicSteamUniverse() ) );
}

void CUiComponent_SteamOverlay::BSignedInToFriends( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const bool bSignedIn = steamapicontext && steamapicontext->SteamFriends() &&
		steamapicontext->SteamFriends()->GetPersonaState() != k_EPersonaStateOffline;
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bSignedIn ) );
}

void CUiComponent_SteamOverlay::GetAppID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const uint32 nAppID = steamapicontext && steamapicontext->SteamUtils() ?
		steamapicontext->SteamUtils()->GetAppID() : 0;
	args.GetReturnValue().Set( v8::Integer::New( args.GetIsolate(), nAppID ) );
}

void CUiComponent_SteamOverlay::GetSteamCommunityURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), GetSteamCommunityDomain() ) );
}

void CUiComponent_SteamOverlay::GetSteamStoreURL( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(),
		IsPublicSteamUniverse() ? "store.steampowered.com" : "store-beta.steampowered.com" ) );
}

void CUiComponent_SteamOverlay::CopyTextToClipboard( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() > 0 && args[0]->IsString() )
	{
		v8::String::Utf8Value text( args[0] );
		if ( *text )
			vgui::system()->SetClipboardText( *text, V_strlen( *text ) );
	}
	// The official function returns false even after copying successfully.
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}
