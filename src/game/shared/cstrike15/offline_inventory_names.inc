// COfflineInventory methods. Names use the runtime's existing hex commands;
// only a matching SO, consumed tag and durable row complete the operation.
private:
	const CEconItemView *OwnedNameItem( uint64 id ) const
	{
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		const CEconItemView *item=inventory ? inventory->GetInventoryItemByItemID(id) : NULL;
		return item && steamapicontext && steamapicontext->SteamUser() && !CombinedItemIdIsDefIndexAndPaint(id)
			&& item->GetAccountID()==steamapicontext->SteamUser()->GetSteamID().GetAccountID()
			&& item->GetItemQuantity()==1 && item->GetOrigin()!=kEconItemOrigin_PreviewItem ? item : NULL;
	}
	bool NameItemUsable( const CEconItemView *item ) const
	{
		if ( !item ) return false;
		static CSchemaAttributeDefHandle escrow("tool escrow until date"), useAfter("use after date");
		uint32 after=0;
		CEconItem *so=CSInventoryManager()->GetLocalCSInventory()->GetSOCDataForItem(item->GetItemID());
		return so && !so->GetInUse() && !(escrow && ::FindAttribute(item,escrow))
			&& !(useAfter && item->FindAttribute(useAfter,&after) && after>uint32(time(NULL)));
	}
	bool NameToolValid( const CEconItemView *tool ) const
	{
		return tool && tool->GetItemIndex()==1200 && tool->GetStaticData() && tool->GetStaticData()->GetEconTool()
			&& !V_stricmp(tool->GetStaticData()->GetEconTool()->GetTypeName(),"name") && NameItemUsable(tool);
	}
	bool NameTargetValid( const CEconItemView *item ) const
	{
		return item && item->GetStaticData() && (item->GetStaticData()->GetCapabilities() & ITEM_CAP_NAMEABLE)
			&& item->GetOrigin()!=kEconItemOrigin_PreviewItem;
	}
	bool ReadNameReceipt( uint64 id, std::string &name, size_t &bareLength, uint64 absentID=0 ) const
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
		bool found=false, valid=size<=8*1024*1024; char row[2048];
		while ( valid && g_pFullFileSystem->ReadLine(row,sizeof(row),file) )
		{
			char *end=NULL; const uint64 rowID=_strtoui64(row,&end,10);
			if ( end==row || *end!=' ' ) continue;
			if ( absentID && rowID==absentID ) valid=false;
			if ( rowID!=id ) continue;
			if ( found || !OfflineInventoryNameRow(row,V_strlen(row),id,name,bareLength) ) valid=false;
			found=true;
		}
		valid=valid && g_pFullFileSystem->IsOk(file) && g_pFullFileSystem->EndOfFile(file)
			&& g_pFullFileSystem->Tell(file)==size && g_pFullFileSystem->Size(path)==size;
		g_pFullFileSystem->Close(file);
		return valid && found;
	}
	bool NameSaveFits( const CEconItemView *item, const std::string &name ) const
	{
		std::string saved; size_t bare=0;
		if ( !item || !ReadNameReceipt(item->GetItemID(),saved,bare) ) return false;
		const char *current=item->GetCustomName();
		return saved==(current ? current : "") && bare+(name.empty() ? 0 : 7+2*name.size())+2<=254;
	}
	bool NameBaseDiscardable( const CEconItemView *item ) const
	{
		if ( !NameTargetValid(item) || !item->GetStaticData()->IsBaseItem() || item->GetCustomPaintKitIndex()
			|| item->GetQuality()!=AE_NORMAL ) return false;
		for ( int s=0; s<5; ++s ) if ( item->GetStickerAttributeBySlotIndexInt(s,k_EStickerAttribute_ID,0) ) return false;
		static CSchemaAttributeDefHandle killEater("kill eater");
		return !killEater || !::FindAttribute(item,killEater);
	}
	bool NameBackendAbsent( uint64 id ) const
	{
		char root[MAX_PATH],path[MAX_PATH];
		if ( !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		V_snprintf(path,sizeof(path),"%s/userdata/%u/730/local/stub_items.txt",root,
			steamapicontext->SteamUser()->GetSteamID().GetAccountID());
		FileHandle_t file=g_pFullFileSystem->Open(path,"rb");
		if ( file==FILESYSTEM_INVALID_HANDLE ) return false;
		const unsigned int size=g_pFullFileSystem->Size(file);
		char row[2048]; bool absent=size<=8*1024*1024;
		while ( absent && g_pFullFileSystem->ReadLine(row,sizeof(row),file) )
		{
			const size_t length=V_strlen(row);
			char *end=NULL; const uint64 rowID=_strtoui64(row,&end,10);
			if ( !length || row[length-1]!='\n' || (end!=row && *end==' ' && rowID==id) ) absent=false;
		}
		absent=absent && g_pFullFileSystem->IsOk(file) && g_pFullFileSystem->EndOfFile(file)
			&& g_pFullFileSystem->Tell(file)==size && g_pFullFileSystem->Size(path)==size;
		g_pFullFileSystem->Close(file); return absent;
	}
	bool RejectName()
	{
		return Reject(1006,"#SFUI_InvError_Item_Not_Given");
	}
	void FailName()
	{
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].name ) m_Commands.Remove(i);
		m_Name.Clear(); NotifyOfflineInventoryUI(); RejectName();
	}
	void QueueNameCommand( const char *command )
	{
		OfflineInventoryCommand pending(command); pending.name=true;
		m_Commands.AddToTail(pending);
		m_Name.sent=m_Name.uncertain=false; m_Name.started=Plat_FloatTime();
	}
	void QueueNameApply()
	{
		char hex[321];
		if ( !InventoryNameEncodeHex(m_Name.after.c_str(),m_Name.after.size(),hex,sizeof(hex)) ) { FailName(); return; }
		QueueNameCommand(CFmtStr("SG|ut|name|%llu|%llu|H%s",m_Name.tool,m_Name.target,hex));
	}
	bool ValidateNameBeforeSubmit()
	{
		if ( !m_Name.Active() || m_Name.sent ) return false;
		if ( m_Name.stage==OfflineNameTransaction::Clone )
		{
			if ( !NameToolValid(OwnedNameItem(m_Name.tool)) ) return false;
			m_Name.existing.clear();
			CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
			for ( int i=0; i<inventory->GetItemCount(); ++i ) m_Name.existing.push_back(inventory->GetItem(i)->GetItemID());
			return true;
		}
		const CEconItemView *target=OwnedNameItem(m_Name.target);
		if ( !NameTargetValid(target) || !NameItemUsable(target) || !NameSaveFits(target,m_Name.after) ) return false;
		const char *before=target->GetCustomName();
		if ( m_Name.before!=(before ? before : "") ) return false;
		if ( m_Name.stage==OfflineNameTransaction::RemoveBase ) return NameBaseDiscardable(target);
		return m_Name.stage==OfflineNameTransaction::ClearName
			|| (NameToolValid(OwnedNameItem(m_Name.tool)) && OfflineInventoryNameValid(m_Name.after.c_str(),m_Name.after.size()));
	}
	void CheckNameTimeout()
	{
		if ( !m_Name.Expired(Plat_FloatTime()) ) return;
		if ( !m_Name.sent ) { FailName(); return; }
		m_Name.uncertain=true;
		Warning("[offline inventory] name result unconfirmed; awaiting late SO/save, no replay\n");
		RejectName();
	}
	void DeliverName()
	{
		if ( !m_Name.Active() || !m_Name.sent ) return;
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		if ( m_Name.stage==OfflineNameTransaction::Clone )
		{
			uint64 candidate=0;
			for ( int i=0; i<inventory->GetItemCount(); ++i )
			{
				const CEconItemView *item=inventory->GetItem(i);
				if ( item->GetItemIndex()!=CombinedItemIdGetDefIndex(m_Name.base) || item->GetCustomPaintKitIndex()
					|| !OwnedNameItem(item->GetItemID()) || (item->GetCustomName() && *item->GetCustomName())
					|| std::find(m_Name.existing.begin(),m_Name.existing.end(),item->GetItemID())!=m_Name.existing.end() ) continue;
				bool plain=true;
				for ( int s=0; s<5; ++s ) plain=plain && !item->GetStickerAttributeBySlotIndexInt(s,k_EStickerAttribute_ID,0);
				static CSchemaAttributeDefHandle killEater("kill eater");
				if ( !plain || (killEater && ::FindAttribute(item,killEater)) ) continue;
				if ( candidate ) { FailName(); return; }
				candidate=item->GetItemID();
			}
			if ( !candidate ) return;
			if ( m_Name.uncertain )
			{
				m_Name.Clear(); NotifyOfflineInventoryUI();
				Warning("[offline inventory] late base clone retained; name tag not consumed\n"); return;
			}
			m_Name.target=candidate; m_Name.stage=OfflineNameTransaction::Apply;
			QueueNameApply(); return;
		}
		const CEconItemView *target=OwnedNameItem(m_Name.target);
		const bool removedBase=m_Name.stage==OfflineNameTransaction::RemoveBase;
		if ( removedBase )
		{
			if ( target || !NameBackendAbsent(m_Name.target) ) return;
		}
		else
		{
			if ( !target || !m_Name.Matches(target->GetCustomName(),OwnedNameItem(m_Name.tool)!=NULL) ) return;
			std::string saved; size_t bare=0;
			if ( !ReadNameReceipt(m_Name.target,saved,bare,m_Name.tool) || saved!=m_Name.after ) return;
		}
		const bool apply=m_Name.stage==OfflineNameTransaction::Apply;
		const uint64 id=removedBase ? m_Name.base : m_Name.target, base=m_Name.base;
		m_Name.Clear();
		if ( apply && base )
		{
			CSInventoryManager()->RebuildUnacknowledgedItemList();
			CSInventoryManager()->AcknowledgeUnacknowledgedItem(id);
			for ( int team=0; team<LOADOUT_COUNT; ++team ) for ( int slot=0; slot<LOADOUT_POSITION_COUNT; ++slot )
			{
				const CEconItemView *equipped=inventory->GetItemInLoadout(team,slot);
				if ( equipped && (equipped->GetItemID()==base || !equipped->GetItemID()) && equipped->GetItemIndex()==CombinedItemIdGetDefIndex(base)
					&& CSInventoryManager()->EquipItemInLoadout(team,slot,id,true) ) OfflineInventoryEquip(id,team,slot);
			}
		}
#if defined( PANORAMA_ENABLE )
		char text[32]; V_snprintf(text,sizeof(text),"%llu",id);
		panorama::DispatchEvent(PanoramaComponent_Inventory_ItemCustomizationNotification(),NULL,
			apply ? (base ? 1019 : 1006) : 1030,apply ? "nametag_add" : "nametag_remove",(const char *)text);
#endif
		NotifyOfflineInventoryUI();
	}
