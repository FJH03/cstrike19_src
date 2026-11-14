// Goldy's offline_inventory / offline_steam ABI adapter. Included by the existing
// inventory translation unit so generated VPC projects need no extra source entry.
// Backend binaries: jhmhjhjhj-del/CSGO-2019-port-from-x86-to-x64.
namespace
{
struct OfflineProtoField
{
	uint32 number;
	uint64 value;
	const byte *data;
	uint32 size;
};

// Read only the public SO envelope. Econ objects use the game's generated protobuf.
bool OfflineVarint( const byte *&p, const byte *end, uint64 &value )
{
	value = 0;
	for ( int shift = 0; shift < 70 && p < end; shift += 7 )
	{
		byte b = *p++;
		if ( shift == 63 && b > 1 ) return false;
		value |= uint64( b & 127 ) << shift;
		if ( !( b & 128 ) ) return true;
	}
	return false;
}

bool OfflineFields( const byte *p, uint32 size, CUtlVector< OfflineProtoField > &fields )
{
	const byte *end = p + size;
	while ( p < end )
	{
		uint64 tag;
		if ( !OfflineVarint( p, end, tag ) || !(tag >> 3) || (tag >> 3) > 0x1fffffff ) return false;
		OfflineProtoField f = { uint32(tag >> 3), 0, NULL, 0 };
		switch ( tag & 7 )
		{
		case 0: if ( !OfflineVarint( p, end, f.value ) ) return false; break;
		case 1: if ( end-p < 8 ) return false; p += 8; break;
		case 5: if ( end-p < 4 ) return false; p += 4; break;
		case 2:
			if ( !OfflineVarint( p, end, f.value ) || f.value > uint64(end-p) ) return false;
			f.data = p; f.size = uint32(f.value); p += f.size; break;
		default: return false;
		}
		fields.AddToTail( f );
	}
	return true;
}

struct OfflineInventoryCommand
{
	CUtlString text;
	uint64 itemID;
	int team, slot;
	bool gcEquip;
	bool sticker;
	bool spray;
	bool initialization;
	bool purchase;
	bool name;
	bool swap;
	bool deletion;
	uint32 transaction;
	uint64 reward;
	OfflineInventoryCommand( const char *command ) : text(command), itemID(0), team(0), slot(0), gcEquip(false), sticker(false), spray(false), initialization(false), purchase(false), name(false), swap(false), deletion(false), transaction(0), reward(0) {}
	OfflineInventoryCommand( uint64 id, int t, int s ) : itemID(id), team(t), slot(s), gcEquip(true), sticker(false), spray(false), initialization(false), purchase(false), name(false), swap(false), deletion(false), transaction(0), reward(0) {}
};

typedef uint32 (__cdecl *OfflineO1)( uint32, const void *, uint32, void *, uint32, uint32 * );

#include "offline_inventory_patterns.inc"
#include "offline_inventory_attributes.inc"
#include "offline_inventory_stattrak_counts.inc"

struct OfflineInventoryDelete
{
	uint64 id;
	uint32 account,definition;
	bool sent,removed,uncertain,recovering,snapshot;
	double started,retryAfter;
	OfflineInventoryDelete() { Clear(); }
	void Clear() { id=0; account=definition=0; sent=removed=uncertain=recovering=snapshot=false; started=retryAfter=0; }
	bool Active() const { return id!=0; }
};

struct OfflineSprayMutation
{
	enum Kind { Idle, Unseal, Consume };
	Kind kind;
	uint64 id;
	uint32 kit, before, after, world;
	double started;
	bool sent, uncertain;
	PlayerDecalDigitalSignature trace;
	OfflineSprayMutation() { Clear(); }
	void Clear() { kind=Idle; id=0; kit=before=after=world=0; started=0; sent=uncertain=false; trace.Clear(); }
	bool Active() const { return kind!=Idle; }
};

class COfflineInventory : public CAutoGameSystemPerFrame, public CGameEventListener
{
public:
	COfflineInventory() : CAutoGameSystemPerFrame( "OfflineInventory" ), m_pGC(NULL),
		m_pO1(NULL), m_bReady(false), m_bDeleteRecoveryLoaded(false), m_flBridgeReady(0), m_flHello(0), m_flCommand(0), m_unNextReward(0), m_unSprayWorld(0),
		m_flRetiredServerItem(0), m_flCountRetry(0), m_flCountWarning(0), m_flCountRefreshRetry(0), m_bCountRefreshRequested(true) {}

	virtual bool Init() OVERRIDE
	{
		ListenForGameEvent( "round_start" );
		return true;
	}

	virtual void FireGameEvent( IGameEvent *event ) OVERRIDE
	{
		m_bCountRefreshRequested = true;
	}

