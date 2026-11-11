// Included inside offline_inventory_client.inc's anonymous namespace.
// Selection follows the local csgo_gc case-opening implementation. Hidden pools
// must be supplied locally; never turn a missing rare pool into a gun-only case.
#include "offline_inventory_reward_metadata.h"
#include "offline_inventory_kit_types.h"
#include "offline_inventory_store_catalog.h"

struct OfflineRewardEntry
{
	item_list_entry_t item;
	int rarity;
	bool unusual;
	float minWear, maxWear;
};

static const CStickerKit *OfflineValidStickerKit( uint32 id )
{
	const CStickerKit *kit=id && id<=65535 ? GetItemSchema()->GetStickerKitDefinition(id) : NULL;
	// Graffiti shares sticker_kits and material/image paths in the 2019 schema.
	if ( !kit || !*kit->sMaterialPath.String() || OfflineInventoryIsGraffitiKit(kit) ) return NULL;
	return kit;
}

static const CStickerKit *OfflineValidSprayKit( uint32 id )
{
	const CStickerKit *kit=id && id<=65535 ? GetItemSchema()->GetStickerKitDefinition(id) : NULL;
	return OfflineInventoryIsGraffitiKit(kit) ? kit : NULL;
}

static bool OfflineRewardAttributeValue( OfflineInventoryReward &reward, const char *name, uint32 value )
{
	const CEconItemAttributeDefinition *attribute=GetItemSchema()->GetAttributeDefinitionByName(name);
	if ( !attribute || !attribute->IsStoredAsInteger() || !attribute->GetAttributeType() ) return false;
	const uint32 index=attribute->GetDefinitionIndex();
	for ( size_t i=0; i<reward.attributes.size(); ++i )
		if ( reward.attributes[i].index==index ) return reward.attributes[i].bits==value && !reward.attributes[i].floating;
	reward.attributes.push_back(OfflineRewardAttribute(index,value));
	return true;
}

static bool OfflineRewardRandomPaintSeed( OfflineInventoryReward &reward, const item_list_entry_t &item )
{
	if ( !item.m_nPaintKit ) return true;
	if ( item.m_nStickerKit || item.m_nMusicKit
		|| reward.faux!=CombinedItemIdMakeFromDefIndexAndPaint(item.m_nItemDef,item.m_nPaintKit) ) return false;
	const CEconItemAttributeDefinition *definition=GetItemSchema()->GetAttributeDefinitionByName("set item texture seed");
	if ( !definition || definition->GetDefinitionIndex()!=7 || !definition->IsStoredAsFloat() || !definition->GetAttributeType() ) return false;
	for ( size_t i=0; i<reward.attributes.size(); ++i )
		if ( reward.attributes[i].index==7 ) return OfflineRewardPaintSeedValid(reward.attributes[i]);
	// Match the local GC's uniform integer range, stored as legacy float bits.
	// The reservation is durable before the container/key command is published.
	const float seed=float(RandomInt(0,1000)); uint32 bits=0;
	V_memcpy(&bits,&seed,sizeof(bits));
	reward.attributes.push_back(OfflineRewardAttribute(7,bits,true));
	return OfflineRewardPaintSeedValid(reward.attributes.back());
}

static bool OfflineRewardCommodityPin( const CEconItemDefinition *definition )
{
	if ( !definition || !definition->GetRawDefinition() ) return false;
	const char *itemClass=definition->GetItemClass();
	KeyValues *raw=definition->GetRawDefinition();
	return itemClass && !V_strcmp(itemClass,"collectible_item")
		&& !V_strncmp(raw->GetString("name"),"Commodity Pin - ",16)
		&& !V_strcmp(raw->GetString("item_slot"),"flair0")
		&& !V_strcmp(raw->GetString("item_quality"),"unique");
}

