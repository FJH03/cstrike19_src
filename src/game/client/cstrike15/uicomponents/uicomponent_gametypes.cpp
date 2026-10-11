//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component exposing game types / modes / map groups.
// JS global object: GameTypesAPI
//
// Data sources: GameModes.txt for modes/maps, and the econ schema for skirmishes.
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_gametypes.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "gametypes/igametypes.h"
#include "game_item_schema.h"
#include "cstrike15_matchmaking_utils.h"
#include "sharedInterface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
//
// Component instance
//

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_GameTypes )
SF_COMPONENT_API_DEF_END( CUiComponent_GameTypes )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_GameTypes )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_GameTypes, description )
#include "uicomponent_gametypes.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_GameTypes )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_GameTypes, GameTypes, "Game types, modes and map groups." )


//////////////////////////////////////////////////////////////////////////
//
// Construction
//

CUiComponent_GameTypes::CUiComponent_GameTypes()
	: m_pGameModesKV( NULL )
{
}

CUiComponent_GameTypes::~CUiComponent_GameTypes()
{
	if ( m_pGameModesKV )
	{
		m_pGameModesKV->deleteThis();
		m_pGameModesKV = NULL;
	}
}

KeyValues * CUiComponent_GameTypes::GetGameModesKV()
{
	if ( !m_pGameModesKV )
	{
		KeyValues *pKV = new KeyValues( "GameTypes" );
		if ( pKV->LoadFromFile( g_pFullFileSystem, "GameModes.txt" ) )
		{
			m_pGameModesKV = pKV;
		}
		else
		{
			pKV->deleteThis();
		}
	}

	return m_pGameModesKV;
}


//////////////////////////////////////////////////////////////////////////
//
// Internal helpers (ported from the 2017 restored implementation)
//

const char *CUiComponent_GameTypes::GetGameModeTypeInternal( const char *szGameMode )
{
	KeyValues *pKV = GetGameModesKV();
	if ( !pKV || !szGameMode || !*szGameMode )
		return "";

	FOR_EACH_SUBKEY( pKV->FindKey( "gameTypes" ), pGameType )
	{
		FOR_EACH_SUBKEY( pGameType->FindKey( "gameModes" ), pGameMode )
		{
			if ( !V_stricmp( pGameMode->GetName(), szGameMode ) )
				return pGameType->GetName();
		}
	}

	return "";
}

const char *CUiComponent_GameTypes::GetGameModeAttributeInternal( const char *szGameType, const char *szGameMode, const char *szAttribute )
{
	KeyValues *pKV = GetGameModesKV();
	if ( !pKV || !szGameType || !*szGameType || !szGameMode || !*szGameMode || !szAttribute || !*szAttribute )
		return "";

	KeyValues *pKey = pKV->FindKey( "gameTypes" );
	pKey = pKey ? pKey->FindKey( szGameType ) : NULL;
	pKey = pKey ? pKey->FindKey( "gameModes" ) : NULL;
	pKey = pKey ? pKey->FindKey( szGameMode ) : NULL;

	return pKey ? pKey->GetString( szAttribute ) : "";
}

const char *CUiComponent_GameTypes::GetMapGroupAttributeSubKeysInternal( const char *szMapGroup, const char *szAttribute )
{
	static CFmtStr1024 s_fmtResult;
	s_fmtResult.Clear();

	KeyValues *pKV = GetGameModesKV();
	if ( !pKV || !szMapGroup || !*szMapGroup || !szAttribute || !*szAttribute )
		return s_fmtResult.Get();

	KeyValues *pGroup = pKV->FindKey( "mapgroups" );
	pGroup = pGroup ? pGroup->FindKey( szMapGroup ) : NULL;
	KeyValues *pAttribute = pGroup ? pGroup->FindKey( szAttribute ) : NULL;
	if ( !pAttribute )
		return s_fmtResult.Get();

	FOR_EACH_SUBKEY( pAttribute, pSubKey )
	{
		if ( s_fmtResult.Length() > 0 )
			s_fmtResult.Append( ',' );
		s_fmtResult.Append( pSubKey->GetName() );
	}

	return s_fmtResult.Get();
}

//////////////////////////////////////////////////////////////////////////
//
// JS API
//

void CUiComponent_GameTypes::GetGameModeFromInts( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10520A40.
	if ( !g_pGameTypes || args.Length() < 2 )
		return;
	const char *szMode = g_pGameTypes->GetGameModeFromInt( args[ 0 ]->Int32Value(), args[ 1 ]->Int32Value() );
	if ( szMode )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szMode ) );
}

