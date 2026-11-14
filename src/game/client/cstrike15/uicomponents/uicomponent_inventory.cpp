//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Inventory -- generated from _official_api_730/api_spec.json.
// JS global object: InventoryAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_inventory.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "cstrike15_item_inventory.h"
#include "cstrike15/offline_inventory.h"
#include "econ_item_view_helpers.h"
#include "econ_item_constants.h"
#include "econ_item_description.h"
#include "vgui/ILocalize.h"
#include "cstrike15/gameui/gameui_interface.h"
#include "c_cs_playerresource.h"
#include "player_avatar_identity.h"
#include "cdll_client_int.h"
#include <algorithm>
#include <time.h>

#include "cstrike15/offline_inventory_name_state.h"
#include "panorama/csgo_panorama.h"
#include "panorama/ui_itempreview_panel.h"
extern int g_HighlightedSticker;
extern int g_PeelSticker;

// Cleared by the GameUI destructor; avoid using its static object during late shutdown.
extern CGameUI *g_pGameUI;
extern const char *g_Capabilities[];

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//////////////////////////////////////////////////////////////////////////
// [CSGO2019] Tier-1 helpers.
//
// Panorama passes 64-bit item ids around as decimal strings (the combined "faux" ids have
// the top nibble set - 0xF0... - and would lose precision as a JS double), but a few call
// sites still hand us numbers, so accept both.
//
// Everything below resolves items through CEconItemView::FindOrCreateEconItemViewForItemID(),
// which knows how to build a reference item view for def+paint ids as well as to look up
// genuinely owned items in the local player's inventory.
//////////////////////////////////////////////////////////////////////////
namespace
{
	bool Helper_FilterCanSwapStatTrak( const CEconItem *pItem, const CEconItem *pReference );
	void HelperJS_GetChosenActionItems( itemid_t nReferenceID, const char *pszCapability, CUtlVector< itemid_t > &items );

	bool HelperJS_CanAccessMusicPreview()
	{
		return g_pGameUI && g_pCVar && engine && enginesound;
	}

	uint64 HelperJS_ToItemID( const v8::Local< v8::Value > &value )
	{
		if ( value.IsEmpty() )
			return 0;

		if ( value->IsString() )
		{
			v8::String::Utf8Value szValue( value );
			const char *szText = *szValue;
			return ( szText && *szText ) ? Q_atoui64( szText ) : 0;
		}

		if ( value->IsNumber() )
			return ( uint64 )value->IntegerValue();

		return 0;
	}

	uint64 HelperJS_GetItemIDArg( const v8::FunctionCallbackInfo< v8::Value > &args, int nIndex )
	{
		return args.Length() > nIndex ? HelperJS_ToItemID( args[ nIndex ] ) : 0;
	}

	bool HelperJS_GetTransactionItemID( const v8::FunctionCallbackInfo< v8::Value > &args,
		int nIndex, uint64 &itemID, bool bAllowZero = false )
	{
		itemID = 0;
		if ( args.Length() <= nIndex ) return false;
		if ( args[nIndex]->IsString() )
		{
			v8::String::Utf8Value value( args[nIndex] );
			const char *text = *value;
			const int length = text ? value.length() : 0;
			if ( !length || length > 20 ) return false;
			for ( int i = 0; i < length; ++i )
			{
				if ( text[i] < '0' || text[i] > '9' ) return false;
				const uint64 digit = uint64( text[i] - '0' );
				if ( itemID > ( ~uint64(0) - digit ) / 10 ) return false;
				itemID = itemID * 10 + digit;
			}
		}
		else if ( args[nIndex]->IsNumber() )
		{
			const double value = args[nIndex]->NumberValue();
			if ( !( value >= 0 && value <= 9007199254740991.0 ) ) return false;
			itemID = uint64( value );
			if ( double( itemID ) != value ) return false;
		}
		else return false;
		return bAllowZero || itemID != 0;
	}

	itemid_t HelperJS_GetSwapItemIDArg( const v8::FunctionCallbackInfo< v8::Value > &args, int index )
	{
		itemid_t result = 0;
		return args.Length() > index && args[index]->IsString()
			&& HelperJS_GetTransactionItemID( args, index, result ) ? result : 0;
	}


	const CEconItemView *HelperJS_ResolveItemView( uint64 nItemID )
	{
		if ( !nItemID )
			return NULL;

		const CEconItemView *pItem = CEconItemView::FindOrCreateEconItemViewForItemID( nItemID );
		if ( !pItem || !pItem->IsValid() )
			return NULL;

		return pItem;
	}

	uint32 HelperJS_GetVisibleCapabilities( const CEconItemView *pItem )
	{
		// Official 0x1052B290 / 0x1052B3E0 exclude preview items and the
		// unused out-of-game bit. A key/tool exposes its tool capabilities.
		const GameItemDefinition_t *pDefinition = pItem ? pItem->GetStaticData() : NULL;
		if ( !pDefinition || pItem->GetOrigin() == kEconItemOrigin_PreviewItem )
			return 0;
		uint32 unCapabilities = pDefinition->GetCapabilities();
		if ( pDefinition->IsToolAndNotACrate() )
		{
			if ( pItem->GetUseAfterDateTime() > (RTime32)time( NULL ) )
				return 0;
			unCapabilities = pDefinition->GetEconTool()->GetCapabilities();
		}
		return unCapabilities & ~uint32( ITEM_CAP_USABLE_OUT_OF_GAME );
	}

	bool HelperJS_TradeUpStatus( const CEconItemView *pItem, int &nRemaining )
	{
		// Official 0x1052D890 temporarily selects the trade-up filter, starts
		// with this owned item and greedily adds compatible inventory entries.
		nRemaining = -1;
		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		const GameItemDefinition_t *pDefinition = pItem ? pItem->GetStaticData() : NULL;
		static CSchemaAttributeDefHandle hSeasonAccess( "season access" );
		if ( !pDefinition || !pInventory || !pItem->GetItemID() ||
			pItem->GetOrigin() == kEconItemOrigin_PreviewItem || ::FindAttribute( pItem, hSeasonAccess ) ||
			!V_strncmp( pDefinition->GetRawDefinition()->GetString( "item_slot", "" ), "flair", 5 ) )
			return false;
		const int nSavedTarget = pInventory->GetTargetCraftRecipe();
		pInventory->SetTargetCraftRecipe( CRAFT_FILTER_TRADEUP );
		CUtlVector< itemid_t > ingredients;
		ingredients.AddToTail( pItem->GetItemID() );
		bool bReady = false;
		for ( int i = 0; i < pInventory->GetItemCount(); ++i )
		{
			const CEconItemView *pCandidate = pInventory->GetItem( i );
			if ( !pCandidate || !pInventory->CanAddToCraftTarget( ingredients, pCandidate->GetItemID() ) )
				continue;
			ingredients.AddToTail( pCandidate->GetItemID() );
			int16 nRecipe = 0;
			if ( pInventory->IsCraftReady( ingredients, nRecipe ) )
			{
				bReady = true;
				break;
			}
		}
		nRemaining = MAX( 0, pInventory->GetMaxCraftIngredientsNeeded( ingredients ) - ingredients.Count() );
		pInventory->SetTargetCraftRecipe( nSavedTarget );
		return bReady;
	}

	const CEconLootListDefinition *HelperJS_GetItemLootList( const CEconItemView *pItem )
	{
		// Official 0x1052FB90 / 0x1052FD00 resolve quest rewards, then the
		// revolving crate-series table, falling back to the definition's list.
		if ( !pItem || !pItem->GetStaticData() )
			return NULL;
		const char *pszList = NULL;
		static CSchemaAttributeDefHandle hQuest( "quest id" ), hSeries( "set supply crate series" );
		uint32 nQuestID = 0;
		uint32 nSeries = 0;
		if ( hQuest && pItem->FindAttribute( hQuest, &nQuestID ) )
		{
			const CEconQuestDefinition *pQuest = GetItemSchema()->GetQuestDefinition( nQuestID );
			pszList = pQuest ? pQuest->GetRewardLootList() : NULL;
		}
		else if ( hSeries && pItem->FindAttribute( hSeries, &nSeries ) && nSeries > 0 )
		{
			const CEconItemSchema::RevolvingLootListDefinitionMap_t &lists = GetItemSchema()->GetRevolvingLootLists();
			const int nIndex = lists.Find( nSeries );
			if ( lists.IsValidIndex( nIndex ) )
				pszList = lists.Element( nIndex );
		}
		else
			pszList = pItem->GetStaticData()->GetLootListName();
		return pszList && *pszList ? GetItemSchema()->GetLootListByName( pszList ) : NULL;
	}

	void HelperJS_FlattenLootList( const CEconLootListDefinition *pList, CUtlVector< item_list_entry_t > &items,
		CUtlVector< const CEconLootListDefinition * > &ancestors )
	{
		// Official 0x10530A10 preserves depth-first list order. Guard malformed
		// local schema cycles without dropping repeats from independent branches.
		if ( !pList || ancestors.Count() >= 64 || ancestors.Find( pList ) != ancestors.InvalidIndex() )
			return;
		ancestors.AddToTail( pList );
		const CUtlVector< item_list_entry_t > &entries = pList->GetLootListContents();
		FOR_EACH_VEC( entries, i )
		{
			const item_list_entry_t &entry = entries[ i ];
			if ( entry.m_bIsNestedList )
				HelperJS_FlattenLootList( GetItemSchema()->GetLootListByIndex( entry.m_nItemDef ), items, ancestors );
			else if ( entry.m_bIsUnusualList && entry.m_nItemDef == 0 )
				// The public schema leaves private rare pools as a zero-definition
				// entry. The original popup uses its "0" ID to load the gold tile.
				items.AddToTail( entry );
			else if ( entry.m_nItemDef > 0 && GetItemSchema()->GetItemDefinition( entry.m_nItemDef ) )
				items.AddToTail( entry );
		}
		ancestors.RemoveMultipleFromTail( 1 );
	}

	void HelperJS_GetLootListItems( const CEconItemView *pItem, CUtlVector< item_list_entry_t > &items )
	{
		CUtlVector< const CEconLootListDefinition * > ancestors;
		HelperJS_FlattenLootList( HelperJS_GetItemLootList( pItem ), items, ancestors );
	}

	bool HelperJS_LootListIsStatTrak( const CEconItemView *pItem, const CEconLootListDefinition *pList )
	{
		return ( pList && GetItemSchema()->LootListWillProduceStatTrak( pList->GetName() ) ) ||
			( pItem && pItem->GetStaticData()->GetRawDefinition()->GetBool( "will_produce_stattrak" ) );
	}

	const CEconMusicDefinition *HelperJS_GetMusicForItem( uint64 nItemID )
	{
		if ( !nItemID || !GetItemSchema() || !InventoryManager() )
			return NULL;
		// Validate reference music items before entering the general reference factory.
		// In particular, unrelated malformed sticker/spray IDs must not reach that factory.
		if ( CombinedItemIdIsDefIndexAndPaint( nItemID ) )
		{
			const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( CombinedItemIdGetDefIndex( nItemID ) );
			const char *pszName = pDef ? pDef->GetDefinitionName() : NULL;
			if ( !pszName || ( V_strcmp( pszName, "musickit" ) && V_strcmp( pszName, "musickit_default" ) ) )
				return NULL;
			const uint32 nMusicID = CombinedItemIdGetPaint( nItemID );
			if ( nMusicID && !GetItemSchema()->GetMusicDefinition( nMusicID ) )
				return NULL;
		}
		const CEconItemView *pItem = HelperJS_ResolveItemView( nItemID );
		static CSchemaAttributeDefHandle hMusicID( "music id" );
		attrib_value_t nMusicID = 0;
		return pItem && hMusicID && pItem->FindAttribute( hMusicID, &nMusicID ) ? GetItemSchema()->GetMusicDefinition( nMusicID ) : NULL;
	}

	const CEconMusicDefinition *HelperJS_GetMusicArg( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		if ( !args.Length() || !GetItemSchema() )
			return NULL;
		const double flID = args[ 0 ]->NumberValue();
		if ( !( flID >= 0 && flID <= 2147483647.0 ) )
			return NULL;
		return GetItemSchema()->GetMusicDefinition( uint32( flID ) );
	}

	const GameItemDefinition_t *HelperJS_ResolveItemDef( uint64 nItemID )
	{
		const CEconItemView *pItem = HelperJS_ResolveItemView( nItemID );
		const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;

		// Definition index 0 is the schema's hidden "default" placeholder, never a real item.
		if ( !pDef || pDef->GetDefinitionIndex() == 0 )
			return NULL;

		return pDef;
	}

	const CStickerKit *HelperJS_GetStickerBySlot( const CEconItemView *pItem, int nSlot )
	{
		if ( !pItem || nSlot < 0 || nSlot >= g_nNumStickerAttrs )
			return NULL;
		const uint32 nStickerID = pItem->GetStickerAttributeBySlotIndexInt( nSlot, k_EStickerAttribute_ID, 0 );
		return nStickerID ? GetItemSchema()->GetStickerKitDefinition( nStickerID ) : NULL;
	}

	bool HelperJS_GetStickerSlotArg( const v8::FunctionCallbackInfo< v8::Value > &args, int index, int &slot )
	{
		if ( args.Length() <= index ) return false;
		if ( args[index]->IsString() )
		{
			v8::String::Utf8Value text( args[index] );
			if ( !*text || text.length() != 1 || ( *text )[0] < '0' || ( *text )[0] > '4' ) return false;
			slot = ( *text )[0] - '0';
			return true;
		}
		if ( !args[index]->IsNumber() ) return false;
		const double number = args[index]->NumberValue();
		if ( !( number >= 0 && number <= 4 ) ) return false;
		slot = int( number );
		return number == slot;
	}

	itemid_t HelperJS_StickerPreviewItemID( const CEconItemView *item )
	{
		return item ? ( item->GetItemID() ? item->GetItemID() : item->GetFauxItemIDFromDefinitionIndex() ) : 0;
	}

	const CEconItemView *HelperJS_ActiveStickerPreviewItem( int slot )
	{
		CUI_ItemPreviewPanel *panel = CUI_ItemPreviewPanel::GetActivePreviewPanel();
		const CEconItemView *item = panel ? panel->GetWeaponPreviewItemData() : NULL;
		return item && item->IsValid() && item->GetStaticData() && slot >= 0 && slot < 5
			&& slot < item->GetNumSupportedStickerSlots()
			&& ( item->GetStaticData()->GetCapabilities() & ITEM_CAP_CAN_STICKER ) ? item : NULL;
	}

	const CStickerKit *HelperJS_GetStickerByIndex( const CEconItemView *pItem, int nIndex )
	{
		if ( !pItem || nIndex < 0 )
			return NULL;
		const int nSlots = MIN( pItem->GetNumSupportedStickerSlots(), g_nNumStickerAttrs );
		for ( int nSlot = 0; nSlot < nSlots; ++nSlot )
		{
			if ( pItem->GetStickerAttributeBySlotIndexInt( nSlot, k_EStickerAttribute_ID, 0 ) && nIndex-- == 0 )
				return HelperJS_GetStickerBySlot( pItem, nSlot );
		}
		return NULL;
	}

