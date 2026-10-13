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
	OfflineInventoryCommand( const char *command ) : text(command), itemID(0), team(0), slot(0), gcEquip(false) {}
	OfflineInventoryCommand( uint64 id, int t, int s ) : itemID(id), team(t), slot(s), gcEquip(true) {}
};

typedef uint32 (__cdecl *OfflineO1)( uint32, const void *, uint32, void *, uint32, uint32 * );

class COfflineInventory : public CAutoGameSystemPerFrame
{
public:
	COfflineInventory() : CAutoGameSystemPerFrame( "OfflineInventory" ), m_pGC(NULL),
		m_pO1(NULL), m_bReady(false), m_flBridgeReady(0), m_flHello(0), m_flCommand(0) {}

	bool Queue( const char *command )
	{
		if ( !m_pO1 || m_Commands.Count() >= 128 ) return false;
		m_Commands.AddToTail( OfflineInventoryCommand(command) );
		return true;
	}
	bool QueueBaseEquip( uint64 id, int team, int slot )
	{
		if ( !m_pGC || m_Commands.Count() >= 128 ) return false;
		m_Commands.AddToTail( OfflineInventoryCommand(id,team,slot) );
		return true;
	}
	bool Ready() const { return m_bReady; }

	virtual void Update( float ) OVERRIDE
	{
		if ( !GetModuleHandleA("offline_steam_x64.dll") || !steamapicontext
			|| !steamapicontext->SteamUser() || !steamapicontext->SteamClient()
			|| !GetItemSchema() || GetItemSchema()->GetItemDefinitionCount() == 0 ) return;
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
			Queue("noop"); // Start backend boot guard before the first equip request.
		}
		double now = Plat_FloatTime();
		if ( !m_bReady && now >= m_flHello )
		{
			const byte hello[] = { 0xa6,0x0f,0,0x80, 0,0,0,0, 8,1 }; // ClientHello 4006, version 1.
			m_pGC->SendMessage( 4006u | 0x80000000u, hello, sizeof(hello) );
			m_flHello = now + 5;
		}
		uint32 size;
		for ( int i=0; i<64 && m_pGC->IsMessageAvailable(&size); ++i )
		{
			if ( size < 8 || size > 4*1024*1024 ) { Warning("[offline inventory] invalid packet size\n"); break; }
			CUtlVector<byte> packet; packet.SetCount(size);
			uint32 type=0, received=0;
			if ( m_pGC->RetrieveMessage(&type, packet.Base(), size, &received) != k_EGCResultOK || received < 8 ) break;
			uint32 header=0; V_memcpy(&header, packet.Base()+4, 4);
			if ( header > received-8 ) continue;
			Handle(type & 0x7fffffffu, packet.Base()+8+header, received-8-header);
		}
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
			if ( !V_strncmp(command, "SG|eq|", 6) && now < m_flBridgeReady ) return;
			uint32 written=0;
			if ( m_pO1(1, command, V_strlen(command)+1, NULL, 0, &written) != 0 )
			{
				Warning("[offline inventory] command submission failed\n");
				m_flCommand = now + 0.25;
				return;
			}
			// The third-party bridge strips two path components from its DLL path.
			// In bin/x64 it writes bin/cfg; offline_steam reads the EXE's csgo/cfg.
			// Hand the complete command over atomically before awaiting consumption.
			if ( !MoveFileExA(m_szBridgeMailbox,m_szBackendMailbox,MOVEFILE_REPLACE_EXISTING) )
			{
				Warning("[offline inventory] mailbox handoff failed: %lu\n",GetLastError());
				m_flCommand = now + 0.25;
				return;
			}
			if ( !V_strcmp(command,"noop") ) m_flBridgeReady = now + 13;
			m_Commands.Remove(0);
			m_flCommand = now + 0.25;
		}
	}