static bool OfflineRewardPaintEntry( const item_list_entry_t &item, bool unusual, OfflineRewardEntry &out )
{
	if ( item.m_nStickerKit )
	{
		const CStickerKit *kit=item.m_nItemDef==1348 ? OfflineValidSprayKit(item.m_nStickerKit) : OfflineValidStickerKit(item.m_nStickerKit);
		const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(item.m_nItemDef);
		if ( unusual || item.m_bIsNestedList || (item.m_nItemDef!=1209 && item.m_nItemDef!=1348) || item.m_nPaintKit || item.m_nMusicKit
			|| !definition || !definition->GetRawDefinition() || !definition->GetRawDefinition()->GetBool("enabled",true)
			|| !kit || kit->nRarity<1 || kit->nRarity>7 ) return false;
		out.item=item; out.rarity=kit->nRarity; out.unusual=false; out.minWear=out.maxWear=0;
		return true;
	}
	if ( item.m_nMusicKit )
	{
		const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(item.m_nItemDef);
		if ( unusual || item.m_bIsNestedList || item.m_nItemDef!=1314 || item.m_nPaintKit || item.m_nMusicKit>65535
			|| !GetItemSchema()->GetMusicDefinition(item.m_nMusicKit) || !definition || !definition->GetRawDefinition()
			|| !definition->GetRawDefinition()->GetBool("enabled",true) || definition->GetRarity()<1 || definition->GetRarity()>7 ) return false;
		out.item=item; out.rarity=definition->GetRarity(); out.unusual=false; out.minWear=out.maxWear=0;
		return true;
	}
	if ( item.m_bIsNestedList
		|| item.m_nItemDef<=0 || item.m_nItemDef>65535 || item.m_nPaintKit<0 || item.m_nPaintKit>65535 ) return false;
	const CEconItemDefinition *def=GetItemSchema()->GetItemDefinition(item.m_nItemDef);
	if ( !def || !def->GetRawDefinition() || !def->GetRawDefinition()->GetBool("enabled",true) ) return false;
	const char *itemClass=def->GetItemClass();
	const bool knife=item.m_nItemDef>=500 && item.m_nItemDef<1000
		&& itemClass && !V_strncmp(itemClass,"weapon_",7);
	if ( !item.m_nPaintKit )
	{
		// Vanilla knives are real outcomes in the hidden knife pools.
		if ( !knife && (unusual || !OfflineRewardCommodityPin(def)) ) return false;
		out.minWear=out.maxWear=0;
		out.rarity=unusual ? 7 : def->GetRarity();
	}
	else
	{
		const CPaintKit *paint=GetItemSchema()->GetPaintKitDefinition(item.m_nPaintKit);
		if ( !paint || (!GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(item.m_nItemDef,item.m_nPaintKit,0))
			&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(item.m_nItemDef,item.m_nPaintKit,1))
			&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(item.m_nItemDef,item.m_nPaintKit,2))) ) return false;
		out.minWear=paint->flWearRemapMin; out.maxWear=paint->flWearRemapMax;
		if ( !IsFinite(out.minWear) || !IsFinite(out.maxWear) || out.minWear<0 || out.maxWear>1 || out.minWear>out.maxWear ) return false;
		out.rarity=unusual ? 7 : EconRarity_CombinedItemAndPaintRarity(def->GetRarity(),paint->nRarity);
	}
	if ( out.rarity<1 || out.rarity>7 ) return false;
	out.item=item; out.unusual=unusual;
	return true;
}

static void OfflineNormalizeWeaponRarity( CSOEconItem &item )
{
	if ( item.def_index()==1209 || item.def_index()==1348 || item.def_index()==1349 )
	{
		for ( int i=0; i<item.attribute_size(); ++i )
		{
			const CSOEconItemAttribute &attribute=item.attribute(i);
			if ( attribute.def_index()!=113 || attribute.has_value() || attribute.value_bytes().size()!=sizeof(uint32) ) continue;
			uint32 id=0; V_memcpy(&id,attribute.value_bytes().data(),sizeof(id));
			const CStickerKit *kit=item.def_index()==1209 ? OfflineValidStickerKit(id) : OfflineValidSprayKit(id);
			if ( kit ) item.set_rarity(kit->nRarity);
			return;
		}
		return;
	}
	const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(item.def_index());
	const bool character = definition &&
		!V_strcmp( definition->GetRawDefinition()->GetString( "item_sub_position", "" ), "customplayer" ) &&
		!definition->GetRawDefinition()->GetBool( "legacy_character", false );
	if ( definition && (item.def_index()==1314 || OfflineRewardCommodityPin(definition) || character) )
	{
		if ( definition->GetRarity()>=1 && definition->GetRarity()<=7 ) item.set_rarity(definition->GetRarity());
		return;
	}
	// Some backend rows use a paint-only rarity, ignoring the weapon's base
	// rarity. Correct the SO before both UI recipe matching and submission see it.
	// Rare knives/gloves keep the backend's special rarity and quality.
	if ( !item.def_index() || item.def_index()>=500 ) return;
	for ( int i=0; i<item.attribute_size(); ++i )
	{
		const CSOEconItemAttribute &attribute=item.attribute(i);
		if ( attribute.def_index()!=6 || attribute.has_value() || attribute.value_bytes().size()!=sizeof(float) ) continue;
		float paint;
		V_memcpy(&paint,attribute.value_bytes().data(),sizeof(paint));
		if ( !IsFinite(paint) || paint<1 || paint>65535 || paint!=float(int(paint)) ) return;
		item_list_entry_t input;
		input.m_nItemDef=item.def_index(); input.m_nPaintKit=int(paint);
		OfflineRewardEntry entry;
		if ( OfflineRewardPaintEntry(input,false,entry) ) item.set_rarity(entry.rarity);
		return;
	}
}

