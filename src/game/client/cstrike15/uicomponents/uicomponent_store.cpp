//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Store -- generated from _official_api_730/api_spec.json.
// JS global object: StoreAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_store.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "cstrike15_item_inventory.h"
#include "cstrike15/offline_inventory.h"
#include "cstrike15/offline_inventory_store_catalog.h"
#include "econ_item_view_helpers.h"
#include <cmath>
#include <vector>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

DECLARE_PANORAMA_EVENT1( PanoramaComponent_Store_PurchaseCompleted, const char * );
DEFINE_PANORAMA_EVENT( PanoramaComponent_Store_PurchaseCompleted );

namespace
{
	const int kOfflineStoreCartLimit=20;
	bool StoreDecimal( const char *text, uint64 &id )
	{
		id=0;
		if ( !text || !*text ) return false;
		for ( const char *p=text; *p; ++p )
		{
			if ( *p<'0' || *p>'9' ) return false;
			const uint64 digit=uint64(*p-'0');
			if ( id>(~uint64(0)-digit)/10 ) return false;
			id=id*10+digit;
		}
		return id!=0;
	}
	uint64 StoreItemID( const v8::Local<v8::Value> &value )
	{
		if ( value.IsEmpty() ) return 0;
		if ( value->IsString() )
		{
			v8::String::Utf8Value text(value); uint64 id=0;
			return *text && text.length() == V_strlen(*text) && StoreDecimal(*text,id) ? id : 0;
		}
		if ( value->IsNumber() )
		{
			const double number=value->NumberValue();
			if ( std::isfinite(number) && number>0 && number<=9007199254740991.0 && floor(number)==number ) return uint64(number);
		}
		return 0;
	}
	uint16 StoreDefinition( uint64 id )
	{
		if ( !id || !GetItemSchema() ) return 0;
		if ( CombinedItemIdIsDefIndexAndPaint(id) )
		{
			const uint16 definition=CombinedItemIdGetDefIndex(id);
			return id==CombinedItemIdMakeFromDefIndexAndPaint(definition,0) ? definition : 0;
		}
		if ( id<=65535 ) return GetItemSchema()->GetItemDefinition(uint32(id)) ? uint16(id) : 0;
		CPlayerInventory *inventory=InventoryManager()->GetLocalInventory();
		const CEconItemView *item=inventory ? inventory->GetInventoryItemByItemID(id) : NULL;
		return item && item->IsValid() ? item->GetItemIndex() : 0;
	}
	const OfflineStoreEntry *StoreEntry( uint64 id )
	{
		const uint16 definition=StoreDefinition(id);
		const OfflineStoreEntry *entry=definition ? OfflineInventoryStoreFind(definition) : NULL;
		return entry && OfflineInventoryCanPurchaseStoreItem(CombinedItemIdMakeFromDefIndexAndPaint(definition,0)) ? entry : NULL;
	}
	bool StoreQuantity( const v8::FunctionCallbackInfo<v8::Value> &args, int index, int &count )
	{
		if ( args.Length()<=index || !args[index]->IsNumber() ) return false;
		const double quantity=args[index]->NumberValue();
		if ( !std::isfinite(quantity) || quantity<1 || quantity>kOfflineStoreCartLimit || floor(quantity)!=quantity ) return false;
		count=int(quantity); return true;
	}
	void StorePrice( const v8::FunctionCallbackInfo<v8::Value> &args, const OfflineStoreEntry *entry, int count, bool sale )
	{
		char text[64]={0};
		if ( entry && count>0 )
		{
			const uint64 cents=uint64(sale ? entry->sale : entry->original)*uint64(count);
			V_snprintf(text,sizeof(text),"$%llu.%02u",cents/100,uint32(cents%100));
		}
		args.GetReturnValue().Set(v8::String::NewFromUtf8(args.GetIsolate(),text));
	}
	void StoreReduction( const v8::FunctionCallbackInfo<v8::Value> &args, const OfflineStoreEntry *entry )
	{
		char text[32]={0};
		if ( entry && entry->original && entry->sale<entry->original )
			V_snprintf(text,sizeof(text),"-%u%%",uint32((uint64(entry->original-entry->sale)*100)/entry->original));
		args.GetReturnValue().Set(v8::String::NewFromUtf8(args.GetIsolate(),text));
	}
	const OfflineStoreEntry *StoreEntryByAttribute( const char *name, double value )
	{
		if ( !name || !*name || !std::isfinite(value) || !GetItemSchema() ) return NULL;
		const CEconItemAttributeDefinition *attribute=GetItemSchema()->GetAttributeDefinitionByName(name);
		if ( !attribute || !attribute->GetAttributeType() ) return NULL;
		const OfflineStoreEntry *found=NULL;
		for ( int i=0; i<OfflineInventoryStoreCount(); ++i )
		{
			const OfflineStoreEntry *entry=OfflineInventoryStoreAt(i);
			const uint64 id=CombinedItemIdMakeFromDefIndexAndPaint(entry->definition,0);
			if ( !StoreEntry(id) ) continue;
			const CEconItemView *item=CEconItemView::FindOrCreateEconItemViewForItemID(id);
			uint32 bits=0;
			if ( !item || !item->IsValid() || !item->FindAttribute(attribute,&bits) ) continue;
			bool matches=false;
			if ( attribute->IsStoredAsInteger() ) matches=value>=0 && value<=4294967295.0 && floor(value)==value && bits==uint32(value);
			else { float number=0; V_memcpy(&number,&bits,sizeof(number)); matches=std::isfinite(number) && double(number)==value; }
			if ( !matches ) continue;
			if ( found ) return NULL; // An ambiguous attribute cannot authorize a different purchase.
			found=entry;
		}
		return found;
	}
	const OfflineStoreEntry *StoreAttributeArg( const v8::FunctionCallbackInfo<v8::Value> &args )
	{
		if ( args.Length()<2 || !args[0]->IsString() || !args[1]->IsNumber() ) return NULL;
		v8::String::Utf8Value name(args[0]);
		return *name && name.length() == V_strlen(*name) ? StoreEntryByAttribute(*name,args[1]->NumberValue()) : NULL;
	}
	bool StoreCart( const char *text, std::vector<const OfflineStoreEntry *> &items )
	{
		if ( !text || !*text || V_strlen(text)>kOfflineStoreCartLimit*21 ) return false;
		const char *p=text;
		while ( *p )
		{
			char token[32]; size_t length=0;
			while ( *p && *p!=',' && length<sizeof(token)-1 ) token[length++]=*p++;
			token[length]=0; uint64 id=0;
			if ( !StoreDecimal(token,id) || items.size()>=kOfflineStoreCartLimit ) return false;
			const OfflineStoreEntry *entry=StoreEntry(id);
			if ( !entry ) return false;
			items.push_back(entry);
			if ( *p==',' ) { ++p; if ( !*p ) return false; }
			else if ( *p ) return false;
		}
		return !items.empty();
	}
}

