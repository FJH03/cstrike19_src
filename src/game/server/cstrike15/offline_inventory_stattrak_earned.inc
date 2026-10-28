// Included by cs_player.cpp for the offline inventory.
// The client persists earned increments separately before acknowledging them.
struct OfflineStatTrakEarnedItem_t
{
	itemid_t id;
	uint32 definition, scoreType, count, sequence, savedSequence;
	OfflineStatTrakEarnedItem_t() : id(0), definition(0), scoreType(0), count(0), sequence(0), savedSequence(0) {}
	bool Pending() const { return sequence != savedSequence; }
};

struct OfflineStatTrakEarnedOwner_t
{
	CHandle<CCSPlayer> player;
	int userID;
	uint32 account, sequence;
	uint64 session;
	CUtlVector<OfflineStatTrakEarnedItem_t> items;
	CUtlVector<itemid_t> deletedItems;
};

class COfflineStatTrakEarned : public CAutoGameSystem
{
public:
	COfflineStatTrakEarned() : CAutoGameSystem("OfflineStatTrakEarned"), m_NextSession(0) {}
	~COfflineStatTrakEarned() { Clear(); }
	virtual void LevelShutdownPostEntity() { Clear(); }
	OfflineStatTrakEarnedOwner_t *Find( CCSPlayer *player, bool create )
	{
		CSteamID steamID;
		if ( !player || player->IsFakeClient() || !player->GetSteamID(&steamID) || !steamID.GetAccountID() ) return NULL;
		for ( int i=m_Owners.Count()-1; i>=0; --i )
		{
			OfflineStatTrakEarnedOwner_t *owner=m_Owners[i];
			if ( !owner->player.Get() ) { delete owner; m_Owners.FastRemove(i); continue; }
			if ( owner->player.Get()!=player ) continue;
			if ( owner->userID==player->GetUserID() && owner->account==steamID.GetAccountID() ) return owner;
			delete owner; m_Owners.FastRemove(i);
		}
		if ( !create ) return NULL;
		// The random starting nonce is incremented for every new connection/map.
		// It is deliberately not reset with the entity/session table.
		if ( !m_NextSession )
		{
			for ( int i=0; i<4; ++i ) m_NextSession=(m_NextSession<<16)|uint64(RandomInt(0,65535));
			// Source's random stream may repeat after restart. Mix independent OS
			// time/counter/process values before assigning a durable ledger nonce.
#if defined( _WIN32 )
			FILETIME now={}; LARGE_INTEGER counter={};
			GetSystemTimeAsFileTime(&now); QueryPerformanceCounter(&counter);
			m_NextSession^=(uint64(now.dwHighDateTime)<<32)|uint64(now.dwLowDateTime);
			m_NextSession^=uint64(counter.QuadPart)^(uint64(GetCurrentProcessId())<<32);
#else
			m_NextSession^=Plat_Rdtsc()^(uint64(ThreadGetCurrentId())<<32);
#endif
			m_NextSession=(m_NextSession^(m_NextSession>>30))*0xbf58476d1ce4e5b9ULL;
			m_NextSession=(m_NextSession^(m_NextSession>>27))*0x94d049bb133111ebULL;
			m_NextSession^=m_NextSession>>31;
			if ( !m_NextSession || m_NextSession==~uint64(0) ) m_NextSession=1;
		}
		if ( m_NextSession==~uint64(0) ) return NULL;
		OfflineStatTrakEarnedOwner_t *owner=new OfflineStatTrakEarnedOwner_t;
		owner->player=player; owner->userID=player->GetUserID(); owner->account=steamID.GetAccountID();
		owner->sequence=0; owner->session=m_NextSession++;
		m_Owners.AddToTail(owner);
		return owner;
	}
	static OfflineStatTrakEarnedItem_t *FindItem( OfflineStatTrakEarnedOwner_t *owner, itemid_t id )
	{
		if ( owner ) for ( int i=0; i<owner->items.Count(); ++i ) if ( owner->items[i].id==id ) return &owner->items[i];
		return NULL;
	}
	static bool IsDeleted( const OfflineStatTrakEarnedOwner_t *owner, itemid_t id )
	{
		if ( owner ) for ( int i=0; i<owner->deletedItems.Count(); ++i ) if ( owner->deletedItems[i]==id ) return true;
		return false;
	}
private:
	void Clear()
	{
		for ( int i=0; i<m_Owners.Count(); ++i ) delete m_Owners[i];
		m_Owners.RemoveAll();
	}
	CUtlVector<OfflineStatTrakEarnedOwner_t *> m_Owners;
	uint64 m_NextSession;
};
static COfflineStatTrakEarned s_OfflineStatTrakEarned;

