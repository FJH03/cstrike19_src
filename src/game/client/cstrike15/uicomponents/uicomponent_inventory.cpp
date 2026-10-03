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
#include "econ_item_view_helpers.h"
#include "econ_item_constants.h"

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

	const CEconItemView *HelperJS_ResolveItemView( uint64 nItemID )
	{
		if ( !nItemID )
			return NULL;

		const CEconItemView *pItem = CEconItemView::FindOrCreateEconItemViewForItemID( nItemID );
		if ( !pItem || !pItem->IsValid() )
			return NULL;

		return pItem;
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

	//-----------------------------------------------------------------------------
	// [CSGO2019] Route-A local inventory ("no GC") item list.
	//
	// The shipping client builds its inventory view from the GC's SO cache and from
	// scripts/inventory_structure.txt (see _official_api_730\impl\InventoryViewBuilder_730.c);
	// neither exists in this build/depot. Until a real GC client is restored, present the
	// schema's stock items (every definition flagged "default_slot_item") addressed by their
	// definition+paint "faux" id - which every item getter implemented above understands.
	//-----------------------------------------------------------------------------
	const CUtlVector< uint64 > &HelperJS_GetLocalInventory()
	{
		static CUtlVector< uint64 > s_LocalInventory;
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

		return s_LocalInventory;
	}
}

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Inventory )
SF_COMPONENT_API_DEF_END( CUiComponent_Inventory )

// [CSGO2019] Statics + auto-registration for the panel event declared in the header
// (DEFINE_PANORAMA_EVENT also sets pchEvent and registers the name with the UI engine).
DEFINE_PANORAMA_EVENT( PanoramaComponent_Inventory_PlayerEquipSlotChanged )

//-----------------------------------------------------------------------------
// [CSGO2019] Sort/filter helpers for the inventory item list panel. The official
// implementations were removed with the rest of the inventory view code; keep the sort
// deterministic (definition index, then pointer) and the name filter a plain substring match
// (the official UTIL_FilterByItemName behaved the same way from the panel's point of view).
//-----------------------------------------------------------------------------
InventorySort InventorySortFromName( const char *szName )
{
	if ( !szName )
		return k_InventorySort_Age;

	if ( !V_stricmp( szName, "inv_sort_rarity" ) )		return k_InventorySort_Rarity;
	if ( !V_stricmp( szName, "inv_sort_alpha" ) )		return k_InventorySort_Alpha;
	if ( !V_stricmp( szName, "inv_sort_slot" ) )		return k_InventorySort_Slot;
	if ( !V_stricmp( szName, "inv_sort_collection" ) )	return k_InventorySort_Collection;
	if ( !V_stricmp( szName, "inv_sort_equipped" ) )	return k_InventorySort_Equipped;

	return k_InventorySort_Age;
}

int CUiComponent_Inventory::SortFunc_Helper( const CEconItemView **ppLHS, const CEconItemView **ppRHS, InventorySort eSort )
{
	const CEconItemView *pLHS = ppLHS ? *ppLHS : NULL;
	const CEconItemView *pRHS = ppRHS ? *ppRHS : NULL;

	if ( pLHS == pRHS )
		return 0;
	if ( !pLHS )
		return 1;
	if ( !pRHS )
		return -1;

	const item_definition_index_t nDefLHS = pLHS->GetItemDefinition() ? pLHS->GetItemDefinition()->GetDefinitionIndex() : 0;
	const item_definition_index_t nDefRHS = pRHS->GetItemDefinition() ? pRHS->GetItemDefinition()->GetDefinitionIndex() : 0;
	if ( nDefLHS != nDefRHS )
		return nDefLHS < nDefRHS ? -1 : 1;

	return pLHS < pRHS ? -1 : 1;
}

bool UTIL_FilterByItemName( const char *m_szSubStringFilter, const CEconItemView *pEconItem )
{
	if ( !m_szSubStringFilter || !m_szSubStringFilter[ 0 ] )
		return false;
	if ( !pEconItem || !pEconItem->IsValid() )
		return true;

	char szName[ 256 ] = { 0 };
	pEconItem->GetItemDisplayNameUtf8( szName, sizeof( szName ) );

	return ( V_stristr( szName, m_szSubStringFilter ) == NULL );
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
}

CUiComponent_Inventory::~CUiComponent_Inventory()
{
}

void CUiComponent_Inventory::GetInventoryCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	args.GetReturnValue().Set( v8::Int32::New( pIsolate, HelperJS_GetLocalInventory().Count() ) );
}

void CUiComponent_Inventory::GetInventoryItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const CUtlVector< uint64 > &inventory = HelperJS_GetLocalInventory();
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
	if ( args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szSort( args[ 0 ] );
		if ( *szSort && **szSort )
		{
			ConVarRef savedSort( "cl_inventory_saved_sort2" );
			if ( savedSort.IsValid() )
				savedSort.SetValue( *szSort );
		}
	}
}