	bool Queue( const char *command )
	{
		if ( !m_bDeleteRecoveryLoaded || m_Delete.Active() ) return false;
		if ( Busy() && !V_strncmp(command,"SG|f|",5) ) return false;
		if ( !m_pO1 || m_Commands.Count() >= 128 ) return false;
		m_Commands.AddToTail( OfflineInventoryCommand(command) );
		return true;
	}
	bool QueueBaseEquip( uint64 id, int team, int slot )
	{
		if ( !m_bDeleteRecoveryLoaded || m_Delete.Active() ) return false;
		if ( !m_pGC || m_Commands.Count() >= 128 ) return false;
		m_Commands.AddToTail( OfflineInventoryCommand(id,team,slot) );
		return true;
	}
	bool Ready() const { return m_bReady && m_bDeleteRecoveryLoaded && !m_Delete.recovering; }
	bool CanSpray() const { return SprayAvailable(); }
	bool Busy() const { return !m_bDeleteRecoveryLoaded || m_Delete.Active() || m_Transaction.Active() || m_Sticker.Active() || m_Name.Active() || m_Swap.Active() || m_Counts.HasPendingSwap() || m_Spray.Active() || m_StorePurchase.Active() || m_Attributes.HasPendingStickerInitialization() || !m_StatTrakEarnings.empty(); }
	void ReceiveStatTrakEarning( const OfflineStatTrakEarning &earned )
	{
		if ( m_DeletedItems.Find(earned.item)!=m_DeletedItems.InvalidIndex() ) return;
		if ( !earned.session || !earned.sequence || !earned.item || CombinedItemIdIsDefIndexAndPaint(earned.item)
			|| !earned.definition || earned.definition>65535 || earned.scoreType>1 || !earned.amount || earned.amount>0x7fffffffu ) return;
		// Network commands are reliable, but retaining the event until the durable
		// ledger accepts it also handles a temporarily unavailable save directory.
		m_StatTrakEarnings.push_back(earned);
	}
	void PrintTransaction() const
	{
		Msg("[offline inventory] transaction=%u sent=%d unconfirmed=%d reward=%llu\n",
			m_Transaction.Request(),m_Transaction.Sent(),m_Transaction.Uncertain(),m_Transaction.Reward());
		Msg("[offline inventory] sticker stage=%d sent=%d unconfirmed=%d tool=%llu target=%llu slot=%d kit=%u wear=%.4f\n",
			int(m_Sticker.stage),m_Sticker.sent,m_Sticker.uncertain,m_Sticker.tool,m_Sticker.target,m_Sticker.slot,m_Sticker.kit,m_Sticker.after);
	}
	bool OpenCrate( uint64 keyID, uint64 crateID )
	{
		if ( Busy() ) return RejectBusy();
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory || !crateID || keyID==crateID || !inventory->GetInventoryItemByItemID(crateID)
			|| (keyID && !inventory->GetInventoryItemByItemID(keyID)) ) return Reject(1007);
		const CEconItemView *crate=inventory->GetInventoryItemByItemID(crateID);
		if ( !crate->GetStaticData() || !(crate->GetStaticData()->GetCapabilities() & ITEM_CAP_DECODABLE) ) return Reject(1007);
		if ( crate->GetOrigin()==kEconItemOrigin_PreviewItem ) return Reject(1007);
		if ( keyID )
		{
			const CEconItemView *key=inventory->GetInventoryItemByItemID(keyID);
			static CSchemaAttributeDefHandle escrowAttr("tool escrow until date"), useAfterAttr("use after date");
			RTime32 useAfter=0;
			if ( (escrowAttr && ::FindAttribute(key,escrowAttr))
				|| (useAfterAttr && key->FindAttribute(useAfterAttr,&useAfter) && useAfter>RTime32(time(NULL))) ) return Reject(1007);
			if ( !key->GetStaticData() || !key->GetStaticData()->GetEconTool()
				|| V_stricmp(key->GetStaticData()->GetEconTool()->GetTypeName(),"decoder_ring")
				|| !(key->GetStaticData()->GetEconTool()->GetCapabilities() & ITEM_CAP_DECODABLE)
				|| !key->GetStaticData()->GetEconTool()->CanApplyTo(key,crate) )
				return Reject(1007,"#StoreCheckout_ContainerOpening_NoMatch");
			// IEconTool::CanApplyTo defaults to true. Match the actual key/crate
			// restriction too, as the inventory context-menu compatibility filter does.
			if ( crate->GetStaticData()->GetEconTool() )
			{
				const char *required=crate->GetStaticData()->GetEconTool()->GetUsageRestriction();
				const char *provided=key->GetStaticData()->GetEconTool()->GetUsageRestriction();
				if ( provided && !V_strcmp(provided,"any") ) provided=required;
				if ( (provided==NULL)!=(required==NULL) || (provided && V_strcmp(provided,required)) )
					return Reject(1007,"#StoreCheckout_ContainerOpening_NoMatch");
			}
			else if ( crate->GetStaticData()->GetAssociatedItemsDefIndexes().Find(key->GetItemIndex())
				==crate->GetStaticData()->GetAssociatedItemsDefIndexes().InvalidIndex() )
				return Reject(1007,"#StoreCheckout_ContainerOpening_NoMatch");
		}
		else
		{
			const CUtlVector<item_definition_index_t> &tools=crate->GetStaticData()->GetAssociatedItemsDefIndexes();
			FOR_EACH_VEC(tools,i)
			{
				const CEconItemDefinition *tool=GetItemSchema()->GetItemDefinition(tools[i]);
				if ( tool && tool->GetEconTool() && !V_stricmp(tool->GetEconTool()->GetTypeName(),"decoder_ring") )
					return Reject(1007,"#StoreCheckout_ContainerOpening_NoMatch");
			}
		}
		OfflineInventoryReward reward;
		if ( !OfflineChooseCrateReward(crate,reward) ) return Reject(1007);
		const uint64 rewardID=AllocateRewardID();
		if ( !rewardID ) return Reject(1007);
		// Match the backend's six-decimal save format before it publishes the SO.
		CFmtStr command("SG|ut|decode|%llu|%llu|%llu|%llu|w%.6f|st%d",keyID,crateID,rewardID,reward.faux,reward.wear,int(reward.stattrak));
		uint64 inputs[2]={crateID,keyID};
		if ( !m_Attributes.Reserve(rewardID,reward,inputs,keyID ? 2 : 1) ) return Reject(1007);
		if ( QueueTransaction(1007,command,rewardID,inputs,keyID ? 2 : 1) ) return true;
		m_Attributes.Remove(rewardID);
		return false;
	}
	bool Craft( const uint64 *ids, int count, int16 recipe )
	{
		if ( Busy() ) return RejectBusy();
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory || !ids || count!=10 || recipe<0 ) return Reject(1002);
		for ( int i=0; i<count; ++i )
		{
			if ( !ids[i] || !inventory->GetInventoryItemByItemID(ids[i]) ) return Reject(1002);
			for ( int j=0; j<i; ++j ) if ( ids[j]==ids[i] ) return Reject(1002);
		}
		OfflineInventoryReward reward;
		if ( !OfflineChooseTradeUpReward(ids,count,recipe,reward) )
		{
			for ( int i=0; i<count; ++i ) Warning("[offline inventory] trade-up input[%d]=%llu\n",i,ids[i]);
			return Reject(1002);
		}
		const uint64 rewardID=AllocateRewardID();
		if ( !rewardID ) return Reject(1002);
		CUtlString command(CFmtStr("SG|ut|tradeup|%llu|%llu|w%.6f|st%d",rewardID,reward.faux,reward.wear,int(reward.stattrak)));
		for ( int i=0; i<count; ++i ) command += CFmtStr("|%llu",ids[i]);
		if ( !m_Attributes.Reserve(rewardID,reward,ids,count) ) return Reject(1002);
		if ( QueueTransaction(1002,command.Get(),rewardID,ids,count) ) return true;
		m_Attributes.Remove(rewardID);
		return false;
	}
	bool SetItemPosition( uint64 itemID, uint32 position )
	{
		if ( !m_bReady || !position || !CSInventoryManager()->GetLocalCSInventory()->GetInventoryItemByItemID(itemID) ) return false;
		// This runtime has no GC 1001/1077 handlers. Its existing acknowledgement
		// command persists positions and publishes the authoritative SO update.
		const bool queued=Queue(CFmtStr("SG|ack|%llu|%u",itemID,position));
		if ( queued ) m_UnclaimedCrateRewards.FindAndRemove(itemID);
		return queued;
	}
	bool IsUnclaimedCrateReward( uint64 itemID ) const
	{
		return m_UnclaimedCrateRewards.Find(itemID)!=m_UnclaimedCrateRewards.InvalidIndex();
	}
	bool SetItemPositions( const CMsgSetItemPositions &positions )
	{
		const int count=positions.item_positions_size();
		if ( !m_pO1 || !m_bReady || !count || count>128-m_Commands.Count() ) return false;
		for ( int i=0; i<count; ++i )
			if ( !positions.item_positions(i).position() || !CSInventoryManager()->GetLocalCSInventory()->GetInventoryItemByItemID(positions.item_positions(i).item_id()) ) return false;
		for ( int i=0; i<count; ++i )
			SetItemPosition(positions.item_positions(i).item_id(),positions.item_positions(i).position());
		return true;
	}