// Existing loadout/swap reports can be older than an earned increment. Keep
// that item's authoritative value until its newest notification is durable.
static bool PreserveOfflineEarnedStatTrakReport( CCSPlayer *player, itemid_t id, uint32 definition,
	uint32 scoreType, bool hasStatTrak, uint32 &count )
{
	OfflineStatTrakEarnedOwner_t *owner=s_OfflineStatTrakEarned.Find(player,false);
	if ( COfflineStatTrakEarned::IsDeleted(owner,id) ) return false;
	OfflineStatTrakEarnedItem_t *item=COfflineStatTrakEarned::FindItem(owner,id);
	if ( !item || !item->Pending() ) return true;
	if ( !hasStatTrak || item->definition!=definition || item->scoreType!=scoreType ) return false;
	count=item->count;
	return true;
}

static bool ReadOfflineEarnedStatTrak( const CEconItem *item, itemid_t id, uint32 account,
	uint32 definition, uint32 scoreType, uint32 &count )
{
	static CSchemaAttributeDefHandle score("kill eater"), type("kill eater score type");
	uint32 actualType=0;
	return item && item->GetItemID()==id && item->GetAccountID()==account && item->GetDefinitionIndex()==definition
		&& score && type && score->IsStoredAsInteger() && type->IsStoredAsInteger()
		&& item->FindAttribute(score,&count) && item->FindAttribute(type,&actualType) && actualType==scoreType;
}

static void RefreshOfflineEarnedStatTrakView( CEconItemView *view, uint32 count, uint32 scoreType )
{
	if ( !view ) return;
	CEconItem *snapshot=view->GetSOCData();
	uint32 previous=0;
	if ( !ReadOfflineEarnedStatTrak(snapshot,view->GetItemID(),view->GetAccountID(),view->GetItemIndex(),scoreType,previous) ) return;
	static CSchemaAttributeDefHandle score("kill eater");
	snapshot->SetDynamicAttributeValue(score,count);
	snapshot->SetSOUpdateFrame(gpGlobals->framecount);
	float bits=0; V_memcpy(&bits,&count,sizeof(bits));
	view->UpdateNetworkedDynamicAttributesForDemos(score->GetDefinitionIndex(),bits);
	view->m_bKillEaterTypesCached=false;
	view->m_nKillEaterValuesCacheFrame=-2;
	view->NetworkStateChanged();
}

static bool SetOfflineEarnedStatTrakCount( CCSPlayer *player, itemid_t id, uint32 definition,
	uint32 scoreType, uint32 count, CEconItemView *hint )
{
	CSteamID steamID;
	if ( !player || !player->GetSteamID(&steamID) ) return false;
	if ( COfflineStatTrakEarned::IsDeleted(s_OfflineStatTrakEarned.Find(player,false),id) ) return false;
	CCSPlayerInventory *inventory=player->Inventory();
	if ( !inventory || GetSteamIDFromSOID(inventory->GetOwner()).GetAccountID()!=steamID.GetAccountID() ) return false;
	const CEconItem *stored=inventory->GetSOCDataForItem(id);
	uint32 previous=0;
	if ( stored )
	{
		if ( !ReadOfflineEarnedStatTrak(stored,id,steamID.GetAccountID(),definition,scoreType,previous) ) return false;
		if ( previous!=count )
		{
			static CSchemaAttributeDefHandle score("kill eater");
			CSOEconItem updated; stored->SerializeToProtoBufItem(updated);
			bool found=false;
			for ( int i=0; i<updated.attribute_size(); ++i )
				if ( updated.attribute(i).def_index()==score->GetDefinitionIndex() )
				{
					CSOEconItemAttribute *attribute=updated.mutable_attribute(i);
					attribute->clear_value(); attribute->set_value_bytes(&count,sizeof(count)); found=true;
				}
			if ( !found || !inventory->ApplyLocalEconItem(updated) ) return false;
		}
	}
	else
	{
		if ( !hint )
			for ( int i=0; i<MAX_WEAPONS; ++i )
			{
				CWeaponCSBase *weapon=dynamic_cast<CWeaponCSBase *>(player->GetWeapon(i));
				CEconItemView *view=weapon ? weapon->GetAttributeContainer()->GetItem() : NULL;
				if ( view && ReadOfflineEarnedStatTrak(view->GetSOCData(),id,steamID.GetAccountID(),definition,scoreType,previous) )
				{ hint=view; break; }
			}
		if ( !hint || !ReadOfflineEarnedStatTrak(hint->GetSOCData(),id,steamID.GetAccountID(),definition,scoreType,previous) ) return false;
	}
	RefreshOfflineLoadoutStatTrak(player,id,count,scoreType);
	// A saved MVP acknowledgement has no entity hint. Refresh the inventory
	// view too, so music counters do not retain a cached pre-acknowledgement value.
	CEconItemView *inventoryView=inventory->GetInventoryItemByItemID(id);
	if ( inventoryView && inventoryView!=hint ) RefreshOfflineEarnedStatTrakView(inventoryView,count,scoreType);
	// MVP inventory views and the killing entity need not be in GetWeapon().
	if ( hint && hint->GetItemID()==id && hint->GetItemIndex()==definition && hint->GetAccountID()==steamID.GetAccountID() )
		RefreshOfflineEarnedStatTrakView(hint,count,scoreType);
	return true;
}