void CUiComponent_GameTypes::GetGameTypeAttribute( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	KeyValues *pKV = GetGameModesKV();
	if ( pKV && args.Length() >= 2 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szGameType( args[ 0 ] );
		v8::String::Utf8Value szAttribute( args[ 1 ] );

		KeyValues *pKey = pKV->FindKey( "gameTypes" );
		pKey = pKey ? pKey->FindKey( *szGameType ) : NULL;
		if ( pKey && *szAttribute && **szAttribute )
			szResult = pKey->GetString( *szAttribute );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetGameModeType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	if ( args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szGameMode( args[ 0 ] );
		szResult = GetGameModeTypeInternal( *szGameMode );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetGameModeAttribute( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	if ( args.Length() >= 3 && args[ 0 ]->IsString() && args[ 1 ]->IsString() && args[ 2 ]->IsString() )
	{
		v8::String::Utf8Value szGameType( args[ 0 ] );
		v8::String::Utf8Value szGameMode( args[ 1 ] );
		v8::String::Utf8Value szAttribute( args[ 2 ] );
		szResult = GetGameModeAttributeInternal( *szGameType, *szGameMode, *szAttribute );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetMapGroupsCountByGameTypeModePlay( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int nResult = 0;
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 3 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szGameType( args[ 0 ] );
		v8::String::Utf8Value szGameMode( args[ 1 ] );

		bool bSP = ( args[ 2 ]->IsString() && V_stristr( *v8::String::Utf8Value( args[ 2 ] ), "SP" ) != NULL );
		const char *szListName = bSP ? "mapgroupsSP" : "mapgroupsMP";

		KeyValues *pKey = pKV->FindKey( "gameTypes" );
		pKey = pKey ? pKey->FindKey( *szGameType ) : NULL;
		pKey = pKey ? pKey->FindKey( "gameModes" ) : NULL;
		pKey = pKey ? pKey->FindKey( *szGameMode ) : NULL;
		pKey = pKey ? pKey->FindKey( szListName ) : NULL;

		FOR_EACH_SUBKEY( pKey, pEntry )
		{
			++nResult;
		}
	}

	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nResult ) );
}

void CUiComponent_GameTypes::GetMapGroupByGameTypeModePlayIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 4 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szGameType( args[ 0 ] );
		v8::String::Utf8Value szGameMode( args[ 1 ] );
		int iIndex = args[ 3 ]->Int32Value() - 1;

		bool bSP = ( args[ 2 ]->IsString() && V_stristr( *v8::String::Utf8Value( args[ 2 ] ), "SP" ) != NULL );
		const char *szListName = bSP ? "mapgroupsSP" : "mapgroupsMP";

		KeyValues *pKey = pKV->FindKey( "gameTypes" );
		pKey = pKey ? pKey->FindKey( *szGameType ) : NULL;
		pKey = pKey ? pKey->FindKey( "gameModes" ) : NULL;
		pKey = pKey ? pKey->FindKey( *szGameMode ) : NULL;
		pKey = pKey ? pKey->FindKey( szListName ) : NULL;

		if ( pKey && iIndex >= 0 )
		{
			FOR_EACH_SUBKEY( pKey, pEntry )
			{
				if ( iIndex-- <= 0 )
				{
					szResult = pEntry->GetName();
					break;
				}
			}
		}
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetMapGroupAttribute( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";

	if ( args.Length() >= 2 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szMapGroup( args[ 0 ] );
		v8::String::Utf8Value szAttribute( args[ 1 ] );
		szResult = GetMapGroupAttribute( *szMapGroup, *szAttribute );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

const char *CUiComponent_GameTypes::GetMapGroupAttribute( const char *szMapGroup, const char *szAttribute )
{
	KeyValues *pKV = GetGameModesKV();
	if ( !pKV || !szMapGroup || !*szMapGroup || !szAttribute || !*szAttribute )
		return "";

	KeyValues *pKey = pKV->FindKey( "mapgroups" );
	pKey = pKey ? pKey->FindKey( szMapGroup ) : NULL;

	return pKey ? pKey->GetString( szAttribute ) : "";
}

void CUiComponent_GameTypes::GetMapGroupAttributeSubKeys( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	if ( args.Length() >= 2 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szMapGroup( args[ 0 ] );
		v8::String::Utf8Value szAttribute( args[ 1 ] );
		szResult = GetMapGroupAttributeSubKeysInternal( *szMapGroup, *szAttribute );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetMapsCountByMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int nResult = 0;
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szMapGroup( args[ 0 ] );

		KeyValues *pKey = pKV->FindKey( "mapgroups" );
		pKey = pKey ? pKey->FindKey( *szMapGroup ) : NULL;
		pKey = pKey ? pKey->FindKey( "maps" ) : NULL;

		FOR_EACH_SUBKEY( pKey, pEntry )
		{
			++nResult;
		}
	}

	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nResult ) );
}

void CUiComponent_GameTypes::GetMapByMapGroupAndIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 2 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szMapGroup( args[ 0 ] );
		int iIndex = args[ 1 ]->Int32Value() - 1;

		KeyValues *pKey = pKV->FindKey( "mapgroups" );
		pKey = pKey ? pKey->FindKey( *szMapGroup ) : NULL;
		pKey = pKey ? pKey->FindKey( "maps" ) : NULL;

		if ( pKey && iIndex >= 0 )
		{
			FOR_EACH_SUBKEY( pKey, pEntry )
			{
				if ( iIndex-- <= 0 )
				{
					szResult = pEntry->GetName();
					break;
				}
			}
		}
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetMapAttribute( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 2 && args[ 0 ]->IsString() && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szMap( args[ 0 ] );
		v8::String::Utf8Value szAttribute( args[ 1 ] );

		KeyValues *pKey = pKV->FindKey( "maps" );
		pKey = pKey ? pKey->FindKey( *szMap ) : NULL;
		if ( pKey && *szAttribute && **szAttribute )
			szResult = pKey->GetString( *szAttribute );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetFriendlyMapName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	KeyValues *pKV = GetGameModesKV();

	if ( pKV && args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szMap( args[ 0 ] );

		KeyValues *pKey = pKV->FindKey( "maps" );
		pKey = pKey ? pKey->FindKey( *szMap ) : NULL;
		if ( pKey )
			szResult = pKey->GetString( "nameID", *szMap );
		else
			szResult = *szMap;
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ? szResult : "" ) );
}

void CUiComponent_GameTypes::GetActiveSeasionIndexValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105213F0; no active operation season.
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), -1 ) );
}

