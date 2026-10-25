// The external offline backend does not persist paint seeds. Apply explicit
// per-item seeds to every incoming SO, including later equip/position updates.
struct OfflineInventoryPattern
{
	uint64 itemID;
	uint32 account;
	int definition, paint, seed;
};

static void OfflineApplyInventoryPattern( CSOEconItem &item )
{
	if ( !g_pFullFileSystem ) return;
	static bool loaded=false;
	static CUtlVector<OfflineInventoryPattern> patterns;
	if ( !loaded )
	{
		loaded=true;
		const char *path="cfg/offline_inventory_patterns.txt";
		KeyValues *config=new KeyValues("offline_inventory_patterns");
		if ( g_pFullFileSystem->FileExists(path,"MOD")
			&& g_pFullFileSystem->Size(path,"MOD")<=128*1024
			&& config->LoadFromFile(g_pFullFileSystem,path,"MOD") )
		{
			FOR_EACH_TRUE_SUBKEY(config,key)
			{
				const uint64 account=key->GetUint64("account");
				OfflineInventoryPattern pattern={Q_atoui64(key->GetName()),uint32(account),
					key->GetInt("definition",-1),key->GetInt("paint",-1),key->GetInt("seed",-1)};
				if ( !pattern.itemID || CombinedItemIdIsDefIndexAndPaint(pattern.itemID)
					|| !account || account>0xffffffffull || pattern.definition<=0 || pattern.definition>65535
					|| pattern.paint<=0 || pattern.paint>65535 || pattern.seed<0 || pattern.seed>1000 ) continue;
				patterns.AddToTail(pattern);
				if ( patterns.Count()>=4096 ) break;
			}
		}
		config->deleteThis();
	}
	FOR_EACH_VEC(patterns,i)
	{
		const OfflineInventoryPattern &pattern=patterns[i];
		if ( item.id()!=pattern.itemID || item.account_id()!=pattern.account
			|| item.def_index()!=pattern.definition ) continue;
		bool matchingPaint=false;
		for ( int j=0; j<item.attribute_size(); ++j )
		{
			const CSOEconItemAttribute &attribute=item.attribute(j);
			if ( attribute.def_index()!=6 || attribute.has_value() || attribute.value_bytes().size()!=sizeof(float) ) continue;
			float paint;
			V_memcpy(&paint,attribute.value_bytes().data(),sizeof(paint));
			matchingPaint=paint==float(pattern.paint);
			break;
		}
		if ( !matchingPaint ) continue;
		// Legacy attributes 6/7 store float bits in their four-byte payloads.
		const float seed=float(pattern.seed);
		bool found=false;
		for ( int j=0; j<item.attribute_size(); ++j )
		{
			if ( item.attribute(j).def_index()!=7 ) continue;
			CSOEconItemAttribute *attribute=item.mutable_attribute(j);
			attribute->clear_value();
			attribute->set_value_bytes(&seed,sizeof(seed));
			found=true;
		}
		if ( !found )
		{
			CSOEconItemAttribute *attribute=item.add_attribute();
			attribute->set_def_index(7);
			attribute->set_value_bytes(&seed,sizeof(seed));
		}
		return;
	}
}