#include "offline_inventory_stickers.inc"
#include "offline_inventory_names.inc"
#include "offline_inventory_stattrak_swap.inc"
#include "offline_inventory_sprays.inc"
#include "offline_inventory_purchases.inc"
#include "offline_inventory_delete.inc"

	virtual void LevelInitPreEntity() OVERRIDE { ++m_unSprayWorld; m_SprayTraceIDs.clear(); AbandonSprayTrace(); m_RetiredServerItems.RemoveAll(); }
	virtual void LevelShutdownPreEntity() OVERRIDE { ++m_unSprayWorld; m_SprayTraceIDs.clear(); AbandonSprayTrace(); m_RetiredServerItems.RemoveAll(); }

	virtual void Shutdown() OVERRIDE
	{
		StopListeningForAllEvents();
		// The client inventory is still live here. Join the last writer before
		// client teardown, including earnings queued since that writer started.
		for ( int failures=0; !m_StatTrakEarnings.empty() && failures<8; )
		{
			if ( (m_StatTrakSave.Active() || StartStatTrakSave()) && FinishStatTrakSave(true)==COfflineStatTrakSave::Saved )
				failures=0;
			else
			{
				++failures;
				if ( failures<8 ) ThreadSleep(250);
			}
		}
		if ( !m_StatTrakEarnings.empty() )
			Warning("[offline inventory] could not save %u pending StatTrak earnings before shutdown\n",uint32(m_StatTrakEarnings.size()));
	}

	virtual void Update( float ) OVERRIDE
	{
		// The inventory pump also takes the ledger lock for SOs, swaps and
		// deletions. Let it resume only once our writer has released that lock.
		if ( m_StatTrakSave.Active() && FinishStatTrakSave(false)==COfflineStatTrakSave::Pending ) return;
		UpdateInventory();
		if ( !m_StatTrakEarnings.empty() && Plat_FloatTime()>=m_flCountRetry && !StartStatTrakSave() )
			RetryStatTrakSave();
	}

