//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_ItemData -- generated from _official_api_730/api_spec.json.
// JS global object: ItemDataAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_itemdata.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "uicomponent_store.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// [CSGO2019] The ItemData variants of these APIs take a numeric item id (see the official
// handlers, e.g. sub_10531790 / sub_10549C80); resolve it to the econ item view / definition.
namespace
{
	uint64 ItemDataJS_ToItemID( const v8::Local< v8::Value > &value )
	{
		return value->IsNumber() ? ( uint64 )value->IntegerValue() : 0;
	}

	const CEconItemView *ItemDataJS_ResolveItemView( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		const uint64 nItemID = args.Length() > 0 ? ItemDataJS_ToItemID( args[ 0 ] ) : 0;
		if ( !nItemID )
			return NULL;

		const CEconItemView *pItem = CEconItemView::FindOrCreateEconItemViewForItemID( nItemID );
		return ( pItem && pItem->IsValid() ) ? pItem : NULL;
	}

	const GameItemDefinition_t *ItemDataJS_ResolveItemDef( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		const CEconItemView *pItem = ItemDataJS_ResolveItemView( args );
		const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
		return ( pDef && pDef->GetDefinitionIndex() != 0 ) ? pDef : NULL;
	}
}

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_ItemData )
SF_COMPONENT_API_DEF_END( CUiComponent_ItemData )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_ItemData )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_ItemData, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_ItemData, description )
#include "uicomponent_itemdata.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_ItemData )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_ItemData, ItemData, "ItemData (generated placeholders)" )

CUiComponent_ItemData::CUiComponent_ItemData()
{
}

CUiComponent_ItemData::~CUiComponent_ItemData()
{
}

void CUiComponent_ItemData::GetItemInventoryImage( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored from the official build-730 client_panorama.dll (sub_10531790 /
	// sub_10549C80, the ItemData registration of "GetItemInventoryImage"): the JS side passes a
	// numeric item id, the engine resolves it to an econ item view and returns that item's
	// inventory image name.
	const uint64 nItemID = ( args.Length() > 0 && args[ 0 ]->IsNumber() ) ? ( uint64 )args[ 0 ]->IntegerValue() : 0;
	const CEconItemView *pItem = nItemID ? CEconItemView::FindOrCreateEconItemViewForItemID( nItemID ) : NULL;
	const char *szImageName = ( pItem && pItem->IsValid() ) ? pItem->GetInventoryImage() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szImageName ? szImageName : "" ) );
}

void CUiComponent_ItemData::GetItemName( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetItemName (official ItemData handler
	// sub_105499B0): the item view's display name.
	char szName[ 256 ] = { 0 };
	if ( const CEconItemView *pItem = ItemDataJS_ResolveItemView( args ) )
		pItem->GetItemDisplayNameUtf8( szName, sizeof( szName ) );
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szName ) );
}

void CUiComponent_ItemData::GetItemDescription( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Official (sub_10549B10) returns the definition's description for a single
	// argument, and builds the full attribute description (CEconItemDescription) for two.
	// Neither accessor exists in this dump (the partner depot removed the econ description
	// class), so this stays a placeholder - same gap as CEconItemView::EnsureDescriptionIsBuilt.
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), "" ) );
}

void CUiComponent_ItemData::OpenStoreToItem( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored from the official build-730 client_panorama.dll (sub_10549D10): take
	// the numeric item id and forward it to the store component (the official handler calls the
	// store object's vtable+44 with the id and three "open" flags).
	const uint64 nItemID = ( args.Length() > 0 && args[ 0 ]->IsNumber() ) ? ( uint64 )args[ 0 ]->IntegerValue() : 0;
	if ( CUiComponent_Store *pStore = CUiComponent_Store::GetInstance() )
		pStore->OpenStoreToItem( nItemID );
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_ItemData::GetItemRarityColor( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetItemRarityColor (official ItemData handler
	// sub_10549D50): the schema's rarity color string for the item's rarity.
	const char *szColor = "";
	if ( const CEconItemView *pItem = ItemDataJS_ResolveItemView( args ) )
	{
		if ( const char *szRarityColor = GetItemSchema()->GetRarityColor( ( uint8 )pItem->GetRarity() ) )
			szColor = szRarityColor;
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szColor ) );
}

void CUiComponent_ItemData::GetItemTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetItemTeam (official ItemData handler
	// sub_1054A060): "ct" / "t" / "any" - the JS side lower-cases it into
	// "csgo_inventory_team_<...>" tokens.
	const char *szResult = "any";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		const bool bCT = pDef->CanBeUsedByTeam( TEAM_CT );
		const bool bT = pDef->CanBeUsedByTeam( TEAM_TERRORIST );
		if ( bCT && !bT )
			szResult = "ct";
		else if ( bT && !bCT )
			szResult = "t";
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szResult ) );
}

void CUiComponent_ItemData::GetItemRarity( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetItemRarity (official ItemData handler
	// sub_10549F10): the item view's rarity index.
	int nRarity = 0;
	if ( const CEconItemView *pItem = ItemDataJS_ResolveItemView( args ) )
		nRarity = pItem->GetRarity();
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), nRarity ) );
}

void CUiComponent_ItemData::GetItemSelectSound( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored from the official build-730 client_panorama.dll (ItemData handler
	// sub_1054A170): the definition's "mouse_pressed_sound" schema string.
	const char *szSound = "";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSound = pKV->GetString( "mouse_pressed_sound", "" );
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szSound ) );
}

void CUiComponent_ItemData::GetItemMoveSound( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Restored from the official build-730 client_panorama.dll (ItemData handler
	// sub_1054A210): the definition's "drop_sound" schema string.
	const char *szSound = "";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSound = pKV->GetString( "drop_sound", "" );
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szSound ) );
}

void CUiComponent_ItemData::GetItemType( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetItemType (official ItemData handler
	// sub_1054A2B0): return the definition's item_type_name token.
	const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args );
	const char *szTypeName = pDef ? pDef->GetItemTypeName() : NULL;
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szTypeName ? szTypeName : "" ) );
}

void CUiComponent_ItemData::GetSlot( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetSlot (official ItemData handler
	// sub_1054A4C0): the definition's "item_slot" schema string ("rifle", "secondary", ...).
	const char *szSlot = "";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSlot = pKV->GetString( "item_slot", "" );
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szSlot ) );
}

void CUiComponent_ItemData::GetSlotSubPosition( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [CSGO2019] Same as the inventory component's GetSlotSubPosition (official ItemData handler
	// sub_1054A560): read "item_sub_position" from the definition's keyvalues.
	const char *szSubPosition = "";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		KeyValues *pKV = pDef->GetRawDefinition();
		if ( pKV )
			szSubPosition = pKV->GetString( "item_sub_position", "" );
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szSubPosition ) );
}

