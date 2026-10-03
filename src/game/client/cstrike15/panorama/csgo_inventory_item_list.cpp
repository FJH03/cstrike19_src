//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Custom panorama panel for a page of inventory items
//
//=============================================================================//

#include "cbase.h"
#include "csgo_inventory_item_list.h"
#include "csgo_loadout.h"
#include "cstrike15_item_inventory.h"
#include "uicomponents/uicomponent_inventory.h"
#include "econ_item_inventory.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

REGISTER_PANEL2D_FACTORY( CCSGO_InventoryItemList, InventoryItemList );

DEFINE_PANORAMA_EVENT( CSGOInventoryItemLoaded );
DEFINE_PANORAMA_EVENT( SetInventoryFilter );
DEFINE_PANORAMA_EVENT( UpdateItemTile );

using namespace panorama;

namespace
{
	CPanoramaSymbolLazyInit k_symItemID( "itemid" );
	CPanoramaSymbolLazyInit k_symContextMenuFilter( "context_menu_filter" );
	CPanoramaSymbolLazyInit k_symFilterCategory( "filter_category" );
	CPanoramaSymbolLazyInit k_symItemImageFallback( "item_fallback_image" );
}

CCSGO_InventoryItemList::CCSGO_InventoryItemList(CPanel2D *pParent, const char *pchID) : CDelayLoadList(pParent, pchID)
{
	m_nLoadoutTeam = -1;

	DbgVerify( BLoadLayout( "file://{resources}/layout/inventory_item_list.xml" ) );
	m_strTileLayoutFile.Set( "file://{resources}/layout/itemtile.xml" );
	SetAcceptsInput( true );

	SetLoadListItemFunction( [ this ]( panorama::CPanel2D *pParent, int nItemIndex, panorama::CPanel2D *pReuseItemPanel ) -> CPanel2D*
	{
		itemid_t unItemId = m_vecItems[ nItemIndex ];
		CEconItemView* pItem = const_cast< CEconItemView* > ( CEconItemView::FindOrCreateEconItemViewForItemID( unItemId ) );

		// JS uses 0 as an error value for item ids: if the object has been removed set the attribute used by UI script to 0. 
		if ( !pItem || !pItem->IsValid() )
			unItemId = 0;
		
		CPanelPtr< CPanel2D > pItemPanel;
		if ( pReuseItemPanel )
		{
			pItemPanel = pReuseItemPanel;
		}
		else
		{
			pItemPanel = new CPanel2D( pParent, nullptr );
			pItemPanel->BLoadLayout( m_strTileLayoutFile.Get() );
		}
		
		// For real econ items we own set the item id, for preview items combine def index and paint int a faux id
		// UI code uses these interchangeably as itemid. 
		pItemPanel->SetAttribute( k_symItemID, unItemId );
		pItemPanel->SetAttribute( k_symContextMenuFilter, m_strTileContextMenuFilter );
		pItemPanel->SetAttribute( k_symFilterCategory, m_strPresentationList );

		CPanelPtr< panorama::CImagePanel > pImage = panorama::panel_cast< panorama::CImagePanel* >( pItemPanel->FindChild( "ItemImage" ) );
		if ( pImage.Get() )
		{
			if ( !pReuseItemPanel )
			{
				// created a new panel -> register ImageLoaded / ImageFailedLoad panorama events on the image panel
				RegisterEventHandlerOnPanel( ImageLoaded(), pImage->UIPanel(), this, &CCSGO_InventoryItemList::OnImageLoaded );
				RegisterEventHandlerOnPanel( ImageFailedLoad(), pImage->UIPanel(), this, &CCSGO_InventoryItemList::OnImageFailedLoad );
			}

			pImage->SetAttribute( k_symItemImageFallback, "" );
			
			// GenerateCachedInventoryImageName caches the name internally, otherwise this could be const. 
			if ( pItem && pItem->IsValid() )
			{
				EEconItemInventoryImagePurpose_t eImagePurpose = k_EEconItemInventoryImagePurpose_Generic;
				if ( !V_strcmp( "inv_graphic_art", m_strPresentationList.String() ) )
					eImagePurpose = k_EEconItemInventoryImagePurpose_Graffiti;
				CUtlString strDefaultImagePath;
				strDefaultImagePath.Format( "file://{images_econ}/%s.png", pItem->GetInventoryImage( eImagePurpose ) );

				// [CSGO2019] Same as CItemImagePanel: the depot does not carry every static icon
				// (they are CDN-side), so render the item locally when the icon file is missing.
				CFmtStr strStaticImageFile( "resource/flash/%s.png", pItem->GetInventoryImage( eImagePurpose ) );
				const bool bHasStaticImage = g_pFullFileSystem->FileExists( strStaticImageFile.Get() )
					|| g_pFullFileSystem->FileExists( strStaticImageFile.Get(), "GAME" );

				if ( pItem->HasGeneratedInventoryImage() || !bHasStaticImage )
				{
					const char* szCachedImage = pItem->GenerateCachedInventoryImageName();
					if ( g_pFullFileSystem->FileExists( szCachedImage ) )
					{
						pImage->SetAttribute( k_symItemImageFallback, strDefaultImagePath.Get() );
						pImage->SetImage( CFmtStr( "file://{images_econ}/../../%s", szCachedImage ).Get() );
					}
					else
					{
						pItem->GenerateInventoryImage( [pItemPanel, pImage]( const CEconItemView * pItem, CUtlBuffer &rawImageRgba, int nWidth, int nHeight, itemid_t unItemId ) -> void
						{
							if ( pItemPanel.Get() && pItemPanel->GetAttribute( k_symItemID, 0llu ) == unItemId )
							{
								pImage->SetImage( rawImageRgba, nWidth, nHeight, nullptr, k_EImageFormatB8G8R8A8 );
							}
						} );
					}
				}
				else
				{
					// Unpainted items just use image specified in schema
					pImage->SetImage( strDefaultImagePath.Get() );
				}
			}
		}

		DispatchEvent( CSGOInventoryItemLoaded(), pItemPanel.Get() );

		return pItemPanel.Get();

	} );

	RegisterEventHandler( SetInventoryFilter(), this, &CCSGO_InventoryItemList::EventSetCategorySortAndFilters );
	RegisterForUnhandledEvent( PanoramaComponent_Inventory_PlayerEquipSlotChanged(), this, &CCSGO_InventoryItemList::EventEconItemEquipStateChange );
}

