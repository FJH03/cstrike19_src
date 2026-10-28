// COfflineInventory methods. Publish one atomic runtime swap, then confirm both
// original identities, their counters, the consumed tool and the durable save.
private:
	const CEconItemView *SwapOwnedItem( uint64 id ) const
	{
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		const CEconItemView *item=inventory ? inventory->GetInventoryItemByItemID(id) : NULL;
		return item && steamapicontext && steamapicontext->SteamUser() && !CombinedItemIdIsDefIndexAndPaint(id)
			&& item->GetAccountID()==steamapicontext->SteamUser()->GetSteamID().GetAccountID()
			&& item->GetItemQuantity()==1 && item->GetOrigin()!=kEconItemOrigin_PreviewItem ? item : NULL;
	}
	bool SwapItemUsable( const CEconItemView *item ) const
	{
		if ( !item ) return false;
		static CSchemaAttributeDefHandle escrow("tool escrow until date"), useAfter("use after date");
		uint32 after=0;
		CEconItem *so=CSInventoryManager()->GetLocalCSInventory()->GetSOCDataForItem(item->GetItemID());
		return so && !so->GetInUse() && !(escrow && ::FindAttribute(item,escrow))
			&& !(useAfter && item->FindAttribute(useAfter,&after) && after>uint32(time(NULL)));
	}
	bool SwapValues( const CEconItemView *item, uint32 &count, uint32 &scoreType ) const
	{
		static CSchemaAttributeDefHandle eater("kill eater"), type("kill eater score type");
		return item && item->GetStaticData() && (item->GetStaticData()->GetCapabilities() & ITEM_CAP_STATTRACK_SWAP)
			&& item->GetQuality()==AE_STRANGE && eater && type && !eater->IsStoredAsFloat() && !type->IsStoredAsFloat()
			&& item->FindAttribute(eater,&count) && item->FindAttribute(type,&scoreType);
	}
	bool SwapCompatible( const CEconItemView *first, const CEconItemView *second ) const
	{
		if ( !first || !second || first->GetItemID()==second->GetItemID() || !SwapItemUsable(first) || !SwapItemUsable(second) ) return false;
		const GameItemDefinition_t *a=first->GetStaticData(), *b=second->GetStaticData();
		if ( !a || !b ) return false;
		if ( a!=b && (!a->GetItemClass() || !b->GetItemClass()
			|| V_strcmp(a->GetItemClass(),"weapon_knife") || V_strcmp(b->GetItemClass(),"weapon_knife")) ) return false;
		uint32 firstCount=0,secondCount=0,firstType=0,secondType=0;
		return SwapValues(first,firstCount,firstType) && SwapValues(second,secondCount,secondType)
			&& firstType==secondType && firstCount!=secondCount;
	}
	bool SwapToolValid() const
	{
		const CEconItemView *tool=SwapOwnedItem(m_Swap.tool);
		return tool && tool->GetItemIndex()==1324 && tool->GetStaticData() && tool->GetStaticData()->GetEconTool()
			&& !V_strcmp(tool->GetStaticData()->GetEconTool()->GetTypeName(),"stattrak_swap") && SwapItemUsable(tool);
	}
	bool SwapFingerprint( const CEconItemView *view, std::string &fingerprint ) const
	{
		const CEconItem *data=view ? view->GetSOCData() : NULL;
		if ( !data ) return false;
		CSOEconItem item; data->SerializeToProtoBufItem(item);
		// Equipping or acknowledging an item while waiting does not change its
		// appearance. All other fields, including names and stickers, must match.
		item.clear_inventory(); item.clear_equipped_state(); item.clear_in_use();
		static CSchemaAttributeDefHandle eater("kill eater");
		if ( !eater ) return false;
		for ( int i=item.attribute_size()-1; i>=0; --i )
			if ( item.attribute(i).def_index()==eater->GetDefinitionIndex() ) item.mutable_attribute()->DeleteSubrange(i,1);
		return item.SerializeToString(&fingerprint);
	}
	bool ReadSwapReceipts( OfflineStatTrakReceipt &first, OfflineStatTrakReceipt &second, bool &toolPresent ) const
	{
		char root[MAX_PATH],path[MAX_PATH];
		if ( !g_pFullFileSystem || !steamapicontext || !steamapicontext->SteamUser()
			|| !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		V_snprintf(path,sizeof(path),"%s/userdata/%u/730/local/stub_items.txt",root,
			steamapicontext->SteamUser()->GetSteamID().GetAccountID());
		FileHandle_t file=g_pFullFileSystem->Open(path,"rb");
		if ( file==FILESYSTEM_INVALID_HANDLE ) return false;
		const unsigned int size=g_pFullFileSystem->Size(file);
		bool valid=size<=8*1024*1024,haveFirst=false,haveSecond=false;
		toolPresent=false; char row[2048]; std::vector<uint64> ids;
		while ( valid && g_pFullFileSystem->ReadLine(row,sizeof(row),file) )
		{
			const size_t length=V_strlen(row);
			if ( !length || length>255 || row[length-1]!='\n' ) { valid=false; break; }
			const char *at=row; while ( *at==' ' || *at=='\t' || *at=='\r' ) ++at;
			if ( *at=='\n' || *at=='#' ) continue;
			const char *end=at; while ( *end>='0' && *end<='9' ) ++end;
			uint64 id=0;
			if ( (*end!=' ' && *end!='\t') || !OfflineNameUnsigned(std::string(at,end-at),~uint64(0),id) || !id ) { valid=false; break; }
			ids.push_back(id);
			if ( id==m_Swap.tool ) toolPresent=true;
			if ( id==m_Swap.first ) { haveFirst=OfflineReadStatTrakRow(row,length,id,first); valid=haveFirst; }
			if ( id==m_Swap.second ) { haveSecond=OfflineReadStatTrakRow(row,length,id,second); valid=haveSecond; }
		}
		valid=valid && g_pFullFileSystem->IsOk(file) && g_pFullFileSystem->EndOfFile(file)
			&& g_pFullFileSystem->Tell(file)==size && g_pFullFileSystem->Size(path)==size;
		g_pFullFileSystem->Close(file);
		std::sort(ids.begin(),ids.end());
		for ( size_t i=1; i<ids.size(); ++i ) if ( ids[i]==ids[i-1] ) valid=false;
		return valid && haveFirst && haveSecond;
	}
	bool SwapReceiptMatchesItem( const OfflineStatTrakReceipt &receipt, const CEconItemView *item, uint32 count ) const
	{
		if ( !item || receipt.definition!=item->GetItemIndex() || receipt.count!=count ) return false;
		uint32 extra=uint32(item->GetCustomPaintKitIndex());
		if ( item->GetItemIndex()==1314 )
		{
			static CSchemaAttributeDefHandle music("music id");
			if ( !music || !item->FindAttribute(music,&extra) ) return false;
		}
		return receipt.extra==extra;
	}
	bool ValidateSwapBeforeSubmit()
	{
		if ( !m_Swap.Active() || m_Swap.sent || !SwapToolValid() ) return false;
		const CEconItemView *first=SwapOwnedItem(m_Swap.first), *second=SwapOwnedItem(m_Swap.second);
		if ( !SwapCompatible(first,second) ) return false;
		uint32 a=0,b=0,at=0,bt=0;
		if ( !SwapValues(first,a,at) || !SwapValues(second,b,bt)
			|| at!=m_Swap.scoreType || bt!=m_Swap.scoreType ) return false;
		std::string fingerprint;
		if ( !SwapFingerprint(first,fingerprint) || fingerprint!=m_Swap.firstFingerprint
			|| !SwapFingerprint(second,fingerprint) || fingerprint!=m_Swap.secondFingerprint ) return false;
		OfflineStatTrakReceipt savedFirst,savedSecond; bool hasTool=false;
		return ReadSwapReceipts(savedFirst,savedSecond,hasTool) && hasTool
			&& SwapReceiptMatchesItem(savedFirst,first,savedFirst.count) && SwapReceiptMatchesItem(savedSecond,second,savedSecond.count)
			&& savedFirst.Fits(savedSecond.count) && savedSecond.Fits(savedFirst.count)
			&& m_Counts.ValidateSwap(m_Swap.tool,m_Swap.first,m_Swap.second,m_Swap.scoreType,savedFirst,savedSecond,&a,&b);
	}
	bool RejectSwap()
	{
		return Reject(1088,"#SFUI_InvError_Item_Not_Given");
	}
	void FailSwap()
	{
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].swap ) m_Commands.Remove(i);
		if ( !m_Swap.sent && !m_Counts.CancelSwap(m_Swap.tool,m_Swap.first,m_Swap.second) )
			Warning("[offline inventory] cannot cancel durable StatTrak swap; recovery remains pending\n");
		m_Swap.Clear(); NotifyOfflineInventoryUI(); RejectSwap();
	}
	void CheckSwapTimeout()
	{
		if ( !m_Swap.Expired(Plat_FloatTime()) ) return;
		if ( !m_Swap.sent ) { FailSwap(); return; }
		m_Swap.uncertain=true;
		Warning("[offline inventory] StatTrak swap unconfirmed; awaiting late SO/save, no replay\n");
		RejectSwap();
	}
	void DeliverSwap()
	{
		if ( !m_Swap.Active() || !m_Swap.sent ) return;
		const CEconItemView *first=SwapOwnedItem(m_Swap.first), *second=SwapOwnedItem(m_Swap.second);
		uint32 a=0,b=0,at=0,bt=0;
		if ( !SwapValues(first,a,at) || !SwapValues(second,b,bt) || at!=m_Swap.scoreType || bt!=m_Swap.scoreType
			|| SwapOwnedItem(m_Swap.tool)!=NULL ) return;
		std::string fingerprint;
		if ( !SwapFingerprint(first,fingerprint) || fingerprint!=m_Swap.firstFingerprint
			|| !SwapFingerprint(second,fingerprint) || fingerprint!=m_Swap.secondFingerprint ) return;
		OfflineStatTrakReceipt savedFirst,savedSecond; bool hasTool=true;
		if ( !ReadSwapReceipts(savedFirst,savedSecond,hasTool) || hasTool
			|| !SwapReceiptMatchesItem(savedFirst,first,savedFirst.count) || !SwapReceiptMatchesItem(savedSecond,second,savedSecond.count)
			|| !m_Counts.CommitSwap(m_Swap.tool,m_Swap.first,m_Swap.second,m_Swap.scoreType,
				savedFirst,savedSecond,hasTool,CSInventoryManager()->GetLocalCSInventory()) ) return;
		const uint64 firstID=m_Swap.first, secondID=m_Swap.second;
		m_Swap.Clear(); // Release Busy before callbacks, never dispatch for a partial swap.
		NotifyOfflineInventoryStatTrakChanged(firstID,secondID);
#if defined( PANORAMA_ENABLE )
		if ( CUiComponent_Inventory *ui=CUiComponent_Inventory::GetInstance() )
			ui->SetItemSessionProperty(secondID,"updated","1");
		char text[32]; V_snprintf(text,sizeof(text),"%llu",firstID);
		panorama::DispatchEvent(PanoramaComponent_Inventory_ItemCustomizationNotification(),NULL,1088,"stattrack_swap",(const char *)text);
#endif
		NotifyOfflineInventoryUI();
	}