private:
	char m_szBridgeMailbox[MAX_PATH], m_szBackendMailbox[MAX_PATH];
	bool OwnerMatches( const OfflineProtoField &field )
	{
		CUtlVector<OfflineProtoField> owner;
		if ( !field.data || !OfflineFields(field.data, field.size, owner) ) return false;
		FOR_EACH_VEC(owner, i)
			if ( owner[i].number == 2 ) return owner[i].value == steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
		return false;
	}
	bool Object( int type, const byte *data, uint32 size, bool remove )
	{
		CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
		if ( type == CEconItem::k_nTypeID )
		{
			CSOEconItem item;
			if ( !item.ParseFromArray(data,size) || !item.id() ) return false;
			if ( remove ) { inventory->RemoveLocalEconItem(item.id()); return true; }
			for ( int i=0; i<item.equipped_state_size(); ++i )
				if ( item.equipped_state(i).new_class() >= LOADOUT_COUNT || item.equipped_state(i).new_slot() >= LOADOUT_POSITION_COUNT ) return false;
			return inventory->ApplyLocalEconItem(item);
		}
		if ( type == CEconDefaultEquippedDefinitionInstanceClient::k_nTypeID && !remove )
		{
			CSOEconDefaultEquippedDefinitionInstanceClient item;
			if ( !item.ParseFromArray(data,size) || item.account_id() != steamapicontext->SteamUser()->GetSteamID().GetAccountID()
				|| item.class_id() >= LOADOUT_COUNT || item.slot_id() >= LOADOUT_POSITION_COUNT ) return false;
			inventory->SetDefaultEquippedDefinitionItemBySlot(item.class_id(),item.slot_id(),item.item_definition());
			inventory->ClearLoadoutSlot(item.class_id(),item.slot_id());
			return true;
		}
		return false;
	}
	void Handle( uint32 type, const byte *data, uint32 size )
	{
		CUtlVector<OfflineProtoField> fields;
		if ( !OfflineFields(data,size,fields) ) return;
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
					changed |= Object(objectType,objects[j].data,objects[j].size,false);
				}
			}
			if ( econSnapshot )
			{
				CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
				for ( int i=inventory->GetItemCount()-1; i>=0; --i )
					if ( present.Find(inventory->GetItem(i)->GetItemID())==present.InvalidIndex() ) inventory->RemoveLocalEconItem(inventory->GetItem(i)->GetItemID());
			}
		}
		if ( changed || type==24 )
		{
			CSInventoryManager()->GetLocalCSInventory()->FinishLocalInventoryUpdate();
			if ( type==24 ) m_bReady=true;
			NotifyOfflineInventoryUI();
			if ( engine->IsInGame() ) engine->ClientCmd_Unrestricted("csgo2019_loadout_report");
		}
	}
	static void NotifyOfflineInventoryUI();
	ISteamGameCoordinator *m_pGC;
	OfflineO1 m_pO1;
	bool m_bReady;
	double m_flBridgeReady, m_flHello, m_flCommand;
	CUtlVector<OfflineInventoryCommand> m_Commands;
};
COfflineInventory g_OfflineInventory;
}

extern void NotifyMyPersonaInventoryUpdatedToUI();
void COfflineInventory::NotifyOfflineInventoryUI() { NotifyMyPersonaInventoryUpdatedToUI(); }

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

CON_COMMAND( csgo2019_inventory_status, "Print offline inventory and equipped item IDs." )
{
	CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
	Msg("[offline inventory] subscribed=%d items=%d\n",g_OfflineInventory.Ready(),inventory->GetItemCount());
	for ( int i=0; i<inventory->GetItemCount(); ++i )
	{
		CEconItemView *view=inventory->GetItem(i);
		CEconItem *item=inventory->GetSOCDataForItem(view->GetItemID());
		Msg("[offline inventory] id=%llu def=%d paint=%d viewpaint=%d soc=%d t=%d ct=%d\n",view->GetItemID(),view->GetItemIndex(),
			item ? item->GetCustomPaintKitIndex() : 0,view->GetCustomPaintKitIndex(),view->GetSOCData()!=NULL,
			view->GetEquippedPositionForClass(2),view->GetEquippedPositionForClass(3));
	}
}

CON_COMMAND( csgo2019_inventory_grant, "Grant offline item: <def> [paint] [wear] [stattrak 0/1]." )
{
	if ( args.ArgC()<2 || !g_OfflineInventory.Ready() ) return;
	int def=atoi(args[1]), paint=args.ArgC()>2 ? atoi(args[2]) : 0;
	if ( def<=0 || def>65535 || paint<0 || paint>65535 || !GetItemSchema()->GetItemDefinition(def)
		|| (paint && !GetItemSchema()->GetPaintKitDefinition(paint)) ) return;
	if ( paint && !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,0))
		&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,1))
		&& !GetItemSchema()->GetAlternateIcon(Helper_GetAlternateIconKeyForWeaponPaintWearItem(def,paint,2)) )
	{
		Warning("[offline inventory] paint kit does not belong to this weapon\n");
		return;
	}
	float wear=args.ArgC()>3 ? atof(args[3]) : 0.01f;
	if ( !IsFinite(wear) || wear<0 || wear>1 ) return;
	uint64 faux=CombinedItemIdMakeFromDefIndexAndPaint(def,paint);
	if ( g_OfflineInventory.Queue(CFmtStr("SG|f|%llu|W%.6f|ST%d",faux,wear,args.ArgC()>4 && atoi(args[4]) ? 1 : 0)) )
		Msg("[offline inventory] grant queued; waiting for backend SO update\n");
}

CON_COMMAND( csgo2019_inventory_equip, "Equip offline item: <itemid> <team 0/2/3> <slot>." )
{
	if ( args.ArgC()!=4 || !g_OfflineInventory.Ready() ) return;
	int team=atoi(args[2]),slot=atoi(args[3]); uint64 id=Q_atoui64(args[1]);
	if ( team<0 || team>=LOADOUT_COUNT || slot<0 || slot>=LOADOUT_POSITION_COUNT ) return;
	if ( CSInventoryManager()->EquipItemInLoadout(team,slot,id,true) ) OfflineInventoryEquip(id,team,slot);
}