private:
	void UpdateInventory()
	{
		if ( !GetModuleHandleA("offline_steam_x64.dll") || !steamapicontext
			|| !steamapicontext->SteamUser() || !steamapicontext->SteamClient()
			|| !GetItemSchema() || GetItemSchema()->GetItemDefinitionCount() == 0 )
		{
			CheckTransactionTimeout();
			return;
		}
		LoadPendingDeletion();
		if ( !m_pGC )
		{
			m_pGC = static_cast<ISteamGameCoordinator *>( steamapicontext->SteamClient()->GetISteamGenericInterface(
				SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), STEAMGAMECOORDINATOR_INTERFACE_VERSION ) );
			if ( !m_pGC ) return;
			// Register the inventory as well as its owner: in-game item views resolve
			// their SO backing through GetInventoryForAccount(), not the menu shortcut.
			InventoryManager()->SteamRequestInventory(CSInventoryManager()->GetLocalCSInventory(),
				steamapicontext->SteamUser()->GetSteamID());
			char root[MAX_PATH], path[MAX_PATH];
			if ( GetModuleFileNameA(NULL, root, sizeof(root)) )
			{
				V_StripFilename(root);
				V_snprintf(path,sizeof(path),"%s/bin/x64/offline_inventory_x64.dll",root);
				V_FixSlashes(path);
				V_snprintf(m_szBridgeMailbox,sizeof(m_szBridgeMailbox),"%s/bin/cfg/stub_bridge_cmd.txt",root);
				V_snprintf(m_szBackendMailbox,sizeof(m_szBackendMailbox),"%s/csgo/cfg/stub_bridge_cmd.txt",root);
				HMODULE module = LoadLibraryA(path);
				if ( module ) m_pO1 = reinterpret_cast<OfflineO1>(GetProcAddress(module, "O1"));
			}
			if ( !m_pO1 ) Warning("[offline inventory] command DLL unavailable; inventory is read-only\n");
			// Internal startup guard must also run while a durable deletion is
			// being recovered; user inventory commands remain blocked.
			if ( m_pO1 ) m_Commands.AddToTail(OfflineInventoryCommand("noop"));
		}
		double now = Plat_FloatTime();
		if ( !m_bReady && now >= m_flHello )
		{
			const byte hello[] = { 0xa6,0x0f,0,0x80, 0,0,0,0, 8,1 }; // ClientHello 4006, version 1.
			m_pGC->SendMessage( 4006u | 0x80000000u, hello, sizeof(hello) );
			m_flHello = now + 5;
		}
		uint32 size;
		int messages=0;
		for ( ; messages<64 && m_pGC->IsMessageAvailable(&size); ++messages )
		{
			if ( size < 8 || size > 4*1024*1024 ) { Warning("[offline inventory] invalid packet size\n"); break; }
			CUtlVector<byte> packet; packet.SetCount(size);
			uint32 type=0, received=0;
			if ( m_pGC->RetrieveMessage(&type, packet.Base(), size, &received) != k_EGCResultOK || received < 8 ) break;
			if ( !(type & 0x80000000u) )
			{
				// Public legacy payload excludes GCMsgHdr_t (16 bytes), leaving
				// version + target/source jobs (18 bytes) before the typed body.
				uint16 version=0;
				if ( received>=18 ) V_memcpy(&version,packet.Base(),2);
				if ( version==1 ) HandleLegacy(type,packet.Base()+18,received-18);
				continue;
			}
			uint32 header=0; V_memcpy(&header, packet.Base()+4, 4);
			if ( header > received-8 ) continue;
			Handle(type & 0x7fffffffu, packet.Base()+8+header, received-8-header);
		}
		RefreshStatTrakCounts(now,messages<64 || !m_pGC->IsMessageAvailable(&size));
		// Finish the newly awarded souvenir's planned stickers through the same
		// serialized backend mailbox. Reserved tool IDs make these internal
		// initialization commands idempotent, including after a restart.
		if ( (messages<64 || !m_pGC->IsMessageAvailable(&size)) && m_bReady && !m_Delete.Active() && !m_Sticker.Active() && !m_Name.Active() && !m_Swap.Active() && !m_Spray.Active()
			&& (!m_Transaction.Active() || m_Transaction.Request()==1007) && !m_Commands.Count() && m_flBridgeReady>0 && now>=m_flBridgeReady
			&& (!g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt","MOD") || !g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt","MOD")) )
		{
			uint64 reward=0; CUtlString command;
			const bool recovering=m_Attributes.HasPendingStickerInitialization() && !m_Transaction.Active();
			if ( m_Attributes.NextStickerInitialization(CSInventoryManager()->GetLocalCSInventory(),reward,command) )
			{
				OfflineInventoryCommand pending(command.Get()); pending.initialization=true; pending.reward=reward;
				m_Commands.AddToTail(pending);
			}
			if ( recovering && !m_Attributes.HasPendingStickerInitialization() )
			{
				NotifyOfflineInventoryUI();
				if ( engine->IsInGame() ) engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
			}
		}
		DeliverRewards();
		DeliverSticker();
		DeliverName();
		DeliverSwap();
		DeliverSpray();
		DeliverStorePurchase();
		DeliverDelete(messages<64 || !m_pGC->IsMessageAvailable(&size));
		SendRetiredItemNotification(now);
		if ( (messages<64 || !m_pGC->IsMessageAvailable(&size)) && m_bReady && !Busy() && !m_Commands.Count() && m_flBridgeReady>0 && now>=m_flBridgeReady
			&& (!g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt","MOD") || !g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt","MOD")) )
			m_Attributes.Reconcile(CSInventoryManager()->GetLocalCSInventory());
		// Drain already queued success/SO traffic before deciding a request
		// timed out, including a backlog exceeding this frame's packet budget.
		if ( messages<64 || !m_pGC->IsMessageAvailable(&size) ) CheckTransactionTimeout();
		if ( m_Commands.Count() && now >= m_flCommand
			&& ( !g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt", "MOD")
				|| g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt", "MOD") == 0 ) )
		{
			const OfflineInventoryCommand &pending = m_Commands[0];
			if ( pending.gcEquip )
			{
				if ( !m_bReady ) return;
				// The backend's SG|eq mailbox only handles owned items. GC 1059
				// also persists base definitions in loadout.txt and updates the SOs.
				CMsgAdjustItemEquippedState request;
				request.set_item_id(pending.itemID);
				request.set_new_class(pending.team);
				request.set_new_slot(pending.slot);
				request.set_swap(false);
				const uint32 messageType = 1059u | 0x80000000u;
				CUtlVector<byte> packet; packet.SetCount(8+request.ByteSize());
				V_memset(packet.Base(),0,8);
				V_memcpy(packet.Base(),&messageType,sizeof(messageType));
				if ( !request.SerializeToArray(packet.Base()+8,packet.Count()-8)
					|| m_pGC->SendMessage(messageType,packet.Base(),packet.Count()) != k_EGCResultOK )
				{
					Warning("[offline inventory] base equip submission failed\n");
					m_flCommand = now + 0.25;
					return;
				}
				m_Commands.Remove(0);
				m_flCommand = now + 0.25;
				return;
			}
			const char *command = pending.text.Get();
			if ( pending.initialization )
			{
				uint64 reward=0; CUtlString expected;
				if ( !m_Attributes.NextStickerInitialization(CSInventoryManager()->GetLocalCSInventory(),reward,expected)
					|| reward!=pending.reward || V_strcmp(command,expected.Get()) )
				{
					m_Commands.Remove(0);
					return;
				}
			}
			if ( (pending.transaction || pending.sticker || pending.name || pending.swap || pending.spray || pending.initialization || pending.purchase || pending.deletion || !V_strncmp(command, "SG|eq|", 6)) && (m_flBridgeReady<=0 || now < m_flBridgeReady) ) return;
			const bool deletion=pending.deletion;
			if ( deletion && !ValidateDeleteBeforeSubmit() ) { FailDelete(); return; }
			const bool swap=pending.swap;
			if ( swap && !ValidateSwapBeforeSubmit() ) { FailSwap(); return; }
			const bool name=pending.name;
			if ( name && !ValidateNameBeforeSubmit() ) { FailName(); return; }
			const bool purchase=pending.purchase;
			if ( purchase && m_StorePurchase.Active() && m_StorePurchase.items[m_StorePurchase.next].sent ) return;
			if ( purchase && !ValidateStorePurchaseBeforeSubmit(pending.reward) ) { FailStorePurchase(); return; }
			const bool sticker=pending.sticker;
			const bool spray=pending.spray;
			if ( sticker && !ValidateStickerBeforeSubmit() ) { FailSticker(); return; }
			if ( spray && !ValidateSprayBeforeSubmit() ) { FailSpray(); return; }
			const uint32 transaction=pending.transaction;
			const uint64 reward=pending.reward;
			if ( transaction )
			{
				// Revalidate immediately before publishing: queued grants/equips can
				// run before this command, and decoding does not validate ownership.
				CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
				bool valid=m_Transaction.Request()==transaction && !m_Transaction.Sent() && !inventory->GetInventoryItemByItemID(reward);
				const std::vector<uint64_t> &inputs=m_Transaction.Inputs();
				for ( size_t i=0; i<inputs.size(); ++i ) valid=valid && inventory->GetInventoryItemByItemID(inputs[i]);
				if ( !valid ) { FailTransaction(); return; }
			}
			uint32 written=0;
			if ( m_pO1(1, command, V_strlen(command)+1, NULL, 0, &written) != 0 )
			{
				Warning("[offline inventory] command submission failed\n");
				if ( transaction ) { FailTransaction(); return; }
				if ( sticker ) { FailSticker(); return; }
				if ( name ) { FailName(); return; }
				if ( swap ) { FailSwap(); return; }
				if ( spray ) { FailSpray(); return; }
				if ( purchase ) { FailStorePurchase(); return; }
				if ( deletion ) { FailDelete(); return; }
				m_flCommand = now + 0.25;
				return;
			}
			// The third-party bridge strips two path components from its DLL path.
			// In bin/x64 it writes bin/cfg; offline_steam reads the EXE's csgo/cfg.
			// Hand the complete command over atomically before awaiting consumption.
			if ( !MoveFileExA(m_szBridgeMailbox,m_szBackendMailbox,MOVEFILE_REPLACE_EXISTING) )
			{
				Warning("[offline inventory] mailbox handoff failed: %lu\n",GetLastError());
				if ( transaction ) { FailTransaction(); return; }
				if ( sticker ) { FailSticker(); return; }
				if ( name ) { FailName(); return; }
				if ( swap ) { FailSwap(); return; }
				if ( spray ) { FailSpray(); return; }
				if ( purchase ) { FailStorePurchase(); return; }
				if ( deletion ) { FailDelete(); return; }
				m_flCommand = now + 0.25;
				return;
			}
			if ( !V_strcmp(command,"noop") ) m_flBridgeReady = now + 13;
			m_Commands.Remove(0);
			m_flCommand = now + 0.25;
			if ( deletion ) { m_Delete.sent=true; m_Delete.started=now; }
			if ( purchase )
			{
				m_StorePurchase.items[m_StorePurchase.next].sent=true;
				m_StorePurchase.started=now;
			}
			if ( spray )
			{
				m_Spray.sent=true; m_Spray.started=now;
			}
			if ( sticker )
			{
				m_Sticker.sent=true;
				m_Sticker.started=now;
				Msg("[offline inventory] sticker submitted stage=%d target=%llu slot=%d\n",int(m_Sticker.stage),m_Sticker.target,m_Sticker.slot);
			}
			if ( name ) { m_Name.sent=true; m_Name.started=now; }
			if ( swap ) { m_Swap.sent=true; m_Swap.started=now; }
			if ( transaction )
			{
				m_Transaction.Submitted(now);
				m_Transaction.SetReward(transaction,reward);
				Msg("[offline inventory] transaction %u submitted via command bridge reward=%llu\n",transaction,reward);
			}
		}
	}

private:
	void RefreshStatTrakCounts( double now, bool drained )
	{
		const bool pending = m_Counts.HasPendingSwap();
		if ( (!m_bCountRefreshRequested && !pending) || now < m_flCountRefreshRetry )
			return;
		if ( !drained || !m_bReady || !m_bDeleteRecoveryLoaded || m_flBridgeReady<=0 || now<m_flBridgeReady
			|| m_Transaction.Active() || m_Sticker.Active() || m_Name.Active() || m_Swap.Active()
			|| m_Delete.Active() || m_Spray.Active() || m_StorePurchase.Active() || m_Commands.Count() || !m_StatTrakEarnings.empty()
			|| (g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt","MOD") && g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt","MOD")) ) return;
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !m_Counts.Recover( inventory ) )
		{
			m_flCountRefreshRetry = now + 1.0;
			return;
		}
		bool changed = false;
		m_bCountRefreshRequested = !m_Counts.Refresh( inventory, changed );
		m_flCountRefreshRetry = m_bCountRefreshRequested ? now + 1.0 : 0.0;
		if ( changed || (pending && !m_Counts.HasPendingSwap()) )
		{
			NotifyOfflineInventoryUI();
			if ( engine->IsInGame() ) engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
		}
	}
	bool StartStatTrakSave()
	{
		if ( !m_bDeleteRecoveryLoaded || !m_bReady || m_StatTrakEarnings.empty() ) return false;
		const OfflineStatTrakEarning &earned=m_StatTrakEarnings.front();
		if ( m_Delete.Active() && earned.item==m_Delete.id ) return false;
		return m_StatTrakSave.Start(m_Counts,earned,CSInventoryManager()->GetLocalCSInventory());
	}
	void RetryStatTrakSave()
	{
		const double now=Plat_FloatTime();
		if ( now>=m_flCountWarning )
		{
			Warning("[offline inventory] StatTrak save pending item=%llu; no acknowledgement sent\n",m_StatTrakEarnings.front().item);
			m_flCountWarning=now+5;
		}
		m_flCountRetry=now+0.25;
	}
	COfflineStatTrakSave::Result FinishStatTrakSave( bool shuttingDown )
	{
		OfflineStatTrakCount committed;
		const COfflineStatTrakSave::Result result=m_StatTrakSave.Finish(committed,shuttingDown);
		if ( result!=COfflineStatTrakSave::Saved )
		{
			if ( result==COfflineStatTrakSave::Failed && !shuttingDown ) RetryStatTrakSave();
			return result;
		}
		const OfflineStatTrakEarning earned=m_StatTrakEarnings.front();
		Assert(earned.item==committed.id);
		m_StatTrakEarnings.erase(m_StatTrakEarnings.begin());
		m_flCountRetry=0;
		if ( !shuttingDown )
		{
			m_Counts.PublishIncrement(CSInventoryManager()->GetLocalCSInventory(),committed);
			if ( engine->IsInGame() && !engine->IsPlayingDemo() )
				engine->ServerCmd(CFmtStr("csgo2019_inventory_stattrak_saved %llu %u %llu %u",earned.session,earned.sequence,earned.item,committed.value));
			NotifyOfflineInventoryUI();
		}
		return result;
	}
	bool RejectBusy()
	{
		Warning("[offline inventory] an inventory transaction is already pending\n");
		return false; // Do not close or fail the operation already being displayed.
	}
	static bool Reject( uint32 request, const char *error=NULL )
	{
		if ( !error ) error=request==1002 ? "#SFUI_SteamConnectionErrorText" : "#StoreCheckout_ContainerOpening_TransientError";
		Warning("[offline inventory] transaction %u failed: %s\n",request,error);
#if defined( PANORAMA_ENABLE )
		if ( request==1007 && panorama::UIEngine()->BAnyHandlerRegisteredForEvent(PanoramaComponent_Inventory_CrateOpenError::symbol) )
			panorama::DispatchEvent(PanoramaComponent_Inventory_CrateOpenError(),NULL,error);
		else if ( CCSGO_GlobalPopups *root=CCSGO_GlobalPopups::GetInstance() )
		{
			// The shipped 2019 scripts have no CrateOpenError listener. Use the
			// existing popup implementation without changing packaged UI data.
			CUI_PopupManager *manager=root->GetPopupManager();
			if ( manager )
			{
				CUI_Popup_Generic *popup=new CUI_Popup_Generic(manager,NULL,NULL);
				popup->SetDisplayOk(request==1002 ? "#CSGO_Recipe_TradeUp" : "",error,NULL);
				manager->ShowPopup(popup);
			}
		}
#endif
		return false;
	}
	void FailTransaction( const char *error=NULL )
	{
		if ( !m_Transaction.Active() ) return;
		const uint32 request=m_Transaction.Request();
		if ( !m_Transaction.Sent() )
			FOR_EACH_VEC(m_Commands,i) if ( m_Commands[i].transaction==request ) m_Attributes.Remove(m_Commands[i].reward);
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].transaction==request ) m_Commands.Remove(i);
		m_Transaction.Finish();
		Reject(request,error);
	}
	void UncertainTransaction()
	{
		if ( !m_Transaction.MarkUncertain() ) return;
		// A timeout is not proof that the backend did not consume the items.
		// Retain this transaction for late replies; do not assign them to a
		// subsequent request or automatically replay the consumption.
		Warning("[offline inventory] transaction result unconfirmed; awaiting inventory synchronization\n");
		Reject(m_Transaction.Request());
	}
	void CheckTransactionTimeout()
	{
		CheckStickerTimeout();
		CheckNameTimeout();
		CheckSwapTimeout();
		CheckSprayTimeout();
		CheckStorePurchaseTimeout();
		CheckDeleteTimeout();
		if ( !m_Transaction.Expired(Plat_FloatTime()) ) return;
		if ( m_Transaction.Sent() ) UncertainTransaction();
		else FailTransaction();
	}
	uint64 AllocateRewardID()
	{
		// Keep IDs above queued ordinary grants, including across a restart.
		uint64 newest=MAX(MAX(m_unNextReward,m_Attributes.MaxID()),1ull<<40);
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		for ( int i=0; i<inventory->GetItemCount(); ++i ) newest=MAX(newest,inventory->GetItem(i)->GetItemID());
		if ( newest>=0xefffffffffffff7full ) return 0;
		return m_unNextReward=newest+129; // At most 128 ordinary grants can precede us.
	}
	bool QueueTransaction( uint32 type, const char *command, uint64 reward, const uint64 *ids, int count )
	{
		if ( !m_pO1 || !m_bReady || m_Commands.Count()>=128 || !m_Attributes.Load() ) return Reject(type);
		// Do not let the popup expire while a consuming command waits for the
		// backend boot guard. Inventory reads and loadout readiness stay separate.
		if ( m_flBridgeReady<=0 || Plat_FloatTime()<m_flBridgeReady )
		{
			Warning("[offline inventory] command bridge is still initializing; transaction not queued\n");
			return Reject(type);
		}
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		std::vector<uint64_t> inputs, existing;
		for ( int i=0; i<count; ++i ) inputs.push_back(ids[i]);
		for ( int i=0; i<inventory->GetItemCount(); ++i ) existing.push_back(inventory->GetItem(i)->GetItemID());
		if ( !m_Transaction.Begin(type,inputs,existing,Plat_FloatTime()) ) return RejectBusy();
		OfflineInventoryCommand pending(command); pending.transaction=type; pending.reward=reward;
		m_Commands.AddToTail(pending);
		return true;
	}
	void DeliverRewards()
	{
		if ( !m_Transaction.Active() ) return;
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		bool consumed=true;
		const std::vector<uint64_t> &inputs=m_Transaction.Inputs();
		for ( size_t i=0; i<inputs.size(); ++i )
			if ( inventory->GetInventoryItemByItemID(inputs[i]) ) consumed=false;
		if ( consumed && m_Transaction.UnlockAccepted() && !m_Transaction.Reward() )
		{
			std::vector<uint64_t> candidates;
			for ( int i=0; i<inventory->GetItemCount(); ++i )
			{
				const CEconItemView *item=inventory->GetItem(i);
				if ( (item->GetInventoryPosition() & 0x3fffffffu)==UNACK_ITEM_FOUND_IN_CRATE ) candidates.push_back(item->GetItemID());
			}
			const uint64 id=m_Transaction.FindUnlockFallback(candidates);
			if ( id ) m_Transaction.SetReward(1007,id);
		}
		const uint64 reward=m_Transaction.Reward();
		if ( reward && inventory->GetSOCDataForItem(reward) && !m_Attributes.Ready(reward) )
		{
			CSOEconItem item; inventory->GetSOCDataForItem(reward)->SerializeToProtoBufItem(item);
			if ( m_Attributes.Apply(item) )
			{
				OfflineApplyInventoryPattern(item);
				inventory->ApplyLocalEconItem(item); inventory->FinishLocalInventoryUpdate();
			}
		}
		if ( !m_Attributes.Ready(reward) ) return;
		if ( !m_Transaction.Ready(reward && inventory->GetInventoryItemByItemID(reward),consumed) ) return;
		const std::vector<uint64_t> retiredInputs(inputs);
		if ( !RetireConsumedInputs(reward,retiredInputs) ) return;
		const uint32 request=m_Transaction.Request();
		Msg("[offline inventory] transaction %u completed reward=%llu\n",request,reward);
		if ( request==1007 && !IsUnclaimedCrateReward(reward) )
			m_UnclaimedCrateRewards.AddToTail(reward);
		m_Transaction.Finish(); // Clear before UI callbacks can submit another request.
		NotifyOfflineInventoryUI();
#if defined( PANORAMA_ENABLE )
		char id[32]; V_snprintf(id,sizeof(id),"%llu",reward);
		if ( request==1007 )
			panorama::DispatchEvent(PanoramaComponent_Inventory_ItemCustomizationNotification(),NULL,1007,"crate_unlock",(const char *)id);
		else if ( panorama::UIEngine()->BAnyHandlerRegisteredForEvent(PanoramaComponent_Inventory_CrateOpened::symbol) )
			panorama::DispatchEvent(PanoramaComponent_Inventory_CrateOpened(),NULL,(const char *)id);
		else
		{
			// 2019 mainmenu.js exposes this existing two-string event; its
			// acknowledgement popup commits the item position on confirmation.
			panorama::UIEngine()->DispatchEvent(new panorama::CUIEvent2<const char *, const char *>(
				panorama::CPanoramaSymbol("ShowAcknowledgePopup"),NULL,"",(const char *)id));
		}
#endif
	}
	void HandleLegacy( uint32 type, const byte *body, uint32 size )
	{
		if ( type==1003 )
		{
			if ( m_Transaction.Request()!=1002 || !m_Transaction.Sent() ) return;
			if ( m_Transaction.CraftResponse(body,size)==COfflineInventoryTransaction::CraftInvalid ) UncertainTransaction();
		}
		else if ( type==1008 )
		{
			const COfflineInventoryTransaction::UnlockReply reply=m_Transaction.UnlockResponse(body,size);
			if ( reply==COfflineInventoryTransaction::NoMatch ) FailTransaction("#StoreCheckout_ContainerOpening_NoMatch");
			else if ( reply==COfflineInventoryTransaction::LimitExceeded ) FailTransaction("#StoreCheckout_ContainerOpening_LimitExceeded");
			else if ( reply==COfflineInventoryTransaction::Failed ) FailTransaction();
			else if ( reply==COfflineInventoryTransaction::Malformed ) UncertainTransaction();
		}
	}
	char m_szBridgeMailbox[MAX_PATH], m_szBackendMailbox[MAX_PATH];
	bool OwnerMatches( const OfflineProtoField &field )
	{
		CUtlVector<OfflineProtoField> owner;
		if ( !field.data || !OfflineFields(field.data, field.size, owner) ) return false;
		FOR_EACH_VEC(owner, i)
			if ( owner[i].number == 2 ) return owner[i].value == steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
		return false;
	}
	bool Object( int type, const byte *data, uint32 size, bool remove, COfflineInventoryAttributes::ReceiptSnapshot *receipt=NULL )
	{
		CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
		if ( type == CEconItem::k_nTypeID )
		{
			CSOEconItem item;
			if ( !item.ParseFromArray(data,size) || !item.id() ) return false;
			if ( remove )
			{
				if ( RetainPendingDeletion(item.id()) ) return false;
				inventory->RemoveLocalEconItem(item.id()); m_Attributes.Remove(item.id()); return true;
			}
			if ( m_DeletedItems.Find(item.id())!=m_DeletedItems.InvalidIndex() ) return false;
			if ( m_Delete.Active() && m_Delete.sent && m_Delete.id==item.id() ) m_Delete.removed=false;
			for ( int i=0; i<item.equipped_state_size(); ++i )
				if ( item.equipped_state(i).new_class() >= LOADOUT_COUNT || item.equipped_state(i).new_slot() >= LOADOUT_POSITION_COUNT ) return false;
			m_Attributes.Apply(item,receipt);
			OfflineNormalizeWeaponRarity(item);
			// Explicit per-item templates retain priority over generated rewards.
			OfflineApplyInventoryPattern(item);
			m_Counts.Apply(item);
			return inventory->ApplyLocalEconItem(item);
		}
		if ( type == CEconDefaultEquippedDefinitionInstanceClient::k_nTypeID && !remove )
		{
			CSOEconDefaultEquippedDefinitionInstanceClient item;
			if ( !item.ParseFromArray(data,size) || item.account_id() != steamapicontext->SteamUser()->GetSteamID().GetAccountID()
				|| item.class_id() >= LOADOUT_COUNT || item.slot_id() >= LOADOUT_POSITION_COUNT ) return false;
			inventory->SetDefaultEquippedDefinitionItemBySlot(item.class_id(),item.slot_id(),item.item_definition());
			// SG|eq publishes the owned SO before clearing the old base mapping.
			// A zero definition is only that mapping's removal, not an unequip.
			if ( item.item_definition() ) inventory->ClearLoadoutSlot(item.class_id(),item.slot_id());
			return true;
		}
		return false;
	}
	void Handle( uint32 type, const byte *data, uint32 size )
	{
		CUtlVector<OfflineProtoField> fields;
		if ( !OfflineFields(data,size,fields) ) return;
		if ( type==1090 )
		{
			// Official CMsgGCItemCustomizationNotification descriptor:
			// repeated uint64 item_id=1; optional uint32 request=2.
			uint32 request=0; uint64 first=0;
			FOR_EACH_VEC(fields,i) if ( fields[i].number==2 ) request=uint32(fields[i].value);
			FOR_EACH_VEC(fields,i) if ( fields[i].number==1 )
			{
				if ( !fields[i].data ) first=fields[i].value;
				else { const byte *at=fields[i].data; if ( !OfflineVarint(at,at+fields[i].size,first) ) return; }
				break;
			}
			if ( request==1007 ) m_Transaction.SetReward(request,first);
			return;
		}
		if ( type == 4004 )
		{
			FOR_EACH_VEC(fields,i) if ( fields[i].number==3 && fields[i].data ) Handle(24,fields[i].data,fields[i].size);
			return;
		}
		// This adapter consumes inventory SO traffic only. Matchmaking messages are ignored.
		if ( type != 21 && type != 22 && type != 23 && type != 24 && type != 26 ) return;
		uint32 ownerField = type==24 ? 4 : type==26 ? 6 : 5;
		bool owned=false;
		FOR_EACH_VEC(fields,i) if ( fields[i].number==ownerField ) owned=OwnerMatches(fields[i]);
		if ( !owned ) return;
		bool changed=false;
		if ( type==21 || type==22 || type==23 )
		{
			int objectType=0;
			FOR_EACH_VEC(fields,i) if ( fields[i].number==2 ) objectType=int(fields[i].value);
			FOR_EACH_VEC(fields,i) if ( fields[i].number==3 && fields[i].data ) changed |= Object(objectType,fields[i].data,fields[i].size,type==23);
		}
		else
		{
			CUtlVector<uint64> present;
			bool econSnapshot=false;
			COfflineInventoryAttributes::ReceiptSnapshot receipt;
			FOR_EACH_VEC(fields,i)
			{
				if ( fields[i].number!=2 || !fields[i].data ) continue;
				CUtlVector<OfflineProtoField> objects;
				if ( !OfflineFields(fields[i].data,fields[i].size,objects) ) continue;
				int objectType=0;
				FOR_EACH_VEC(objects,j) if ( objects[j].number==1 ) objectType=int(objects[j].value);
				if ( type==24 && objectType==CEconItem::k_nTypeID ) econSnapshot=true;
				FOR_EACH_VEC(objects,j)
				{
					if ( objects[j].number!=2 || !objects[j].data ) continue;
					if ( type==24 && objectType==CEconItem::k_nTypeID )
					{
						CSOEconItem item;
						if ( !item.ParseFromArray(objects[j].data,objects[j].size) ) return;
						present.AddToTail(item.id());
					}
					changed |= Object(objectType,objects[j].data,objects[j].size,false,type==24 ? &receipt : NULL);
				}
			}
			if ( econSnapshot )
			{
				CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
				for ( int i=inventory->GetItemCount()-1; i>=0; --i )
					if ( present.Find(inventory->GetItem(i)->GetItemID())==present.InvalidIndex() )
					{
						const uint64 id=inventory->GetItem(i)->GetItemID();
						if ( RetainPendingDeletion(id) ) continue;
						inventory->RemoveLocalEconItem(id); m_Attributes.Remove(id);
					}
				ObserveDeleteSnapshot(present);
			}
		}
		if ( changed || type==24 )
		{
			CSInventoryManager()->GetLocalCSInventory()->FinishLocalInventoryUpdate();
			if ( type==24 ) m_bReady=true;
			// The apply popup also listens to PersonaUpdated and would close
			// before receiving its completion event. Publish it after confirmation.
			if ( (!m_Sticker.Active() || m_Sticker.uncertain) && (!m_Name.Active() || m_Name.uncertain)
				&& (!m_Swap.Active() || m_Swap.uncertain) && (!m_Spray.Active() || m_Spray.uncertain)
				&& !m_Delete.Active() && !m_Attributes.HasPendingStickerInitialization()
				&& (!m_Transaction.Active() || m_Attributes.Ready(m_Transaction.Reward())) ) NotifyOfflineInventoryUI();
			if ( engine->IsInGame() && !m_Delete.Active() && m_Spray.kind!=OfflineSprayMutation::Consume ) engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
		}
	}
	static void NotifyOfflineInventoryUI();
	ISteamGameCoordinator *m_pGC;
	OfflineO1 m_pO1;
	bool m_bReady,m_bDeleteRecoveryLoaded;
	double m_flBridgeReady, m_flHello, m_flCommand;
	uint64 m_unNextReward;
	CUtlVector<OfflineInventoryCommand> m_Commands;
	CUtlVector<uint64> m_UnclaimedCrateRewards;
	OfflineNameTransaction m_Name;
	OfflineInventoryDelete m_Delete;
	CUtlVector<uint64> m_DeletedItems;
	CUtlVector<uint64> m_RetiredServerItems;
	double m_flRetiredServerItem;
	OfflineStatTrakSwap m_Swap;
	COfflineInventoryCounts m_Counts;
	COfflineStatTrakSave m_StatTrakSave;
	std::vector<OfflineStatTrakEarning> m_StatTrakEarnings;
	double m_flCountRetry, m_flCountWarning, m_flCountRefreshRetry;
	bool m_bCountRefreshRequested;
	COfflineInventoryTransaction m_Transaction;
	OfflineStickerTransaction m_Sticker;
	OfflineSprayMutation m_Spray;
	COfflineInventoryAttributes m_Attributes;
	uint32 m_unSprayWorld;
	std::vector<uint32> m_SprayTraceIDs;
};
COfflineInventory g_OfflineInventory;
}

