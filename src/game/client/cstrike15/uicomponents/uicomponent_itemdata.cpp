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
#include "cstrike15_item_inventory.h"
#include "econ_item_description.h"
#include "vgui/ILocalize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// Official build-730 client_panorama.dll 105499B0..1054A560: ItemData takes
// numeric definition indices, optionally followed by a paint kit, not owned IDs.
namespace
{
	const GameItemDefinition_t *ItemDataJS_ResolveItemDef( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		const int nDefinition = args.Length() && args[ 0 ]->IsNumber() ? args[ 0 ]->Int32Value() : 0;
		return nDefinition > 0 ? dynamic_cast< const GameItemDefinition_t * >( GetItemSchema()->GetItemDefinition( nDefinition ) ) : NULL;
	}

	const CEconItemView *ItemDataJS_ResolveItemView( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		const GameItemDefinition_t *pDefinition = ItemDataJS_ResolveItemDef( args );
		if ( !pDefinition || !InventoryManager() )
			return NULL;

		const int nPaint = args.Length() > 1 && args[ 1 ]->IsNumber() ? args[ 1 ]->Int32Value() : 0;
		// The reference factory dereferences sticker-kit data for these definitions.
		// Validate raw JS input before it can create a reference item.
		const char *pszDefinition = pDefinition->GetDefinitionName();
		if ( nPaint > 0 && pszDefinition &&
			( !V_strcmp( pszDefinition, "sticker" ) || !V_strcmp( pszDefinition, "spray" ) || !V_strcmp( pszDefinition, "spraypaint" ) ) &&
			!GetItemSchema()->GetStickerKitDefinition( nPaint ) )
			return NULL;
		const CEconItemView *pItem = InventoryManager()->GetReferenceEconItem( pDefinition->GetDefinitionIndex(), nPaint, 0 );
		return ( pItem && pItem->IsValid() ) ? pItem : NULL;
	}

	int ItemDataJS_GetRarity( const v8::FunctionCallbackInfo< v8::Value > &args )
	{
		const GameItemDefinition_t *pDefinition = ItemDataJS_ResolveItemDef( args );
		if ( !pDefinition )
			return 0;
		const int nPaint = args.Length() > 1 && args[ 1 ]->IsNumber() ? args[ 1 ]->Int32Value() : 0;
		if ( nPaint )
		{
			const CPaintKit *pPaint = GetItemSchema()->GetPaintKitDefinition( nPaint );
			return pPaint ? EconRarity_CombinedItemAndPaintRarity( pDefinition->GetRarity(), pPaint->nRarity ) : pDefinition->GetRarity();
		}
		return pDefinition->IsBaseItem() ? 0 : pDefinition->GetRarity();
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
	// Official 10549C80 reads the definition's base icon, independent of paint.
	const GameItemDefinition_t *pDefinition = ItemDataJS_ResolveItemDef( args );
	const char *szImageName = pDefinition ? pDefinition->GetInventoryImage() : NULL;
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
	// Official build-730 client_panorama.dll 10549B10: definition index, then
	// optional paint-kit index. A zero/absent paint index returns the raw token.
	const int nDefinition = args.Length() && args[ 0 ]->IsNumber() ? args[ 0 ]->Int32Value() : 0;
	const int nPaint = args.Length() > 1 && args[ 1 ]->IsNumber() ? args[ 1 ]->Int32Value() : 0;
	const CEconItemDefinition *pDefinition = GetItemSchema()->GetItemDefinition( nDefinition );
	if ( !nPaint )
	{
		const char *pszDescription = pDefinition ? pDefinition->GetItemDesc() : NULL;
		args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), pszDescription ? pszDescription : "" ) );
		return;
	}

	locchar_t wszDescription[ 4096 ] = {};
	const CEconItemView *pItem = ItemDataJS_ResolveItemView( args );
	if ( pItem && pItem->IsValid() )
		FormatEconItemDescriptionHTML( *pItem->GetDescription(), wszDescription, ARRAYSIZE( wszDescription ), ~uint32( kDescLineFlag_Scorecard ) );
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )wszDescription ) );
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
	const char *szColor = "";
	if ( ItemDataJS_ResolveItemDef( args ) )
	{
		const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinition( ItemDataJS_GetRarity( args ) );
		if ( !pRarity )
			pRarity = GetItemSchema()->GetRarityDefinition( 0 );
		if ( pRarity )
			szColor = GetHexColorForAttribColor( pRarity->GetAttribColor() );
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szColor ) );
}

void CUiComponent_ItemData::GetItemTeam( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 1054A060 returns the localization token, including its prefix.
	const char *szResult = "#CSGO_Inventory_Team_Any";
	if ( const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args ) )
	{
		const bool bCT = pDef->CanBeUsedByTeam( TEAM_CT );
		const bool bT = pDef->CanBeUsedByTeam( TEAM_TERRORIST );
		if ( bCT && !bT )
			szResult = "#CSGO_Inventory_Team_CT";
		else if ( bT && !bCT )
			szResult = "#CSGO_Inventory_Team_T";
	}
	args.GetReturnValue().Set( v8::String::NewFromUtf8( args.GetIsolate(), szResult ) );
}

void CUiComponent_ItemData::GetItemRarity( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// Official 10549F10 combines definition and paint rarity; base items are stock.
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), ItemDataJS_GetRarity( args ) ) );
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
	// Official 1054A2B0 returns localized rarity + item type, not the raw type token.
	const GameItemDefinition_t *pDef = ItemDataJS_ResolveItemDef( args );
	wchar_t wszType[ 256 ] = {};
	if ( pDef && g_pVGuiLocalize )
	{
		const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinition( ItemDataJS_GetRarity( args ) );
		const wchar_t *pType = g_pVGuiLocalize->Find( pDef->GetItemTypeName() );
		const char *szRarityToken = pRarity ? ( StringHasPrefix( pDef->GetDefinitionName(), "weapon_" ) ? pRarity->GetWepLocKey() : pRarity->GetLocKey() ) : "";
		if ( pRarity && !V_strcmp( pDef->GetRawDefinition()->GetString( "item_sub_position", "" ), "customplayer" ) )
		{
			KeyValues *raw = static_cast<const IEconItemSchema *>( GetItemSchema() )->GetRawDefinition();
			KeyValues *rarities = raw ? raw->FindKey( "rarities" ) : NULL;
			KeyValues *rarity = rarities ? rarities->FindKey( pRarity->GetName() ) : NULL;
			if ( rarity ) szRarityToken = rarity->GetString( "loc_key_character", szRarityToken );
		}
		const wchar_t *pRarityName = g_pVGuiLocalize->Find( szRarityToken );
		const wchar_t *pFormat = g_pVGuiLocalize->Find( "#RarityTypeDesc" );
		if ( pFormat )
			g_pVGuiLocalize->ConstructString( wszType, sizeof( wszType ), pFormat, 2, pRarityName ? pRarityName : L"", pType ? pType : L"" );
	}
	args.GetReturnValue().Set( v8::String::NewFromTwoByte( args.GetIsolate(), ( const uint16 * )wszType ) );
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