// Delivery is reported only after the offline adapter has confirmed the saved
// item. The original popup expects one owned item-ID string, not a transaction.
void NotifyOfflineInventoryStoreItemGranted( uint64 itemID )
{
#if defined(PANORAMA_ENABLE)
	if ( !itemID || !panorama::UIEngine() ) return;
	char text[32]; V_snprintf(text,sizeof(text),"%llu",itemID);
	panorama::DispatchEvent(PanoramaComponent_Store_PurchaseCompleted(),NULL,(const char *)text);
#endif
}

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

void CUiComponent_Store::PurchaseItemWithStaticAttrValue( const char * arg0, int arg1 )
{
	const OfflineStoreEntry *entry=StoreEntryByAttribute(arg0,double(arg1));
	if ( !entry ) return;
	char id[32]; V_snprintf(id,sizeof(id),"%llu",CombinedItemIdMakeFromDefIndexAndPaint(entry->definition,0));
	StoreItemPurchase(id);
}

void CUiComponent_Store::GetStoreItemOriginalPriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	StorePrice(args,StoreAttributeArg(args),1,false);
}

void CUiComponent_Store::GetStoreItemSalePriceByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	StorePrice(args,StoreAttributeArg(args),1,true);
}

void CUiComponent_Store::GetStoreItemPercentReductionByAttr( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	StoreReduction(args,StoreAttributeArg(args));
}