CCSGO_InventoryItemList::~CCSGO_InventoryItemList()
{
}

void CCSGO_InventoryItemList::SetupJavascriptObjectTemplate()
{
	BaseClass::SetupJavascriptObjectTemplate();
	RegisterJSAccessorReadOnly( "count", PANORAMA_DELEGATE( &CCSGO_InventoryItemList::GetItemCount ) );
}

bool CCSGO_InventoryItemList::EventSetCategorySortAndFilters( const panorama::CPanelPtr< panorama::IUIPanel > &ptrPanel, const char* szCategory, const char* szSubCategory /*= "any"*/, const char* szGroup /*= "any"*/, const char* szSort /*= nullptr*/, const char* szFilterString /*= nullptr*/, const char* szSubStringFilter /*=nullptr*/ )
{
	SetCategorySortAndFilters( szCategory, szSubCategory, szGroup, szSort, szFilterString, szSubStringFilter );
	return true;
}

// When UI relevant state changes on an econ item this event should fire to update the UI side. This isn't needed for 
// newly created or deleted items, as we tear down the whole list through SetCategorySortAndFilters but for equip state changes
// we don't want to force a full refresh like that, just update the item here.
bool CCSGO_InventoryItemList::EventEconItemEquipStateChange( int nSlot, const char* szSubPosition, itemid_t ullOldItem, itemid_t ullNewItem )
{
	for ( int i = 0; i < GetListItemCount(); ++i )
	{
		CPanel2D *pCurItemPanel = GetListItemAtIndex( i );
		if ( !pCurItemPanel )
			continue;
		itemid_t ullItemId = pCurItemPanel->GetAttribute( k_symItemID, 0llu );
		if ( ullItemId == ullNewItem )
		{
			DispatchEvent( UpdateItemTile(), pCurItemPanel, ullNewItem );
		}
		else if ( ullItemId == ullOldItem )
		{
			DispatchEvent( UpdateItemTile(), pCurItemPanel, ullOldItem );
		}
	}
	return false;
}