static KeyValues *OfflineRewardSchemaList( const char *name )
{
	KeyValues *raw=static_cast<const IEconItemSchema *>(GetItemSchema())->GetRawDefinition();
	if ( !raw || !name || !*name ) return NULL;
	// The 2019 schema contains several distinct client_loot_lists sections.
	FOR_EACH_TRUE_SUBKEY(raw,section)
	{
		if ( V_stricmp(section->GetName(),"client_loot_lists") ) continue;
		if ( KeyValues *list=section->FindKey(name) ) return list;
	}
	return NULL;
}

static KeyValues *OfflineRewardExtraList( KeyValues *extra, const char *name )
{
	// Accept both the GC example's multiple roots and a single wrapper root.
	for ( KeyValues *root=extra; root; root=root->GetNextKey() )
	{
		if ( !V_strcmp(root->GetName(),name) ) return root;
		if ( !V_strcmp(root->GetName(),"offline_inventory_unusual_loot_lists") )
			if ( KeyValues *list=root->FindKey(name) ) return list;
	}
	return NULL;
}

static bool OfflineRewardListMetadata( const char *name )
{
	return !V_strcmp(name,"public_list_contents") || !V_strcmp(name,"will_produce_stattrak")
		|| !V_strcmp(name,"contains_patches_representing_organizations")
		|| !V_strcmp(name,"contains_stickers_autographed_by_proplayers")
		|| !V_strcmp(name,"contains_stickers_representing_organizations")
		|| !V_strcmp(name,"limit_description_to_number_rnd");
}

static bool OfflineRewardFlatten( KeyValues *list, KeyValues *extra, bool unusual,
	CUtlVector<KeyValues *> &parents, CUtlVector<OfflineRewardEntry> &entries, bool &hasUnusual )
{
	if ( !list || parents.Count()>=64 || parents.Find(list)!=parents.InvalidIndex() ) return false;
	parents.AddToTail(list);
	bool valid=true;
	FOR_EACH_SUBKEY(list,key)
	{
		const char *name=key->GetName();
		if ( OfflineRewardListMetadata(name) ) continue;
		// These features require attributes/additional items the W/ST bridge
		// cannot express. Reject before consuming any container or materials.
		if ( key->GetDataType()==KeyValues::TYPE_NONE || !V_strcmp(name,"all_entries_as_additional_drops") ) { valid=false; break; }
		const float weight=key->GetFloat();
		// The installed 2019 client pools all use unit entries. The local GC
		// ignores these numbers; reject custom weighted pools rather than
		// silently claiming their authored weights are honored.
		if ( !IsFinite(weight) || weight!=1.0f ) { valid=false; break; }
		KeyValues *nested=OfflineRewardSchemaList(name);
		const bool nestedUnusual=unusual || V_strstr(name,"unusual")!=NULL;
		if ( !nested && nestedUnusual ) nested=OfflineRewardExtraList(extra,name);
		if ( nested )
		{
			if ( !OfflineRewardFlatten(nested,extra,nestedUnusual,parents,entries,hasUnusual) ) { valid=false; break; }
			continue;
		}
		// InitFromName does not report every unknown definition as an error;
		// validate the parsed definition/paint pair independently afterwards.
		item_list_entry_t item;
		OfflineRewardEntry entry;
		if ( !item.InitFromName(name) || !OfflineRewardPaintEntry(item,unusual,entry) || entries.Count()>=8192 ) { valid=false; break; }
		entries.AddToTail(entry);
		hasUnusual=hasUnusual || unusual;
	}
	parents.RemoveMultipleFromTail(1);
	return valid;
}

static bool OfflineRewardNameEndsWith( const char *name, const char *suffix )
{
	const int length=V_strlen(name), tail=V_strlen(suffix);
	return length>=tail && !V_strcmp(name+length-tail,suffix);
}

// Match explicit schema identities, never team-name guesses or a random MVP.
// Return the number of candidates so ambiguity cannot fall back to another finish.
static int OfflineRewardTournamentKit( uint32 event, uint32 team, uint32 player, const char *finish, uint32 &id )
{
	int count=0; id=0;
	for ( int i=0; i<GetItemSchema()->GetStickerKitDefinitionCount(); ++i )
	{
		const CStickerKit *kit=GetItemSchema()->GetStickerKitDefinitionByMapIndex(i);
		if ( !kit || uint32(kit->m_nEventID)!=event || uint32(kit->m_nEventTeamID)!=team
			|| uint32(kit->m_nPlayerID)!=player || !OfflineRewardNameEndsWith(kit->sName.String(),finish)
			|| !OfflineValidStickerKit(kit->nID) ) continue;
		id=kit->nID; ++count;
	}
	return count;
}