	//-----------------------------------------------------------------------------
	// [CSGO2019] Route-A local inventory ("no GC") item list.
	//
	// The shipping client builds its inventory view from the GC's SO cache and from
	// scripts/inventory_structure.txt (see _official_api_730\impl\InventoryViewBuilder_730.c);
	// the local structure is available, but the GC cache is not. Also present the
	// schema's stock items (every definition flagged "default_slot_item") addressed by their
	// definition+paint "faux" id - which every item getter implemented above understands.
	//-----------------------------------------------------------------------------
	const CUtlVector< uint64 > &HelperJS_GetLocalInventory()
	{
		static CUtlVector< uint64 > s_LocalInventory;
		static CUtlVector< uint64 > s_VisibleInventory;
		static bool s_bBuilt = false;

		if ( !s_bBuilt )
		{
			CEconItemSchema *pSchema = GetItemSchema();
			// [CSGO2019] Only latch once the schema is actually parsed. The previous version set
			// the flag first, so a call that ran before CEconItemSystem::Init() finished froze an
			// empty list for the rest of the session.
			if ( pSchema && pSchema->GetItemDefinitionCount() > 0 )
			{
				s_bBuilt = true;

				const CEconItemSchema::ItemDefinitionMap_t &mapDefs = pSchema->GetItemDefinitionMap();
				FOR_EACH_MAP_FAST( mapDefs, i )
				{
					const CEconItemDefinition *pDef = mapDefs[ i ];
					if ( !pDef || pDef->GetDefinitionIndex() == 0 )
						continue;

					KeyValues *pKV = pDef->GetRawDefinition();
					// Same set the inventory view tree attaches (default_slot_item plus the
					// baseitem="1" alternatives such as M4A1-S / USP-S / CZ75-Auto).
					if ( !pKV || ( !pKV->GetBool( "default_slot_item" ) && !pKV->GetBool( "baseitem" ) ) || pKV->GetBool( "hidden" ) )
						continue;

					const uint64 nItemID = CombinedItemIdMakeFromDefIndexAndPaint( pDef->GetDefinitionIndex(), 0 );
					if ( nItemID )
						s_LocalInventory.AddToTail( nItemID );
				}
			}
		}

		CPlayerInventory *pInventory = InventoryManager()->GetLocalInventory();
		bool bOwnedDefaultMusic = false;
		static CSchemaAttributeDefHandle hMusicID( "music id" );
		if ( pInventory )
			for ( int i = 0; i < pInventory->GetItemCount(); ++i )
			{
				const CEconItemView *pItem = pInventory->GetItem( i );
				const CEconItemDefinition *pDef = pItem ? pItem->GetStaticData() : NULL;
				uint32 unMusicID = 0;
				if ( pItem && pItem->IsValid() && pDef && !pDef->IsHidden()
					&& !V_strcmp( pDef->GetDefinitionName(), "musickit" )
					&& !IsUnacknowledged( pItem->GetInventoryPosition() )
					&& InventoryManager()->GetBackpackPositionFromBackend( pItem->GetInventoryPosition() )
					&& pItem->FindAttribute( hMusicID, &unMusicID ) && unMusicID == 1 )
					bOwnedDefaultMusic = true;
			}
		s_VisibleInventory.RemoveAll();
		FOR_EACH_VEC( s_LocalInventory, i )
		{
			const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( CombinedItemIdGetDefIndex( s_LocalInventory[ i ] ) );
			// The offline backend can own music #1 as well as the schema's stock
			// musickit_default. Present that recording once, retaining the owned ID.
			if ( bOwnedDefaultMusic && pDef && !V_strcmp( pDef->GetDefinitionName(), "musickit_default" ) )
				continue;
			s_VisibleInventory.AddToTail( s_LocalInventory[ i ] );
		}
		if ( pInventory )
			for ( int i = 0; i < pInventory->GetItemCount(); ++i )
				s_VisibleInventory.AddToTail( pInventory->GetItem(i)->GetItemID() );
		return s_VisibleInventory;
	}
}

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Inventory )
SF_COMPONENT_API_DEF_END( CUiComponent_Inventory )

// [CSGO2019] Statics + auto-registration for the panel event declared in the header
// (DEFINE_PANORAMA_EVENT also sets pchEvent and registers the name with the UI engine).
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_PlayerEquipSlotChanged )

// Official build-730 client_panorama.dll: 0x10534C00 / 0x10534B40 (no parameters).
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Inventory_CraftIngredientAdded );
DECLARE_PANORAMA_EVENT0( PanoramaComponent_Inventory_CraftIngredientRemoved );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_CraftIngredientAdded );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_CraftIngredientRemoved );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_ItemCustomizationNotification );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_CrateOpened );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_CrateOpenError );

//-----------------------------------------------------------------------------
// Official build-730 client_panorama.dll: 1004E2B0/1004E2F0, 10526FA0,
// comparator 10530340, name filter 1089F560.
//-----------------------------------------------------------------------------
static ConVar cl_inventory_saved_filter2( "cl_inventory_saved_filter2", "all", FCVAR_ARCHIVE | FCVAR_RELEASE );
static ConVar cl_inventory_saved_sort2( "cl_inventory_saved_sort2", "inv_sort_age", FCVAR_ARCHIVE | FCVAR_RELEASE );

InventorySort InventorySortFromName( const char *szName )
{
	if ( !szName )
		return k_InventorySort_Age;

	if ( !V_strcmp( szName, "inv_sort_rarity" ) )		return k_InventorySort_Rarity;
	if ( !V_strcmp( szName, "inv_sort_alpha" ) )		return k_InventorySort_Alpha;
	if ( !V_strcmp( szName, "inv_sort_slot" ) )		return k_InventorySort_Slot;
	if ( !V_strcmp( szName, "inv_sort_collection" ) )	return k_InventorySort_Collection;
	if ( !V_strcmp( szName, "inv_sort_equipped" ) )	return k_InventorySort_Equipped;

	return k_InventorySort_Age;
}

namespace
{
	// Shared with the restored filter predicate below, including its offline
	// faux-loadout comparison when there is no SO equipped state.
	bool Helper_FilterEquippedForClass( const CEconItemView *pItem, int nTeam );

	template < typename T > int InventoryCompareDescending( T lhs, T rhs )
	{
		return lhs > rhs ? -1 : lhs < rhs ? 1 : 0;
	}

	enum
	{
		k_InventorySort_Wear = 6,
		k_InventorySort_Paint = 7,
		k_InventorySort_Quality = 8,
		k_InventorySort_Definition = 9,
	};

	int CompareInventoryItems( const CEconItemView *pLHS, const CEconItemView *pRHS, int nSort )
	{
		if ( pLHS == pRHS )
			return 0;
		const bool bLHSValid = pLHS && pLHS->GetItemDefinition();
		const bool bRHSValid = pRHS && pRHS->GetItemDefinition();
		if ( !bLHSValid || !bRHSValid )
			return bLHSValid == bRHSValid ? 0 : ( bLHSValid ? -1 : 1 );

		int nResult = 0;
		int nNextSort = k_InventorySort_Slot;
		switch ( nSort )
		{
		case k_InventorySort_Alpha:
			{
				// GetItemName currently uses scratch buffers; keep each result before
				// requesting the other. Official compares UTF-16 code units, not UTF-8.
				locchar_t wszLeft[ 512 ], wszRight[ 512 ];
				V_wcsncpy( wszLeft, pLHS->GetItemName(), sizeof( wszLeft ) );
				V_wcsncpy( wszRight, pRHS->GetItemName(), sizeof( wszRight ) );
				nResult = wcscmp( wszLeft, wszRight );
				nNextSort = k_InventorySort_Paint;
			}
			break;
		case k_InventorySort_Rarity:
			nResult = InventoryCompareDescending( pLHS->GetItemID() ? pLHS->GetRarity() : 0, pRHS->GetItemID() ? pRHS->GetRarity() : 0 );
			nNextSort = k_InventorySort_Quality;
			break;
		case k_InventorySort_Slot:
			nResult = InventoryCompareDescending( pRHS->GetItemDefinition()->GetLoadoutSlot( 0 ), pLHS->GetItemDefinition()->GetLoadoutSlot( 0 ) );
			nNextSort = k_InventorySort_Definition;
			break;
		case k_InventorySort_Collection:
			nResult = InventoryCompareDescending( pLHS->GetItemSetIndex(), pRHS->GetItemSetIndex() );
			nNextSort = k_InventorySort_Rarity;
			break;
		case k_InventorySort_Equipped:
			{
				bool bLeft = false, bRight = false;
				for ( int nTeam = 0; nTeam < TEAM_MAXCOUNT; ++nTeam )
				{
					bLeft = bLeft || Helper_FilterEquippedForClass( pLHS, nTeam );
					bRight = bRight || Helper_FilterEquippedForClass( pRHS, nTeam );
				}
				nResult = InventoryCompareDescending( bLeft, bRight );
			}
			break;
		case k_InventorySort_Wear:
			{
				// Official build-730 client_panorama.dll: 0x10530340, case 6.
				// Wear uses legacy uint32 storage containing float bits; the
				// official comparator groups those values into thousandths.
				static CSchemaAttributeDefHandle hWear( "set item texture wear" );
				float flLeft = 0.0f, flRight = 0.0f;
				if ( FindAttribute_UnsafeBitwiseCast< attrib_value_t >( pLHS, hWear, &flLeft ) &&
					FindAttribute_UnsafeBitwiseCast< attrib_value_t >( pRHS, hWear, &flRight ) )
					return InventoryCompareDescending( int64( flLeft * 1000.0f ), int64( flRight * 1000.0f ) );
				return 0;
			}
		case k_InventorySort_Paint:
			{
				const CPaintKit *pLeft = pLHS->GetCustomPaintKit(), *pRight = pRHS->GetCustomPaintKit();
				if ( pLeft && pRight )
					nResult = V_strcmp( pLeft->sName.String(), pRight->sName.String() );
				nNextSort = k_InventorySort_Wear;
			}
			break;
		case k_InventorySort_Quality:
			{
				const CEconItemQualityDefinition *pLeft = GetItemSchema()->GetQualityDefinition( pLHS->GetQuality() );
				const CEconItemQualityDefinition *pRight = GetItemSchema()->GetQualityDefinition( pRHS->GetQuality() );
				nResult = InventoryCompareDescending( pLeft ? pLeft->GetWeight() : 0u, pRight ? pRight->GetWeight() : 0u );
				if ( !nResult && pLHS->GetQuality() == AE_UNUSUAL && pRHS->GetQuality() == AE_UNUSUAL )
				{
					CUtlSortVector< uint32 > leftTypes, rightTypes;
					pLHS->GetKillEaterTypes( leftTypes );
					pRHS->GetKillEaterTypes( rightTypes );
					nResult = InventoryCompareDescending( leftTypes.Count(), rightTypes.Count() );
				}
				nNextSort = k_InventorySort_Alpha;
			}
			break;
		case k_InventorySort_Definition:
			nResult = InventoryCompareDescending( pLHS->GetItemIndex(), pRHS->GetItemIndex() );
			nNextSort = k_InventorySort_Rarity;
			break;
		default:
			if ( pLHS->GetItemID() || pRHS->GetItemID() )
				return InventoryCompareDescending( pLHS->GetItemID(), pRHS->GetItemID() );
			break;
		}
		return nResult ? ( nResult < 0 ? -1 : 1 ) : CompareInventoryItems( pLHS, pRHS, nNextSort );
	}
}

int CUiComponent_Inventory::SortFunc_Helper( const CEconItemView **ppLHS, const CEconItemView **ppRHS, InventorySort eSort )
{
	return CompareInventoryItems( ppLHS ? *ppLHS : NULL, ppRHS ? *ppRHS : NULL, eSort );
}

bool UTIL_FilterByItemName( const char *m_szSubStringFilter, const CEconItemView *pEconItem )
{
	if ( !m_szSubStringFilter || !m_szSubStringFilter[ 0 ] )
		return false;
	if ( !pEconItem || !pEconItem->IsValid() )
		return true;

	locchar_t wszFilter[ 255 ] = {};
	V_UTF8ToUnicode( m_szSubStringFilter, wszFilter, sizeof( wszFilter ) );
	return V_wcsistr( pEconItem->GetItemName(), wszFilter ) == NULL;
}

// [CSGO2019][TEMP DIAG] Dump the local inventory view so the route-A shim can be verified
// from the console log without hand-checking the UI. Remove once the inventory page works.
static void Helper_DumpInventoryTree( CPlayerInventory::CClientInventoryViewTier *pTier, int nDepth )
{
	if ( !pTier )
		return;

	char szIndent[ 32 ] = { 0 };
	for ( int i = 0; i < nDepth && i < 20; ++i )
		szIndent[ i ] = ' ';

	Warning( "[inv diag] %s%s depth=%d items=%d children=%d\n",
		szIndent, pTier->GetName() ? pTier->GetName() : "(null)",
		( int )pTier->m_nDepth, pTier->m_Items.Count(), pTier->m_vecChildren.Count() );

	FOR_EACH_VEC( pTier->m_vecChildren, i )
	{
		Helper_DumpInventoryTree( pTier->m_vecChildren[ i ], nDepth + 1 );
	}
}

static void CC_CSGO_DumpInvView( const CCommand &args )
{
	CEconItemSchema *pSchema = GetItemSchema();
	int nDefs = 0, nDefaultSlot = 0, nAttachable = 0;

	if ( pSchema )
	{
		const CEconItemSchema::ItemDefinitionMap_t &mapDefs = pSchema->GetItemDefinitionMap();
		FOR_EACH_MAP_FAST( mapDefs, i )
		{
			const CEconItemDefinition *pDef = mapDefs[ i ];
			if ( !pDef )
				continue;
			++nDefs;
			KeyValues *pKV = pDef->GetRawDefinition();
			if ( !pKV || ( !pKV->GetBool( "default_slot_item" ) && !pKV->GetBool( "baseitem" ) ) )
				continue;
			++nDefaultSlot;
			if ( pDef->GetDefinitionIndex() != 0 && !pKV->GetBool( "hidden" ) )
				++nAttachable;
		}
	}

	Warning( "[inv diag] schema defs=%d default_slot_item=%d attachable=%d\n", nDefs, nDefaultSlot, nAttachable );

	CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
	Warning( "[inv diag] root=%p\n", pRoot );
	Helper_DumpInventoryTree( pRoot, 0 );
}

static ConCommand csgo_dump_inv_view( "csgo_dump_inv_view", CC_CSGO_DumpInvView, "Dump the local (route-A) inventory view tree." );

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Inventory )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Inventory, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Inventory, description )
#include "uicomponent_inventory.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Inventory )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Inventory, Inventory, "Inventory (generated placeholders)" )

CUiComponent_Inventory::CUiComponent_Inventory()
{
	V_strncpy( m_szInventorySort, "inv_sort_age", sizeof( m_szInventorySort ) );
	V_strncpy( m_szInventoryFilters, "all", sizeof( m_szInventoryFilters ) );
	m_szInventoryNameFilter[ 0 ] = 0;
	m_bInventoryQueryInitialized = false;
	m_StatTrakSwapItems[ 0 ] = m_StatTrakSwapItems[ 1 ] = 0;
	m_bMusicPreviewActive = false;
	ResetStickerSelection();
}

void CUiComponent_Inventory::ResetStickerSelection()
{
	m_StickerPreviewTool = m_StickerPreviewSubject = 0;
	m_StickerPreviewSlot = -1;
	m_pStickerPreviewPanel = NULL;
	m_bStickerSlotConfirmed = false;
}

bool CUiComponent_Inventory::StickerSelectionMatches( itemid_t subject, int slot ) const
{
	const CEconItemView *item = HelperJS_ActiveStickerPreviewItem( slot );
	return m_StickerPreviewTool && subject && subject == m_StickerPreviewSubject && slot == m_StickerPreviewSlot
		&& CUI_ItemPreviewPanel::GetActivePreviewPanel() == m_pStickerPreviewPanel
		&& HelperJS_StickerPreviewItemID( item ) == subject
		&& item->GetStickerAttributeBySlotIndexInt( slot, k_EStickerAttribute_ID, 0 ) == 0;
}

CUiComponent_Inventory::~CUiComponent_Inventory()
{
	if ( m_bMusicPreviewActive && HelperJS_CanAccessMusicPreview() )
		GameUI().SetPreviewBackgroundMusic( NULL );
}

void CUiComponent_Inventory::CopyInventoryQuerySettings( CUtlString &sort, CUtlString &filters, CUtlString &name ) const
{
	sort = m_szInventorySort;
	filters = m_szInventoryFilters;
	name = m_szInventoryNameFilter;
}

void CUiComponent_Inventory::RestoreInventoryQuerySettings( const char *sort, const char *filters, const char *name )
{
	V_strncpy( m_szInventorySort, sort ? sort : "inv_sort_age", sizeof( m_szInventorySort ) );
	V_strncpy( m_szInventoryFilters, filters ? filters : "all", sizeof( m_szInventoryFilters ) );
	V_strncpy( m_szInventoryNameFilter, name ? name : "", sizeof( m_szInventoryNameFilter ) );
	RebuildInventoryQuery();
}