bool CCSGO_InventoryItemList::SetCategorySortAndFilters( const char* szCategory, const char* szSubCategory /*= "any"*/, const char* szGroup /*= "any"*/, const char* szSort /*= nullptr*/, const char* szFilterString /*= nullptr*/, const char* szSubStringFilter /*= nullptr */ )
{
	// [CSGO2019] Remember the filter so the loadout page can rebuild the list when the selected
	// team changes (see ReapplyCurrentFilters).
	m_strLastCategory.Set( szCategory );
	m_strLastSubCategory.Set( szSubCategory ? szSubCategory : "any" );
	m_strLastGroup.Set( szGroup ? szGroup : "any" );
	m_strLastSort.Set( szSort ? szSort : "" );
	m_strLastFilterString.Set( szFilterString ? szFilterString : "" );
	m_strLastSubStringFilter.Set( szSubStringFilter ? szSubStringFilter : "" );

	// [CSGO2019] Rebuild the inventory view every time the page (re)opens. The depot build built
	// it once per session, which left these lists stale or empty after entering a game. A short
	// rate limit keeps a single open (which can fire several filter updates) to one rebuild.
	static double s_flLastReloadTime = -1.0;
	const double flNow = Plat_FloatTime();
	if ( s_flLastReloadTime < 0.0 || flNow - s_flLastReloadTime > 1.0 )
	{
		s_flLastReloadTime = flNow;
		CPlayerInventory::CClientInventoryViewTier::ReloadClientInventoryView();
	}

	CPlayerInventory::CClientInventoryViewTier * pRoot = CSInventoryManager()->GetLocalCSInventory()->GetClientInventoryView();
	CPlayerInventory::CClientInventoryViewTier * pCategory = pRoot ? pRoot->Find( szCategory ) : NULL;
	if ( !pCategory )
	{
		Warning( "CCSGO_InventoryItemList: Failed to find category %s\n", szCategory );
		return false;
	}

	CPlayerInventory::CClientInventoryViewTier * pSubCategory = pCategory->Find( szSubCategory );
	if ( !pSubCategory )
	{
		Warning( "CCSGO_InventoryItemList: Failed to find subcategory %s\n", szSubCategory );
		return false;
	}

	CPlayerInventory::CClientInventoryViewTier * pGroup = V_strcmp( "any", szGroup ) ? NULL : pSubCategory;
	if ( !pGroup )
	{
		Warning( "CCSGO_InventoryItemList: Failed to find group %s\n", szGroup );
		return false;
	}

	CInventoryFilters filters( szFilterString );

	// [CSGO2019] Which team's items this list shows. The live radio button selection in the
	// loadout team selector is the source of truth (loadout.js reads the same "checked" state);
	// m_nLoadoutTeam is the fallback for refreshes where the selector isn't available.
	int nLoadoutTeam = m_nLoadoutTeam;
	if ( CCSGO_Loadout::s_pLoadout )
	{
		const int nTeamFromUI = CCSGO_Loadout::s_pLoadout->GetSelectedTeamFromUI();
		if ( nTeamFromUI > 0 )
			nLoadoutTeam = nTeamFromUI;
	}

	// Copy the selected view tier into the our internal list for display
	m_vecItems.RemoveAll();
	int nFilteredOut = 0;
	FOR_EACH_MAP( pGroup->m_Items, i )
	{
		const CEconItemView *pCurItem = pGroup->m_Items.Key( i );

		// [CSGO2019] Single-team items are filtered against the team the loadout page currently
		// shows: loadout.js lists the melee slot with a team-less filter string ("melee"), so
		// without this the CT list showed the T default knife (and vice versa). Team-agnostic
		// items (the equippable knives) have GetUsedByTeam() == 0 and stay visible for both.
		if ( nLoadoutTeam > 0 && pCurItem && pCurItem->GetStaticData() )
		{
			const int nItemTeam = pCurItem->GetStaticData()->GetUsedByTeam();
			if ( nItemTeam > 0 && nItemTeam != nLoadoutTeam )
			{
				++nFilteredOut;
				continue;
			}
		}

		// Apply legacy custom filters, if any.
		if ( szFilterString && filters.BShouldFilterItem( pCurItem ) )
		{
			++nFilteredOut;
			continue;
		}

		// Filter the old way for now, just searching item name
		// From uicomponent_inventory.cpp
		extern bool UTIL_FilterByItemName( const char * m_szSubStringFilter, const CEconItemView * pEconItem );
		if ( szSubStringFilter && !StringIsEmpty( szSubStringFilter ) && UTIL_FilterByItemName( szSubStringFilter, pCurItem ) )
			continue;

		m_vecItems.AddToTail( pCurItem->GetItemID() ? pCurItem->GetItemID() : pCurItem->GetFauxItemIDFromDefinitionIndex() );
	}
	if ( szSort )
	{
		m_vecItems.SortPredicate( [ szSort ]( itemid_t lhs, itemid_t rhs )
		{
			// Use old scaleform sort function
			const CEconItemView* pLHS = CEconItemView::FindOrCreateEconItemViewForItemID( lhs );
			const CEconItemView* pRHS = CEconItemView::FindOrCreateEconItemViewForItemID( rhs );
			return CUiComponent_Inventory::SortFunc_Helper( &pLHS, &pRHS, InventorySortFromName( szSort ) ) == -1;
		} );
	}

	// Reload the list with the new contained items, remember the filters to set attribute tags on the children during delayed lambda population
	UpdateListItems( m_vecItems.Count() );
	m_strPresentationList = szCategory;

	// [CSGO2019][TEMP DIAG] Which tier the UI asked for and how many items it yielded (empty 手套 /
	// 音乐盒 tabs).
	Msg( "[inv list] category '%s' sub '%s' group '%s' -> %d of %d item(s) (filter '%s' dropped %d, loadoutTeam %d)\n", szCategory, szSubCategory, szGroup,
		 m_vecItems.Count(), pGroup->m_Items.Count(), szFilterString ? szFilterString : "", nFilteredOut, nLoadoutTeam );
	return m_vecItems.Count() > 0;
}