extern void NotifyMyPersonaInventoryUpdatedToUI();
void COfflineInventory::NotifyOfflineInventoryUI()
{
	// The adapter applies SOs directly, bypassing the usual pickup-panel refresh.
	// Single-item acknowledgement looks up this existing manager-owned list.
	CSInventoryManager()->RebuildUnacknowledgedItemList();
#if defined( PANORAMA_ENABLE )
	if ( CUiComponent_Inventory::GetInstance() ) CUiComponent_Inventory::GetInstance()->InvalidateInventoryQuery();
#endif
	NotifyMyPersonaInventoryUpdatedToUI();
}

bool OfflineInventoryReadyForLoadout()
{
	return !GetModuleHandleA("offline_steam_x64.dll") || g_OfflineInventory.Ready();
}

bool OfflineInventoryEquip( uint64 itemID, int team, int slot )
{
	if ( team<0 || team>=LOADOUT_COUNT || slot<0 || slot>=LOADOUT_POSITION_COUNT ) return false;
	if ( CombinedItemIdIsDefIndexAndPaint(itemID) )
		return g_OfflineInventory.QueueBaseEquip(itemID,team,slot);
	return g_OfflineInventory.Queue(CFmtStr("SG|eq|%llu|%d|%d",itemID,team,slot));
}