void CUiComponent_Inventory::RebuildInventoryQuery()
{
	// Official 10528200 keeps a filtered, sorted view that the count/index APIs
	// enumerate. Store IDs so a later inventory update cannot leave dangling views.
	m_vecInventoryQuery.RemoveAll();
	CUtlVector< const CEconItemView * > items;
	const CInventoryFilters filters( m_szInventoryFilters );
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory )
	{
		for ( int i = 0; i < pInventory->GetItemCount(); ++i )
		{
			const CEconItemView *pItem = pInventory->GetItem( i );
			const GameItemDefinition_t *pDefinition = pItem ? pItem->GetStaticData() : NULL;
			if ( !pItem || !pItem->IsValid() || !pDefinition || pDefinition->IsHidden() )
				continue;
			const uint32 unPosition = pItem->GetInventoryPosition();
			if ( IsUnacknowledged( unPosition ) || !InventoryManager()->GetBackpackPositionFromBackend( unPosition ) )
				continue;
			if ( !filters.BShouldFilterItem( pItem ) && !UTIL_FilterByItemName( m_szInventoryNameFilter, pItem ) )
				items.AddToTail( pItem );
		}
	}

	// Offline adaptation: retain the existing schema stock/alternative weapons
	// as faux IDs. These entries do not acquire an owned item ID or SO state.
	const CUtlVector< uint64 > &baseItems = HelperJS_GetLocalInventory();
	FOR_EACH_VEC( baseItems, i )
	{
		const CEconItemView *pItem = HelperJS_ResolveItemView( baseItems[ i ] );
		if ( pItem && !filters.BShouldFilterItem( pItem ) && !UTIL_FilterByItemName( m_szInventoryNameFilter, pItem ) && items.Find( pItem ) == items.InvalidIndex() )
			items.AddToTail( pItem );
	}

	const InventorySort sort = InventorySortFromName( m_szInventorySort );
	if ( items.Count() > 1 )
		std::stable_sort( items.Base(), items.Base() + items.Count(), [sort]( const CEconItemView *pLeft, const CEconItemView *pRight )
		{
			return CUiComponent_Inventory::SortFunc_Helper( &pLeft, &pRight, sort ) < 0;
		} );
	FOR_EACH_VEC( items, i )
	{
		const itemid_t nItemID = items[ i ]->GetItemID() ? items[ i ]->GetItemID() : items[ i ]->GetFauxItemIDFromDefinitionIndex();
		if ( nItemID && m_vecInventoryQuery.Find( nItemID ) == m_vecInventoryQuery.InvalidIndex() )
			m_vecInventoryQuery.AddToTail( nItemID );
	}
	// A query before schema initialization should retry when the UI asks again.
	m_bInventoryQueryInitialized = GetItemSchema()->GetItemDefinitionCount() > 0;
}

void CUiComponent_Inventory::GetInventoryCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	if ( !m_bInventoryQueryInitialized )
		RebuildInventoryQuery();
	args.GetReturnValue().Set( v8::Int32::New( pIsolate, m_vecInventoryQuery.Count() ) );
}

void CUiComponent_Inventory::GetInventoryUsagePercentage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official Legacy 105DADF0: round used capacity upward, then clamp 0..100.
	// No local inventory leaves the JS result undefined, as in the official path.
	CCSPlayerInventory *inventory = CSInventoryManager() ? CSInventoryManager()->GetLocalCSInventory() : NULL;
	if ( !inventory ) return;
	const int capacity = inventory->GetMaxItemCount();
	if ( capacity <= 0 ) return;
	const float usage = 100.0f * float( inventory->GetItemCount() ) / float( capacity );
	const int percent = usage >= 100.0f ? 100 : usage <= 0.0f ? 0 : int( ceilf( usage ) );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), percent ) );
}

void CUiComponent_Inventory::GetInventoryItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	if ( !m_bInventoryQueryInitialized )
		RebuildInventoryQuery();
	const CUtlVector< itemid_t > &inventory = m_vecInventoryQuery;
	const int nIndex = ( args.Length() >= 1 && args[ 0 ]->IsNumber() ) ? args[ 0 ]->Int32Value() : -1;
	if ( nIndex < 0 || nIndex >= inventory.Count() )
	{
		args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, "" ) );
		return;
	}

	// Official returns ids as "%llu" decimal strings (faux ids exceed 2^53).
	char szItemID[ 32 ];
	V_snprintf( szItemID, sizeof( szItemID ), "%llu", ( unsigned long long )inventory[ nIndex ] );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szItemID ) );
}

void CUiComponent_Inventory::SetInventorySortAndFilters( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 10528050: (sort, unused bool, filters, "save"/"load", name).
	// The second argument does not control persistence.
	bool bSave = false, bLoad = false;
	if ( args.Length() > 3 && args[ 3 ]->IsString() )
	{
		v8::String::Utf8Value control( args[ 3 ] );
		bSave = *control && !V_strcmp( *control, "save" );
		bLoad = *control && !V_strcmp( *control, "load" );
	}
	if ( args.Length() > 0 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value sort( args[ 0 ] );
		const char *pszSort = bLoad ? cl_inventory_saved_sort2.GetString() : ( *sort ? *sort : "" );
		if ( bSave )
			cl_inventory_saved_sort2.SetValue( pszSort );
		V_strncpy( m_szInventorySort, pszSort, sizeof( m_szInventorySort ) );
	}
	else
	{
		Warning( "ActionScript passed undefined param for sort method to SetInventorySortAndFilters!\n" );
		V_strncpy( m_szInventorySort, "none", sizeof( m_szInventorySort ) );
	}
	if ( args.Length() > 2 && args[ 2 ]->IsString() )
	{
		v8::String::Utf8Value filter( args[ 2 ] );
		const char *pszFilter = bLoad ? cl_inventory_saved_filter2.GetString() : ( *filter ? *filter : "" );
		if ( bSave )
			cl_inventory_saved_filter2.SetValue( pszFilter );
		V_strncpy( m_szInventoryFilters, pszFilter, sizeof( m_szInventoryFilters ) );
	}
	else
	{
		Warning( "ActionScript passed undefined param for filters to SetInventorySortAndFilters!\n" );
		V_strncpy( m_szInventoryFilters, "all", sizeof( m_szInventoryFilters ) );
	}
	m_szInventoryNameFilter[ 0 ] = 0;
	if ( args.Length() > 4 && args[ 4 ]->IsString() )
	{
		v8::String::Utf8Value name( args[ 4 ] );
		V_strncpy( m_szInventoryNameFilter, *name ? *name : "", sizeof( m_szInventoryNameFilter ) );
	}
	if ( bSave )
		engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
	RebuildInventoryQuery();
}

void CUiComponent_Inventory::GetSavedSortMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), cl_inventory_saved_sort2.GetString() ) );
}

void CUiComponent_Inventory::GetSavedFilterMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 105292F0 returns a string, not an integer.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), cl_inventory_saved_filter2.GetString() ) );
}

void CUiComponent_Inventory::GetSortMethodsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official hard-codes 6 (_official_api_730\impl\InventoryViewAPI_730.c).
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 6 ) );
}

void CUiComponent_Inventory::GetSortMethodByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official table off_10B586D8, dumped from build 730 client_panorama.dll.
	static const char *k_SortMethods[ 6 ] =
	{
		"inv_sort_age", "inv_sort_rarity", "inv_sort_alpha",
		"inv_sort_slot", "inv_sort_collection", "inv_sort_equipped",
	};

	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const int nIndex = ( args.Length() >= 1 && args[ 0 ]->IsNumber() ) ? args[ 0 ]->Int32Value() : -1;
	const char *szResult = ( nIndex >= 0 && nIndex < 6 ) ? k_SortMethods[ nIndex ] : "";
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ) );
}

void CUiComponent_Inventory::AcknowledgeNewItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::AcknowledgeNewItembyItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const itemid_t nItemID = HelperJS_GetItemIDArg( args, 0 );
	if ( !nItemID )
		return;
#if defined( PANORAMA_ENABLE )
	// The container animation acknowledges before opening its inspect page.
	// Keep this completed offline reward new until the pickup card's Continue
	// action: closing the capability page then runs the original new-item scan.
	if ( OfflineInventoryIsUnclaimedCrateReward( nItemID ) )
	{
		panorama::IUIPanel *pContext = panorama::UIEngine()->GetPanelForJavaScriptContext(
			*( args.GetIsolate()->GetCurrentContext() ) );
		if ( pContext && !V_stricmp( V_UnqualifiedFileName( pContext->GetLayoutFile().String() ),
			"popup_capability_decodable.xml" ) )
			return;
	}
#endif
	if ( CSInventoryManager() )
		CSInventoryManager()->AcknowledgeUnacknowledgedItem( nItemID );
	m_bInventoryQueryInitialized = false;
}

void CUiComponent_Inventory::AcknowledgeNewBaseItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetUnacknowledgeItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	int nCount = 0;
	if ( pInventory )
	{
		for ( int i = 0; i < pInventory->GetItemCount(); ++i )
		{
			CEconItemView *pItem = pInventory->GetItem( i );
			// The backend position can lag a local acknowledgement by several frames.
			if ( pItem && pItem->GetItemID() && IsUnacknowledged( pItem->GetInventoryPosition() ) &&
				!CSInventoryManager()->HasBeenAckedByClient( pItem ) )
				++nCount;
		}
	}
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nCount ) );
}

void CUiComponent_Inventory::GetUnacknowledgeItemByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( !args.Length() || !args[ 0 ]->IsNumber() )
		return;
	const int nIndex = args[ 0 ]->Int32Value();
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( !pInventory || nIndex < 0 )
		return;
	int nUnacknowledged = 0;
	for ( int i = 0; i < pInventory->GetItemCount(); ++i )
	{
		CEconItemView *pItem = pInventory->GetItem( i );
		if ( !pItem || !pItem->GetItemID() || !IsUnacknowledged( pItem->GetInventoryPosition() ) ||
			CSInventoryManager()->HasBeenAckedByClient( pItem ) )
			continue;
		if ( nUnacknowledged++ == nIndex )
		{
			char szID[ 32 ];
			V_snprintf( szID, sizeof( szID ), "%llu", pItem->GetItemID() );
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szID ) );
			return;
		}
	}
}

void CUiComponent_Inventory::IsItemInfoValid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// True when we can resolve a real item definition for this id (owned item, or a
	// definition+paint "faux" id that the schema knows about).
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) ) != NULL ) );
}

void CUiComponent_Inventory::IsItemNew( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetItemTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Location token describing which team may use the item (JS lower-cases it and looks for
	// "csgo_inventory_team_<ct|t|any>").
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef )
	{
		const bool bCT = pDef->CanBeUsedByTeam( TEAM_CT );
		const bool bT = pDef->CanBeUsedByTeam( TEAM_TERRORIST );

		if ( bCT && bT )
			szResult = "#CSGO_Inventory_Team_Any";
		else if ( bCT )
			szResult = "#CSGO_Inventory_Team_CT";
		else if ( bT )
			szResult = "#CSGO_Inventory_Team_T";
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ) );
}

void CUiComponent_Inventory::GetItemName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	char szName[ 256 ] = { 0 };
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
	{
		pItem->GetItemDisplayNameUtf8( szName, sizeof( szName ) );
		// The display name decorates custom names with quotes. The name-entry
		// popup needs the original text so reopening it never renames the quotes.
		const char *custom = pItem->GetCustomName();
		panorama::IUIPanel *context = custom && *custom ? panorama::UIEngine()->GetPanelForJavaScriptContext(
			*( args.GetIsolate()->GetCurrentContext() ) ) : NULL;
		if ( context && !V_stricmp( V_UnqualifiedFileName( context->GetLayoutFile().String() ), "popup_capability_nameable.xml" ) )
			V_strncpy( szName, custom, sizeof( szName ) );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szName ) );
}

void CUiComponent_Inventory::GetItemType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 1052A0D0: localized rarity + type.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
	if ( !pDef )
		return;
	wchar_t wszType[ 256 ] = {};
	if ( g_pVGuiLocalize )
	{
		const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinition( pItem->GetRarity() );
		const char *szRarityToken = pRarity ? ( StringHasPrefix( pDef->GetDefinitionName(), "weapon_" ) ? pRarity->GetWepLocKey() : pRarity->GetLocKey() ) : "";
		if ( pRarity && !V_strcmp( pDef->GetRawDefinition()->GetString( "item_sub_position", "" ), "customplayer" ) )
		{
			KeyValues *raw = static_cast<const IEconItemSchema *>( GetItemSchema() )->GetRawDefinition();
			KeyValues *rarities = raw ? raw->FindKey( "rarities" ) : NULL;
			KeyValues *rarity = rarities ? rarities->FindKey( pRarity->GetName() ) : NULL;
			if ( rarity ) szRarityToken = rarity->GetString( "loc_key_character", szRarityToken );
		}
		const wchar_t *pType = g_pVGuiLocalize->Find( pDef->GetItemTypeName() );
		const wchar_t *pRarityName = g_pVGuiLocalize->Find( szRarityToken );
		const wchar_t *pFormat = g_pVGuiLocalize->Find( "#RarityTypeDesc" );
		if ( pFormat )
			g_pVGuiLocalize->ConstructString( wszType, sizeof( wszType ), pFormat, 2, pRarityName ? pRarityName : L"", pType ? pType : L"" );
	}
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )wszType ) );
}

void CUiComponent_Inventory::GetItemBaseName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: localization token for the base item name ("#SFUI_WPNHUD_AK47", ...).
	// The JS side wraps the result in $.Localize().
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	const char *szBaseName = pDef ? pDef->GetItemBaseName() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szBaseName ? szBaseName : "" ) );
}

void CUiComponent_Inventory::GetItemRarityColor( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szColor = "";
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
	{
		if ( const char *szRarityColor = GetItemSchema()->GetRarityColor( ( uint8 )pItem->GetRarity() ) )
			szColor = szRarityColor;
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szColor ) );
}

void CUiComponent_Inventory::GetItemRarity( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	int nRarity = 0;
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
		nRarity = pItem->GetRarity();

	args.GetReturnValue().Set( v8::Int32::New( pIsolate, nRarity ) );
}

void CUiComponent_Inventory::GetItemGifterXuid( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10529750: absent attribute is undefined.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	static CSchemaAttributeDefHandle hGifterAccountID( "gifter account id" );
	attrib_value_t unAccountID = 0;
	if ( pItem && pItem->FindAttribute( hGifterAccountID, &unAccountID ) && unAccountID &&
		steamapicontext && steamapicontext->SteamUtils() )
	{
		const CSteamID gifter( unAccountID, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );
		char szXuid[ 32 ];
		V_snprintf( szXuid, sizeof( szXuid ), "%llu", gifter.ConvertToUint64() );
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szXuid ) );
	}
}

void CUiComponent_Inventory::GetItemPickupMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10529850, table 10B92C98.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem )
		return;
	uint32 nMethod = uint32( GetUnacknowledgedReason( pItem->GetInventoryPosition() ) ) - 1;
	if ( nMethod >= UNACK_NUM_METHODS )
		nMethod = 0;
	const char *szMethod = g_pszItemPickupMethodStringsUnloc[ nMethod ];
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szMethod ? szMethod : "" ) );
}

void CUiComponent_Inventory::GetItemStickerSlotCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105298D0.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem && pItem->GetStaticData() )
		args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), pItem->GetNumSupportedStickerSlots() ) );
}

void CUiComponent_Inventory::GetItemStickerImageBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10529960; this is a physical slot.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem && args.Length() > 1 )
	{
		const CStickerKit *pSticker = HelperJS_GetStickerBySlot( pItem, args[ 1 ]->Int32Value() );
		if ( pSticker )
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pSticker->GetInventoryImage() ) );
	}
}

void CUiComponent_Inventory::GetItemStickerCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10529A20; count nonempty supported slots.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem || !pItem->GetStaticData() )
		return;
	int nCount = 0;
	const int nSlots = MIN( pItem->GetNumSupportedStickerSlots(), g_nNumStickerAttrs );
	for ( int nSlot = 0; nSlot < nSlots; ++nSlot )
	{
		if ( pItem->GetStickerAttributeBySlotIndexInt( nSlot, k_EStickerAttribute_ID, 0 ) )
			++nCount;
	}
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nCount ) );
}