bool IncrementOfflineStatTrak( CCSPlayer *owner, CEconItemView *item, uint32 scoreType, uint32 amount, uint32 *newValue )
{
	if ( newValue ) *newValue=0;
	CSteamID steamID;
	if ( !owner || owner->IsFakeClient() || !owner->GetSteamID(&steamID) || !steamID.GetAccountID()
		|| !item || !amount || scoreType>1 || !item->GetItemID() || CombinedItemIdIsDefIndexAndPaint(item->GetItemID())
		|| item->GetAccountID()!=steamID.GetAccountID() ) return false;
	const CCStrike15ItemDefinition *definition=dynamic_cast<const CCStrike15ItemDefinition *>(item->GetStaticData());
	if ( !definition ) return false;
	if ( scoreType==0 )
	{
		const gear_slot_t slot=definition->GetWeaponSlot();
		if ( slot!=GEAR_SLOT_RIFLE && slot!=GEAR_SLOT_PISTOL && slot!=GEAR_SLOT_KNIFE ) return false;
	}
	else
	{
		static CSchemaAttributeDefHandle music("music id");
		uint32 musicID=0;
		if ( definition->GetLoadoutSlot(0)!=LOADOUT_POSITION_MUSICKIT || !music || !music->IsStoredAsInteger()
			|| !item->GetSOCData() || !item->GetSOCData()->FindAttribute(music,&musicID) || !musicID
			|| !GetItemSchema()->GetMusicDefinition(musicID) ) return false;
	}
	uint32 current=0;
	if ( !ReadOfflineEarnedStatTrak(item->GetSOCData(),item->GetItemID(),steamID.GetAccountID(),item->GetItemIndex(),scoreType,current) ) return false;
	CCSPlayerInventory *inventory=owner->Inventory();
	if ( !inventory || GetSteamIDFromSOID(inventory->GetOwner()).GetAccountID()!=steamID.GetAccountID() ) return false;
	if ( const CEconItem *stored=inventory->GetSOCDataForItem(item->GetItemID()) )
		if ( !ReadOfflineEarnedStatTrak(stored,item->GetItemID(),steamID.GetAccountID(),item->GetItemIndex(),scoreType,current) ) return false;
	OfflineStatTrakEarnedOwner_t *stream=s_OfflineStatTrakEarned.Find(owner,true);
	if ( !stream || COfflineStatTrakEarned::IsDeleted(stream,item->GetItemID()) || stream->sequence==0xffffffffu ) return false;
	OfflineStatTrakEarnedItem_t *earned=COfflineStatTrakEarned::FindItem(stream,item->GetItemID());
	if ( earned && earned->Pending() )
	{
		if ( earned->definition!=item->GetItemIndex() || earned->scoreType!=scoreType ) return false;
		current=earned->count;
	}
	const uint32 delta=MIN(amount,0xffffffffu-current);
	if ( !delta ) { if ( newValue ) *newValue=current; return false; }
	const uint32 count=current+delta;
	if ( !SetOfflineEarnedStatTrakCount(owner,item->GetItemID(),item->GetItemIndex(),scoreType,count,item) ) return false;
	if ( !earned ) earned=&stream->items[stream->items.AddToTail()];
	earned->id=item->GetItemID(); earned->definition=item->GetItemIndex(); earned->scoreType=scoreType;
	earned->count=count; earned->sequence=++stream->sequence;
	engine->ClientCommand(owner->edict(),"csgo2019_inventory_stattrak_earned %llu %u %llu %u %u %u",
		static_cast<unsigned long long>(stream->session),earned->sequence,static_cast<unsigned long long>(earned->id),
		earned->definition,scoreType,delta);
	if ( newValue ) *newValue=count;
	return true;
}

