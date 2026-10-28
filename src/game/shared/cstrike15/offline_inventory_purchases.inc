// Methods and state of COfflineInventory. Purchases have no owned inputs and
// never share crate-open response state or automatically open their output.
private:
	struct StorePurchaseItem
	{
		uint64 id;
		OfflineInventoryReward reward;
		bool sent;
		StorePurchaseItem() : id(0), sent(false) {}
	};
	struct StorePurchaseBatch
	{
		std::vector<StorePurchaseItem> items;
		size_t next;
		double started;
		bool uncertain;
		StorePurchaseBatch() : next(0), started(0), uncertain(false) {}
		bool Active() const { return next<items.size(); }
		void Clear() { items.clear(); next=0; started=0; uncertain=false; }
	} m_StorePurchase;

	bool ValidateStorePurchaseBeforeSubmit( uint64 id ) const
	{
		if ( !m_StorePurchase.Active() || m_StorePurchase.items[m_StorePurchase.next].id!=id
			|| m_StorePurchase.items[m_StorePurchase.next].sent ) return false;
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		return inventory && !inventory->GetInventoryItemByItemID(id);
	}
	void FailStorePurchase()
	{
		// Only commands which never reached the backend may be abandoned.
		if ( m_StorePurchase.Active() && m_StorePurchase.items[m_StorePurchase.next].sent ) return;
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].purchase ) m_Commands.Remove(i);
		for ( size_t n=m_StorePurchase.next; n<m_StorePurchase.items.size(); ++n )
			m_Attributes.Remove(m_StorePurchase.items[n].id);
		m_StorePurchase.Clear();
		Warning("[offline inventory] store purchase was not submitted; no automatic retry\n");
		NotifyOfflineInventoryUI();
	}
	void CheckStorePurchaseTimeout()
	{
		if ( !m_StorePurchase.Active() || m_StorePurchase.uncertain || Plat_FloatTime()-m_StorePurchase.started<30 ) return;
		if ( !m_StorePurchase.items[m_StorePurchase.next].sent ) { FailStorePurchase(); return; }
		m_StorePurchase.uncertain=true;
		Warning("[offline inventory] store purchase unconfirmed; waiting for late SO/save, no replay\n");
	}
	void DeliverStorePurchase()
	{
		if ( !m_StorePurchase.Active() ) return;
		const StorePurchaseItem &pending=m_StorePurchase.items[m_StorePurchase.next];
		if ( !pending.sent || !steamapicontext || !steamapicontext->SteamUser() ) return;
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		CEconItem *owned=inventory ? inventory->GetSOCDataForItem(pending.id) : NULL;
		if ( !owned || owned->GetAccountID()!=steamapicontext->SteamUser()->GetSteamID().GetAccountID() ) return;
		CSOEconItem item; owned->SerializeToProtoBufItem(item);
		if ( !COfflineInventoryAttributes::ItemMatchesReward(item,pending.reward) ) return;
		if ( !m_Attributes.Ready(pending.id) && m_Attributes.Apply(item) )
		{
			inventory->ApplyLocalEconItem(item);
			inventory->FinishLocalInventoryUpdate();
		}
		if ( !m_Attributes.PurchaseSaved(inventory,pending.id,pending.reward) ) return;
		++m_StorePurchase.next;
		m_StorePurchase.started=Plat_FloatTime(); m_StorePurchase.uncertain=false;
		if ( m_StorePurchase.Active() ) return;
		std::vector<uint64> delivered;
		for ( size_t n=0; n<m_StorePurchase.items.size(); ++n ) delivered.push_back(m_StorePurchase.items[n].id);
		m_StorePurchase.Clear(); // Release Busy before any purchase/UI callback.
		NotifyOfflineInventoryUI();
		for ( size_t n=0; n<delivered.size(); ++n ) NotifyOfflineInventoryStoreItemGranted(delivered[n]);
	}

public:
	bool StorePurchase( const char *references )
	{
		if ( !references || !*references || !m_pO1 || !m_bReady || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || Busy() || m_Commands.Count()>=128 || !m_Attributes.Load() ) return false;
		std::vector<StorePurchaseItem> items;
		const char *p=references;
		while ( *p )
		{
			if ( items.size()>=20 || *p<'1' || *p>'9' ) return false;
			uint64 reference=0;
			do
			{
				const uint64 digit=uint64(*p-'0');
				if ( reference>(~uint64(0)-digit)/10 ) return false;
				reference=reference*10+digit;
				++p;
			} while ( *p>='0' && *p<='9' );
			if ( *p && *p!=',' ) return false;
			StorePurchaseItem item;
			if ( !OfflineInventoryResolveStorePurchase(reference,item.reward,true) ) return false;
			items.push_back(item);
			if ( *p==',' && !*++p ) return false;
		}
		if ( items.empty() || items.size()>size_t(128-m_Commands.Count()) ) return false;
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return false;
		// Resolve the whole cart before reserving IDs or publishing any command.
		// Gaps after a failed reservation are intentional: IDs are never reused.
		size_t reserved=0;
		for ( ; reserved<items.size(); ++reserved )
		{
			items[reserved].id=AllocateRewardID();
			if ( !items[reserved].id || inventory->GetInventoryItemByItemID(items[reserved].id)
				|| !m_Attributes.Reserve(items[reserved].id,items[reserved].reward) ) break;
		}
		if ( reserved!=items.size() )
		{
			for ( size_t n=0; n<reserved; ++n ) m_Attributes.Remove(items[n].id);
			return false;
		}
		m_StorePurchase.items.swap(items); m_StorePurchase.next=0;
		m_StorePurchase.started=Plat_FloatTime(); m_StorePurchase.uncertain=false;
		for ( size_t n=0; n<m_StorePurchase.items.size(); ++n )
		{
			const StorePurchaseItem &item=m_StorePurchase.items[n];
			OfflineInventoryCommand command(CFmtStr("SG|ut|decode|0|%llu|%llu|%llu|w%.6f|st%d",
				item.id,item.id,item.reward.faux,item.reward.wear,int(item.reward.stattrak)));
			command.purchase=true; command.reward=item.id;
			m_Commands.AddToTail(command);
		}
		return true;
	}