static bool OfflineRewardSouvenirStickers( const uint32 *values, OfflineInventoryReward &reward )
{
	if ( !values[0] || !values[1] || !values[2] || !values[3] || values[2]==values[3] ) return false;
	const uint32 event=values[0];
	uint32 host=0,team0=0,team1=0,player=0;
	int hosts=OfflineRewardTournamentKit(event,0,0,"_gold",host);
	// DreamHack 2014's schema has one event foil and gold team logos. Older
	// packages with several candidate emblems remain unsupported, not guessed.
	if ( !hosts && event==5 ) hosts=OfflineRewardTournamentKit(event,0,0,"_foil",host);
	if ( hosts!=1 || OfflineRewardTournamentKit(event,values[2],0,"_gold",team0)!=1
		|| OfflineRewardTournamentKit(event,values[3],0,"_gold",team1)!=1 ) return false;
	bool signatures=false;
	for ( int i=0; i<GetItemSchema()->GetStickerKitDefinitionCount(); ++i )
	{
		const CStickerKit *kit=GetItemSchema()->GetStickerKitDefinitionByMapIndex(i);
		if ( kit && uint32(kit->m_nEventID)==event && kit->m_nPlayerID
			&& OfflineRewardNameEndsWith(kit->sName.String(),"_gold") ) signatures=true;
	}
	if ( signatures || values[4] )
	{
		if ( !values[4] ) return false;
		uint32 other=0;
		const int first=OfflineRewardTournamentKit(event,values[2],values[4],"_gold",player);
		const int second=OfflineRewardTournamentKit(event,values[3],values[4],"_gold",other);
		if ( first+second!=1 ) return false;
		if ( second ) player=other;
	}
	// Identity is restored from the source match. This deterministic local slot
	// order does not claim the official GC's private random placement algorithm.
	reward.stickers.push_back(OfflineRewardSticker(0,host));
	reward.stickers.push_back(OfflineRewardSticker(1,team0));
	reward.stickers.push_back(OfflineRewardSticker(2,team1));
	if ( player ) reward.stickers.push_back(OfflineRewardSticker(3,player));
	return true;
}

static bool OfflineRewardSouvenir( const CEconItemView *source, OfflineInventoryReward &reward )
{
	const char *names[]={"tournament event id","tournament event stage id","tournament event team0 id",
		"tournament event team1 id","tournament mvp account id"};
	uint32 values[ARRAYSIZE(names)]={0};
	for ( int i=0; i<ARRAYSIZE(names); ++i )
	{
		const CEconItemAttributeDefinition *attribute=GetItemSchema()->GetAttributeDefinitionByName(names[i]);
		if ( !attribute || !attribute->IsStoredAsInteger() || !attribute->GetAttributeType() ) return false;
		const bool present=source->FindAttribute(attribute,&values[i]);
		if ( !i && (!present || !values[i]) ) return false;
		if ( present && !OfflineRewardAttributeValue(reward,names[i],values[i]) ) return false;
	}
	bool knownEvent=false;
	for ( int i=0; i<GetItemSchema()->GetStickerKitDefinitionCount(); ++i )
	{
		const CStickerKit *kit=GetItemSchema()->GetStickerKitDefinitionByMapIndex(i);
		if ( kit && uint32(kit->m_nEventID)==values[0] ) { knownEvent=true; break; }
	}
	if ( !knownEvent ) return false;
	// Console-granted packages have only the static event ID. Retain every
	// recorded provenance field, but never invent a match, team, MVP or sticker.
	// A complete, uniquely restorable source still gets real initial stickers.
	if ( !OfflineRewardSouvenirStickers(values,reward) )
		Warning("[offline inventory] partial offline souvenir provenance; preserving recorded fields without guessing match stickers\n");
	reward.quality=AE_TOURNAMENT;
	return true;
}