public:
	bool NameItem( uint64 toolID, uint64 itemID, const char *name )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || m_Commands.Count()>=128 || toolID==itemID
			|| !name || !OfflineInventoryNameValid(name,V_strlen(name)) ) return RejectName();
		const bool base=CombinedItemIdIsDefIndexAndPaint(itemID);
		const CEconItemView *target=base ? InventoryManager()->GetReferenceEconItem(itemID) : OwnedNameItem(itemID);
		if ( !NameToolValid(OwnedNameItem(toolID)) || !NameTargetValid(target) ) return RejectName();
		if ( base && (CombinedItemIdGetPaint(itemID) || !target->GetStaticData()->IsBaseItem() || m_Commands.Count()) ) return RejectName();
		if ( !base && (!NameItemUsable(target) || !NameSaveFits(target,name)) ) return RejectName();
		m_Name.stage=base ? OfflineNameTransaction::Clone : OfflineNameTransaction::Apply;
		m_Name.tool=toolID; m_Name.target=base ? 0 : itemID; m_Name.base=base ? itemID : 0;
		m_Name.after=name;
		const char *before=target->GetCustomName(); m_Name.before=before ? before : "";
		if ( base ) QueueNameCommand(CFmtStr("SG|f|%llu|W0.000000|ST0",itemID));
		else QueueNameApply();
		return m_Name.Active();
	}
	bool ClearName( uint64 itemID )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || m_Commands.Count()>=128 ) return RejectName();
		const CEconItemView *target=OwnedNameItem(itemID);
		const char *before=target ? target->GetCustomName() : NULL;
		if ( !NameTargetValid(target) || !NameItemUsable(target) || !before || !*before || !NameSaveFits(target,"") ) return RejectName();
		m_Name.stage=OfflineNameTransaction::ClearName; m_Name.target=itemID; m_Name.before=before;
		if ( NameBaseDiscardable(target) )
		{
			// Official GC removes a name-only stock identity. Preserve any sticker
			// identity; a real painted or customized gun is only renamed in place.
			CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
			m_Name.stage=OfflineNameTransaction::RemoveBase;
			m_Name.base=CombinedItemIdMakeFromDefIndexAndPaint(target->GetItemIndex(),0);
			int equippedCount=0;
			for ( int team=0; team<LOADOUT_COUNT; ++team ) for ( int slot=0; slot<LOADOUT_POSITION_COUNT; ++slot )
			{
				const CEconItemView *equipped=inventory->GetItemInLoadout(team,slot);
				if ( equipped && equipped->GetItemID()==itemID ) ++equippedCount;
			}
			if ( m_Commands.Count()+equippedCount+1>128 ) { m_Name.Clear(); return RejectName(); }
			for ( int team=0; team<LOADOUT_COUNT; ++team ) for ( int slot=0; slot<LOADOUT_POSITION_COUNT; ++slot )
			{
				const CEconItemView *equipped=inventory->GetItemInLoadout(team,slot);
				if ( equipped && equipped->GetItemID()==itemID )
				{
					if ( !CSInventoryManager()->EquipItemInLoadout(team,slot,m_Name.base,true)
						|| !OfflineInventoryEquip(m_Name.base,team,slot) ) { m_Name.Clear(); return RejectName(); }
				}
			}
			QueueNameCommand(CFmtStr("SG|del|%llu",itemID));
		}
		else QueueNameCommand(CFmtStr("SG|ut|clearname|%llu",itemID));
		return true;
	}
