//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Store -- generated from _official_api_730/api_spec.json.
// JS global object: StoreAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Store.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_STORE_H
#define UICOMPONENT_STORE_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Store : public CUiComponentGlobalInstanceHelper< CUiComponent_Store >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Store );

public:
	void PurchaseItemWithStaticAttrValue( const char * arg0, int arg1 );
	void GetStoreItemOriginalPriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStoreItemSalePriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStoreItemPercentReductionByAttr( const v8::FunctionCallbackInfo< v8::Value > &args );
	int GetStoreItemCount(  );
	const char * GetStoreItemByIndex( int arg0 );
	bool IsBundle( uint64 arg0 );
	int GetBundleItemCount( uint64 arg0 );
	const char * GetBundleItemByIndex( uint64 arg0, int arg1 );
	bool IsItemNew( uint64 arg0 );
	const char * GetStoreItemName_Underscores( uint64 arg0 );
	void GetStoreItemOriginalPrice( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStoreItemSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStoreItemsSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetStoreItemPercentReduction( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StoreItemPurchase( const char * arg0 );
	void StoreProceedAfterCheckoutConfirmation(  );
	int GetBannerEntryCount(  );
	int GetExpirationTimeForItem( uint64 arg0 );
	uint16 GetBannerEntryDefIdx( int arg0 );
	const char * GetBannerEntryCustomFormatString( int arg0 );
	bool IsBannerEntryMarketLink( int arg0 );
	bool PurchaseKeyAndOpenCrate( uint64 arg0 );
	int GetSecondsUntilTimestamp( uint32 arg0 );
	void OpenStoreToItem( uint64 arg0 );
	void RecordUIEvent( const char * arg0 );
	bool RequestStoreLayout(  );
	int GetStoreCartItemLimit(  );
	bool BStoreDisabledInBetaMode(  );
	const char * GetAccountWalletBalance(  );
	void OpenAccountWalletAddFundsURL(  );
	void GetStoreLayoutObject( const v8::FunctionCallbackInfo< v8::Value > &args );
};

#endif // UICOMPONENT_STORE_H