int CUiComponent_Store::GetStoreItemCount(  )
{
	int count=0;
	for ( int i=0; i<OfflineInventoryStoreCount(); ++i )
		if ( StoreEntry(CombinedItemIdMakeFromDefIndexAndPaint(OfflineInventoryStoreAt(i)->definition,0)) ) ++count;
	return count;
}

const char * CUiComponent_Store::GetStoreItemByIndex( int arg0 )
{
	static char id[32]; id[0]=0;
	if ( arg0<0 ) return id;
	for ( int i=0; i<OfflineInventoryStoreCount(); ++i )
	{
		const uint64 faux=CombinedItemIdMakeFromDefIndexAndPaint(OfflineInventoryStoreAt(i)->definition,0);
		if ( StoreEntry(faux) && arg0--==0 ) { V_snprintf(id,sizeof(id),"%llu",faux); break; }
	}
	return id;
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

const char * CUiComponent_Store::GetStoreItemName_Underscores( uint64 arg0 )
{
	static char name[256]; name[0]=0;
	const OfflineStoreEntry *entry=StoreEntry(arg0);
	const CEconItemDefinition *definition=entry ? GetItemSchema()->GetItemDefinition(entry->definition) : NULL;
	if ( definition && definition->GetDefinitionName() )
	{
		V_strncpy(name,definition->GetDefinitionName(),sizeof(name));
		for ( char *p=name; *p; ++p ) if ( *p==' ' ) *p='_';
	}
	return name;
}

void CUiComponent_Store::GetStoreItemOriginalPrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int count=0;
	const OfflineStoreEntry *entry=args.Length()>=2 && StoreQuantity(args,1,count) ? StoreEntry(StoreItemID(args[0])) : NULL;
	StorePrice(args,entry,count,false);
}

void CUiComponent_Store::GetStoreItemSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	int count=0;
	const OfflineStoreEntry *entry=args.Length()>=2 && StoreQuantity(args,1,count) ? StoreEntry(StoreItemID(args[0])) : NULL;
	StorePrice(args,entry,count,true);
}

void CUiComponent_Store::GetStoreItemsSalePrice( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	std::vector<const OfflineStoreEntry *> items;
	char price[64]={0};
	if ( args.Length() && args[0]->IsString() )
	{
		v8::String::Utf8Value text(args[0]);
		if ( *text && text.length() == V_strlen(*text) && StoreCart(*text,items) )
		{
			uint64 cents=0; for ( size_t i=0; i<items.size(); ++i ) cents+=items[i]->sale;
			V_snprintf(price,sizeof(price),"$%llu.%02u",cents/100,uint32(cents%100));
		}
	}
	args.GetReturnValue().Set(v8::String::NewFromUtf8(args.GetIsolate(),price));
}

void CUiComponent_Store::GetStoreItemPercentReduction( const v8::FunctionCallbackInfo< v8::Value > &args )
{
	StoreReduction(args,args.Length() ? StoreEntry(StoreItemID(args[0])) : NULL);
}

void CUiComponent_Store::StoreItemPurchase( const char * arg0 )
{
	std::vector<const OfflineStoreEntry *> items;
	if ( !StoreCart(arg0,items) ) { Warning("[offline store] unsupported or invalid cart\n"); return; }
	// Match the local csgo_gc: initialization gives the items, no wallet debit.
	CUtlString request;
	for ( size_t i=0; i<items.size(); ++i )
	{
		if ( i ) request+=",";
		request+=CFmtStr("%llu",CombinedItemIdMakeFromDefIndexAndPaint(items[i]->definition,0));
	}
	if ( !OfflineInventoryStorePurchase(request.Get()) ) Warning("[offline store] purchase not queued; inventory busy or unavailable\n");
}

void CUiComponent_Store::StoreProceedAfterCheckoutConfirmation(  )
{
	// The local GC grants at purchase initialization; there is no payment step.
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

int CUiComponent_Store::GetStoreCartItemLimit(  )
{
	return kOfflineStoreCartLimit;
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

