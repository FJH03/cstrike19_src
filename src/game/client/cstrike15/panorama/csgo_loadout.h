//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#pragma once

#include "panorama/csgo_panorama.h"
#include "gameui_interface.h"
#include "cs_shareddefs.h"
#include "cstrike15_item_inventory.h"
#include "csgo_inventory_item_list.h"
#include "cstrikeloadout.h"
#include "csgo_radial_selector.h"
#include "uicomponents/uicomponent_loadout.h"
#include "csgo_item_image_panel.h"

DECLARE_PANORAMA_EVENT2( ShowLoadout, const char*, int );

class CCSGO_Loadout : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_Loadout, panorama::CPanel2D );

public:
	CCSGO_Loadout( panorama::CPanel2D *pParent, const char *pchID );
	virtual ~CCSGO_Loadout();
	bool EventOnLoadoutChanged( int nSlot, const char* szSlotName, itemid_t oldItem, itemid_t newItem );
	bool EventShowLoadout( const char* szLoadoutSlot, int nTeam );
	bool EventFilterForPosition( int nTeam, int nPosition );
	bool EventTeamActivated( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel, panorama::EPanelEventSource_t eSource );
	void UpdatePanelsForLoadout( int nTeam, loadout_positions_t nStart, loadout_positions_t nEnd );

	// [CSGO2019] Which team the user currently has selected in the loadout team selector
	// ("LoadoutSelectTeam" radio buttons, data-team attribute). The item list reads this every
	// refresh so the melee page keeps the right team's default knife (its filter string comes
	// from loadout.js without any team).
	int GetSelectedTeamFromUI( void );
	static CCSGO_Loadout *s_pLoadout;

private:
	panorama::CPanelPtr< CCSGO_RadialSelector > m_pItemWheel;
	panorama::CPanelPtr< panorama::CImagePanel > m_pTeamLogo;
	panorama::CPanelPtr< CCSGO_InventoryItemList > m_pItemList;
};