static bool RemoveOfflineDeletedInventoryItem( CCSPlayer *player, itemid_t id )
{
	CSteamID steamID;
	if ( !id || id==~itemid_t(0) || CombinedItemIdIsDefIndexAndPaint(id)
		|| !player || player->IsFakeClient() || !player->GetSteamID(&steamID) || !steamID.GetAccountID() ) return false;
	CCSPlayerInventory *inventory=player->Inventory();
	if ( !inventory || GetSteamIDFromSOID(inventory->GetOwner()).GetAccountID()!=steamID.GetAccountID() ) return false;
	const CEconItem *stored=inventory->GetSOCDataForItem(id);
	CEconItemView *view=inventory->GetInventoryItemByItemID(id);
	if ( ( stored && ( stored->GetItemID()!=id || stored->GetAccountID()!=steamID.GetAccountID() ) )
		|| ( view && ( !stored || view->GetItemID()!=id || view->GetAccountID()!=steamID.GetAccountID() ) ) ) return false;
	OfflineStatTrakEarnedOwner_t *owner=s_OfflineStatTrakEarned.Find(player,true);
	if ( !owner ) return false;
	// Keep a connection-local tombstone even when the item was never equipped.
	// Delayed loadout reports and issued weapon snapshots must not restore it.
	if ( !COfflineStatTrakEarned::IsDeleted(owner,id) ) owner->deletedItems.AddToTail(id);
	for ( int i=owner->items.Count()-1; i>=0; --i )
		if ( owner->items[i].id==id ) owner->items.FastRemove(i);
	const bool refreshHands=view && view->GetEquippedPositionForClass(player->GetTeamNumber())==LOADOUT_POSITION_CLOTHING_HANDS;
	if ( stored ) inventory->RemoveLocalEconItem(id);
	player->UpdateEquippedCoinFromInventory();
	player->UpdateEquippedMusicFromInventory();
	player->UpdateEquippedPlayerSprayFromInventory();
	if ( refreshHands && player->IsAlive() ) player->GiveDefaultWearables();
	return true;
}

CON_COMMAND_F( csgo2019_inventory_item_deleted, "Remove a deleted offline item from this player's server inventory.", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS )
{
	CCSPlayer *player=ToCSPlayer(UTIL_GetCommandClient());
	itemid_t id=0;
	if ( args.ArgC()==2 && ParseOfflineLoadoutItemID(args[1],id) ) RemoveOfflineDeletedInventoryItem(player,id);
}

CON_COMMAND_F( csgo2019_inventory_stattrak_saved, "Acknowledge a durably saved offline StatTrak increment.", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS )
{
	CCSPlayer *player=ToCSPlayer(UTIL_GetCommandClient());
	itemid_t session=0, id=0; uint32 sequence=0, count=0;
	if ( !player || args.ArgC()!=5 || !ParseOfflineLoadoutItemID(args[1],session) || !session
		|| !ParseOfflineLoadoutUnsigned(args[2],sequence) || !sequence || !ParseOfflineLoadoutItemID(args[3],id)
		|| !ParseOfflineLoadoutUnsigned(args[4],count) ) return;
	OfflineStatTrakEarnedOwner_t *owner=s_OfflineStatTrakEarned.Find(player,false);
	OfflineStatTrakEarnedItem_t *item=COfflineStatTrakEarned::FindItem(owner,id);
	if ( !owner || COfflineStatTrakEarned::IsDeleted(owner,id) || owner->session!=session || !item || !item->Pending() || item->sequence!=sequence ) return;
	if ( !SetOfflineEarnedStatTrakCount(player,id,item->definition,item->scoreType,count,NULL) ) return;
	item->count=count;
	item->savedSequence=sequence;
}
