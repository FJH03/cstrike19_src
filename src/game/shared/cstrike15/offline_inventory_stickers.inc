// Methods of COfflineInventory. Consume only after validation, then wait for SOs;
// a mailbox acknowledgement is not an inventory result and is never replayed.
private:
	const CEconItemView *OwnedStickerItem( uint64 id ) const
	{
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		const CEconItemView *item=inventory ? inventory->GetInventoryItemByItemID(id) : NULL;
		return item && !CombinedItemIdIsDefIndexAndPaint(id) && item->GetAccountID()==steamapicontext->SteamUser()->GetSteamID().GetAccountID()
			&& item->GetItemQuantity()==1 && item->GetOrigin()!=kEconItemOrigin_PreviewItem ? item : NULL;
	}
	bool StickerSlotValid( const CEconItemView *item, int slot ) const
	{
		if ( !item || !item->GetStaticData() || slot<0 || slot>=5 || slot>=g_nNumStickerAttrs
			|| slot>=item->GetNumSupportedStickerSlots() ) return false;
		const char *cls=item->GetStaticData()->GetItemClass();
		return cls && !V_strncmp(cls,"weapon_",7) && (item->GetStaticData()->GetCapabilities() & ITEM_CAP_CAN_STICKER);
	}
	uint32 StickerToolKit( const CEconItemView *tool ) const
	{
		if ( !tool || tool->GetItemIndex()!=1209 || !tool->GetStaticData() || !tool->GetStaticData()->GetEconTool()
			|| V_stricmp(tool->GetStaticData()->GetEconTool()->GetTypeName(),"sticker") ) return 0;
		const uint32 kit=tool->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0);
		return OfflineValidStickerKit(kit) ? kit : 0;
	}
	bool StickerItemUsable( const CEconItemView *item ) const
	{
		if ( !item ) return false;
		static CSchemaAttributeDefHandle escrow("tool escrow until date"), useAfter("use after date");
		uint32 after=0;
		CEconItem *so=CSInventoryManager()->GetLocalCSInventory()->GetSOCDataForItem(item->GetItemID());
		return so && !so->GetInUse() && !(escrow && ::FindAttribute(item,escrow))
			&& !(useAfter && item->FindAttribute(useAfter,&after) && after>uint32(time(NULL)));
	}
	bool StickerSaveFits( const CEconItemView *item, int slot, uint32 kit, float wear ) const
	{
		// Save is variable-length, but this backend's loader uses fgets(256).
		// Check the actual row rather than sacrificing a named gun on restart.
		char root[MAX_PATH],path[MAX_PATH];
		if ( !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		V_snprintf(path,sizeof(path),"%s/userdata/%u/730/local/stub_items.txt",root,item->GetAccountID());
		FileHandle_t file=g_pFullFileSystem->Open(path,"rb");
		if ( file==FILESYSTEM_INVALID_HANDLE ) return false;
		char row[2048]; bool fits=false;
		while ( g_pFullFileSystem->ReadLine(row,sizeof(row),file) )
		{
			char *end=NULL; const uint64 id=_strtoui64(row,&end,10);
			if ( id!=item->GetItemID() || end==row || *end!=' ' ) continue;
			int length=V_strlen(row);
			while ( length && (row[length-1]=='\r' || row[length-1]=='\n') ) row[--length]=0;
			const char *old=V_strstr(row," stk:");
			if ( old ) { const char *tail=V_strstr(old+1," "); length-=int((tail ? tail : row+V_strlen(row))-old); }
			CUtlString fields; bool first=true;
			for ( int s=0; s<5; ++s )
			{
				const uint32 k=s==slot ? kit : item->GetStickerAttributeBySlotIndexInt(s,k_EStickerAttribute_ID,0);
				const float w=s==slot ? wear : item->GetStickerAttributeBySlotIndexFloat(s,k_EStickerAttribute_Wear,0);
				if ( !k ) continue;
				fields+=CFmtStr("%s%d=%u",first ? " stk:" : ",",s,k);
				if ( w>0.0001f ) fields+=CFmtStr("@%.4f",w);
				first=false;
			}
			fits=length+fields.Length()+2<=254; // include CRLF
			break;
		}
		g_pFullFileSystem->Close(file);
		if ( !fits ) Warning("[offline inventory] sticker save row missing or exceeds backend loader limit\n");
		return fits;
	}
	bool RejectSticker()
	{
		return Reject(1086,"#SFUI_InvError_Item_Not_Given");
	}
	void FailSticker()
	{
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].sticker ) m_Commands.Remove(i);
		m_Sticker.Clear();
		NotifyOfflineInventoryUI();
		RejectSticker();
	}
	void QueueStickerCommand( const char *command )
	{
		OfflineInventoryCommand pending(command); pending.sticker=true;
		m_Commands.AddToTail(pending);
		m_Sticker.sent=false; m_Sticker.uncertain=false; m_Sticker.started=Plat_FloatTime();
	}
	bool ValidateStickerBeforeSubmit()
	{
		if ( !m_Sticker.Active() || m_Sticker.sent ) return false;
		const CEconItemView *tool=OwnedStickerItem(m_Sticker.tool);
		if ( m_Sticker.stage==OfflineStickerTransaction::Clone )
		{
			if ( StickerToolKit(tool)!=m_Sticker.kit || !StickerItemUsable(tool) ) return false;
			m_Sticker.existing.clear();
			CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
			for ( int i=0; i<inventory->GetItemCount(); ++i ) m_Sticker.existing.push_back(inventory->GetItem(i)->GetItemID());
			return true;
		}
		const CEconItemView *target=OwnedStickerItem(m_Sticker.target);
		if ( !StickerSlotValid(target,m_Sticker.slot) || !StickerItemUsable(target) ) return false;
		const uint32 kit=target->GetStickerAttributeBySlotIndexInt(m_Sticker.slot,k_EStickerAttribute_ID,0);
		if ( m_Sticker.stage==OfflineStickerTransaction::Apply )
			return !kit && StickerToolKit(tool)==m_Sticker.kit && StickerItemUsable(tool)
				&& StickerSaveFits(target,m_Sticker.slot,m_Sticker.kit,0);
		const float wear=target->GetStickerAttributeBySlotIndexFloat(m_Sticker.slot,k_EStickerAttribute_Wear,0);
		return kit==m_Sticker.kit && wear==m_Sticker.before
			&& StickerSaveFits(target,m_Sticker.slot,m_Sticker.after>=0.99f ? 0 : kit,m_Sticker.after);
	}
	void CheckStickerTimeout()
	{
		if ( !m_Sticker.Expired(Plat_FloatTime()) ) return;
		if ( !m_Sticker.sent ) { FailSticker(); return; }
		m_Sticker.uncertain=true;
		Warning("[offline inventory] sticker result unconfirmed; retaining request for late SOs, no retry\n");
		RejectSticker();
	}
	void DeliverSticker()
	{
		if ( !m_Sticker.Active() || !m_Sticker.sent ) return;
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		if ( m_Sticker.stage==OfflineStickerTransaction::Clone )
		{
			const uint32 def=CombinedItemIdGetDefIndex(m_Sticker.base);
			uint64 candidate=0;
			for ( int i=0; i<inventory->GetItemCount(); ++i )
			{
				const CEconItemView *item=inventory->GetItem(i);
				if ( item->GetItemIndex()!=def || item->GetCustomPaintKitIndex() || !OwnedStickerItem(item->GetItemID())
					|| std::find(m_Sticker.existing.begin(),m_Sticker.existing.end(),item->GetItemID())!=m_Sticker.existing.end() ) continue;
				bool plain=true;
				for ( int s=0; s<5; ++s ) plain=plain && !item->GetStickerAttributeBySlotIndexInt(s,k_EStickerAttribute_ID,0);
				static CSchemaAttributeDefHandle killEater("kill eater");
				if ( !plain || (killEater && ::FindAttribute(item,killEater)) ) continue;
				if ( candidate ) { FailSticker(); return; } // ambiguity must never consume the sticker
				candidate=item->GetItemID();
			}
			if ( !candidate ) return;
			if ( m_Sticker.uncertain )
			{
				// Grant timed out before any sticker was consumed. Keep the late
				// plain gun, but require a fresh user action to apply the sticker.
				m_Sticker.Clear(); NotifyOfflineInventoryUI();
				Warning("[offline inventory] late base clone retained; sticker not consumed\n");
				return;
			}
			m_Sticker.target=candidate; m_Sticker.stage=OfflineStickerTransaction::Apply;
			QueueStickerCommand(CFmtStr("SG|ut|sticker|%llu|%llu|%d",m_Sticker.tool,candidate,m_Sticker.slot));
			return;
		}
		const CEconItemView *target=OwnedStickerItem(m_Sticker.target);
		if ( !target ) return;
		const uint32 kit=target->GetStickerAttributeBySlotIndexInt(m_Sticker.slot,k_EStickerAttribute_ID,0);
		const float wear=target->GetStickerAttributeBySlotIndexFloat(m_Sticker.slot,k_EStickerAttribute_Wear,0);
		if ( !m_Sticker.Matches(kit,wear,OwnedStickerItem(m_Sticker.tool)!=NULL) ) return;
		const bool apply=m_Sticker.stage==OfflineStickerTransaction::Apply;
		const uint64 id=m_Sticker.target, base=m_Sticker.base;
		const bool removed=!kit;
		Msg("[offline inventory] sticker completed action=%s target=%llu slot=%d kit=%u wear=%.4f\n",
			apply ? "apply" : "scrape",id,m_Sticker.slot,kit,wear);
		m_Sticker.Clear();
		if ( apply && base )
		{
			// This is the player's existing default gun gaining an owned identity,
			// not a second pickup. Avoid listing it twice in the apply result card.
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
		if ( apply || removed )
		{
			char text[32]; V_snprintf(text,sizeof(text),"%llu",id);
			panorama::DispatchEvent(PanoramaComponent_Inventory_ItemCustomizationNotification(),NULL,
				apply ? 1086 : 1053,apply ? "sticker_apply" : "sticker_remove",(const char *)text);
		}
#endif
		NotifyOfflineInventoryUI();
	}
public:
	bool ApplySticker( uint64 toolID, uint64 itemID, int slot )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady
			|| m_Commands.Count()>=128 || toolID==itemID ) return RejectSticker();
		const CEconItemView *tool=OwnedStickerItem(toolID);
		const uint32 kit=StickerToolKit(tool);
		const bool base=CombinedItemIdIsDefIndexAndPaint(itemID);
		const CEconItemView *target=base ? InventoryManager()->GetReferenceEconItem(itemID) : OwnedStickerItem(itemID);
		if ( !kit || !StickerItemUsable(tool) || !StickerSlotValid(target,slot)
			|| target->GetStickerAttributeBySlotIndexInt(slot,k_EStickerAttribute_ID,0) ) return RejectSticker();
		if ( base && (CombinedItemIdGetPaint(itemID) || !target->GetStaticData()->IsBaseItem() || m_Commands.Count()) ) return RejectSticker();
		if ( !base && (!StickerItemUsable(target) || !StickerSaveFits(target,slot,kit,0)) ) return RejectSticker();
		m_Sticker.stage=base ? OfflineStickerTransaction::Clone : OfflineStickerTransaction::Apply;
		m_Sticker.tool=toolID; m_Sticker.target=base ? 0 : itemID; m_Sticker.base=base ? itemID : 0;
		m_Sticker.slot=slot; m_Sticker.kit=kit;
		if ( base ) QueueStickerCommand(CFmtStr("SG|f|%llu|W0.000000|ST0",itemID));
		else QueueStickerCommand(CFmtStr("SG|ut|sticker|%llu|%llu|%d",toolID,itemID,slot));
		return true;
	}
	bool WearSticker( uint64 itemID, int slot )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady
			|| m_Commands.Count()>=128 ) return RejectSticker();
		const CEconItemView *target=OwnedStickerItem(itemID);
		if ( !StickerSlotValid(target,slot) || !StickerItemUsable(target) ) return RejectSticker();
		const uint32 kitID=target->GetStickerAttributeBySlotIndexInt(slot,k_EStickerAttribute_ID,0);
		const CStickerKit *kit=OfflineValidStickerKit(kitID);
		const float before=target->GetStickerAttributeBySlotIndexFloat(slot,k_EStickerAttribute_Wear,0);
		if ( !kit || !OfflineStickerWearValid(before) || !OfflineStickerWearValid(kit->flWearMin)
			|| !OfflineStickerWearValid(kit->flWearMax) || kit->flWearMin>kit->flWearMax ) return RejectSticker();
		const float after=OfflineStickerNextWear(before,kit->flWearMin,kit->flWearMax);
		if ( !StickerSaveFits(target,slot,after>=0.99f ? 0 : kitID,after) ) return RejectSticker();
		m_Sticker.stage=OfflineStickerTransaction::Scrape; m_Sticker.target=itemID;
		m_Sticker.slot=slot; m_Sticker.kit=kitID; m_Sticker.before=before; m_Sticker.after=after;
		QueueStickerCommand(CFmtStr("SG|ut|stickerwear|%llu|%d|%.4f",itemID,slot,after));
		return true;
	}