static bool OfflineChooseCrateReward( const CEconItemView *crate, OfflineInventoryReward &out )
{
	out=OfflineInventoryReward();
	if ( !crate || !crate->GetStaticData() || !GetItemSchema()
		|| !(crate->GetStaticData()->GetCapabilities() & ITEM_CAP_DECODABLE) ) return false;
	KeyValues *crateDefinition=crate->GetStaticData()->GetRawDefinition();
	if ( !crateDefinition || !V_strcmp(crateDefinition->GetString("item_type"),"coupon") ) return false;
	const bool souvenir=!V_strcmp(crateDefinition->GetString("inv_container_and_tools"),"souvenir_case");
	if ( souvenir && !OfflineRewardSouvenir(crate,out) )
	{
		Warning("[offline inventory] souvenir package has missing or invalid recorded event metadata\n");
		return false;
	}
	static CSchemaAttributeDefHandle questAttr("quest id"), seriesAttr("set supply crate series");
	uint32 quest=0,series=0;
	if ( questAttr && crate->FindAttribute(questAttr,&quest) && quest ) return false;
	const char *name=crate->GetStaticData()->GetLootListName();
	if ( seriesAttr && crate->FindAttribute(seriesAttr,&series) && series )
	{
		const CEconItemSchema::RevolvingLootListDefinitionMap_t &lists=GetItemSchema()->GetRevolvingLootLists();
		const int index=lists.Find(series);
		if ( !lists.IsValidIndex(index) ) return false;
		name=lists.Element(index);
	}
	KeyValues *list=OfflineRewardSchemaList(name);
	if ( !list )
	{
		Warning("[offline inventory] container has no local loot pool: %s (series %u); request not consumed\n",name ? name : "",series);
		return false;
	}
	KeyValues *extra=new KeyValues("offline_inventory_unusual_loot_lists");
	KeyValues::AutoDelete deleteExtra(extra);
	KeyValues *loadedExtra=NULL;
	const char *path="cfg/offline_inventory_unusual_loot_lists.txt";
	if ( g_pFullFileSystem && g_pFullFileSystem->FileExists(path,"MOD")
		&& g_pFullFileSystem->Size(path,"MOD")<=4*1024*1024
		&& extra->LoadFromFile(g_pFullFileSystem,path,"MOD") ) loadedExtra=extra;
	CUtlVector<KeyValues *> parents;
	CUtlVector<OfflineRewardEntry> entries;
	bool hasUnusual=false;
	if ( !OfflineRewardFlatten(list,loadedExtra,false,parents,entries,hasUnusual) || !entries.Count() )
	{
		Warning("[offline inventory] container loot pool is missing, invalid, or unsupported: %s\n",name ? name : "");
		return false;
	}
	// csgo_gc/config.h defaults: draw among present rarities first, then
	// uniformly within the selected rarity, independent of its item count.
	const float weights[8]={0,10000000,2000000,400000,80000,16000,3200,1280};
	int counts[8]={0}; float total=0;
	FOR_EACH_VEC(entries,i) ++counts[entries[i].rarity];
	for ( int rarity=1; rarity<=7; ++rarity ) if ( counts[rarity] ) total+=weights[rarity];
	const float roll=RandomFloat(0,total); float sum=0; int rarity=0;
	for ( int i=1; i<=7; ++i ) if ( counts[i] ) { sum+=weights[i]; rarity=i; if ( roll<sum ) break; }
	if ( !rarity ) return false;
	int choice=RandomInt(0,counts[rarity]-1);
	FOR_EACH_VEC(entries,i)
	{
		const OfflineRewardEntry &entry=entries[i];
		if ( entry.rarity!=rarity || choice-- ) continue;
		const uint32 kit=entry.item.m_nStickerKit ? entry.item.m_nStickerKit
			: entry.item.m_nMusicKit ? entry.item.m_nMusicKit : entry.item.m_nPaintKit;
		out.faux=CombinedItemIdMakeFromDefIndexAndPaint(entry.item.m_nItemDef,kit);
		out.wear=RandomFloat(entry.minWear,entry.maxWear);
		const bool forced=list->GetBool("will_produce_stattrak") || crate->GetStaticData()->GetRawDefinition()->GetBool("will_produce_stattrak");
		const bool knife=entry.item.m_nItemDef>=500 && entry.item.m_nItemDef<1000;
		// The external runtime strips knife StatTrak; preserve that limitation.
		out.stattrak=!souvenir && !knife && (entry.item.m_nMusicKit || entry.item.m_nItemDef<1000)
			&& (forced || (hasUnusual && RandomInt(1,10)==1));
		const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(entry.item.m_nItemDef);
		if ( souvenir && (!entry.item.m_nPaintKit || entry.item.m_nItemDef>=500 || !definition
			|| definition->GetNumSupportedStickerSlots()<int(out.stickers.size())) ) return false;
		if ( OfflineRewardCommodityPin(definition) ) out.quality=AE_UNIQUE;
		if ( entry.item.m_nMusicKit )
		{
			if ( !OfflineRewardAttributeValue(out,"music id",entry.item.m_nMusicKit) ) return false;
			if ( out.stattrak && (!OfflineRewardAttributeValue(out,"kill eater",0)
				|| !OfflineRewardAttributeValue(out,"kill eater score type",1)) ) return false;
			out.quality=out.stattrak ? AE_STRANGE : AE_UNIQUE;
		}
		if ( entry.item.m_nItemDef==1348 )
		{
			const CStickerKit *spray=OfflineValidSprayKit(entry.item.m_nStickerKit);
			if ( !spray ) return false;
			uint32 tint=0;
			// Event logos retain their authored colors. The local schema has no
			// official GC palette rule for them; do not randomly recolor them.
			if ( !V_strnicmp(spray->sName.String(),"spray_",6) )
			{
				CUtlVector<uint32> tints;
				const int maximum=GetItemSchema()->GetGraffitiTintMaxValidDefID();
				if ( maximum<1 || maximum>65535 ) return false;
				for ( int tintID=1; tintID<=maximum; ++tintID )
					if ( GetItemSchema()->GetGraffitiTintDefinitionByID(tintID) ) tints.AddToTail(tintID);
				if ( !tints.Count() ) return false;
				tint=tints[RandomInt(0,tints.Count()-1)];
			}
			if ( !OfflineRewardAttributeValue(out,"sticker slot 0 id",entry.item.m_nStickerKit)
				|| !OfflineRewardAttributeValue(out,"spray tint id",tint) ) return false;
			out.quality=AE_UNIQUE;
		}
		return OfflineRewardRandomPaintSeed(out,entry.item) && OfflineRewardMetadataValid(out);
	}
	return false;
}