void CUiComponent_Inventory::GetSavedSortMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official reads the saved sort out of a ConVar (cl_inventory_saved_sort2).
	ConVarRef savedSort( "cl_inventory_saved_sort2" );
	const char *szSaved = savedSort.IsValid() ? savedSort.GetString() : "";
	if ( !szSaved || !szSaved[ 0 ] )
		szSaved = "inv_sort_age";

	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szSaved ) );
}

void CUiComponent_Inventory::GetSavedFilterMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::AcknowledgeNewBaseItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetUnacknowledgeItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetUnacknowledgeItemByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	}

	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szName ) );
}

void CUiComponent_Inventory::GetItemType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored: the tooltip sets its "rarity" variable straight from this string
	// (no $.Localize call), so return the definition's item_type_name token
	// ("#CSGO_Type_MusicKit", ...) - the UI resolves "#" tokens itself.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	const char *szTypeName = pDef ? pDef->GetItemTypeName() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szTypeName ? szTypeName : "" ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemPickupMethod( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemStickerSlotCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemStickerImageBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetItemStickerCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemStickerNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetItemStickerImageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::PreviewStickerInModelPanel( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsItemStickerAtExtremeWear( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::WearItemSticker( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::HighlightStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::PeelEffectStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsItemUnusual( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::IsItemDefault( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetItemDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetItemAttributeValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const CEconItemView *pItem = HelperJS_ResolveItemView( HelperJS_GetItemIDArg( args, 0 ) );
	if ( pItem && args.Length() >= 2 && args[ 1 ]->IsString() )
	{
		v8::String::Utf8Value szAttribute( args[ 1 ] );
		if ( *szAttribute && **szAttribute )
		{
			const CEconItemAttributeDefinition *pAttrDef = GetItemSchema()->GetAttributeDefinitionByName( *szAttribute );
			float flValue = 0.0f;
			if ( pAttrDef && pItem->FindAttribute( pAttrDef, &flValue ) )
			{
				args.GetReturnValue().Set( v8::Number::New( pIsolate, flValue ) );
				return;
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SetItemSessionPropertyValue( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetSetItemCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetSetItemNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetSetNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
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
			// The local build has no per-item wear attribute, so fall back to the paint kit's
			// default wear - the tooltip then still shows a plausible exterior.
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetAssociatedItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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

void CUiComponent_Inventory::IsDeletable( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::CanTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetNumItemsNeededToTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsTool( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const GameItemDefinition_t *pDef = HelperJS_ResolveItemDef( HelperJS_GetItemIDArg( args, 0 ) );
	args.GetReturnValue().Set( v8::Boolean::New( pIsolate, pDef && pDef->IsTool() ) );
}

void CUiComponent_Inventory::GetToolType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::UseTool( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SetStatTrakSwapToolItems( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SetStickerToolSlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SetNameToolString( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::ClearCustomName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::HasCustomName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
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
		}

		if ( !nTeams )
		{
			// 'noteam' (and anything unrecognised) - the item may live in either loadout.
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemCapabilityByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemCapabilityDisabledMessageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetChosenActionItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetChosenActionItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::DeleteItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SellItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetLootListItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetLootListItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetLootListUnusualItemImage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetLootListUnusualItemName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetItemMoveSound( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::ClearCraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::AddCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::RemoveCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCraftIngredientCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetCraftIngredientByIndex( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMaxCraftIngredientsNeeded( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMarketCraftCompletionLink( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultsCount( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetPossibleCraftResultDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::SetCraftTarget( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::IsCraftReady( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::CraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::PlayItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::StopItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetMusicNameFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetItemInventoryImageFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetMusicDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::TestMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::SetDefaultMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Inventory::GetTradeUpContractItemID( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetDecodeableRestriction( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::GetSprayChargesAsBaseline( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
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

void CUiComponent_Inventory::GetInventoryStructureJSON( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// JS does JSON.parse() on the result and reads "nametoken" out of it.
	v8::Isolate *pIsolate = args.GetIsolate();
	v8::HandleScope handleScope( pIsolate );

	const char *szNameToken = "";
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

		CPlayerInventory::CClientInventoryViewTier *pNode = szCategory[ 0 ] ? pRoot->Find( szCategory ) : NULL;
		if ( pNode && szSubCategory[ 0 ] )
			pNode = pNode->Find( szSubCategory );
		if ( pNode && szGroup[ 0 ] )
			pNode = pNode->Find( szGroup );

		if ( pNode )
		{
			const char *szToken = pNode->m_kvMetaData.GetString( "nametoken", NULL );
			szNameToken = ( szToken && *szToken ) ? szToken : pNode->GetName();
		}
	}

	char szJSON[ 512 ];
	V_snprintf( szJSON, sizeof( szJSON ), "{\"nametoken\":\"%s\"}", szNameToken ? szNameToken : "" );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( pIsolate, szJSON ) );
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
	const char *szCategoryName = "";
	CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
	if ( pRoot && args.Length() >= 1 && args[ 0 ]->IsString() )
	{
		v8::String::Utf8Value szCategory( args[ 0 ] );
		szCategoryName = ( *szCategory && **szCategory ) ? *szCategory : "";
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

	// [CSGO2019][TEMP DIAG] Which sub category tags the inventory UI is offered (empty 手套 /
	// 音乐盒 tabs).
	Msg( "[inv subcat] category '%s' -> '%s'\n", szCategoryName, szResult.Get() ? szResult.Get() : "" );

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
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::HasTag( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Boolean::New( args.GetIsolate(), false ) );
}

void CUiComponent_Inventory::GetTagString( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_Inventory::BuildItemTagsObject( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Object::New( args.GetIsolate() ) );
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
// [CSGO2019] CInventoryFilters
//
// See the declaration in uicomponent_inventory.h for the call sites. The slot tokens the
// loadout UI uses are the same strings as g_szLoadoutStringsSubPositions[]
// (cstrike15_item_schema.cpp), i.e. the item_sub_position of the slot's default item.
//////////////////////////////////////////////////////////////////////////
// Defined in the shared schema code (cstrike15_item_schema.cpp); declared here the same way
// csgo_loadout.cpp does it.
extern const char *g_szLoadoutStringsSubPositions[];

namespace
{
	bool Helper_ItemMatchesSlotFilter( const CEconItemView *pItem, const char *szSlotFilter )
	{
		const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
		if ( !pDef || !szSlotFilter || !*szSlotFilter )
			return false;

		for ( int iTeam = 0; iTeam < LOADOUT_COUNT; ++iTeam )
		{
			const int nSlot = pDef->GetLoadoutSlot( iTeam );
			if ( nSlot >= 0 && nSlot < LOADOUT_POSITION_COUNT &&
				 !V_stricmp( g_szLoadoutStringsSubPositions[ nSlot ], szSlotFilter ) )
			{
				return true;
			}
		}

		// Fall back to the schema key; covers items the loadout tables do not map to a slot.
		KeyValues *pKV = pDef->GetRawDefinition();
		return pKV && !V_stricmp( pKV->GetString( "item_sub_position", "" ), szSlotFilter );
	}

	bool Helper_IsLoadoutTeamToken( const char *szToken )
	{
		return !V_stricmp( szToken, "ct" ) || !V_stricmp( szToken, "t" ) || !V_stricmp( szToken, "noteam" ) ||
			   !V_stricmp( szToken, "counter-terrorists" ) || !V_stricmp( szToken, "terrorists" );
	}
}

CInventoryFilters::CInventoryFilters( const char *szFilterString )
{
	m_nTeamFilter = 0;

	if ( !szFilterString || !*szFilterString )
		return;

	CUtlVector< CUtlString > vecTokens;
	V_SplitString( szFilterString, ",", vecTokens );

	FOR_EACH_VEC( vecTokens, i )
	{
		const char *szToken = vecTokens[ i ].Get();
		if ( !szToken || !*szToken )
			continue;

		// "<capability>:<itemid>" - the local (Route-A) build has no capability back end.
		if ( strchr( szToken, ':' ) )
			continue;

		// [CSGO2019] Restored from the official parser (client_panorama.dll sub_10527160): "t"
		// stores team 2, "ct" stores team 3, and the verdict below enforces it.
		if ( Helper_IsLoadoutTeamToken( szToken ) )
		{
			if ( !V_stricmp( szToken, "ct" ) || !V_stricmp( szToken, "counter-terrorists" ) )
				m_nTeamFilter = TEAM_CT;
			else if ( !V_stricmp( szToken, "t" ) || !V_stricmp( szToken, "terrorists" ) )
				m_nTeamFilter = TEAM_TERRORIST;
			continue;
		}

		m_vecSlotFilters.AddToTail( vecTokens[ i ] );
	}

	vecTokens.Purge();
}

bool CInventoryFilters::BShouldFilterItem( const CEconItemView *pItem ) const
{
	// [CSGO2019] Restored from the official client (sub_105274D0): the team the filter string
	// asked for is compared against the definition's GetUsedByTeam(). A definition that belongs
	// to exactly one team is hidden in the other team's lists; team-agnostic items
	// (GetUsedByTeam() == 0, e.g. music kits, graffiti) stay visible.
	const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
	if ( m_nTeamFilter > 0 && pDef )
	{
		const int nItemTeam = pDef->GetUsedByTeam();
		if ( nItemTeam > 0 && nItemTeam != m_nTeamFilter )
			return true;
	}

	// Nothing we understand was asked for -> keep every item visible.
	if ( m_vecSlotFilters.Count() == 0 )
		return false;

	FOR_EACH_VEC( m_vecSlotFilters, i )
	{
		if ( Helper_ItemMatchesSlotFilter( pItem, m_vecSlotFilters[ i ].Get() ) )
			return false;
	}

	return true;
}