public:
	bool SwapStatTrak( uint64 tool, uint64 firstID, uint64 secondID )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || m_Commands.Count()>=128
			|| !tool || tool==firstID || tool==secondID || firstID==secondID ) return RejectSwap();
		const CEconItemView *first=SwapOwnedItem(firstID), *second=SwapOwnedItem(secondID);
		if ( !SwapCompatible(first,second) ) return RejectSwap();
		m_Swap.tool=tool; m_Swap.first=firstID; m_Swap.second=secondID; m_Swap.active=true;
		uint32 secondType=0;
		if ( !SwapValues(first,m_Swap.beforeFirst,m_Swap.scoreType) || !SwapValues(second,m_Swap.beforeSecond,secondType)
			|| !SwapFingerprint(first,m_Swap.firstFingerprint) || !SwapFingerprint(second,m_Swap.secondFingerprint) ) { m_Swap.Clear(); return RejectSwap(); }
		OfflineStatTrakReceipt rawFirst,rawSecond; bool hasTool=false;
		if ( !ReadSwapReceipts(rawFirst,rawSecond,hasTool) || !hasTool
			|| !SwapReceiptMatchesItem(rawFirst,first,rawFirst.count) || !SwapReceiptMatchesItem(rawSecond,second,rawSecond.count)
			|| !rawFirst.Fits(rawSecond.count) || !rawSecond.Fits(rawFirst.count)
			|| !m_Counts.PrepareSwap(tool,firstID,secondID,m_Swap.scoreType,rawFirst,rawSecond,m_Swap.beforeFirst,m_Swap.beforeSecond) )
		{
			m_Swap.Clear(); return RejectSwap();
		}
		if ( !ValidateSwapBeforeSubmit() ) { FailSwap(); return false; }
		OfflineInventoryCommand command(CFmtStr("SG|ut|stswap|%llu|%llu|%llu",tool,firstID,secondID));
		command.swap=true; m_Commands.AddToTail(command); m_Swap.started=Plat_FloatTime();
		return true;
	}