bool OfflineInventoryOpenCrate( uint64 keyID, uint64 crateID ) { return g_OfflineInventory.OpenCrate(keyID,crateID); }
bool OfflineInventoryCraft( const uint64 *ids, int count, int16 recipe ) { return g_OfflineInventory.Craft(ids,count,recipe); }
bool OfflineInventoryApplySticker( uint64 tool, uint64 item, int slot ) { return g_OfflineInventory.ApplySticker(tool,item,slot); }
bool OfflineInventoryWearSticker( uint64 item, int slot ) { return g_OfflineInventory.WearSticker(item,slot); }
bool OfflineInventoryNameItem( uint64 tool, uint64 item, const char *name ) { return g_OfflineInventory.NameItem(tool,item,name); }
bool OfflineInventoryClearName( uint64 item ) { return g_OfflineInventory.ClearName(item); }
bool OfflineInventoryDelete( uint64 item ) { return g_OfflineInventory.DeleteItem(item); }
bool OfflineInventorySwapStatTrak( uint64 tool, uint64 first, uint64 second ) { return g_OfflineInventory.SwapStatTrak(tool,first,second); }
bool OfflineInventoryCanSpray() { return g_OfflineInventory.CanSpray(); }
bool OfflineInventoryUnsealSpray( uint64 item ) { return g_OfflineInventory.UnsealSpray(item); }
bool OfflineInventoryConsumeSpray( uint64 item, const PlayerDecalDigitalSignature &trace ) { return g_OfflineInventory.ConsumeSpray(item,trace); }
bool OfflineInventorySetItemPosition( uint64 itemID, uint32 position ) { return g_OfflineInventory.SetItemPosition(itemID,position); }
bool OfflineInventorySetItemPositions( const CMsgSetItemPositions &positions ) { return g_OfflineInventory.SetItemPositions(positions); }
bool OfflineInventoryIsUnclaimedCrateReward( uint64 itemID ) { return g_OfflineInventory.IsUnclaimedCrateReward(itemID); }
bool OfflineInventoryStorePurchase( const char *references ) { return g_OfflineInventory.StorePurchase(references); }