void CUiComponent_Inventory::GetItemStickerNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10529AC0; dense index, unlocalized token.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem && args.Length() > 1 )
	{
		const CStickerKit *pSticker = HelperJS_GetStickerByIndex( pItem, args[ 1 ]->Int32Value() );
		if ( pSticker )
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pSticker->sItemName.String() ) );
	}
}

void CUiComponent_Inventory::GetItemStickerImageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10529BB0; empty slots do not consume an index.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem && args.Length() > 1 )
	{
		const CStickerKit *pSticker = HelperJS_GetStickerByIndex( pItem, args[ 1 ]->Int32Value() );
		if ( pSticker )
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pSticker->GetInventoryImage() ) );
	}
}

void CUiComponent_Inventory::PreviewStickerInModelPanel( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x10529F00 previews through the active model panel.
	ResetStickerSelection();
	int slot = -1;
	if ( !HelperJS_GetStickerSlotArg( args, 1, slot ) ) return;
	itemid_t toolID = 0;
	if ( !HelperJS_GetTransactionItemID( args, 0, toolID ) ) return;
	CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
	const CEconItemView *tool = inventory ? inventory->GetInventoryItemByItemID( toolID ) : NULL;
	const CEconItemView *subject = HelperJS_ActiveStickerPreviewItem( slot );
	if ( !tool || !tool->IsStickerTool() || !subject
		|| subject->GetStickerAttributeBySlotIndexInt( slot, k_EStickerAttribute_ID, 0 ) ) return;
	const uint32 kitID = tool->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 );
	if ( !kitID || kitID > 65535 || !GetItemSchema()->GetStickerKitDefinition( kitID ) ) return;
	const itemid_t subjectID = HelperJS_StickerPreviewItemID( subject );
	if ( !subjectID || subjectID == toolID ) return;
	CUI_ItemPreviewPanel *panel = CUI_ItemPreviewPanel::GetActivePreviewPanel();
	panel->ApplySticker( slot, kitID );
	m_StickerPreviewTool = toolID;
	m_StickerPreviewSubject = subjectID;
	m_StickerPreviewSlot = slot;
	m_pStickerPreviewPanel = panel;
}

void CUiComponent_Inventory::IsItemStickerAtExtremeWear( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10529DD0; use the kit's own wear limits.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem || args.Length() < 2 || !CSInventoryManager()->GetLocalCSInventory() )
		return;
	const int nSlot = args[ 1 ]->Int32Value();
	if ( nSlot < 0 || nSlot >= pItem->GetNumSupportedStickerSlots() )
		return;
	int validatedSlot = -1;
	if ( !HelperJS_GetStickerSlotArg( args, 1, validatedSlot ) || validatedSlot != nSlot ) return;
	const CStickerKit *pSticker = HelperJS_GetStickerBySlot( pItem, nSlot );
	if ( !pSticker )
		return;
	const float flWear = pItem->GetStickerAttributeBySlotIndexFloat( nSlot, k_EStickerAttribute_Wear, 0.0f );
	float flWearLimit = pSticker->flWearMax;
	flWearLimit = OfflineInventoryStickerWearLimit( flWearLimit );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), MAX( pSticker->flWearMin, flWear ) >= flWearLimit ) );
}

void CUiComponent_Inventory::WearItemSticker( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x10529CA0 does not depend on the active preview panel.
	int slot = -1;
	itemid_t itemID = 0;
	if ( !HelperJS_GetTransactionItemID( args, 0, itemID ) ) return;
	const CEconItemView *item = HelperJS_ResolveItemView( itemID );
	if ( HelperJS_GetStickerSlotArg( args, 1, slot ) && item && slot < item->GetNumSupportedStickerSlots()
		&& HelperJS_GetStickerBySlot( item, slot ) && OfflineInventoryWearSticker( itemID, slot ) )
		args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), true ) );
}

void CUiComponent_Inventory::HighlightStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int slot = -1;
	if ( HelperJS_GetStickerSlotArg( args, 0, slot ) && HelperJS_ActiveStickerPreviewItem( slot ) )
		g_HighlightedSticker = slot;
}

void CUiComponent_Inventory::PeelEffectStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int slot = -1;
	if ( HelperJS_GetStickerSlotArg( args, 0, slot ) && HelperJS_ActiveStickerPreviewItem( slot ) )
		g_PeelSticker = slot;
}

void CUiComponent_Inventory::IsItemUnusual( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10529FE0.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem )
		args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), pItem->GetQuality() == AE_UNUSUAL ) );
}

void CUiComponent_Inventory::IsItemDefault( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 1052A050: reference views have no owned ID.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem )
		args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), pItem->GetItemID() == 0 ) );
}

void CUiComponent_Inventory::GetItemDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 1052A260 / formatter 10530AA0.
	uint32 unMask = ~uint32( kDescLineFlag_Scorecard );
	if ( args.Length() > 1 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value filter( args[ 1 ] );
		const char *pszFilter = *filter ? *filter : "";
		unMask = V_strstr( pszFilter, "default" ) ? ~uint32( kDescLineFlag_Scorecard ) : 0;
		if ( V_strstr( pszFilter, "-lootlist" ) ) unMask &= ~uint32( kDescLineFlag_LootList );
		else if ( V_strstr( pszFilter, "lootlist" ) ) unMask |= kDescLineFlag_LootList;
		if ( V_strstr( pszFilter, "-detailedinfo" ) ) unMask &= ~uint32( kDescLineFlag_DetailedInfo );
		else if ( V_strstr( pszFilter, "detailedinfo" ) ) unMask |= kDescLineFlag_DetailedInfo;
		if ( V_strstr( pszFilter, "scorecard" ) ) unMask |= kDescLineFlag_Scorecard;
	}
	if ( !unMask )
		return;
	locchar_t wszDescription[ 4096 ] = {};
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
		FormatEconItemDescriptionHTML( *pItem->GetDescription(), wszDescription, ARRAYSIZE( wszDescription ), unMask );
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )wszDescription ) );
}

void CUiComponent_Inventory::GetItemAttributeValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const itemid_t nItemID = HelperJS_GetItemIDArg( args, 0 );
	const CEconItemView *pItem = HelperJS_ResolveItemView( nItemID );
	// The official contract API returns the schema definition string "62".
	// It is a stock recipe, not an owned inventory object.
	if ( !pItem && nItemID == 62 && InventoryManager() )
		pItem = InventoryManager()->GetReferenceEconItem( 62, 0, 0 );
	if ( pItem && args.Length() >= 2 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szAttribute( args[ 1 ] );
		if ( *szAttribute && **szAttribute )
		{
			const CEconItemAttributeDefinition *pAttrDef = GetItemSchema()->GetAttributeDefinitionByName( *szAttribute );
			if ( pAttrDef && pAttrDef->IsStoredAsInteger() )
			{
				attrib_value_t unValue = 0;
				if ( pItem->FindAttribute( pAttrDef, &unValue ) )
				{
					args.GetReturnValue().Set( v8::Number::New( pIsolate, unValue ) );
					return;
				}
			}
			else if ( pAttrDef )
			{
				// Official 0x1052A9F0 -> 0x10544E90 uses the legacy
				// CAttributeIterator_GetTypedAttributeValue<uint32,float>.
				float flValue = 0.0f;
				if ( FindAttribute_UnsafeBitwiseCast< attrib_value_t >( pItem, pAttrDef, &flValue ) )
				{
					args.GetReturnValue().Set( v8::Number::New( pIsolate, flValue ) );
					return;
				}
			}
		}
	}

	// Items that don't carry the attribute must read as "undefined" - JS checks results such
	// as 'season access' against undefined before using them.
	args.GetReturnValue().SetUndefined();
}

void CUiComponent_Inventory::SetItemAttributeValueAsync( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemSessionPropertyValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 2 || !args[ 1 ]->IsString() )
		return;
	const itemid_t nItemID = HelperJS_GetItemIDArg( args, 0 );
	v8::String::Utf8Value name( args[ 1 ] );
	FOR_EACH_VEC( m_SessionProperties, i )
	{
		const SessionProperty &property = m_SessionProperties[ i ];
		if ( property.itemID == nItemID && *name && !V_strcmp( property.name.Get(), *name ) )
		{
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), property.value.Get() ) );
			return;
		}
	}
}

void CUiComponent_Inventory::SetItemSessionPropertyValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// The shipped reveal/acknowledgement panels mark reward IDs as recent;
	// itemtile.js reads the same property. It is session state, not save data.
	if ( args.Length() < 3 || !args[ 1 ]->IsString() || !args[ 2 ]->IsString() )
		return;
	const itemid_t nItemID = HelperJS_GetItemIDArg( args, 0 );
	v8::String::Utf8Value name( args[ 1 ] ), value( args[ 2 ] );
	SetItemSessionProperty( nItemID, *name, *value );
}

void CUiComponent_Inventory::SetItemSessionProperty( itemid_t itemID, const char *name, const char *value )
{
	if ( !itemID || !name || !*name || !value )
		return;
	FOR_EACH_VEC( m_SessionProperties, i )
	{
		SessionProperty &property = m_SessionProperties[ i ];
		if ( property.itemID == itemID && !V_strcmp( property.name.Get(), name ) )
		{
			property.value = value;
			return;
		}
	}
	SessionProperty property;
	property.itemID = itemID;
	property.name = name;
	property.value = value;
	m_SessionProperties.AddToTail( property );
}

void CUiComponent_Inventory::ItemHasScorecardValues( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetScorecardAttributes( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemInventoryImage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: inventory image name from the econ item view (the item panel later
	// falls back to the locally rendered cached icon when the static file is missing).
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const char *szImage = pItem ? pItem->GetInventoryImage() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szImage ? szImage : "" ) );
}

void CUiComponent_Inventory::GetItemDefinitionIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: definition index behind the (possibly faux) item id.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	args.GetReturnValue().Set( v8::Int32::New( pIsolate, pDef ? ( int )pDef->GetDefinitionIndex() : 0 ) );
}

void CUiComponent_Inventory::GetWeaponTypeString( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official Legacy 105D31D0: one string item ID; unresolved items leave
	// the JS result undefined, while a definition without a weapon type is "".
	if ( args.Length() < 1 || !args[0]->IsString() )
		return;
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const GameItemDefinition_t *pDefinition = pItem ? pItem->GetStaticData() : NULL;
	if ( !pDefinition )
		return;
	const char *pszType = pDefinition->GetWeaponTypeString();
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszType ? pszType : "" ) );
}

void CUiComponent_Inventory::IsFauxItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official Legacy 105D2D90 checks the encoded ID range directly; it
	// does not require that the definition or an owned item exists.
	const bool bFaux = args.Length() >= 1 && args[0]->IsString()
		&& CombinedItemIdIsDefIndexAndPaint( HelperJS_GetItemIDArg( args, 0 ) );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bFaux ) );
}

void CUiComponent_Inventory::DoesItemMatchDefinitionByName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	bool bMatch = false;
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef && args.Length() >= 2 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szName( args[ 1 ] );
		if ( *szName && **szName )
		{
			const char *szItemClass = pDef->GetItemClass();
			bMatch = ( pDef->GetDefinitionName() && !V_stricmp( pDef->GetDefinitionName(), *szName ) ) ||
					 ( szItemClass && !V_stricmp( szItemClass, *szName ) );
		}
	}

	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, bMatch ) );
}

void CUiComponent_Inventory::GetFauxItemIDFromDefAndPaintIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const uint16 nDefIndex = ( args.Length() >= 1 && args[ 0 ]->IsNumber() ) ? ( uint16 )args[ 0 ]->Int32Value() : 0;
	const uint16 nPaintIndex = ( args.Length() >= 2 && args[ 1 ]->IsNumber() ) ? ( uint16 )args[ 1 ]->Int32Value() : 0;

	const uint64 nItemID = CombinedItemIdMakeFromDefIndexAndPaint( nDefIndex, nPaintIndex );

	// Hand ids back as decimal strings - combined ids have the top nibble set (0xF0...) and
	// would lose precision if they travelled as JS numbers.
	char szItemID[ 32 ];
	V_snprintf( szItemID, sizeof( szItemID ), "%llu", ( unsigned long long )nItemID );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szItemID ) );
}

void CUiComponent_Inventory::GetSlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] "slot" is the item's item_slot, i.e. the weapon class name the loadout code
	// expects ("rifle", "secondary", ...). See ItemInfo.GetSlot() and the
	// "ShowLoadoutForItem" dispatch in item_context_entries.js.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szSlot = "";
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSlot = pKV->GetString( "item_slot", "" );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szSlot ? szSlot : "" ) );
}

void CUiComponent_Inventory::GetSlotSubPosition( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] The sub position ("rifle1", "flair0", "musickit", ...) is what identifies the
	// loadout slot an item belongs to. ItemInfo.GetSlotSubPosition() feeds the "equip" entries
	// of the item context menu and the loadout API, so returning an empty string here hides the
	// whole equip feature.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szSubPosition = "";
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSubPosition = pKV->GetString( "item_sub_position", "" );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szSubPosition ? szSubPosition : "" ) );
}

void CUiComponent_Inventory::GetSet( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: the inspect popup renders the item's collection as
	//     $.Localize( '#CSGO_' + InventoryAPI.GetSet( itemid ) )
	// so return the schema item-set *name* (e.g. "set_community_3"). The placeholder used to
	// return the integer 0, which made the popup display the literal token "CSGO_0".
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szSetName = "";
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
	CEconItemSchema *pSchema = GetItemSchema();

	if ( pDef && pSchema )
	{
		const int nPaintKit = pItem->GetCustomPaintKitIndex();
		const CUtlVector< int > &vecSets = pDef->GetItemSets();

		for ( int i = 0; i < vecSets.Count() && !szSetName[ 0 ]; ++i )
		{
			const CEconItemSetDefinition *pSet = pSchema->GetItemSetByIndex( vecSets[ i ] );
			if ( !pSet )
				continue;

			// Stock (unpainted) items just take the definition's first set.
			if ( nPaintKit == 0 )
			{
				szSetName = pSet->GetName() ? pSet->GetName() : "";
				break;
			}

			// Painted items: use the set that lists this exact definition + paint kit pair.
			for ( int j = 0; j < pSet->GetItemCount(); ++j )
			{
				if ( pSet->GetItemDef( j ) == ( int )pDef->GetDefinitionIndex() && pSet->GetItemPaintKit( j ) == nPaintKit )
				{
					szSetName = pSet->GetName() ? pSet->GetName() : "";
					break;
				}
			}
		}
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szSetName ) );
}

void CUiComponent_Inventory::GetSetCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052C530.
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), GetItemSchema()->GetItemSetCount() ) );
}

void CUiComponent_Inventory::GetSetItemCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052C560.
	const int nSet = args.Length() > 0 ? args[ 0 ]->Int32Value() : -1;
	const CEconItemSetDefinition *pSet = GetItemSchema()->GetItemSetByIndex( nSet );
	if ( pSet )
		args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), pSet->GetItemCount() ) );
}

void CUiComponent_Inventory::GetSetItemNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052C5C0. This is the localized
	// base item name, not the painted item's display name or its localization token.
	const int nSet = args.Length() > 0 ? args[ 0 ]->Int32Value() : -1;
	const int nItem = args.Length() > 1 ? args[ 1 ]->Int32Value() : -1;
	const CEconItemSetDefinition *pSet = GetItemSchema()->GetItemSetByIndex( nSet );
	if ( !pSet || nItem < 0 || nItem >= pSet->GetItemCount() )
		return;
	const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( pSet->GetItemDef( nItem ) );
	const char *szName = pDef ? pDef->GetItemBaseName() : NULL;
	if ( szName && *szName && g_pVGuiLocalize )
	{
		const wchar_t *wszName = g_pVGuiLocalize->Find( szName );
		args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )( wszName ? wszName : L"" ) ) );
	}
}

void CUiComponent_Inventory::GetSetNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052C6A0.
	const int nSet = args.Length() > 0 ? args[ 0 ]->Int32Value() : -1;
	const CEconItemSetDefinition *pSet = GetItemSchema()->GetItemSetByIndex( nSet );
	if ( pSet )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pSet->GetName() ) );
}