void CUiComponent_GameTypes::GetActiveSeasionCodeName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521410.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_GameTypes::GetRankTypeFromGameMode( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105214B0 / 0x10521430.
	const char *szRankType = "";
	if ( args.Length() && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szMode( args[ 0 ] );
		EMsgGCCStrike15_v2_MatchmakingGame_t eGameMode;
		if ( UTIL_GenerateMMGame( *szMode, eGameMode ) )
		{
			switch ( MatchmakingGameToRankTypeID( eGameMode ) )
			{
			case k_EPlayerRankTypeID_Glicko_ClassicCompetitive: szRankType = "Competitive"; break;
			case k_EPlayerRankTypeID_Glicko_ScrimComp2v2: szRankType = "Wingman"; break;
			case k_EPlayerRankTypeID_Pips_ScrimComp2v2_2017: szRankType = "ScrimComp2v2_2017"; break;
			case k_EPlayerRankTypeID_Pips_ScrimComp5v5_2017: szRankType = "ScrimComp5v5_2017"; break;
			default: break;
			}
		}
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szRankType ) );
}

void CUiComponent_GameTypes::GetSkirmishIdFromInternalName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105214E0 / 0x10633420.
	int nResult = 0;
	if ( args.Length() && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szInternalName( args[ 0 ] );
		const CSkirmishModeDefinition *pSkirmish = *szInternalName ? GetItemSchema()->GetSkirmishModeDefinitionByName( *szInternalName ) : NULL;
		if ( pSkirmish )
			nResult = pSkirmish->GetID();
	}
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nResult ) );
}

void CUiComponent_GameTypes::GetCurrentSkirmishId( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105217D0.
	static ConVarRef sv_skirmish_id( "sv_skirmish_id" );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), sv_skirmish_id.GetInt() ) );
}

void CUiComponent_GameTypes::GetSkirmishInternalName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521530.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szName = pSkirmish ? pSkirmish->GetName() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szName ? szName : "" ) );
}

void CUiComponent_GameTypes::GetSkirmishGameMode( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521590.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szMode = pSkirmish ? pSkirmish->GetGameMode() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szMode ? szMode : "" ) );
}

void CUiComponent_GameTypes::GetSkirmishName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105215F0.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szName = pSkirmish ? pSkirmish->GetLocNameToken() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szName ? szName : "" ) );
}

void CUiComponent_GameTypes::GetSkirmishRules( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521650.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szRules = pSkirmish ? pSkirmish->GetLoadingScreenRulesToken() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szRules ? szRules : "" ) );
}

void CUiComponent_GameTypes::GetSkirmishDesc( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105216B0.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szDescription = pSkirmish ? pSkirmish->GetDescToken() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szDescription ? szDescription : "" ) );
}

void CUiComponent_GameTypes::GetSkirmishDetails( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521710; returns a localization token.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szDetails = pSkirmish ? pSkirmish->GetDetailsToken() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szDetails ? szDetails : "" ) );
}

void CUiComponent_GameTypes::GetSkrimishIcon( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10521770.
	const CSkirmishModeDefinition *pSkirmish = args.Length() ? GetItemSchema()->GetSkirmishModeDefinition( args[ 0 ]->Int32Value() ) : NULL;
	const char *szIcon = pSkirmish ? pSkirmish->GetIcon() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szIcon ? szIcon : "" ) );
}

void CUiComponent_GameTypes::GetCustomBotDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int nResult = g_pGameTypes ? g_pGameTypes->GetCustomBotDifficulty() : 0;
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nResult ) );
}

void CUiComponent_GameTypes::SetCustomBotDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !g_pGameTypes || args.Length() < 1 )
		return;

	int nDifficulty = 0;
	if ( args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szValue( args[ 0 ] );
		nDifficulty = V_atoi( *szValue );
	}
	else
	{
		nDifficulty = args[ 0 ]->Int32Value();
	}

	g_pGameTypes->SetCustomBotDifficulty( nDifficulty );
}

void CUiComponent_GameTypes::GetConfig( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	KeyValues *pKV = GetGameModesKV();
	if ( !pKV )
	{
		args.GetReturnValue().Set( v8::Object::New( pIsolate ) );
		return;
	}

	args.GetReturnValue().Set( JSObjectFromKeyValues( pIsolate, pKV ) );
}