void CCSGO_InventoryItemList::ReapplyCurrentFilters( void )
{
	if ( m_strLastCategory.IsEmpty() )
		return;

	SetCategorySortAndFilters( m_strLastCategory.Get(), m_strLastSubCategory.Get(), m_strLastGroup.Get(),
		m_strLastSort.IsEmpty() ? NULL : m_strLastSort.Get(),
		m_strLastFilterString.IsEmpty() ? NULL : m_strLastFilterString.Get(),
		m_strLastSubStringFilter.IsEmpty() ? NULL : m_strLastSubStringFilter.Get() );
}

bool CCSGO_InventoryItemList::BSetProperties( const CUtlVector< ParsedPanelProperty_t > &vecProperties )
{
	static const CPanoramaSymbol k_symInventoryFilter( "inventoryfilter" );
	static const CPanoramaSymbol k_symItemLayoutFile( "itemlayout" );
	static const CPanoramaSymbol k_symItemContextMenuFilter( "item_context_menu_filter" );

	for ( const ParsedPanelProperty_t &prop : vecProperties )
	{
		if ( prop.m_symName == k_symInventoryFilter )
		{
			SetCategorySortAndFilters( prop.m_pchValue, "any", "any" );
		}
		else if ( prop.m_symName == k_symItemLayoutFile )
		{
			m_strTileLayoutFile.Set( prop.m_pchValue );
		}
		else if ( prop.m_symName == k_symItemContextMenuFilter )
		{
			m_strTileContextMenuFilter.Set( prop.m_pchValue );
		}
	}

	return BaseClass::BSetProperties( vecProperties );
}

bool CCSGO_InventoryItemList::OnImageLoaded( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel, panorama::IImageSource *pImage )
{
	panorama::CImagePanel *pImagePanel = panorama::panel_cast< panorama::CImagePanel* >( (panorama::CPanel2D*)pPanel->ClientPtr() );
	if ( pImagePanel && pImage == pImagePanel->GetImage() )
	{
		// Successfully loaded the image, no need for the image fallback anymore
		pImagePanel->SetAttribute( k_symItemImageFallback, "" );
	}

	// Always return false so CImagePanel handler gets called next (that should return true)
	return false;
}

bool CCSGO_InventoryItemList::OnImageFailedLoad( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel, panorama::IImageSource *pImage )
{
	panorama::CImagePanel *pImagePanel = panorama::panel_cast< panorama::CImagePanel* >( (panorama::CPanel2D*)pPanel->ClientPtr() );
	if ( pImagePanel && ( pImage == pImagePanel->GetImage() ) /*&& !m_strImageFallback.IsEmpty()*/ )
	{
		const char *pchFallbackImage = pImagePanel->GetAttribute( k_symItemImageFallback, "" );
		if ( pchFallbackImage && pchFallbackImage[0] != '\0' )
		{
			// Loading fallback image (asynchronously)
			pImagePanel->SetImage( pchFallbackImage );
			// Clearing image fallback to avoid trying to reload it in case of failure
			pImagePanel->SetAttribute( k_symItemImageFallback, "" );

			return true;
		}
	}

	return false;
}