void CUiComponent_Inventory::GetWear( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: returns the exterior wear *category* (index into
	// #SFUI_InvTooltip_Wear_Amount_<n>), or -1 when the item has no exterior. The placeholder
	// always returned 0, so every tooltip claimed "Factory New".
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	int nWear = -1;
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
	{
		if ( pItem->GetCustomPaintKitIndex() != 0 )
		{
			// Owned items carry their actual wear; reference items without that
			// attribute fall back to the paint kit's default.
			const CPaintKit *pPaintKit = pItem->GetCustomPaintKit();
			const float flWearDefault = pPaintKit ? pPaintKit->flWearDefault : 0.0f;
			const float flWear = pItem->GetCustomPaintKitWear( flWearDefault );
			if ( flWear >= 0.0f )
				nWear = EconWear_ToIntCategory( flWear );
		}
	}

	args.GetReturnValue().Set( v8::Int32::New( pIsolate, nWear ) );
}

void CUiComponent_Inventory::GetItemCertificateInfo( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052C820. The stock inspect
	// script expects alternating localized label/value lines, ending in '\n'.
	if ( args.Length() < 1 || !args[ 0 ]->IsString() )
		return;
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem )
		return;

	wchar_t wszInfo[ 4096 ] = {};
	auto AppendLine = [&]( const wchar_t *pText ) {
		V_wcsncat( wszInfo, pText ? pText : L"", sizeof( wszInfo ) );
		V_wcsncat( wszInfo, L"\n", sizeof( wszInfo ) );
	};
	auto Localized = []( const char *pToken ) -> const wchar_t * {
		return g_pVGuiLocalize ? g_pVGuiLocalize->Find( pToken ) : NULL;
	};

	const CPaintKit *pPaint = pItem->GetCustomPaintKit();
	const CEconItemDefinition *pDefinition = pItem->GetStaticData();
	if ( pPaint && pPaint->nID && pDefinition )
	{
		const char *pSlot = pDefinition->GetRawDefinition()->GetString( "item_slot" );
		const bool bWeapon = !V_strcmp( pSlot, "melee" ) || !V_strcmp( pSlot, "secondary" ) ||
			!V_strcmp( pSlot, "smg" ) || !V_strcmp( pSlot, "rifle" ) || !V_strcmp( pSlot, "heavy" );
		const bool bClothing = !V_strcmp( pSlot, "clothing" );
		if ( bWeapon || bClothing )
		{
			AppendLine( Localized( "#SFUI_ItemInfo_FinishStyle" ) );
			const wchar_t *pStyle = bWeapon ? Localized( CFmtStr( "#SFUI_ItemInfo_FinishStyle_%d", pPaint->nStyle ) ) :
				Localized( pPaint->sDescriptionTag.String() );
			AppendLine( pStyle ? pStyle : Localized( "#SFUI_ItemInfo_FinishStyle_Unknown" ) );

			wchar_t wszValue[ 128 ];
			AppendLine( Localized( "#SFUI_ItemInfo_FinishCatalog" ) );
			V_swprintf_safe( wszValue, L"%d", pItem->GetCustomPaintKitIndex() );
			AppendLine( wszValue );
			AppendLine( Localized( "#SFUI_ItemInfo_PatternTemplate" ) );
			V_swprintf_safe( wszValue, L"%d", pItem->GetCustomPaintKitSeed() );
			AppendLine( wszValue );
			AppendLine( Localized( "#SFUI_ItemInfo_WearAmount" ) );
			const float flWear = pItem->GetCustomPaintKitWear();
			if ( flWear == 0.0f )
				AppendLine( Localized( "#SFUI_ItemInfo_WearAmount_None" ) );
			else if ( flWear == 1.0f )
				AppendLine( Localized( "#SFUI_ItemInfo_WearAmount_Full" ) );
			else
			{
				// Preserve the official extra precision near zero/one, including
				// positive subnormals that nine decimal places would print as zero.
				const float flDistance = MIN( flWear, 1.0f - flWear );
				const int nPrecision = flDistance < 1.0e-28f ? 47 : flDistance < 1.0e-18f ? 35 :
					flDistance < 1.0e-12f ? 21 : flDistance < 1.0e-5f ? 15 : 9;
				V_swprintf_safe( wszValue, L"%0.*f", nPrecision, flWear );
				AppendLine( wszValue );
			}
		}
	}
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )wszInfo ) );
}

void CUiComponent_Inventory::GetActiveTournamentCoinItemId( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetActiveSeasonCoinItemId( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetActiveSeasonPassItemId( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetFlairItemId( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetFlairItemImage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetFlairItemName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetAssociatedItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official client 0x1052D530 returns the definition's associated items.
	// Returning zero here makes the original popup treat locked cases as keyless.
	if ( !args.Length() || !args[ 0 ]->IsString() ) return;
	const GameItemDefinition_t *pDefinition = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDefinition )
		args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), pDefinition->GetAssociatedItemsDefIndexes().Count() ) );
}

void CUiComponent_Inventory::GetAssociatedItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official client 0x1052D590 exposes a reference ID, not an owned key ID.
	if ( args.Length() < 2 || !args[ 0 ]->IsString() || !args[ 1 ]->IsNumber() ) return;
	const GameItemDefinition_t *pDefinition = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pDefinition ) return;
	const CUtlVector<item_definition_index_t> &items = pDefinition->GetAssociatedItemsDefIndexes();
	const double flIndex = args[ 1 ]->NumberValue();
	if ( !( flIndex >= 0 && flIndex < items.Count() ) ) return;
	const uint64 unItemID = CombinedItemIdMakeFromDefIndexAndPaint( items[ int( flIndex ) ], 0 );
	char szID[ 32 ]; V_snprintf( szID, sizeof( szID ), "%llu", unItemID );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szID ) );
}

void CUiComponent_Inventory::IsMarketable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Approximation until the market/GC side exists: only genuinely owned items (real item
	// ids, not def+paint "faux" ids) are sellable. InventoryAPI.SellItem() itself still has
	// no backend.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, pItem && pItem->GetItemID() != 0 ) );
}

void CUiComponent_Inventory::IsPotentiallyMarketable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Legacy 1.38.8.1 client.dll (x86), 0x105D4900.
	if ( !args.Length() || !args[0]->IsString() )
		return;
	if ( const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) )
		args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), pItem->IsPotentiallyMarketable() ) );
}

void CUiComponent_Inventory::IsDeletable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), OfflineInventoryCanDelete(HelperJS_GetSwapItemIDArg(args,0)) ) );
}

void CUiComponent_Inventory::CanTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052D9D0 -> 0x1052D890.
	int nRemaining = -1;
	const bool bReady = HelperJS_TradeUpStatus( HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ), nRemaining );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bReady ) );
}

void CUiComponent_Inventory::GetNumItemsNeededToTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052DA40 returns the helper's remaining count.
	int nRemaining = -1;
	HelperJS_TradeUpStatus( HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ), nRemaining );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nRemaining ) );
}

void CUiComponent_Inventory::IsTool( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	// itemtile.js uses this to order (key, crate). Supply crates also have an
	// EconTool definition, but they must remain the subject of that action.
	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, pDef && pDef->IsToolAndNotACrate() ) );
}

void CUiComponent_Inventory::GetToolType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x1052F070. Supply crates are excluded.
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef && pDef->IsToolAndNotACrate() )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pDef->GetEconTool()->GetTypeName() ) );
}

void CUiComponent_Inventory::UseTool( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052F0F0 takes (tool ID, subject ID) as strings
	// and delegates to the tool implementation.
	if ( args.Length() < 2 || !args[ 0 ]->IsString() || !args[ 1 ]->IsString() )
		return;
	itemid_t nToolID = 0, nCrateID = 0;
	if ( !HelperJS_GetTransactionItemID( args, 0, nToolID, true ) ) return;
	// Swap tools and sealed graffiti use the stock popup's empty subject string.
	// Every nonempty ID still passes the same strict parser as crate/sticker actions.
	if ( args[1].As< v8::String >()->Length() != 0
		&& !HelperJS_GetTransactionItemID( args, 1, nCrateID, true ) ) return;
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const CEconItemView *pTool = pInventory ? pInventory->GetInventoryItemByItemID( nToolID ) : NULL;
	if ( pTool && pTool->GetItemIndex() == 1324 )
	{
		// Official 0x1063B420 consumes the pair explicitly selected by 0x1052F500.
		const itemid_t first = m_StatTrakSwapItems[ 0 ], second = m_StatTrakSwapItems[ 1 ];
		m_StatTrakSwapItems[ 0 ] = m_StatTrakSwapItems[ 1 ] = 0;
		if ( first && second && args[ 1 ].As< v8::String >()->Length() == 0 )
			OfflineInventorySwapStatTrak( nToolID, first, second );
		return;
	}
	if ( pTool && pTool->GetItemIndex() == 1200 )
	{
		// Official 0x1066C5A0 uses the name previously accepted by 0x1052F700.
		// Consume the selection before submitting: completion is asynchronous.
		const CUtlString name = m_NameToolString;
		m_NameToolString = "";
		if ( name.Length() ) OfflineInventoryNameItem( nToolID, nCrateID, name.Get() );
		return;
	}
	if ( pTool && pTool->GetItemIndex() == 1348 && !nCrateID )
	{
		OfflineInventoryUnsealSpray( nToolID );
		return;
	}
	if ( pTool && pTool->IsStickerTool() )
	{
		const int slot = m_StickerPreviewSlot;
		const bool confirmed = m_bStickerSlotConfirmed && m_StickerPreviewTool == nToolID
			&& StickerSelectionMatches( nCrateID, slot );
		// The authorization belongs to one previewed tool/target/slot and one
		// confirmation. The adapter handles ownership and asynchronous completion.
		ResetStickerSelection();
		if ( confirmed ) OfflineInventoryApplySticker( nToolID, nCrateID, slot );
		return;
	}
	const CEconItemView *pCrate = pInventory ? pInventory->GetInventoryItemByItemID( nCrateID ) : NULL;
	const GameItemDefinition_t *pDefinition = pCrate ? pCrate->GetStaticData() : NULL;
	if ( pDefinition && ( pDefinition->GetCapabilities() & ITEM_CAP_DECODABLE ) )
		OfflineInventoryOpenCrate( nToolID, nCrateID );
}

void CUiComponent_Inventory::SetStatTrakSwapToolItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052F500 validates and remembers the confirmed pair.
	m_StatTrakSwapItems[ 0 ] = m_StatTrakSwapItems[ 1 ] = 0;
	CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
	const itemid_t firstID = HelperJS_GetSwapItemIDArg( args, 0 ), secondID = HelperJS_GetSwapItemIDArg( args, 1 );
	const CEconItemView *first = inventory ? inventory->GetInventoryItemByItemID( firstID ) : NULL;
	const CEconItemView *second = inventory ? inventory->GetInventoryItemByItemID( secondID ) : NULL;
	const bool compatible = first && second && Helper_FilterCanSwapStatTrak( first->GetSOCData(), second->GetSOCData() );
	if ( compatible )
	{
		m_StatTrakSwapItems[ 0 ] = firstID;
		m_StatTrakSwapItems[ 1 ] = secondID;
	}
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), compatible ) );
}

void CUiComponent_Inventory::SetStickerToolSlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052F5C0 confirms the subject and selected free slot.
	int slot = -1;
	itemid_t subject = 0;
	m_bStickerSlotConfirmed = HelperJS_GetStickerSlotArg( args, 1, slot )
		&& HelperJS_GetTransactionItemID( args, 0, subject ) && StickerSelectionMatches( subject, slot );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), m_bStickerSlotConfirmed ) );
}

void CUiComponent_Inventory::SetNameToolString( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052F700 / 0x105309B0 return a validity boolean.
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
	m_NameToolString = "";
	if ( !args.Length() || !args[ 0 ]->IsString() ) return;
	const int units = args[ 0 ].As< v8::String >()->Length();
	if ( units < 1 || units > 20 ) return;
	v8::String::Utf8Value name( args[ 0 ] );
	// Pass the actual byte length so embedded NUL cannot validate a prefix.
	if ( !*name || !OfflineInventoryNameValid( *name, size_t( name.length() ) ) ) return;
	m_NameToolString = *name;
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), true ) );
}

void CUiComponent_Inventory::ClearCustomName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1052F790 sends the removal for this item without a name tag.
	const itemid_t itemID = HelperJS_GetSwapItemIDArg( args, 0 );
	if ( itemID ) OfflineInventoryClearName( itemID );
}

void CUiComponent_Inventory::HasCustomName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052F7F0 checks the resolved item's custom UTF-8 name.
	const CEconItemView *item = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const char *name = item ? item->GetCustomName() : NULL;
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), name && *name ) );
}

void CUiComponent_Inventory::IsEquipped( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	bool bEquipped = false;
	const uint64 nItemID = HelperJS_GetItemIDArg( args, 0 );

	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory && nItemID )
	{
		int arrTeams[ 2 ];
		int nTeams = 0;

		if ( args.Length() >= 2 && args[ 1 ]->IsString() )
		{
			v8::String::Utf8Value szTeam( args[ 1 ] );
			if ( *szTeam && !V_stricmp( *szTeam, "ct" ) )
				arrTeams[ nTeams++ ] = TEAM_CT;
			else if ( *szTeam && !V_stricmp( *szTeam, "t" ) )
				arrTeams[ nTeams++ ] = TEAM_TERRORIST;
			else if ( *szTeam && !V_stricmp( *szTeam, "noteam" ) )
				arrTeams[ nTeams++ ] = TEAM_UNASSIGNED;
		}

		if ( !nTeams )
		{
			// Preserve the existing fallback for omitted or unrecognised teams.
			arrTeams[ nTeams++ ] = TEAM_CT;
			arrTeams[ nTeams++ ] = TEAM_TERRORIST;
		}

		for ( int i = 0; i < nTeams && !bEquipped; ++i )
		{
			for ( int nSlot = 0; nSlot < LOADOUT_POSITION_COUNT; ++nSlot )
			{
				const CEconItemView *pLoadoutItem = pInventory->GetItemInLoadout( arrTeams[ i ], nSlot );
				if ( !pLoadoutItem || !pLoadoutItem->IsValid() )
					continue;

				if ( pLoadoutItem->GetItemID() == nItemID )
				{
					bEquipped = true;
					break;
				}

				// Base loadout items (e.g. the stock pistol) have no item id; they are
				// addressed by their definition+paint "faux" id.
				if ( pLoadoutItem->GetItemID() == 0 &&
					 CombinedItemIdMakeFromDefIndexAndPaint( pLoadoutItem->GetItemIndex(), pLoadoutItem->GetCustomPaintKitIndex() ) == nItemID )
				{
					bEquipped = true;
					break;
				}
			}
		}
	}

	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, bEquipped ) );
}

void CUiComponent_Inventory::GetItemCapabilitiesCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	uint32 unCapabilities = HelperJS_GetVisibleCapabilities( pItem );
	int nCount = 0;
	while ( unCapabilities )
	{
		nCount += unCapabilities & 1u;
		unCapabilities >>= 1;
	}
	if ( nCount && pItem->GetStaticData()->IsToolAndNotACrate() )
		nCount = 1;
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nCount ) );
}

void CUiComponent_Inventory::GetItemCapabilityByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 2 || !args[ 1 ]->IsNumber() )
		return;
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const uint32 unCapabilities = HelperJS_GetVisibleCapabilities( pItem );
	const int nIndex = args[ 1 ]->Int32Value();
	int nVisibleIndex = 0;
	for ( int i = 0; i < NUM_ITEM_CAPS; ++i )
	{
		if ( ( unCapabilities & ( 1u << i ) ) && nVisibleIndex++ == nIndex )
		{
			args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), g_Capabilities[ i ] ) );
			return;
		}
	}
}

void CUiComponent_Inventory::GetItemCapabilityDisabledMessageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1052B550 returns an empty string for an unrestricted action.
	// Crate decoding is an out-of-game local transaction, independent of a server.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetChosenActionItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 2 || !args[ 1 ]->IsString() )
		return;
	v8::String::Utf8Value capability( args[ 1 ] );
	CUtlVector< itemid_t > items;
	HelperJS_GetChosenActionItems( HelperJS_GetItemIDArg( args, 0 ), *capability, items );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), items.Count() ) );
}

