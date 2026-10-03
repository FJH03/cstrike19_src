//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Custom panorama panel for a page of inventory items
//
//=============================================================================//
#pragma once

#include "panorama/csgo_panorama.h"
#include "panorama/controls/delayloadlist.h"
#include "econ_item_inventory.h"

DECLARE_PANEL_EVENT0( CSGOInventoryItemLoaded );
DECLARE_PANEL_EVENT6( SetInventoryFilter, const char *, const char *, const char *, const char*, const char*, const char* );
DECLARE_PANEL_EVENT1( UpdateItemTile, itemid_t );



class CCSGO_InventoryItemList : public panorama::CDelayLoadList
{
	DECLARE_PANEL2D( CCSGO_InventoryItemList, panorama::CDelayLoadList );
public:
	CCSGO_InventoryItemList( panorama::CPanel2D *pParent, const char* pchID );
	virtual ~CCSGO_InventoryItemList();

	virtual void SetupJavascriptObjectTemplate() OVERRIDE;

	bool SetCategorySortAndFilters( const char* szCategory, const char* szSubCategory = "any", const char* szGroup = "any", const char* szSort = nullptr, const char* szFilterString = nullptr, const char* szSubStringFilter = nullptr );
	int GetItemCount( void ) const { return m_vecItems.Count(); }

	// [CSGO2019] The team the loadout page is currently showing (set from
	// CCSGO_Loadout::UpdatePanelsForLoadout). loadout.js lists the melee slot with a team-less
	// filter string ("melee"), so single-team items (the two default knives) are filtered against
	// this team here: CT keeps weapon_knife, T keeps weapon_knife_t.
	void SetLoadoutTeam( int nTeam ) { m_nLoadoutTeam = nTeam; Msg( "[inv teamfilter] SetLoadoutTeam( %d )\n", nTeam ); }

	// [CSGO2019] Re-run the filter that was applied last. The loadout page calls this when the
	// selected team radio button changes: loadout.js re-sends the filter string without a team
	// ("melee"), so the list has to be rebuilt once the new selection is live.
	void ReapplyCurrentFilters( void );

protected:
	// CPanel2D overrides
	virtual bool BSetProperties( const CUtlVector< panorama::ParsedPanelProperty_t > &vecProperties ) OVERRIDE;

	bool EventSetCategorySortAndFilters( const panorama::CPanelPtr< panorama::IUIPanel > &ptrPanel, const char* szCategory, const char* szSubCategory = "any", const char* szGroup = "any", const char* szSort = nullptr, const char* szFilterString = nullptr, const char* szSubStringFilter = nullptr );
	bool EventEconItemEquipStateChange( int nSlot, const char* szSubPosition, itemid_t ullOldItem, itemid_t ullNewItem );

	bool OnImageLoaded( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel, panorama::IImageSource *pImage );
	bool OnImageFailedLoad( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel, panorama::IImageSource *pImage );

	//const CPlayerInventory::CClientInventoryViewTier *m_pItemList;
//	CUtlMap< itemid_t, CUtlBuffer > m_mapItemToRGBABuffer;

	// FIXME: Would love to make this const but the old sort code doesn't operate on const econ item views...
	CUtlVector < itemid_t > m_vecItems;
	int m_nLoadoutTeam;
	CUtlString m_strLastCategory;
	CUtlString m_strLastSubCategory;
	CUtlString m_strLastGroup;
	CUtlString m_strLastSort;
	CUtlString m_strLastFilterString;
	CUtlString m_strLastSubStringFilter;
	CUtlString m_strTileLayoutFile;
	CUtlString m_strTileContextMenuFilter;
	CUtlString m_strPresentationList;
};