// Match the local GC's GetItemDesc purchase path: a coupon is one explicit
// loot-list result; a non-coupon is the base item, not an automatic crate open.
// Price queries validate with randomize=false and never advance the game RNG.
static bool OfflineInventoryResolveStorePurchase( uint64 reference, OfflineInventoryReward &out, bool randomize=false )
{
	out=OfflineInventoryReward();
	const uint16 index=CombinedItemIdGetDefIndex(reference);
	if ( reference!=CombinedItemIdMakeFromDefIndexAndPaint(index,0) || !OfflineInventoryStoreFind(index) || !GetItemSchema() ) return false;
	const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(index);
	KeyValues *raw=definition ? definition->GetRawDefinition() : NULL;
	if ( !raw || !raw->GetBool("enabled",true) ) return false;
	if ( V_strcmp(raw->GetString("item_type"),"coupon") )
	{
		// These four base definitions require a concrete kit. Never advertise
		// or grant an unusable blank sticker, music kit, or graffiti.
		if ( index==1209 || index==1314 || index==1348 || index==1349 ) return false;
		out.faux=reference; out.quality=definition->GetQuality();
		return OfflineRewardMetadataValid(out);
	}
	KeyValues *list=OfflineRewardSchemaList(definition->GetLootListName());
	if ( !list || list->GetBool("will_produce_stattrak") || V_strstr(list->GetName(),"unusual") ) return false;
	OfflineRewardEntry entry;
	int count=0;
	FOR_EACH_SUBKEY(list,key)
	{
		const char *name=key->GetName();
		if ( OfflineRewardListMetadata(name) ) continue;
		if ( key->GetDataType()==KeyValues::TYPE_NONE || !V_strcmp(name,"all_entries_as_additional_drops")
			|| key->GetFloat()!=1.0f || ++count!=1 ) return false;
		item_list_entry_t item;
		if ( !item.InitFromName(name) ) return false;
		if ( !OfflineRewardPaintEntry(item,false,entry) )
		{
			// Store coupons can resolve to a bare tool or another container.
			// Such items are valid purchases, but are not weapon-case prizes.
			const CEconItemDefinition *basic=GetItemSchema()->GetItemDefinition(item.m_nItemDef);
			KeyValues *basicRaw=basic ? basic->GetRawDefinition() : NULL;
			if ( item.m_bIsNestedList || item.m_nPaintKit || item.m_nStickerKit || item.m_nMusicKit
				|| !basicRaw || !basicRaw->GetBool("enabled",true) || !V_strcmp(basicRaw->GetString("item_type"),"coupon")
				|| item.m_nItemDef==1209 || item.m_nItemDef==1314 || item.m_nItemDef==1348 || item.m_nItemDef==1349 ) return false;
			entry.item=item; entry.rarity=basic->GetRarity(); entry.unusual=false; entry.minWear=entry.maxWear=0;
		}
	}
	if ( count!=1 ) return false;
	const uint32 kit=entry.item.m_nStickerKit ? entry.item.m_nStickerKit
		: entry.item.m_nMusicKit ? entry.item.m_nMusicKit : entry.item.m_nPaintKit;
	out.faux=CombinedItemIdMakeFromDefIndexAndPaint(entry.item.m_nItemDef,kit);
	out.wear=randomize ? RandomFloat(entry.minWear,entry.maxWear) : entry.minWear;
	definition=GetItemSchema()->GetItemDefinition(entry.item.m_nItemDef);
	out.quality=definition->GetQuality();
	out.stattrak=raw->GetBool("will_produce_stattrak");
	if ( out.stattrak && !entry.item.m_nMusicKit && (!entry.item.m_nPaintKit || entry.item.m_nItemDef>=500) )
	{
		// The Radicals offer sells a sealed forced-StatTrak music container.
		// Its own definition controls future contents; the box is not StatTrak.
		if ( !kit && (definition->GetCapabilities() & ITEM_CAP_DECODABLE) ) out.stattrak=false;
		else return false;
	}
	if ( out.stattrak ) out.quality=AE_STRANGE;
	if ( entry.item.m_nMusicKit )
	{
		if ( !OfflineRewardAttributeValue(out,"music id",entry.item.m_nMusicKit) ) return false;
		if ( out.stattrak && (!OfflineRewardAttributeValue(out,"kill eater",0)
			|| !OfflineRewardAttributeValue(out,"kill eater score type",1)) ) return false;
	}
	if ( entry.item.m_nStickerKit )
	{
		if ( !OfflineRewardAttributeValue(out,"sticker slot 0 id",entry.item.m_nStickerKit) ) return false;
		if ( entry.item.m_nItemDef==1348 )
		{
			const CStickerKit *spray=OfflineValidSprayKit(entry.item.m_nStickerKit);
			if ( !spray ) return false;
			uint32 tint=0;
			if ( !V_strnicmp(spray->sName.String(),"spray_",6) )
			{
				CUtlVector<uint32> tints;
				const int maximum=GetItemSchema()->GetGraffitiTintMaxValidDefID();
				if ( maximum<1 || maximum>65535 ) return false;
				for ( int id=1; id<=maximum; ++id ) if ( GetItemSchema()->GetGraffitiTintDefinitionByID(id) ) tints.AddToTail(id);
				if ( !tints.Count() ) return false;
				tint=tints[randomize ? RandomInt(0,tints.Count()-1) : 0];
			}
			if ( !OfflineRewardAttributeValue(out,"spray tint id",tint) ) return false;
		}
	}
	return OfflineRewardMetadataValid(out);
}