CON_COMMAND_F( csgo2019_inventory_stattrak_earned, "Persist an earned offline StatTrak event.", FCVAR_SERVER_CAN_EXECUTE | FCVAR_HIDDEN )
{
	// Source tags listen-server notifications as code in InternalProcessStringCmd.
	if ( (args.Source()!=kCommandSrcNetServer && args.Source()!=kCommandSrcCode)
		|| args.ArgC()!=7 || !engine->IsInGame() || engine->IsPlayingDemo()
		|| !GetModuleHandleA("offline_steam_x64.dll") ) return;
	uint64 values[6]={};
	for ( int i=0; i<6; ++i )
		if ( !OfflineNameUnsigned(std::string(args[i+1]),i==0 || i==2 ? ~uint64(0) : 0xffffffffull,values[i]) ) return;
	OfflineStatTrakEarning earned={values[0],values[2],uint32(values[1]),uint32(values[3]),uint32(values[4]),uint32(values[5])};
	g_OfflineInventory.ReceiveStatTrakEarning(earned);
}

CON_COMMAND( csgo2019_inventory_status, "Print offline inventory and equipped item IDs." )
{
	CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
	Msg("[offline inventory] subscribed=%d items=%d\n",g_OfflineInventory.Ready(),inventory->GetItemCount());
	g_OfflineInventory.PrintTransaction();
	for ( int i=0; i<inventory->GetItemCount(); ++i )
	{
		CEconItemView *view=inventory->GetItem(i);
		CEconItem *item=inventory->GetSOCDataForItem(view->GetItemID());
		Msg("[offline inventory] id=%llu def=%d paint=%d viewpaint=%d soc=%d t=%d ct=%d quality=%d rarity=%d wear=%.9g\n",view->GetItemID(),view->GetItemIndex(),
			item ? item->GetCustomPaintKitIndex() : 0,view->GetCustomPaintKitIndex(),view->GetSOCData()!=NULL,
			view->GetEquippedPositionForClass(2),view->GetEquippedPositionForClass(3),
			item ? item->GetQuality() : -1,item ? item->GetRarity() : -1,item ? item->GetCustomPaintKitWear(-1) : -1);
	}
}

