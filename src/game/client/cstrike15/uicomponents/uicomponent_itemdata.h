//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_ItemData -- generated from _official_api_730/api_spec.json.
// JS global object: ItemDataAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_ItemData.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_ITEMDATA_H
#define UICOMPONENT_ITEMDATA_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_ItemData : public CUiComponentGlobalInstanceHelper< CUiComponent_ItemData >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_ItemData );

public:
	void GetItemInventoryImage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OpenStoreToItem( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemRarityColor( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemRarity( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemSelectSound( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemMoveSound( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSlotSubPosition( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_ITEMDATA_H
