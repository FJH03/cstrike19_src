// Included inside offline_inventory_client.inc's anonymous namespace.
// Selection follows the local csgo_gc case-opening implementation. Hidden pools
// must be supplied locally; never turn a missing rare pool into a gun-only case.
static ConVar csgo2019_inventory_unusual_chance( "csgo2019_inventory_unusual_chance", "-1", FCVAR_RELEASE,
	"Offline case test: -1 uses normal odds; 0..100 overrides the rare special item chance in percent. Not saved.",
	true, -1.0f, true, 100.0f );

struct OfflineInventoryReward
{
	uint64 faux;
	float wear;
	bool stattrak;
	OfflineInventoryReward() : faux(0), wear(0), stattrak(false) {}
};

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
	if ( !kit || !*kit->sMaterialPath.String() || !V_strnicmp(kit->sName.String(),"spray_",6) ) return NULL;
	return kit;
}

static bool OfflineRewardPaintEntry( const item_list_entry_t &item, bool unusual, OfflineRewardEntry &out )
{
	if ( item.m_nStickerKit )
	{
		const CStickerKit *kit=OfflineValidStickerKit(item.m_nStickerKit);
		if ( unusual || item.m_bIsNestedList || item.m_nItemDef!=1209 || item.m_nPaintKit || item.m_nMusicKit
			|| !kit || kit->nRarity<1 || kit->nRarity>7 ) return false;
		out.item=item; out.rarity=kit->nRarity; out.unusual=false; out.minWear=out.maxWear=0;
		return true;
	}
	if ( item.m_bIsNestedList || item.m_nMusicKit
		|| item.m_nItemDef<=0 || item.m_nItemDef>65535 || item.m_nPaintKit<0 || item.m_nPaintKit>65535 ) return false;
	const CEconItemDefinition *def=GetItemSchema()->GetItemDefinition(item.m_nItemDef);
	if ( !def || !def->GetRawDefinition() || !def->GetRawDefinition()->GetBool("enabled",true) ) return false;
	const char *itemClass=def->GetItemClass();
	const bool knife=item.m_nItemDef>=500 && item.m_nItemDef<1000
		&& itemClass && !V_strncmp(itemClass,"weapon_",7);
	if ( !item.m_nPaintKit )
	{
		// Vanilla knives are real outcomes in the hidden knife pools.
		if ( !knife ) return false;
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
	if ( item.def_index()==1209 )
	{
		for ( int i=0; i<item.attribute_size(); ++i )
		{
			const CSOEconItemAttribute &attribute=item.attribute(i);
			if ( attribute.def_index()!=113 || attribute.has_value() || attribute.value_bytes().size()!=sizeof(uint32) ) continue;
			uint32 id=0; V_memcpy(&id,attribute.value_bytes().data(),sizeof(id));
			if ( const CStickerKit *kit=OfflineValidStickerKit(id) ) item.set_rarity(kit->nRarity);
			return;
		}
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

static bool OfflineChooseCrateReward( const CEconItemView *crate, OfflineInventoryReward &out )
{
	out=OfflineInventoryReward();
	if ( !crate || !crate->GetStaticData() || !GetItemSchema()
		|| !(crate->GetStaticData()->GetCapabilities() & ITEM_CAP_DECODABLE) ) return false;
	// Souvenir packages require tournament attributes the bridge cannot write.
	if ( !V_strcmp(crate->GetStaticData()->GetRawDefinition()->GetString("inv_container_and_tools"),"souvenir_case") ) return false;
	static CSchemaAttributeDefHandle questAttr("quest id"), seriesAttr("set supply crate series");
	uint32 quest=0,series=0;
	if ( questAttr && crate->FindAttribute(questAttr,&quest) ) return false;
	const char *name=crate->GetStaticData()->GetLootListName();
	if ( seriesAttr && crate->FindAttribute(seriesAttr,&series) && series )
	{
		const CEconItemSchema::RevolvingLootListDefinitionMap_t &lists=GetItemSchema()->GetRevolvingLootLists();
		const int index=lists.Find(series);
		if ( !lists.IsValidIndex(index) ) return false;
		name=lists.Element(index);
	}
	KeyValues *list=OfflineRewardSchemaList(name);
	if ( !list ) return false;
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
	int counts[8]={0};
	FOR_EACH_VEC(entries,i) ++counts[entries[i].rarity];
	int rarity=0, maxRarity=7;
	const float testChance=csgo2019_inventory_unusual_chance.GetFloat();
	if ( hasUnusual && counts[7] && IsFinite(testChance) && testChance>=0 )
	{
		// Only override an existing, fully validated special pool. Keep the
		// relative normal-rarity weights when this test draw is not special.
		maxRarity=6;
		if ( testChance>=100 || (testChance>0 && RandomFloat(0,100)<testChance) ) rarity=7;
	}
	if ( !rarity )
	{
		float total=0;
		for ( int i=1; i<=maxRarity; ++i ) if ( counts[i] ) total+=weights[i];
		if ( total<=0 ) return false;
		const float roll=RandomFloat(0,total); float sum=0;
		for ( int i=1; i<=maxRarity; ++i ) if ( counts[i] ) { sum+=weights[i]; rarity=i; if ( roll<sum ) break; }
	}
	if ( !rarity ) return false;
	int choice=RandomInt(0,counts[rarity]-1);
	FOR_EACH_VEC(entries,i)
	{
		const OfflineRewardEntry &entry=entries[i];
		if ( entry.rarity!=rarity || choice-- ) continue;
		out.faux=CombinedItemIdMakeFromDefIndexAndPaint(entry.item.m_nItemDef,
			entry.item.m_nStickerKit ? entry.item.m_nStickerKit : entry.item.m_nPaintKit);
		out.wear=RandomFloat(entry.minWear,entry.maxWear);
		const bool forced=list->GetBool("will_produce_stattrak") || crate->GetStaticData()->GetRawDefinition()->GetBool("will_produce_stattrak");
		const bool knife=entry.item.m_nItemDef>=500 && entry.item.m_nItemDef<1000;
		// The external runtime strips knife StatTrak; preserve that limitation.
		out.stattrak=!knife && entry.item.m_nItemDef<1000 && (forced || (hasUnusual && RandomInt(1,10)==1));
		return true;
	}
	return false;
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
	return ( IsFinite(out.wear) && out.wear>=reward.minWear && out.wear<=reward.maxWear )
		|| OfflineTradeUpRejected("output wear",recipeID);
}
