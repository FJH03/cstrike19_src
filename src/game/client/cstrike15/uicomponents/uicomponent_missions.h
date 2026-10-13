//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Missions -- generated from _official_api_730/api_spec.json.
// JS global object: MissionsAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Missions.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_MISSIONS_H
#define UICOMPONENT_MISSIONS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Missions : public CUiComponentGlobalInstanceHelper< CUiComponent_Missions >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Missions );

public:
	int GetMissionFromCampaignAndNode( int arg0, int arg1 );
	int GetCampaignFromMission( int arg0 );
	int GetCampaignNodeFromMission( int arg0 );
	int XpNeededForStar( int arg0, int arg1 );
	int XpNeededForPreviousStar( int arg0, int arg1 );
	int XpNeededForDrop( int arg0, int arg1 );
	int XpNeededForPreviousDrop( int arg0, int arg1 );
	int GetXp( int arg0, int arg1 );
	int GetTotalXpCap( int arg0, int arg1 );
	int GetCurrentXpCap( int arg0, int arg1 );
	int NumUnawardedDrops( int arg0 );
	int SecondsUntilAdditionalOperationXpAvailable( int arg0, int arg1 );
};

#endif // UICOMPONENT_MISSIONS_H
