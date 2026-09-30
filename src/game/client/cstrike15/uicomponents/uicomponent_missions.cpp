//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Missions -- generated from _official_api_730/api_spec.json.
// JS global object: MissionsAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_missions.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Missions )
SF_COMPONENT_API_DEF_END( CUiComponent_Missions )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Missions )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Missions, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Missions, description )
#include "uicomponent_missions.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Missions )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Missions, Missions, "Missions (generated placeholders)" )

CUiComponent_Missions::CUiComponent_Missions()
{
}

CUiComponent_Missions::~CUiComponent_Missions()
{
}

// [TODO RE]
int CUiComponent_Missions::GetMissionFromCampaignAndNode( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::GetCampaignFromMission( int arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::GetCampaignNodeFromMission( int arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::XpNeededForStar( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::XpNeededForPreviousStar( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::XpNeededForDrop( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::XpNeededForPreviousDrop( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::GetXp( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::GetTotalXpCap( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::GetCurrentXpCap( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::NumUnawardedDrops( int arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Missions::SecondsUntilAdditionalOperationXpAvailable( int arg0, int arg1 )
{
	return 0; // [TODO RE]
}

