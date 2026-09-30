//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Store -- generated from _official_api_730/api_spec.json.
// JS global object: StoreAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_store.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Store )
SF_COMPONENT_API_DEF_END( CUiComponent_Store )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Store )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Store, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Store, description )
#include "uicomponent_store.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Store )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Store, Store, "Store (generated placeholders)" )

CUiComponent_Store::CUiComponent_Store()
{
}

CUiComponent_Store::~CUiComponent_Store()
{
}

// [TODO RE]
void CUiComponent_Store::PurchaseItemWithStaticAttrValue( const char * arg0, int arg1 )
{
	// [TODO RE] placeholder body
}

void CUiComponent_Store::GetStoreItemOriginalPriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Store::GetStoreItemSalePriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Store::GetStoreItemPercentReductionByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

// [TODO RE]
int CUiComponent_Store::GetStoreItemCount(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Store::GetStoreItemByIndex( int arg0 )
{
	return ""; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Store::IsBundle( uint64 arg0 )
{
	return false; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Store::GetBundleItemCount( uint64 arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Store::GetBundleItemByIndex( uint64 arg0, int arg1 )
{
	return ""; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Store::IsItemNew( uint64 arg0 )
{
	return false; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Store::GetStoreItemName_Underscores( uint64 arg0 )
{
	return ""; // [TODO RE]
}

void CUiComponent_Store::GetStoreItemOriginalPrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Store::GetStoreItemSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Store::GetStoreItemsSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

void CUiComponent_Store::GetStoreItemPercentReduction( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Int32::New( args.GetIsolate(), 0 ) );
}

// [TODO RE]
void CUiComponent_Store::StoreItemPurchase( const char * arg0 )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
void CUiComponent_Store::StoreProceedAfterCheckoutConfirmation(  )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
int CUiComponent_Store::GetBannerEntryCount(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Store::GetExpirationTimeForItem( uint64 arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
uint16 CUiComponent_Store::GetBannerEntryDefIdx( int arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Store::GetBannerEntryCustomFormatString( int arg0 )
{
	return ""; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Store::IsBannerEntryMarketLink( int arg0 )
{
	return false; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Store::PurchaseKeyAndOpenCrate( uint64 arg0 )
{
	return false; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Store::GetSecondsUntilTimestamp( uint32 arg0 )
{
	return 0; // [TODO RE]
}

// [TODO RE]
void CUiComponent_Store::OpenStoreToItem( uint64 arg0 )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
void CUiComponent_Store::RecordUIEvent( const char * arg0 )
{
	// [TODO RE] placeholder body
}

// [TODO RE]
bool CUiComponent_Store::RequestStoreLayout(  )
{
	return false; // [TODO RE]
}

// [TODO RE]
int CUiComponent_Store::GetStoreCartItemLimit(  )
{
	return 0; // [TODO RE]
}

// [TODO RE]
bool CUiComponent_Store::BStoreDisabledInBetaMode(  )
{
	return false; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Store::GetAccountWalletBalance(  )
{
	return ""; // [TODO RE]
}

// [TODO RE]
void CUiComponent_Store::OpenAccountWalletAddFundsURL(  )
{
	// [TODO RE] placeholder body
}

void CUiComponent_Store::GetStoreLayoutObject( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	// [TODO RE] placeholder return
	args.GetReturnValue().Set( v8::Object::New( args.GetIsolate() ) );
}