static bool OfflineTradeUpRejected( const char *reason, int16 recipe, int index=-1, uint64 id=0 )
{
	Warning("[offline inventory] trade-up validation failed: %s recipe=%d input=%d id=%llu\n",reason,recipe,index,id);
	CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
	CEconItem *item=inventory && id ? inventory->GetSOCDataForItem(id) : NULL;
	if ( item )
	{
		static CSchemaAttributeDefHandle killAttr("kill eater"), scoreAttr("kill eater score type");
		uint32 kills=0,score=0;
		const bool hasKills=killAttr && item->FindAttribute(killAttr,&kills);
		const bool hasScore=scoreAttr && item->FindAttribute(scoreAttr,&score);
		Warning("[offline inventory] rejected material def=%d paint=%d quality=%d rarity=%d wear=%.9g flags=%u in_use=%d set=%d kills=%d:%u score=%d:%u\n",
			item->GetDefinitionIndex(),item->GetCustomPaintKitIndex(),item->GetQuality(),item->GetRarity(),
			item->GetCustomPaintKitWear(-1),item->GetFlags(),item->GetInUse(),item->GetItemSetIndex(),hasKills,kills,hasScore,score);
	}
	return false;
}

static bool OfflineChooseTradeUpReward( const uint64 *ids, int count, int16 recipeID, OfflineInventoryReward &out )
{
	out=OfflineInventoryReward();
	CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
	if ( !inventory || !GetItemSchema() || !ids || count!=10 || recipeID<0 ) return OfflineTradeUpRejected("request",recipeID);
	const CEconCraftingRecipeDefinition *recipe=inventory->GetRecipeDefByDefIndex(recipeID);
	if ( !recipe || recipe->IsDisabled() || recipe->GetFilter()!=CRAFT_FILTER_TRADEUP
		|| recipe->GetTotalInputItemsRequired()!=10 || recipe->GetTotalOutputItems()!=1 ) return OfflineTradeUpRejected("recipe",recipeID);
	CUtlVector<CEconItem *> materials;
	CUtlVector<OfflineRewardEntry> tickets;
	int rarity=-1; bool stattrak=false; double wearTotal=0;
	static CSchemaAttributeDefHandle killAttr("kill eater"), scoreAttr("kill eater score type");
	for ( int i=0; i<count; ++i )
	{
		if ( !ids[i] ) return OfflineTradeUpRejected("missing ID",recipeID,i);
		for ( int j=0; j<i; ++j ) if ( ids[i]==ids[j] ) return OfflineTradeUpRejected("duplicate ID",recipeID,i,ids[i]);
		CEconItem *item=inventory->GetSOCDataForItem(ids[i]);
		const CEconItemView *view=inventory->GetInventoryItemByItemID(ids[i]);
		if ( !item || !view || item->GetInUse() || item->GetQuantity()!=1
			|| (item->GetFlags() & (kEconItemFlags_CheckFlags_NotUsableInCrafting | kEconItemFlag_NonEconomy)) ) return OfflineTradeUpRejected("material state",recipeID,i,ids[i]);
		const bool itemST=item->GetQuality()==AE_STRANGE;
		if ( item->GetQuality()!=AE_UNIQUE && !itemST ) return OfflineTradeUpRejected("quality",recipeID,i,ids[i]);
		uint32 kills=0,score=0;
		const bool hasKills=killAttr && item->FindAttribute(killAttr,&kills);
		if ( itemST ? (!hasKills || !scoreAttr || !item->FindAttribute(scoreAttr,&score) || score!=0) : hasKills ) return OfflineTradeUpRejected("StatTrak attributes",recipeID,i,ids[i]);
		if ( i && (rarity!=item->GetRarity() || stattrak!=itemST) ) return OfflineTradeUpRejected("mixed rarity/quality",recipeID,i,ids[i]);
		rarity=item->GetRarity(); stattrak=itemST;
		if ( rarity<1 || rarity>=6 ) return OfflineTradeUpRejected("rarity",recipeID,i,ids[i]);
		item_list_entry_t input; input.m_nItemDef=item->GetDefinitionIndex(); input.m_nPaintKit=item->GetCustomPaintKitIndex();
		OfflineRewardEntry inputEntry;
		const bool validPaint=OfflineRewardPaintEntry(input,false,inputEntry);
		if ( !input.m_nPaintKit || input.m_nItemDef>=500 || !validPaint || inputEntry.rarity!=rarity )
		{
			const CPaintKit *paint=GetItemSchema()->GetPaintKitDefinition(input.m_nPaintKit);
			Warning("[offline inventory] material schema valid_paint=%d rarity=%d paint_rarity=%d\n",validPaint,validPaint ? inputEntry.rarity : -1,paint ? paint->nRarity : -1);
			return OfflineTradeUpRejected("paint definition",recipeID,i,ids[i]);
		}
		const float wear=item->GetCustomPaintKitWear(-1);
		// Older offline grants may lie outside the paint's authored range. The
		// recipe accepts their actual wear; only the output is remapped to its
		// paint range. Never rewrite an existing item's wear to make it eligible.
		if ( !IsFinite(wear) || wear<0 || wear>1 ) return OfflineTradeUpRejected("wear range",recipeID,i,ids[i]);
		wearTotal+=wear;
		const CEconItemSetDefinition *set=GetItemSchema()->GetItemSetByIndex(item->GetItemSetIndex());
		if ( !set || !set->m_bIsCollection ) return OfflineTradeUpRejected("collection",recipeID,i,ids[i]);
		bool member=false; int added=0;
		for ( int j=0; j<set->GetItemCount(); ++j )
		{
			if ( set->GetItemDef(j)==input.m_nItemDef && set->GetItemPaintKit(j)==input.m_nPaintKit ) member=true;
			if ( set->GetItemRarity(j)!=rarity+1 ) continue;
			OfflineRewardEntry entry;
			if ( !OfflineRewardPaintEntry(set->m_ItemEntries[j],false,entry) || !entry.item.m_nPaintKit || entry.item.m_nItemDef>=500 ) return OfflineTradeUpRejected("output definition",recipeID,i,ids[i]);
			tickets.AddToTail(entry); ++added;
		}
		if ( !member || !added ) return OfflineTradeUpRejected("collection output",recipeID,i,ids[i]);
		materials.AddToTail(item);
	}
	// The bridge stamps both grants and rewards as Purchased, so its origin is
	// unsuitable for the general IsUsableInCrafting() test. Explicit flags,
	// ownership, quality and the complete schema recipe remain mandatory.
	if ( !recipe->ItemListMatchesInputs(materials) || !tickets.Count() ) return OfflineTradeUpRejected("recipe inputs",recipeID);
	const OfflineRewardEntry &reward=tickets[RandomInt(0,tickets.Count()-1)];
	out.faux=CombinedItemIdMakeFromDefIndexAndPaint(reward.item.m_nItemDef,reward.item.m_nPaintKit);
	out.wear=reward.minWear+float(wearTotal/count)*(reward.maxWear-reward.minWear);
	out.stattrak=stattrak;
	if ( !IsFinite(out.wear) || out.wear<reward.minWear || out.wear>reward.maxWear ) return OfflineTradeUpRejected("output wear",recipeID);
	return OfflineRewardRandomPaintSeed(out,reward.item) && OfflineRewardMetadataValid(out);
}
