// Methods of COfflineInventory. A removal SO alone is not a durable deletion:
// the runtime also sends one when its inventory save fails.
public:
	bool CanDeleteItem( uint64 id ) const { return OfflineInventoryCanDelete(id); }
	bool DeleteItem( uint64 id )
	{
		if ( Busy() ) return RejectBusy();
		if ( !m_bReady || !m_pO1 || m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || m_Commands.Count()
			|| !CanDeleteItem(id) || !m_Attributes.Load() || !m_Counts.Load() ) return RejectDelete();
		if ( m_Counts.HasPendingSwap() ) return RejectBusy();
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !m_Attributes.DeletionSaved(inventory,id,false) ) return RejectDelete();
		const uint32 definition=inventory->GetInventoryItemByItemID(id)->GetItemIndex();
		if ( !m_Attributes.BeginDeletion(id,definition) ) return RejectDelete();
		m_Delete.id=id; m_Delete.account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
		m_Delete.definition=definition;
		m_Delete.started=Plat_FloatTime();
		OfflineInventoryCommand pending(CFmtStr("SG|del|%llu",id)); pending.deletion=true;
		m_Commands.AddToTail(pending);
		return true;
	}
private:
	bool RemoveRetiredItemMetadata( uint64 id, uint32 account )
	{
		return OfflineRemoveInventoryPattern(id,account) && m_Counts.RemoveDeleted(id)
			&& m_Attributes.RemoveDeleted(id);
	}
	void RetireItemSession( uint64 id, bool currentSession )
	{
		m_UnclaimedCrateRewards.FindAndRemove(id);
		if ( currentSession && m_DeletedItems.Find(id)==m_DeletedItems.InvalidIndex() ) m_DeletedItems.AddToTail(id);
		for ( size_t i=m_StatTrakEarnings.size(); i>0; --i )
			if ( m_StatTrakEarnings[i-1].item==id ) m_StatTrakEarnings.erase(m_StatTrakEarnings.begin()+i-1);
	}
	bool RetireConsumedInputs( uint64 reward, const std::vector<uint64_t> &inputs )
	{
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory || !reward || !steamapicontext || !steamapicontext->SteamUser() ) return false;
		const uint32 account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
		if ( !account ) return false;
		for ( size_t i=0; i<inputs.size(); ++i )
			if ( !OfflineStatTrakCountsState::RealID(inputs[i]) || inputs[i]==reward
				|| inventory->GetInventoryItemByItemID(inputs[i]) ) return false;
		// Called only after the complete transaction is confirmed. A failed
		// sidecar save keeps it active; never retire an arbitrary removal SO.
		for ( size_t i=0; i<inputs.size(); ++i )
			if ( !RemoveRetiredItemMetadata(inputs[i],account) ) return false;
		for ( size_t i=0; i<inputs.size(); ++i )
		{
			RetireItemSession(inputs[i],true);
			if ( engine->IsInGame() && !engine->IsPlayingDemo()
				&& m_RetiredServerItems.Find(inputs[i])==m_RetiredServerItems.InvalidIndex() ) m_RetiredServerItems.AddToTail(inputs[i]);
		}
		return true;
	}
	void SendRetiredItemNotification( double now )
	{
		if ( !m_RetiredServerItems.Count() || now<m_flRetiredServerItem ) return;
		if ( !engine->IsInGame() || engine->IsPlayingDemo() ) { m_RetiredServerItems.RemoveAll(); return; }
		// A trade-up can retire ten held-item snapshots. Pace these reliable
		// commands like loadout reports; client tombstones already reject earnings.
		engine->ServerCmd(CFmtStr("csgo2019_inventory_item_deleted %llu",m_RetiredServerItems[0]));
		m_RetiredServerItems.Remove(0);
		m_flRetiredServerItem=now+0.1;
	}
	void LoadPendingDeletion()
	{
		if ( m_bDeleteRecoveryLoaded || !m_Attributes.Load() ) return;
		m_bDeleteRecoveryLoaded=true;
		if ( !m_Attributes.PendingDeletion() ) return;
		m_Delete.id=m_Attributes.PendingDeletion(); m_Delete.definition=m_Attributes.PendingDeletionDefinition();
		m_Delete.account=m_Attributes.Account(); m_Delete.sent=m_Delete.recovering=true;
		m_Delete.started=Plat_FloatTime();
	}
	void ObserveDeleteSnapshot( const CUtlVector<uint64> &present )
	{
		if ( !m_Delete.Active() || !m_Delete.recovering ) return;
		m_Delete.snapshot=true;
		m_Delete.removed=present.Find(m_Delete.id)==present.InvalidIndex();
	}
	bool RejectDelete()
	{
		return Reject(1004,"#SFUI_InvError_Item_Not_Given");
	}
	void FailDelete()
	{
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].deletion ) m_Commands.Remove(i);
		if ( m_Attributes.ClearDeletion() ) m_Delete.Clear();
		else
		{
			// Even an unsent request must remain blocked until its durable
			// intent can be retired. Reconcile it without replaying the command.
			m_Delete.sent=m_Delete.recovering=m_Delete.snapshot=m_Delete.uncertain=true;
		}
		RejectDelete(); NotifyOfflineInventoryUI();
	}
	bool ValidateDeleteBeforeSubmit() const
	{
		if ( !m_Delete.Active() || m_Delete.sent || !CanDeleteItem(m_Delete.id)
			|| steamapicontext->SteamUser()->GetSteamID().GetAccountID()!=m_Delete.account ) return false;
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		const CEconItemView *item=inventory->GetInventoryItemByItemID(m_Delete.id);
		return item && item->GetItemIndex()==m_Delete.definition && !m_Counts.HasPendingSwap()
			&& m_Attributes.DeletionSaved(inventory,m_Delete.id,false);
	}
	bool RetainPendingDeletion( uint64 id )
	{
		if ( !m_Delete.Active() || !m_Delete.sent || m_Delete.id!=id ) return false;
		m_Delete.removed=true;
		return true;
	}
	void CheckDeleteTimeout()
	{
		if ( !m_Delete.Active() || m_Delete.uncertain || Plat_FloatTime()-m_Delete.started<15 ) return;
		if ( !m_Delete.sent ) { FailDelete(); return; }
		m_Delete.uncertain=true;
		Warning("[offline inventory] deletion unconfirmed item=%llu; awaiting SO/save, no replay\n",m_Delete.id);
		RejectDelete();
	}
	void DeliverDelete( bool drained=true )
	{
		if ( !m_Delete.Active() || !m_Delete.sent || Plat_FloatTime()<m_Delete.retryAfter ) return;
		if ( m_Delete.recovering && (!m_bReady || !m_Delete.snapshot || !drained
			|| m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady || m_Commands.Count()
			|| (g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt","MOD") && g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt","MOD"))) ) return;
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory || !steamapicontext || !steamapicontext->SteamUser()
			|| steamapicontext->SteamUser()->GetSteamID().GetAccountID()!=m_Delete.account ) return;
		const CEconItemView *retained=inventory->GetInventoryItemByItemID(m_Delete.id);
		if ( m_Delete.recovering && !m_Delete.removed )
		{
			// The previous process may have stopped before publishing the
			// request, or the backend may have failed to save. Keep that item.
			if ( !retained || retained->GetAccountID()!=m_Delete.account || retained->GetItemIndex()!=m_Delete.definition
				|| !m_Attributes.DeletionSaved(inventory,m_Delete.id,false) ) return;
			if ( !m_Attributes.ClearDeletion() ) { m_Delete.retryAfter=Plat_FloatTime()+0.25; return; }
			m_Delete.Clear(); NotifyOfflineInventoryUI(); return;
		}
		if ( !m_Delete.removed ) return;
		if ( (retained && retained->GetAccountID()!=m_Delete.account) || !m_Attributes.DeletionSaved(inventory,m_Delete.id,true) ) return;
		if ( !RemoveRetiredItemMetadata(m_Delete.id,m_Delete.account) || !m_Attributes.ClearDeletion() )
		{
			m_Delete.retryAfter=Plat_FloatTime()+0.25; return;
		}
		const uint64 id=m_Delete.id;
		const bool recovering=m_Delete.recovering;
		inventory->RemoveLocalEconItem(id);
		inventory->FinishLocalInventoryUpdate();
		// On restart the backend can immediately reuse this ID. Old-session
		// tombstones must never suppress that new item's SO or counters.
		RetireItemSession(id,!recovering);
		m_Delete.Clear();
		// Remove the server snapshot before reporting the fallback loadout. An
		// already-held weapon may remain in play, but cannot earn for a deleted ID.
		if ( !recovering && engine->IsInGame() && !engine->IsPlayingDemo() )
		{
			engine->ServerCmd(CFmtStr("csgo2019_inventory_item_deleted %llu",id));
			engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
		}
		NotifyOfflineInventoryUI();
	}