void CUiComponent_Inventory::GetChosenActionItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 3 || !args[ 1 ]->IsString() || !args[ 2 ]->IsNumber() )
		return;
	v8::String::Utf8Value capability( args[ 1 ] );
	CUtlVector< itemid_t > items;
	HelperJS_GetChosenActionItems( HelperJS_GetItemIDArg( args, 0 ), *capability, items );
	const int nIndex = args[ 2 ]->Int32Value();
	if ( !items.IsValidIndex( nIndex ) )
		return;
	char szID[ 32 ];
	V_snprintf( szID, sizeof( szID ), "%llu", items[ nIndex ] );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szID ) );
}

void CUiComponent_Inventory::DeleteItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Destructive actions use the same strict real-ID parser as the swap tool.
	const itemid_t id=HelperJS_GetSwapItemIDArg(args,0);
	if ( id && CSInventoryManager() ) CSInventoryManager()->DeleteItem(id);
}

void CUiComponent_Inventory::SellItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetLootListItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x1052FB90 leaves the result undefined for an invalid/consumed
	// item. Zero is reserved for a valid item with no public loot entries.
	if ( args.Length() < 1 || !args[ 0 ]->IsString() )
		return;
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	static CSchemaAttributeDefHandle hSeries( "set supply crate series" );
	if ( !pItem || !hSeries )
		return;
	CUtlVector< item_list_entry_t > items;
	HelperJS_GetLootListItems( pItem, items );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), items.Count() ) );
}

void CUiComponent_Inventory::GetLootListAllEntriesAreAdditionalDrops( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Legacy 1.38.8.1 client.dll (x86), 0x105D7660 and 0x105D7490.
	const CEconLootListDefinition *pList = NULL;
	if ( args.Length() && args[0]->IsString() )
	{
		v8::String::Utf8Value szValue( args[0] );
		const char *pszValue = *szValue;
		if ( pszValue && !V_strnicmp( pszValue, "lootlist:", 9 ) )
			pList = GetItemSchema()->GetLootListByName( pszValue + 9 );
		else
			pList = HelperJS_GetItemLootList( HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) ) );
	}
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), pList && pList->AllEntriesAreAdditionalDrops() ) );
}

void CUiComponent_Inventory::GetLootListItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	if ( args.Length() < 2 || !args[ 1 ]->IsNumber() )
		return;
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	CUtlVector< item_list_entry_t > items;
	HelperJS_GetLootListItems( pItem, items );
	const int nIndex = args[ 1 ]->Int32Value();
	if ( !items.IsValidIndex( nIndex ) )
		return;
	const item_list_entry_t &entry = items[ nIndex ];
	const uint32 nKit = entry.m_nPaintKit ? entry.m_nPaintKit : entry.m_nStickerKit ? entry.m_nStickerKit : entry.m_nMusicKit;
	const uint8 nQuality = HelperJS_LootListIsStatTrak( pItem, HelperJS_GetItemLootList( pItem ) ) ? AE_STRANGE : 0;
	const itemid_t nID = CombinedItemIdMakeFromDefIndexAndPaint( (uint16)entry.m_nItemDef, (uint16)nKit, nQuality );
	char szID[ 32 ];
	V_snprintf( szID, sizeof( szID ), "%llu", nID );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szID ) );
}

void CUiComponent_Inventory::GetLootListUnusualItemImage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x1052FF60 reads the crate's image_unusual_item.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const char *pszImage = pItem && pItem->GetStaticData() ?
		pItem->GetStaticData()->GetRawDefinition()->GetString( "image_unusual_item", "" ) : "";
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszImage ) );
}

void CUiComponent_Inventory::GetLootListUnusualItemName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build 730: 0x10530050 reads loot_list_rare_item_name.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	const char *pszName = pItem && pItem->GetStaticData() ?
		pItem->GetStaticData()->GetRawDefinition()->GetString( "loot_list_rare_item_name", "" ) : "";
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszName ) );
}

void CUiComponent_Inventory::IsInventoryImageCachable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::LaunchWeaponPreviewPanel( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemSelectSound( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105301A0; this API decodes a definition ID.
	const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( ( item_definition_index_t )HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef && pDef->GetRawDefinition() )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pDef->GetRawDefinition()->GetString( "mouse_pressed_sound", "" ) ) );
}

void CUiComponent_Inventory::GetItemMoveSound( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530260.
	const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( ( item_definition_index_t )HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef && pDef->GetRawDefinition() )
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pDef->GetRawDefinition()->GetString( "drop_sound", "" ) ) );
}

void CUiComponent_Inventory::ClearCraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530D60.
	m_vecCraftIngredients.RemoveAll();
	panorama::DispatchEvent( PanoramaComponent_Inventory_CraftIngredientRemoved(), NULL );
}

void CUiComponent_Inventory::AddCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530D80 / 0x10530E10.
	itemid_t nItemID = 0;
	if ( !HelperJS_GetTransactionItemID( args, 0, nItemID ) ) return;
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( !pInventory || !pInventory->GetInventoryItemByItemID( nItemID ) )
		return;
	const bool bAdded = m_vecCraftIngredients.Count() < 10 &&
		m_vecCraftIngredients.Find( nItemID ) == m_vecCraftIngredients.InvalidIndex();
	if ( bAdded )
	{
		m_vecCraftIngredients.AddToTail( nItemID );
		panorama::DispatchEvent( PanoramaComponent_Inventory_CraftIngredientAdded(), NULL );
	}
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bAdded ) );
}

void CUiComponent_Inventory::RemoveCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530E80; removal swaps in the last entry.
	itemid_t nItemID = 0;
	if ( !HelperJS_GetTransactionItemID( args, 0, nItemID ) ) return;
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( !pInventory || !pInventory->GetInventoryItemByItemID( nItemID ) )
		return;
	m_vecCraftIngredients.FindAndFastRemove( nItemID );
	panorama::DispatchEvent( PanoramaComponent_Inventory_CraftIngredientRemoved(), NULL );
}

void CUiComponent_Inventory::GetCraftIngredientCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530F10.
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), m_vecCraftIngredients.Count() ) );
}

void CUiComponent_Inventory::GetCraftIngredientByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530F30; preserve the full 64-bit ID.
	const int nIndex = args.Length() ? args[ 0 ]->Int32Value() : -1;
	if ( !m_vecCraftIngredients.IsValidIndex( nIndex ) )
		return;
	char szItemID[ 32 ];
	V_snprintf( szItemID, sizeof( szItemID ), "%llu", m_vecCraftIngredients[ nIndex ] );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szItemID ) );
}

void CUiComponent_Inventory::GetMaxCraftIngredientsNeeded( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530FA0.
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	int nMax = 0;
	// The inventory helper assumes that a selected recipe exists.
	if ( pInventory && ( pInventory->GetTargetCraftRecipe() < 0 ||
		pInventory->GetRecipeDef( pInventory->GetTargetCraftRecipe() ) ) )
		nMax = pInventory->GetMaxCraftIngredientsNeeded( m_vecCraftIngredients );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nMax ) );
}

void CUiComponent_Inventory::GetMarketCraftCompletionLink( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10530FF0 / 0x10614520.
	char szLink[ 512 ] = { 0 };
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory && steamapicontext && steamapicontext->SteamUtils() &&
		( pInventory->GetTargetCraftRecipe() < 0 || pInventory->GetRecipeDef( pInventory->GetTargetCraftRecipe() ) ) )
		pInventory->GetMarketCraftCompletionLink( m_vecCraftIngredients, szLink, sizeof( szLink ) );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szLink ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10531040.
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const int nCount = pInventory ? pInventory->GetPossibleCraftResultsCount( m_vecCraftIngredients ) : 0;
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nCount ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105310A0.
	const int nIndex = args.Length() ? args[ 0 ]->Int32Value() : -1;
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const int nRecipe = pInventory && nIndex >= 0 ? pInventory->GetPossibleCraftResultID( m_vecCraftIngredients, nIndex ) : -1;
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nRecipe ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10531120.
	const int nIndex = args.Length() ? args[ 0 ]->Int32Value() : -1;
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const wchar_t *pName = pInventory && nIndex >= 0 ? pInventory->GetPossibleCraftResultName( m_vecCraftIngredients, nIndex ) : L"";
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )( pName ? pName : L"" ) ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10531210.
	const int nIndex = args.Length() ? args[ 0 ]->Int32Value() : -1;
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const wchar_t *pDescription = pInventory && nIndex >= 0 ? pInventory->GetPossibleCraftResultDescription( m_vecCraftIngredients, nIndex ) : L"";
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )( pDescription ? pDescription : L"" ) ) );
}

void CUiComponent_Inventory::SetCraftTarget( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x10531280.
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory && args.Length() )
		pInventory->SetTargetCraftRecipe( args[ 0 ]->Int32Value() );
}

void CUiComponent_Inventory::IsCraftReady( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll: 0x105312C0.
	CPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory )
	{
		int16 nRecipe = 0;
		args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), pInventory->IsCraftReady( m_vecCraftIngredients, nRecipe ) ) );
	}
}

void CUiComponent_Inventory::CraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official client_panorama.dll build 730: 0x10531320 -> 0x106152B0.
	// The panel clears its selection immediately after this call. The inventory
	// implementation validates and copies the complete selection before submitting.
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( pInventory )
		pInventory->CraftIngredients( m_vecCraftIngredients );
}

void CUiComponent_Inventory::PlayItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531390 reads the item ID from arg 1.
	if ( args.Length() < 2 || !args[ 1 ]->IsString() || !HelperJS_CanAccessMusicPreview() )
		return;
	const CEconMusicDefinition *pMusic = HelperJS_GetMusicForItem( HelperJS_GetItemIDArg( args, 1 ) );
	const char *pszPrefix = pMusic ? pMusic->GetName() : NULL;
	if ( !pszPrefix || !*pszPrefix )
		return;
	ConVarRef masterVolume( "snd_musicvolume_fixed", true );
	ConVarRef menuVolume( "snd_menumusic_volume", true );
	if ( !masterVolume.IsValid() || !menuVolume.IsValid() )
		return;
	// SetPreviewBackgroundMusic saves current settings. Restore them before switching
	// previews so a second Play call cannot replace the saved values with defaults.
	if ( m_bMusicPreviewActive )
		GameUI().SetPreviewBackgroundMusic( NULL );
	GameUI().SetPreviewBackgroundMusic( pszPrefix );
	m_bMusicPreviewActive = true;
}

void CUiComponent_Inventory::StopItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531470.
	// Leave another subsystem's music alone when this API has not started a preview.
	if ( m_bMusicPreviewActive && HelperJS_CanAccessMusicPreview() )
		GameUI().SetPreviewBackgroundMusic( NULL );
	m_bMusicPreviewActive = false;
}

void CUiComponent_Inventory::CancelQuestAudio( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::IsQuestAudioPlaying( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetMusicIDForPlayer( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531680, resolver 0x105314E0.
	// In a match use replicated music IDs; outside it only inspect our actual loadout.
	uint32 nMusicID = 0;
	if ( args.Length() && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szXuid( args[ 0 ] );
		const uint64 nRequestedXuid = *szXuid ? Q_atoui64( *szXuid ) : 0;
		const int nAvatarPlayer = PlayerAvatar_GetPlayerIndex( nRequestedXuid );
		CSteamID steamID( PlayerAvatar_ResolveSteamID( nRequestedXuid ) );
		const XUID nXuid = steamID.IsValid() && ( steamID.BIndividualAccount() || steamID.GetEAccountType() == k_EAccountTypeAnonUser ) ? steamID.ConvertToUint64() : 0;
		if ( g_PR )
		{
			if ( engine && engine->IsConnected() )
			{
				C_CS_PlayerResource *pCSResource = dynamic_cast< C_CS_PlayerResource * >( g_PR );
				if ( pCSResource )
				{
					if ( PlayerAvatar_IsDisplayXuid( nRequestedXuid ) )
					{
						if ( nAvatarPlayer && g_PR->IsConnected( nAvatarPlayer ) )
							nMusicID = pCSResource->GetMusicID( nAvatarPlayer );
					}
					else
					{
						for ( int i = 1; i <= MAX_PLAYERS; ++i )
						{
							if ( g_PR->IsConnected( i ) && g_PR->GetXuid( i ) == nXuid )
								nMusicID = pCSResource->GetMusicID( i );
						}
					}
				}
			}
		}
		else if ( nXuid && steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamUser()->GetSteamID().ConvertToUint64() == nXuid )
		{
			CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
			const CEconItemView *pItem = pInventory ? pInventory->GetItemInLoadout( TEAM_UNASSIGNED, LOADOUT_POSITION_MUSICKIT ) : NULL;
			static CSchemaAttributeDefHandle hMusicID( "music id" );
			if ( pItem && pItem->IsValid() && hMusicID )
				pItem->FindAttribute( hMusicID, &nMusicID );
		}
	}
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nMusicID ) );
}

void CUiComponent_Inventory::GetMusicNameFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531730 returns the localization token.
	const CEconMusicDefinition *pMusic = HelperJS_GetMusicArg( args );
	const char *pszName = pMusic ? pMusic->GetNameLocToken() : NULL;
	// Build 730 supplies only the generic "CS:GO" token for #1 and no #2
	// token. These are distinct recordings despite sharing the official cover.
	if ( pMusic && !V_strcmp( pMusic->GetName(), "valve_csgo_01" ) ) pszName = "CS:GO (2012)";
	else if ( pMusic && !V_strcmp( pMusic->GetName(), "valve_csgo_02" ) ) pszName = "CS:GO (2014)";
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszName ? pszName : "" ) );
}

void CUiComponent_Inventory::GetItemInventoryImageFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531790 returns an econ image stem.
	const CEconMusicDefinition *pMusic = HelperJS_GetMusicArg( args );
	const char *pszImage = pMusic ? pMusic->GetInventoryImage() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszImage ? pszImage : "" ) );
}

void CUiComponent_Inventory::GetMusicDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x105317F0 resolves the item ID in arg 1.
	if ( args.Length() < 2 || !args[ 1 ]->IsString() )
		return;
	const CEconMusicDefinition *pMusic = HelperJS_GetMusicForItem( HelperJS_GetItemIDArg( args, 1 ) );
	if ( pMusic )
	{
		const char *pszDescription = pMusic->GetDescription();
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszDescription ? pszDescription : "" ) );
	}
}

void CUiComponent_Inventory::TestMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x105318D0, threshold double 0x10C0E790.
	ConVarRef masterVolume( "snd_musicvolume_fixed", true );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), masterVolume.IsValid() && double( masterVolume.GetFloat() ) >= 0.03 ) );
}

void CUiComponent_Inventory::SetDefaultMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 0x10531940 sets the master music volume to 0.7.
	ConVarRef masterVolume( "snd_musicvolume_fixed", true );
	if ( masterVolume.IsValid() )
		masterVolume.SetValue( 0.7f );
}

void CUiComponent_Inventory::GetTradeUpContractItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official client_panorama.dll build 730: 0x1052EFA0 returns "%llu", 62.
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "62" ) );
}

