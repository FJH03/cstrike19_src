// Methods of COfflineInventory. Use the existing external runtime's public
// command bridge; an accepted mailbox is not proof that charges were saved.
private:
	static bool SprayDecimal( const char *text, size_t length, uint64 maximum, uint64 &value )
	{
		value=0;
		if ( !length ) return false;
		for ( size_t i=0; i<length; ++i )
		{
			if ( text[i]<'0' || text[i]>'9' ) return false;
			const uint64 digit=uint64(text[i]-'0');
			if ( digit>maximum || value>(maximum-digit)/10 ) return false;
			value=value*10+digit;
		}
		return true;
	}
	bool SpraySaved( uint64 id, uint32 kit, uint32 remaining, bool sealed=false ) const
	{
		if ( !id || !kit || !steamapicontext || !steamapicontext->SteamUser() ) return false;
		char root[MAX_PATH],path[MAX_PATH];
		if ( !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		V_snprintf(path,sizeof(path),"%s/userdata/%u/730/local/stub_items.txt",root,steamapicontext->SteamUser()->GetSteamID().GetAccountID());
		FileHandle_t file=g_pFullFileSystem->Open(path,"rb");
		if ( file==FILESYSTEM_INVALID_HANDLE ) return false;
		const unsigned int size=g_pFullFileSystem->Size(file);
		if ( size>8*1024*1024 ) { g_pFullFileSystem->Close(file); return false; }
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		bool valid=inventory!=NULL,found=false,matches=false;
		std::vector<uint64> rows;
		char line[2048];
		while ( valid && g_pFullFileSystem->ReadLine(line,sizeof(line),file) )
		{
			const size_t length=V_strlen(line);
			if ( !length || line[length-1]!='\n' ) { valid=false; break; }
			const char *p=line;
			while ( *p==' ' || *p=='\t' || *p=='\r' ) ++p;
			if ( *p=='\n' ) continue;
			uint64 fields[6]={0};
			for ( int n=0; n<6; ++n )
			{
				while ( *p==' ' || *p=='\t' ) ++p;
				const char *number=p;
				while ( *p>='0' && *p<='9' ) ++p;
				if ( !SprayDecimal(number,size_t(p-number),n ? 0xffffffffull : ~uint64(0),fields[n])
					|| (*p!=' ' && *p!='\t') ) { valid=false; break; }
			}
			if ( !valid || !fields[0] || std::find(rows.begin(),rows.end(),fields[0])!=rows.end()
				|| !inventory->GetInventoryItemByItemID(fields[0]) ) { valid=false; break; }
			rows.push_back(fields[0]);
			while ( *p==' ' || *p=='\t' ) ++p;
			char *end=NULL; const double wear=strtod(p,&end);
			if ( end==p || !std::isfinite(wear) || wear<0 || wear>1
				|| (*end!=' ' && *end!='\t' && *end!='\r' && *end!='\n') ) { valid=false; break; }
			if ( fields[0]!=id ) continue;
			found=true;
			matches=fields[1]==uint32(sealed ? 1348 : 1349) && fields[3]==kit;
			if ( !sealed )
			{
				const char *charges=V_strstr(end," sprays:");
				if ( !charges ) { matches=false; continue; }
				charges+=8;
				const char *last=charges; while ( *last>='0' && *last<='9' ) ++last;
				uint64 count=0;
				matches=matches && !V_strstr(last," sprays:") && SprayDecimal(charges,size_t(last-charges),0xffffffffull,count)
					&& (*last==' ' || *last=='\r' || *last=='\n' || !*last) && count==remaining;
			}
		}
		// A partially rewritten save cannot prove last-charge deletion. Require
		// complete newline-terminated rows and the same full set as the SO cache.
		const bool complete=valid && g_pFullFileSystem->IsOk(file) && g_pFullFileSystem->EndOfFile(file)
			&& g_pFullFileSystem->Tell(file)==size && g_pFullFileSystem->Size(path)==size
			&& rows.size()==size_t(inventory->GetItemCount());
		g_pFullFileSystem->Close(file);
		return complete && (sealed || remaining ? found && matches : !found);
	}
	bool SprayAvailable() const
	{
		return !Busy() && m_bReady && m_pO1 && m_flBridgeReady>0 && Plat_FloatTime()>=m_flBridgeReady && !m_Commands.Count()
			&& (!g_pFullFileSystem->FileExists("cfg/stub_bridge_cmd.txt","MOD") || !g_pFullFileSystem->Size("cfg/stub_bridge_cmd.txt","MOD"));
	}
	void QueueSpray( const char *command )
	{
		OfflineInventoryCommand pending(command); pending.spray=true; m_Commands.AddToTail(pending);
		m_Spray.started=Plat_FloatTime(); m_Spray.sent=m_Spray.uncertain=false;
	}
	void FailSpray()
	{
		const bool consume=m_Spray.kind==OfflineSprayMutation::Consume;
		const uint32 trace=m_Spray.trace.trace_id();
		FOR_EACH_VEC_BACK(m_Commands,i) if ( m_Commands[i].spray ) m_Commands.Remove(i);
		m_Spray.Clear();
		if ( consume ) OfflineInventorySprayFailed(trace);
		else Reject(1086,"#SFUI_InvError_Item_Not_Given");
		NotifyOfflineInventoryUI();
	}
	void AbandonSprayTrace()
	{
		if ( m_Spray.kind!=OfflineSprayMutation::Consume ) return;
		if ( !m_Spray.sent ) { FailSpray(); return; }
		OfflineInventorySprayFailed(m_Spray.trace.trace_id());
		m_Spray.uncertain=true; // Resolve the debit, but never paint in a later map.
	}
	bool ValidateSprayBeforeSubmit() const
	{
		if ( !m_Spray.Active() || m_Spray.sent ) return false;
		const CEconItemView *item=OwnedStickerItem(m_Spray.id);
		if ( !item || !StickerItemUsable(item) || item->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0)!=m_Spray.kit ) return false;
		if ( m_Spray.kind==OfflineSprayMutation::Unseal ) return item->GetItemIndex()==1348 && SpraySaved(m_Spray.id,m_Spray.kit,0,true);
		uint32 count=0,tint=0;
		static CSchemaAttributeDefHandle charges("sprays remaining"),tintID("spray tint id");
		if ( tintID ) item->FindAttribute(tintID,&tint);
		const CEconItemView *equipped=CSInventoryManager()->GetLocalCSInventory()->GetItemInLoadout(0,LOADOUT_POSITION_SPRAY0);
		return item->GetItemIndex()==1349 && charges && item->FindAttribute(charges,&count) && count==m_Spray.before
			&& equipped && equipped->GetItemID()==m_Spray.id && tint==m_Spray.trace.tint_id()
			&& engine->IsInGame() && !engine->IsPlayingDemo() && m_unSprayWorld==m_Spray.world
			&& fabs(gpGlobals->curtime-m_Spray.trace.creationtime())<=10 && SpraySaved(m_Spray.id,m_Spray.kit,count);
	}
	void CheckSprayTimeout()
	{
		if ( !m_Spray.Active() || m_Spray.uncertain || Plat_FloatTime()-m_Spray.started<10 ) return;
		if ( !m_Spray.sent ) { FailSpray(); return; }
		m_Spray.uncertain=true;
		if ( m_Spray.kind==OfflineSprayMutation::Consume ) OfflineInventorySprayFailed(m_Spray.trace.trace_id());
		else Reject(1086,"#SFUI_InvError_Item_Not_Given");
		Warning("[offline inventory] spray result unconfirmed; waiting for late SO/save, no replay\n");
	}
	void DeliverSpray()
	{
		if ( !m_Spray.Active() || !m_Spray.sent ) return;
		CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		const CEconItemView *item=OwnedStickerItem(m_Spray.id);
		uint32 count=0;
		static CSchemaAttributeDefHandle charges("sprays remaining");
		if ( item && charges ) item->FindAttribute(charges,&count);
		if ( m_Spray.kind==OfflineSprayMutation::Unseal )
		{
			if ( !item || item->GetItemIndex()!=1349 || !count
				|| item->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0)!=m_Spray.kit
				|| !SpraySaved(m_Spray.id,m_Spray.kit,count) ) return;
			const uint64 id=m_Spray.id; const bool late=m_Spray.uncertain;
			m_Spray.Clear();
			if ( !late && CSInventoryManager()->EquipItemInLoadout(0,LOADOUT_POSITION_SPRAY0,id,true) ) OfflineInventoryEquip(id,0,LOADOUT_POSITION_SPRAY0);
#if defined( PANORAMA_ENABLE )
			if ( !late )
			{
				char text[32]; V_snprintf(text,sizeof(text),"%llu",id);
				panorama::DispatchEvent(PanoramaComponent_Inventory_ItemCustomizationNotification(),NULL,9185,"graffity_unseal",(const char *)text);
			}
#endif
			NotifyOfflineInventoryUI(); return;
		}
		if ( m_Spray.after ? (!item || item->GetItemIndex()!=1349 || count!=m_Spray.after
			|| item->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0)!=m_Spray.kit) : item!=NULL ) return;
		if ( !SpraySaved(m_Spray.id,m_Spray.kit,m_Spray.after) ) return;
		const PlayerDecalDigitalSignature trace=m_Spray.trace;
		const bool paint=!m_Spray.uncertain && m_Spray.world==m_unSprayWorld && engine->IsInGame()
			&& !engine->IsPlayingDemo() && fabs(gpGlobals->curtime-trace.creationtime())<=10;
		m_Spray.Clear();
		if ( paint ) OfflineInventorySprayCommitted(trace); else OfflineInventorySprayFailed(trace.trace_id());
		NotifyOfflineInventoryUI();
		// Keep last-charge loadout removal behind the confirmed trace reply.
		if ( engine->IsInGame() ) engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
	}