CON_COMMAND( csgo2019_inventory_grant, "Grant offline item: <def> [paint or sticker kit for def 1209] [wear] [stattrak 0/1]." )
{
	if ( args.ArgC()<2 || !g_OfflineInventory.Ready() ) return;
	int def=atoi(args[1]), paint=args.ArgC()>2 ? atoi(args[2]) : 0;
	if ( def<=0 || def>65535 || paint<0 || paint>65535 || !GetItemSchema()->GetItemDefinition(def) ) return;
	const bool sticker=def==1209;
	if ( sticker ? !OfflineValidStickerKit(paint) : paint && !GetItemSchema()->GetPaintKitDefinition(paint) ) return;
	if ( !sticker && paint && !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,0))
		&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,1))
		&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,2)) )
	{
		Warning("[offline inventory] paint kit does not belong to this weapon\n");
		return;
	}
	float wear=args.ArgC()>3 ? atof(args[3]) : 0.01f;
	if ( !IsFinite(wear) || wear<0 || wear>1 ) return;
	uint64 faux=CombinedItemIdMakeFromDefIndexAndPaint(def,paint);
	if ( g_OfflineInventory.Queue(CFmtStr("SG|f|%llu|W%.6f|ST%d",faux,sticker ? 0.0f : wear,!sticker && args.ArgC()>4 && atoi(args[4]) ? 1 : 0)) )
		Msg("[offline inventory] grant queued; waiting for backend SO update\n");
}

CON_COMMAND( csgo2019_inventory_equip, "Equip offline item: <itemid> <team 0/2/3> <slot>." )
{
	if ( args.ArgC()!=4 || !g_OfflineInventory.Ready() ) return;
	int team=atoi(args[2]),slot=atoi(args[3]); uint64 id=Q_atoui64(args[1]);
	if ( team<0 || team>=LOADOUT_COUNT || slot<0 || slot>=LOADOUT_POSITION_COUNT ) return;
	if ( CSInventoryManager()->EquipItemInLoadout(team,slot,id,true) ) OfflineInventoryEquip(id,team,slot);
}