void CUiComponent_Inventory::GetQuestIDFromQuestItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestGameMode( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestMap( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::DoesQuestTeamMatchPlayer( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestIcon( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::IsMissionRefuseAllowed( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetAnItemIDGivenACampaignID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsCouponCrate( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetItemSet( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10531A80 reads the definition index
	// in the low 16 bits, then tags/ItemSet/tag_value (not an owned collection index).
	const uint16 nDefinition = uint16( HelperJS_GetItemIDArg( args, 0 ) );
	const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( nDefinition );
	if ( !pDef )
		return;
	KeyValues *pTags = pDef->GetRawDefinition()->FindKey( "tags" );
	KeyValues *pItemSet = pTags ? pTags->FindKey( "ItemSet" ) : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pItemSet ? pItemSet->GetString( "tag_value", "" ) : "" ) );
}

void CUiComponent_Inventory::CheckCampaignOwnership( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetCampaignDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetCampaignNodeIDbyIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeState( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeSuccessors( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeOperationalPoints( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::PlayCampaignNodeAudio( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::PlayAudioFile( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::DoesCampaignNodeHaveAudio( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeContentFile( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeCharacterName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetCampaignNodeSubtitles( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetAQuestItemIDGivenCampaignNodeID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestItemIDFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCampaignNodeFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::RequestNewMission( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMissionBacklog( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetSecondsUntilNextMission( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMyCoinTotalPoints( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetRequiredPointsForUpgrade( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemTypeFromEnum( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10531D40 uses the schema enum table.
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef )
	{
		// PchNameFromEItemType is declared but absent from this partner depot.
		static const char *s_pszTypes[] = { "none", "coupon", "campaign", "self_opening_purchase",
			"operation_coin", "prestige_coin", "type_tool", "game_license", "fan_shield" };
		const int nType = pDef->GetItemType();
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(),
			( nType >= 0 && nType < ARRAYSIZE( s_pszTypes ) ) ? s_pszTypes[ nType ] : "Unknown" ) );
	}
}

void CUiComponent_Inventory::DoesUserOwnQuest( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetActiveQuest( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetActiveQuestEvents( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetUpcomingQuestEvents( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetQuestEventsByDay( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetLastCompletedNodeIDForCampaign( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsInventoryFull( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::OnViewOffers( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::CanUseStattTrakSwap( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10533090 / 1063B510: only actual
	// inventory items qualify. Filtering must not replace a confirmed selection.
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	const itemid_t nFirstID = HelperJS_GetSwapItemIDArg( args, 0 );
	const itemid_t nSecondID = HelperJS_GetSwapItemIDArg( args, 1 );
	const CEconItemView *pFirst = pInventory ? pInventory->GetInventoryItemByItemID( nFirstID ) : NULL;
	const CEconItemView *pSecond = pInventory ? pInventory->GetInventoryItemByItemID( nSecondID ) : NULL;
	const bool bCompatible = pFirst && pSecond && Helper_FilterCanSwapStatTrak( pFirst->GetSOCData(), pSecond->GetSOCData() );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bCompatible ) );
}

void CUiComponent_Inventory::GetDecodeableRestriction( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 0x10533140 leaves the result undefined on the unrestricted path.
	// This offline implementation has no regional/store license restriction data.
	args.GetReturnValue().SetUndefined();
}

void CUiComponent_Inventory::GetItemDefinitionName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	if ( const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) ) )
	{
		if ( pDef->GetDefinitionName() )
			szResult = pDef->GetDefinitionName();
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ) );
}

void CUiComponent_Inventory::GetSprayTintColorCode( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 105321B0 / 10532000.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	static CSchemaAttributeDefHandle hTint( "spray tint id" );
	uint32 nTint = 0;
	const char *pszColor = "";
	if ( pItem && hTint && pItem->FindAttribute( hTint, &nTint ) && uint8( nTint ) )
	{
		const CEconGraffitiTintDefinition *pTint = GetItemSchema()->GetGraffitiTintDefinitionByID( uint8( nTint ) );
		if ( pTint && pTint->GetHexColor() )
			pszColor = pTint->GetHexColor();
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszColor ) );
}

void CUiComponent_Inventory::GetSprayChargesAsBaseline( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10532200: for a sealed spray,
	// find the first opened spray with the same kit/tint and nonzero charges.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	static CSchemaItemDefHandle hSealed( "spray" ), hOpened( "spraypaint" );
	static CSchemaAttributeDefHandle hCharges( "sprays remaining" ), hTint( "spray tint id" );
	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( !pItem || !hSealed || !hOpened || !hCharges || !hTint || !pInventory ||
		pItem->GetItemDefinition()->GetDefinitionIndex() != hSealed->GetDefinitionIndex() )
		return;
	const uint32 nKit = pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 );
	if ( !nKit )
		return;
	uint32 nTint = 0, nResult = 0;
	pItem->FindAttribute( hTint, &nTint );
	for ( int i = 0; i < pInventory->GetItemCount(); ++i )
	{
		const CEconItemView *pOpened = pInventory->GetItem( i );
		if ( !pOpened || !pOpened->IsValid() ||
			pOpened->GetItemDefinition()->GetDefinitionIndex() != hOpened->GetDefinitionIndex() ||
			pOpened->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 ) != nKit )
			continue;
		uint32 nOpenedTint = 0, nCharges = 0;
		pOpened->FindAttribute( hTint, &nOpenedTint );
		if ( nOpenedTint == nTint && pOpened->FindAttribute( hCharges, &nCharges ) && nCharges )
		{
			nResult = nCharges;
			break;
		}
	}
	args.GetReturnValue().Set( v8::Integer::NewFromUnsigned( args.GetIsolate(), nResult ) );
}

void CUiComponent_Inventory::GetCacheTypeElementsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetCacheTypeElementFieldByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetCampaignForSeason( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMaxLevel( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::RequestPrestigeCoin( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetRawDefinitionKey( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szResult = "";
	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pDef && args.Length() >= 2 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szKey( args[ 1 ] );
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV && *szKey && **szKey )
			szResult = pKV->GetString( *szKey, "" );
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult ) );
}

static void Helper_KeyValuesToJSON( KeyValues *pKV, CUtlString &out );

void CUiComponent_Inventory::GetInventoryStructureJSON( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Return the complete metadata: the original UI uses nameprefix when a
	// generated equipment tier has no explicit nametoken.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	CPlayerInventory::CClientInventoryViewTier *pNode = NULL;
	char szCategory[ 128 ] = { 0 };
	char szSubCategory[ 128 ] = { 0 };
	char szGroup[ 128 ] = { 0 };

	CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
	if ( pRoot && args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szArg0( args[ 0 ] );
		V_strncpy( szCategory, *szArg0 ? *szArg0 : "", sizeof( szCategory ) );
		if ( args.Length() >= 2 && args[ 1 ]->IsString() )
		{
			v8::String::Utf8Value szArg1( args[ 1 ] );
			V_strncpy( szSubCategory, *szArg1 ? *szArg1 : "", sizeof( szSubCategory ) );
		}
		if ( args.Length() >= 3 && args[ 2 ]->IsString() )
		{
			v8::String::Utf8Value szArg2( args[ 2 ] );
			V_strncpy( szGroup, *szArg2 ? *szArg2 : "", sizeof( szGroup ) );
		}

		pNode = szCategory[ 0 ] ? pRoot->Find( szCategory ) : NULL;
		if ( pNode && szSubCategory[ 0 ] )
			pNode = pNode->Find( szSubCategory );
		if ( pNode && szGroup[ 0 ] )
			pNode = pNode->Find( szGroup );
	}

	CUtlString szJSON;
	Helper_KeyValuesToJSON( pNode ? &pNode->m_kvMetaData : NULL, szJSON );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szJSON.Get() ) );
}

void CUiComponent_Inventory::GetCategories( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official (sub_10475380 / GetCategories) walks the client inventory view's children and
	// joins their names with ",".
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	CUtlString szResult;
	CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
	if ( pRoot )
	{
		FOR_EACH_VEC( pRoot->m_vecChildren, i )
		{
			szResult += pRoot->m_vecChildren[ i ]->GetName();
			szResult += ",";
		}
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult.Get() ? szResult.Get() : "" ) );
}

void CUiComponent_Inventory::GetSubCategories( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	CUtlString szResult;
	CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
	if ( pRoot && args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szCategory( args[ 0 ] );
		CPlayerInventory::CClientInventoryViewTier *pCategory = ( *szCategory && **szCategory ) ? pRoot->Find( *szCategory ) : NULL;
		if ( pCategory )
		{
			FOR_EACH_VEC( pCategory->m_vecChildren, i )
			{
				szResult += pCategory->m_vecChildren[ i ]->GetName();
				szResult += ",";
			}
		}
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szResult.Get() ? szResult.Get() : "" ) );
}

void CUiComponent_Inventory::GetGroups( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetGroupItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetGroupItemCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetTag( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10534290: first value for a category.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem || !pItem->GetStaticData() )
		return;
	const char *szValue = "";
	if ( args.Length() > 1 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value category( args[ 1 ] );
		CEconItemView::MapTags_t::IndexType_t nIndex;
		const char *szTag = pItem->GetTagValue( *category, nIndex );
		if ( szTag )
			szValue = szTag;
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szValue ) );
}

void CUiComponent_Inventory::HasTag( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 105341C0: category and value are optional.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem || !pItem->GetStaticData() )
		return;
	CUtlString category, value;
	const bool bCategory = args.Length() > 1 && args[ 1 ]->IsString();
	const bool bValue = args.Length() > 2 && args[ 2 ]->IsString();
	if ( bCategory )
	{
		v8::String::Utf8Value text( args[ 1 ] );
		category = *text;
	}
	if ( bValue )
	{
		v8::String::Utf8Value text( args[ 2 ] );
		value = *text;
	}
	const bool bFound = ( bCategory || bValue ) && pItem->HasTag( bCategory ? category.String() : NULL, bValue ? value.String() : NULL );
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), bFound ) );
}

void CUiComponent_Inventory::GetTagString( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 10534120: tags populate this shared lookup.
	const wchar_t *pText = L"";
	if ( args.Length() && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value tag( args[ 0 ] );
		const auto *pLookup = CEconItemView::s_GetTagsTokenLookup();
		const int nIndex = pLookup->Find( *tag );
		if ( pLookup->IsValidIndex( nIndex ) && pLookup->Element( nIndex ).Get() )
			pText = pLookup->Element( nIndex ).Get();
	}
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )pText ) );
}

void CUiComponent_Inventory::BuildItemTagsObject( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official build-730 client_panorama.dll 105343E0: map indices identify objects
	// with a single category:value property; duplicate categories remain separate.
	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( !pItem || !pItem->GetStaticData() )
		return;
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::Local< v8::Object > result = v8::Object::New( pIsolate );
	const CEconItemView::MapTags_t *pTags = pItem->GetTags();
	for ( int nIndex = pTags->FirstInorder(); nIndex != pTags->InvalidIndex(); nIndex = pTags->NextInorder( nIndex ) )
	{
		v8::Local< v8::Object > tag = v8::Object::New( pIsolate );
		const char *szCategory = pTags->Key( nIndex ).Get();
		const char *szValue = pTags->Element( nIndex ).Get();
		tag->Set( v8::String::NewFromUtf8( pIsolate, szCategory ? szCategory : "" ), v8::String::NewFromUtf8( pIsolate, szValue ? szValue : "" ) );
		result->Set( uint32( nIndex ), tag );
	}
	args.GetReturnValue().Set( result );
}

//-----------------------------------------------------------------------------
// [CSGO2019] KeyValues -> JSON helpers for BuildItemSchemaDefJSON(). Values are emitted as JSON
// strings (the UI only ever reads them as strings / checks hasOwnProperty), nested blocks become
// objects and repeated keys keep the last value (JSON has no duplicate keys).
//-----------------------------------------------------------------------------
static void Helper_AppendJSONString( CUtlString &out, const char *szText )
{
	out += "\"";

	for ( const char *p = szText ? szText : ""; *p; ++p )
	{
		const unsigned char c = ( unsigned char )*p;
		switch ( c )
		{
		case '\"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if ( c < 0x20 )
			{
				char szEscape[ 16 ];
				V_snprintf( szEscape, sizeof( szEscape ), "\\u%04x", c );
				out += szEscape;
			}
			else
			{
				const char ch = ( char )c;
				out.Append( &ch, 1 );
			}
			break;
		}
	}

	out += "\"";
}

static void Helper_KeyValuesToJSON( KeyValues *pKV, CUtlString &out )
{
	out += "{";

	if ( pKV )
	{
		bool bFirst = true;
		for ( KeyValues *pSub = pKV->GetFirstSubKey(); pSub; pSub = pSub->GetNextKey() )
		{
			if ( !bFirst )
				out += ",";
			bFirst = false;

			Helper_AppendJSONString( out, pSub->GetName() );
			out += ":";

			if ( pSub->GetFirstSubKey() )
				Helper_KeyValuesToJSON( pSub, out );
			else
				Helper_AppendJSONString( out, pSub->GetString() );
		}
	}

	out += "}";
}

void CUiComponent_Inventory::BuildItemSchemaDefJSON( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored from the official client: the UI does
	//     var itemSchemaDef = JSON.parse( InventoryAPI.BuildItemSchemaDefJSON( id ) );
	// and reads "name" / "model_player" / attributes[ "pedestal display model" ] out of it (see
	// iteminfo.js _GetModelPath). The placeholder returned a JS *object*, so JSON.parse threw
	// "Unexpected token o" and every script that touched a loadout slot stopped right there - that
	// is what left the inventory lists empty (手套 / 近战武器 / 音乐盒 tabs).
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	CUtlString szJSON;
	if ( const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) ) )
	{
		Helper_KeyValuesToJSON( pDef->GetRawDefinition(), szJSON );
	}
	if ( !szJSON.Length() )
		szJSON = "{}";

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szJSON.Get() ) );
}

void CUiComponent_Inventory::PrecacheCustomMaterials( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsValidItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	bool bValid = false;
	const uint64 nItemID = HelperJS_GetItemIDArg( args, 0 );
	if ( nItemID )
	{
		if ( CombinedItemIdIsDefIndexAndPaint( nItemID ) )
		{
			// Definition+paint id: valid as long as the schema knows the definition.
			bValid = HelperJS_ResolveItemDef( nItemID ) != NULL;
		}
		else if ( CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory() )
		{
			// Genuine item id: must exist in the local player's inventory.
			bValid = pInventory->GetInventoryItemByItemID( nItemID ) != NULL;
		}
	}

	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, bValid ) );
}

// [TODO RE]
const char * CUiComponent_Inventory::GetEconItemDefinition( uint32 arg0 )
{
	return ""; // [TODO RE]
}

//////////////////////////////////////////////////////////////////////////
// [CSGO2019] Official client_panorama.dll 730: parser 0x10527160,
// predicate 0x105274D0; tool applicability 0x1063ADF0 / 0x1063AF10.
//////////////////////////////////////////////////////////////////////////
extern bool Helper_IsGraphicTool( const CEconItemDefinition *pDefinition );
extern bool Helper_IsFanShield( const CEconItemDefinition *pDefinition );

namespace
{
	enum InventoryFilterFlags
	{
		k_FilterEquipped = 0x01,
		k_FilterNotEquipped = 0x02,
		k_FilterNotTradeable = 0x04,
		k_FilterNotBaseItem = 0x08,
		k_FilterNotDefaultEquipped = 0x10,
		k_FilterRecipe = 0x20,
		k_FilterIngredient = 0x40,
		k_FilterXRayMachine = 0x100,
	};

	const uint8 k_ItemFlagXRayMachine = 1 << 4;

	uint32 Helper_FilterCapabilityFromName( const char *szName )
	{
		for ( int i = 0; i < NUM_ITEM_CAPS; ++i )
		{
			if ( !V_stricmp( szName, g_Capabilities[ i ] ) )
				return 1u << i;
		}
		return 0;
	}

	bool Helper_FilterStringTableContains( const CUtlVector< const char * > &strings, const char *szName )
	{
		FOR_EACH_VEC( strings, i )
		{
			if ( strings[ i ] && !V_stricmp( strings[ i ], szName ) )
				return true;
		}
		return false;
	}

	bool Helper_FilterEquippedForClass( const CEconItemView *pItem, int nTeam )
	{
		if ( pItem->GetSOCData() )
			return pItem->IsEquippedForClass( nTeam );

		// Offline adaptation: local faux loadout entries have no SO equipped state.
		// Compare the same full def+paint item IDs used by InventoryAPI.IsEquipped.
		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		if ( !pInventory )
			return false;
		const itemid_t nItemID = pItem->GetItemID() ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex();
		if ( !nItemID )
			return false;
		for ( int nSlot = 0; nSlot < LOADOUT_POSITION_COUNT; ++nSlot )
		{
			const CEconItemView *pEquipped = pInventory->GetItemInLoadout( nTeam, nSlot );
			if ( !pEquipped || !pEquipped->IsValid() )
				continue;
			const itemid_t nEquippedID = pEquipped->GetItemID() ? pEquipped->GetItemID() : pEquipped->GetFauxItemIDFromDefinitionIndex();
			if ( nItemID == nEquippedID )
				return true;
		}
		return false;
	}