public:
	bool UnsealSpray( uint64 id )
	{
		if ( Busy() ) return RejectBusy();
		if ( !SprayAvailable() ) return Reject(1086,"#SFUI_InvError_Item_Not_Given");
		const CEconItemView *item=OwnedStickerItem(id);
		const uint32 kit=item ? item->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0) : 0;
		if ( !item || item->GetItemIndex()!=1348 || !OfflineValidSprayKit(kit) || !StickerItemUsable(item)
			|| !SpraySaved(id,kit,0,true) ) return Reject(1086,"#SFUI_InvError_Item_Not_Given");
		m_Spray.kind=OfflineSprayMutation::Unseal; m_Spray.id=id; m_Spray.kit=kit;
		QueueSpray(CFmtStr("SG|ut|spray|%llu",id)); return true;
	}
	bool ConsumeSpray( uint64 id, const PlayerDecalDigitalSignature &trace )
	{
		if ( !SprayAvailable() || !engine->IsInGame() || engine->IsPlayingDemo() || !trace.trace_id() || trace.equipslot()
			|| std::find(m_SprayTraceIDs.begin(),m_SprayTraceIDs.end(),trace.trace_id())!=m_SprayTraceIDs.end()
			|| trace.accountid()!=steamapicontext->SteamUser()->GetSteamID().GetAccountID() || trace.endpos_size()!=3
			|| trace.startpos_size()!=3 || trace.normal_size()!=3 || trace.right_size()!=3
			|| !IsFinite(trace.creationtime()) || fabs(gpGlobals->curtime-trace.creationtime())>10 ) return false;
		for ( int i=0; i<3; ++i ) if ( !IsFinite(trace.endpos(i)) || !IsFinite(trace.startpos(i))
			|| !IsFinite(trace.normal(i)) || !IsFinite(trace.right(i)) ) return false;
		const CEconItemView *item=OwnedStickerItem(id);
		const CEconItemView *equipped=CSInventoryManager()->GetLocalCSInventory()->GetItemInLoadout(0,LOADOUT_POSITION_SPRAY0);
		uint32 count=0,tint=0;
		static CSchemaAttributeDefHandle charges("sprays remaining"),tintID("spray tint id");
		if ( item && tintID ) item->FindAttribute(tintID,&tint);
		if ( !item || item->GetItemIndex()!=1349 || !StickerItemUsable(item) || !charges || !item->FindAttribute(charges,&count)
			|| !count || !equipped || equipped->GetItemID()!=id || tint!=trace.tint_id()
			|| item->GetStickerAttributeBySlotIndexInt(0,k_EStickerAttribute_ID,0)!=trace.tx_defidx()
			|| !OfflineValidSprayKit(trace.tx_defidx()) || !SpraySaved(id,trace.tx_defidx(),count) ) return false;
		m_Spray.kind=OfflineSprayMutation::Consume; m_Spray.id=id; m_Spray.kit=trace.tx_defidx();
		m_Spray.before=count; m_Spray.after=count-1; m_Spray.trace=trace; m_Spray.world=m_unSprayWorld;
		if ( count==1 ) QueueSpray(CFmtStr("SG|del|%llu",id));
		else QueueSpray(CFmtStr("SG|ut|spraycharges|%llu|%u",id,count-1));
		// The trace validity window is ten seconds; keep ample recent IDs so
		// repeated packets cannot cause a second debit after confirmation.
		if ( m_SprayTraceIDs.size()>=64 ) m_SprayTraceIDs.erase(m_SprayTraceIDs.begin());
		m_SprayTraceIDs.push_back(trace.trace_id());
		return true;
	}