	// Official 0x1063B1C0 / 0x1063B290, with the attribute names verified at 0x10607D40.
	bool Helper_FilterStatTrakValues( const CEconItem *pItem, uint32 &unCount, uint32 &unScoreType )
	{
		static CSchemaAttributeDefHandle hCount( "kill eater" );
		static CSchemaAttributeDefHandle hScoreType( "kill eater score type" );
		return pItem && hCount && hScoreType &&
			pItem->FindAttribute( hCount, &unCount ) && pItem->FindAttribute( hScoreType, &unScoreType );
	}

	bool Helper_FilterCanSwapStatTrak( const CEconItem *pItem, const CEconItem *pReference )
	{
		if ( !pItem || !pReference || pItem == pReference )
			return false;
		const GameItemDefinition_t *pDef = pItem->GetItemDefinition();
		const GameItemDefinition_t *pReferenceDef = pReference->GetItemDefinition();
		if ( !pDef || !pReferenceDef )
			return false;
		if ( pDef != pReferenceDef &&
			( !pDef->GetItemClass() || !pReferenceDef->GetItemClass() ||
			V_strcmp( pDef->GetItemClass(), "weapon_knife" ) || V_strcmp( pReferenceDef->GetItemClass(), "weapon_knife" ) ) )
			return false;
		uint32 unCount = 0, unScoreType = 0, unReferenceCount = 0, unReferenceScoreType = 0;
		return Helper_FilterStatTrakValues( pItem, unCount, unScoreType ) &&
			Helper_FilterStatTrakValues( pReference, unReferenceCount, unReferenceScoreType ) &&
			unScoreType == unReferenceScoreType && unCount != unReferenceCount;
	}

	bool Helper_FilterToolDefinitionsMatch( const GameItemDefinition_t *pToolDef,
		const GameItemDefinition_t *pSubjectDef, uint32 unCapability )
	{
		if ( !pToolDef || !pSubjectDef || !pToolDef->GetItemClass() || V_strcmp( pToolDef->GetItemClass(), "tool" ) )
			return false;
		const IEconTool *pTool = pToolDef->GetEconTool();
		if ( !pTool )
			return false;
		// Filters always supply one of the 22 explicit capability bits.
		if ( !unCapability || ( pTool->GetCapabilities() & unCapability ) != unCapability ||
			( pSubjectDef->GetCapabilities() & unCapability ) == 0 )
			return false;

		const IEconTool *pSubjectTool = pSubjectDef->GetEconTool();
		if ( !pSubjectTool )
			return true;
		const char *szRestriction = pTool->GetUsageRestriction();
		const char *szSubjectRestriction = pSubjectTool->GetUsageRestriction();
		if ( szRestriction && !V_strcmp( szRestriction, "any" ) )
			szRestriction = szSubjectRestriction;
		if ( !szRestriction || !szSubjectRestriction )
			return szRestriction == szSubjectRestriction;
		return !V_strcmp( szRestriction, szSubjectRestriction );
	}

	bool Helper_FilterCanApplyTool( const IEconItemInterface *pTool, const IEconItemInterface *pSubject, uint32 unCapability )
	{
		if ( !pTool || !pSubject || !pTool->GetItemDefinition() )
			return false;
		static CSchemaAttributeDefHandle hEscrow( "tool escrow until date" );
		if ( ::FindAttribute( pTool, hEscrow ) )
			return false;
		static CSchemaAttributeDefHandle hUseAfter( "use after date" );
		RTime32 unUseAfter = 0;
		if ( hUseAfter && pTool->FindAttribute( hUseAfter, &unUseAfter ) && unUseAfter > (RTime32)time( NULL ) )
			return false;
		if ( pSubject->GetOrigin() == kEconItemOrigin_PreviewItem ||
			!Helper_FilterToolDefinitionsMatch( pTool->GetItemDefinition(), pSubject->GetItemDefinition(), unCapability ) )
			return false;
		return pTool->GetItemDefinition()->GetEconTool()->CanApplyTo( pTool, pSubject );
	}

	void HelperJS_GetChosenActionItems( itemid_t nReferenceID, const char *pszCapability, CUtlVector< itemid_t > &items )
	{
		// Official 0x1052B700 / 0x1052B970 enumerate owned items first,
		// then stock alternatives, reversing tool/subject roles for a key.
		const CEconItemView *pReference = HelperJS_ResolveItemView( nReferenceID );
		const GameItemDefinition_t *pDefinition = pReference ? pReference->GetStaticData() : NULL;
		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		const uint32 unCapability = pszCapability ? Helper_FilterCapabilityFromName( pszCapability ) : 0;
		if ( !pDefinition || !pInventory || !unCapability ||
			!( HelperJS_GetVisibleCapabilities( pReference ) & unCapability ) )
			return;
		const bool bReferenceIsTool = pDefinition->IsToolAndNotACrate();
		auto AddCandidate = [&]( const CEconItemView *pCandidate, bool bStock )
		{
			if ( !pCandidate || !pCandidate->IsValid() || !pCandidate->GetStaticData() ||
				pCandidate->GetOrigin() == kEconItemOrigin_PreviewItem )
				return;
			const GameItemDefinition_t *pCandidateDefinition = pCandidate->GetStaticData();
			const char *pszSlot = pCandidateDefinition->GetRawDefinition()->GetString( "item_slot", "" );
			if ( bStock && ( !V_strcmp( pszSlot, "grenade" ) || !V_strcmp( pszSlot, "c4" ) ) )
				return;
			const CEconItemView *pTool = bReferenceIsTool ? pReference : pCandidate;
			const CEconItemView *pSubject = bReferenceIsTool ? pCandidate : pReference;
			if ( !Helper_FilterCanApplyTool( pTool, pSubject, unCapability ) )
				return;
			const itemid_t nID = pCandidate->GetItemID() ? pCandidate->GetItemID() : pCandidate->GetFauxItemIDFromDefinitionIndex();
			if ( nID && items.Find( nID ) == items.InvalidIndex() )
				items.AddToTail( nID );
		};
		for ( int i = 0; i < pInventory->GetItemCount(); ++i )
			AddCandidate( pInventory->GetItem( i ), false );
		const CUtlVector< uint64 > &stock = HelperJS_GetLocalInventory();
		for ( int i = stock.Count() - 1; i >= 0; --i )
			AddCandidate( HelperJS_ResolveItemView( stock[ i ] ), true );
	}
}

CInventoryFilters::CInventoryFilters( const char *szFilterString )
	: m_unFlags( 0 ), m_nTeamFilter( 0 ), m_unCapability( 0 ),
	  m_unCapabilityItem( INVALID_ITEM_ID ), m_pAttribute( NULL )
{
	if ( !szFilterString || !*szFilterString )
		return;

	CUtlVector< CUtlString > tokens;
	V_SplitString( szFilterString, ",", tokens );
	FOR_EACH_VEC( tokens, i )
	{
		const char *szToken = tokens[ i ].Get();
		if ( !szToken || !*szToken )
			continue;
		CUtlVector< CUtlString > parts;
		V_SplitString( szToken, ":", parts );
		if ( parts.Count() == 2 )
		{
			const uint32 unCapability = Helper_FilterCapabilityFromName( parts[ 0 ].Get() );
			if ( unCapability )
			{
				m_unCapability = unCapability;
				m_unCapabilityItem = Q_atoui64( parts[ 1 ].Get() );
				continue;
			}
			parts[ 1 ].ToLower();
			if ( !V_stricmp( parts[ 0 ].Get(), "has_attribute" ) )
			{
				m_pAttribute = GetItemSchema()->GetAttributeDefinitionByName( parts[ 1 ].Get() );
				continue;
			}
			if ( !V_stricmp( parts[ 0 ].Get(), "item_definition" ) )
			{
				m_strDefinition = parts[ 1 ];
				continue;
			}
			if ( !V_stricmp( parts[ 0 ].Get(), "item_feature" ) )
			{
				m_strFeature = parts[ 1 ];
				continue;
			}
		}

		if ( !V_stricmp( szToken, "t" ) )
			m_nTeamFilter = TEAM_TERRORIST;
		else if ( !V_stricmp( szToken, "ct" ) )
			m_nTeamFilter = TEAM_CT;
		else if ( !V_stricmp( szToken, "not_base_item" ) )
			m_unFlags |= k_FilterNotBaseItem;
		else if ( !V_stricmp( szToken, "not_defaultequipped" ) )
			m_unFlags |= k_FilterNotDefaultEquipped;
		else if ( !V_stricmp( szToken, "recipe" ) )
			m_unFlags |= k_FilterRecipe;
		else if ( !V_stricmp( szToken, "ingredient" ) )
			m_unFlags |= k_FilterIngredient;
		else if ( !V_stricmp( szToken, "not_equipped" ) )
			m_unFlags |= k_FilterNotEquipped;
		else if ( !V_stricmp( szToken, "equipped" ) )
			m_unFlags |= k_FilterEquipped;
		else if ( !V_stricmp( szToken, "not_tradeable" ) )
			m_unFlags |= k_FilterNotTradeable;
		else if ( !V_stricmp( szToken, "xraymachine" ) )
			m_unFlags |= k_FilterXRayMachine;
		else if ( !V_stricmp( szToken, "all" ) || !V_stricmp( szToken, "any_equipment" ) ||
			!V_stricmp( szToken, "not_equipment" ) || !V_stricmp( szToken, "only_weapons" ) ||
			Helper_FilterStringTableContains( GetItemSchema()->GetLoadoutStrings(), szToken ) ||
			Helper_FilterStringTableContains( GetItemSchema()->GetLoadoutStringsSubPositions(), szToken ) )
			m_strCategory = szToken;
		else
			Warning( "Inventory filter setting '%s' unhandled\n", szToken );
	}
}

bool CInventoryFilters::BShouldFilterItem( const CEconItemView *pItem ) const
{
	const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
	if ( !pDef )
		return true;

	// Legacy 1.38.8.1 client.dll (x86), 0x105CDDD8.
	const bool bItemInXRayMachine = ( pItem->GetFlags() & k_ItemFlagXRayMachine ) != 0;
	const bool bOnlyXRayMachine = ( m_unFlags & k_FilterXRayMachine ) != 0;
	if ( bItemInXRayMachine != bOnlyXRayMachine )
		return true;

	if ( m_unCapability )
	{
		const CEconItemView *pReference = HelperJS_ResolveItemView( m_unCapabilityItem );
		const GameItemDefinition_t *pReferenceDef = pReference ? pReference->GetStaticData() : NULL;
		// Invalid references cannot provide a safe tool/subject pairing.
		if ( !pReferenceDef )
			return true;
		const bool bReferenceIsTool = pReferenceDef->IsToolAndNotACrate();
		const uint32 unCapabilities = bReferenceIsTool ? pReferenceDef->GetEconTool()->GetCapabilities() : pReferenceDef->GetCapabilities();
		if ( unCapabilities & m_unCapability )
		{
			if ( m_unCapability == ITEM_CAP_STATTRACK_SWAP )
			{
				if ( bReferenceIsTool )
				{
					uint32 unCount = 0, unScoreType = 0;
					if ( !Helper_FilterStatTrakValues( pItem->GetSOCData(), unCount, unScoreType ) )
						return true;
				}
				else if ( !Helper_FilterCanSwapStatTrak( pItem->GetSOCData(), pReference->GetSOCData() ) )
					return true;
			}
			else if ( !Helper_FilterCanApplyTool( bReferenceIsTool ? pReference : pItem,
				bReferenceIsTool ? pItem : pReference, m_unCapability ) )
				return true;
		}
	}

	if ( m_pAttribute && !::FindAttribute( pItem, m_pAttribute ) )
		return true;

	KeyValues *pKV = pDef->GetRawDefinition();
	if ( m_strDefinition.Length() && V_strcmp( m_strDefinition.Get(), pDef->GetDefinitionName() ) )
	{
		if ( V_stricmp( m_strFeature.Get(), "ingamegraffiti" ) || !Helper_IsFanShield( pDef ) ||
			!pKV || V_strcmp( pKV->GetString( "item_sub_position2", "" ), "spray0" ) )
			return true;
	}

	if ( m_unFlags & k_FilterNotEquipped )
	{
		const bool bEquippedT = Helper_FilterEquippedForClass( pItem, TEAM_TERRORIST );
		const bool bEquippedCT = Helper_FilterEquippedForClass( pItem, TEAM_CT );
		if ( ( !pDef->CanBeUsedByTeam( TEAM_TERRORIST ) && bEquippedCT ) ||
			( !pDef->CanBeUsedByTeam( TEAM_CT ) && bEquippedT ) ||
			( bEquippedT && bEquippedCT ) || Helper_FilterEquippedForClass( pItem, 0 ) )
			return true;
	}
	if ( m_unFlags & k_FilterEquipped )
	{
		const bool bEquipped = pItem->GetSOCData() ? pItem->IsEquipped() :
			Helper_FilterEquippedForClass( pItem, 0 ) || Helper_FilterEquippedForClass( pItem, TEAM_TERRORIST ) ||
			Helper_FilterEquippedForClass( pItem, TEAM_CT );
		if ( !bEquipped )
			return true;
	}
	if ( ( m_unFlags & k_FilterNotTradeable ) && pItem->IsTradable() )
		return true;

	if ( m_unFlags & ( k_FilterRecipe | k_FilterIngredient ) )
	{
		const CUtlVector< itemid_t > &ingredients = CUiComponent_Inventory::GetInstance()->GetCraftIngredients();
		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		// The offline UI names stock items by their faux ID, just as the craft JS APIs do.
		const itemid_t nItemID = pItem->GetItemID() ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex();
		if ( ( m_unFlags & k_FilterRecipe ) && ( !pInventory || !pInventory->CanAddToCraftTarget( ingredients, nItemID ) ) )
			return true;
		if ( ( m_unFlags & k_FilterIngredient ) && ingredients.Find( nItemID ) == ingredients.InvalidIndex() )
			return true;
	}

	if ( m_strCategory.Length() && V_stricmp( m_strCategory.Get(), "all" ) )
	{
		const char *szCategory = m_strCategory.Get();
		const char *szSlot = pKV ? pKV->GetString( "item_slot", "" ) : "";
		const CEconItemDefinition *pSprayDef = GetItemSchema()->GetItemDefinitionByName( "spray" );
		const bool bSprayMatch = !V_stricmp( szCategory, "spray" ) && pSprayDef &&
			pSprayDef->GetDefinitionIndex() == pDef->GetDefinitionIndex();
		if ( !*szSlot )
		{
			if ( !bSprayMatch && ( V_stricmp( szCategory, "not_equipment" ) || Helper_IsGraphicTool( pDef ) ) )
				return true;
		}
		else
		{
			if ( !V_stricmp( szCategory, "not_equipment" ) )
				return true;
			if ( !V_stricmp( szCategory, "only_weapons" ) && !pDef->GetWeaponTypeString() )
				return true;
			if ( V_stricmp( szCategory, "any_equipment" ) && V_stricmp( szCategory, "only_weapons" ) && !bSprayMatch )
			{
				const char *szSlot2 = pKV->GetString( "item_slot2", szSlot );
				const char *szSubPosition = pKV->GetString( "item_sub_position", "" );
				const char *szSubPosition2 = pKV->GetString( "item_sub_position2", szSubPosition );
				if ( V_stricmp( szCategory, szSlot ) && V_stricmp( szCategory, szSlot2 ) &&
					V_stricmp( szCategory, szSubPosition ) && V_stricmp( szCategory, szSubPosition2 ) )
					return true;
			}
		}
	}

	if ( m_nTeamFilter && pDef->GetUsedByTeam() > 0 && pDef->GetUsedByTeam() != m_nTeamFilter )
		return true;
	if ( ( m_unFlags & k_FilterNotDefaultEquipped ) && pDef->IsDefaultSlotItem() )
		return true;
	if ( ( m_unFlags & k_FilterNotBaseItem ) && pDef->IsBaseItem() )
		return true;
	return false;
}
