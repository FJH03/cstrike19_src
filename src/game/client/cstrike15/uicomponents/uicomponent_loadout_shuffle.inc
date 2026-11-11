// Official Legacy client.dll: APIs 0x105FAB10-0x105FAF4F, state 0x10726440-
// 0x107275EC. Included by uicomponent_loadout.cpp to share its equip helpers.
namespace
{
	const char *const s_szItemShuffleFile = "cfg/csgo_saved_item_shuffles.txt";

	bool Helper_ShuffleSlotAllowed( int slot )
	{
		return slot == LOADOUT_POSITION_MELEE ||
			( slot >= LOADOUT_POSITION_SECONDARY0 && slot <= LOADOUT_POSITION_HEAVY5 ) ||
			slot == LOADOUT_POSITION_CLOTHING_HANDS || slot == LOADOUT_POSITION_MUSICKIT ||
			slot == LOADOUT_POSITION_FLAIR0 || slot == LOADOUT_POSITION_CLOTHING_CUSTOMPLAYER;
	}

	const CEconItemView *Helper_ShuffleItem( const char *id, bool ownedOnly = false )
	{
		const itemid_t itemID = id && *id ? Q_atoui64( id ) : 0;
		CCSPlayerInventory *inventory = CSInventoryManager() ? CSInventoryManager()->GetLocalCSInventory() : NULL;
		if ( !itemID || !inventory ) return NULL;
		const CEconItemView *item = ownedOnly ? inventory->GetInventoryItemByItemID( itemID )
			: CEconItemView::FindOrCreateEconItemViewForItemID( itemID );
		return item && item->IsValid() && item->GetStaticData() ? item : NULL;
	}

	bool Helper_ShuffleKey( const CEconItemView *item, int team, uint32 &key )
	{
		const GameItemDefinition_t *definition = item && item->IsValid() ? item->GetStaticData() : NULL;
		if ( !definition || team < 0 || team >= LOADOUT_COUNT ) return false;
		const int slot = definition->GetDefaultLoadoutSlot();
		if ( !Helper_ShuffleSlotAllowed( slot ) ) return false;
		// Shared equipment slots keep each weapon definition's shuffle separate.
		key = ( ( uint32( team ) << 14 | uint32( slot ) ) << 16 ) |
			( definition->SharesSlot() ? uint32( definition->GetDefinitionIndex() ) : 0 );
		return true;
	}

	void Helper_ShuffleCandidates( const CEconItemView *item, int team, CUtlVector<itemid_t> &items )
	{
		uint32 key = 0;
		if ( !Helper_ShuffleKey( item, team, key ) ) return;
		CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		for ( int i = 0; i < inventory->GetItemCount(); ++i )
		{
			const CEconItemView *candidate = inventory->GetItem( i );
			const GameItemDefinition_t *definition = candidate ? candidate->GetStaticData() : NULL;
			uint32 candidateKey = 0;
			if ( definition && definition->CanBeUsedByTeam( team ) &&
				Helper_ShuffleKey( candidate, team, candidateKey ) && candidateKey == key )
				items.AddToTail( candidate->GetItemID() );
		}
	}

	struct LocalItemShuffle_t
	{
		explicit LocalItemShuffle_t( uint32 value ) : key( value ), enabled( false ) {}
		uint32 key;
		bool enabled;
		CUtlVector<itemid_t> items;
	};

	class CLocalItemShuffles
	{
	public:
		CLocalItemShuffles() : m_Owner( 0 ), m_Loaded( false ) {}
		~CLocalItemShuffles() { Clear(); }

		LocalItemShuffle_t *Find( uint32 key, bool create = false )
		{
			Load();
			FOR_EACH_VEC( m_Lists, i )
				if ( m_Lists[i]->key == key ) return m_Lists[i];
			if ( !create ) return NULL;
			LocalItemShuffle_t *list = new LocalItemShuffle_t( key );
			m_Lists.AddToTail( list );
			return list;
		}

		void Save()
		{
			ISteamRemoteStorage *storage = steamapicontext ? steamapicontext->SteamRemoteStorage() : NULL;
			if ( !storage )
			{
				Warning( "[offline inventory] Remote Storage unavailable, failing to save shuffle file.\n" );
				return;
			}
			KeyValues *root = new KeyValues( "SavedItemShuffles" );
			FOR_EACH_VEC( m_Lists, i )
			{
				LocalItemShuffle_t *list = m_Lists[i];
				if ( !list->items.Count() ) continue;
				KeyValues *entry = root->FindKey( CFmtStr( "%u", list->key ), true );
				entry->SetBool( "enabled", list->enabled );
				KeyValues *items = entry->FindKey( "items", true );
				FOR_EACH_VEC( list->items, j )
					items->SetUint64( CFmtStr( "%d", j ), list->items[j] );
			}
			CUtlBuffer buffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
			root->RecursiveSaveToFile( buffer, 0 );
			if ( !storage->FileWrite( s_szItemShuffleFile, buffer.Base(), buffer.TellPut() ) )
				Warning( "[offline inventory] Failed to save item shuffle file.\n" );
			root->deleteThis();
		}

	private:
		void Clear()
		{
			FOR_EACH_VEC( m_Lists, i ) delete m_Lists[i];
			m_Lists.RemoveAll();
		}

		void Load()
		{
			if ( !steamapicontext || !steamapicontext->SteamUser() ) return;
			const uint64 owner = steamapicontext->SteamUser()->GetSteamID().ConvertToUint64();
			if ( m_Loaded && owner == m_Owner ) return;
			Clear();
			m_Owner = owner;
			m_Loaded = true;
			ISteamRemoteStorage *storage = steamapicontext->SteamRemoteStorage();
			if ( !storage || !storage->FileExists( s_szItemShuffleFile ) ) return;
			const int size = storage->GetFileSize( s_szItemShuffleFile );
			if ( size <= 0 ) return;
			CUtlVector<char> buffer;
			buffer.SetCount( size + 1 );
			if ( storage->FileRead( s_szItemShuffleFile, buffer.Base(), size ) != size ) return;
			buffer[size] = 0;
			KeyValues *root = new KeyValues( "SavedItemShuffles" );
			if ( root->LoadFromBuffer( s_szItemShuffleFile, buffer.Base() ) )
			{
				for ( KeyValues *entry = root->GetFirstTrueSubKey(); entry; entry = entry->GetNextTrueSubKey() )
				{
					const uint64 value = Q_atoui64( entry->GetName() );
					if ( value > 0xffffffffull ) continue;
					LocalItemShuffle_t *list = new LocalItemShuffle_t( uint32( value ) );
					list->enabled = entry->GetBool( "enabled", true );
					KeyValues *items = entry->FindKey( "items" );
					if ( items )
						for ( KeyValues *item = items->GetFirstValue(); item; item = item->GetNextValue() )
							list->items.AddToTail( item->GetUint64() );
					m_Lists.AddToTail( list );
				}
			}
			root->deleteThis();
		}

		uint64 m_Owner;
		bool m_Loaded;
		CUtlVector<LocalItemShuffle_t *> m_Lists;
	};
	CLocalItemShuffles g_LocalItemShuffles;

	void Helper_ShuffleChanged( const CEconItemView *item, int team )
	{
		g_LocalItemShuffles.Save();
		const int slot = item->GetStaticData()->GetLoadoutSlot( team );
		if ( slot >= 0 && slot < LOADOUT_POSITION_COUNT )
			panorama::DispatchEvent( PanoramaComponent_Inventory_PlayerEquipSlotChanged(), NULL,
				slot, g_szLoadoutStringsSubPositions[slot], uint64( 0 ), uint64( 0 ) );
	}
}

bool CUiComponent_Loadout::IsShuffleAllowed( const char *szItemID )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID );
	return item && Helper_ShuffleSlotAllowed( item->GetStaticData()->GetDefaultLoadoutSlot() );
}

int CUiComponent_Loadout::CountItemsInInventoryForShuffleSlot( const char *szItemID, const char *szTeam )
{
	CUtlVector<itemid_t> items;
	Helper_ShuffleCandidates( Helper_ShuffleItem( szItemID ), Helper_LoadoutTeamFromString( szTeam ), items );
	return items.Count();
}

int CUiComponent_Loadout::GetItemCountInShuffle( const char *szItemID, const char *szTeam )
{
	uint32 key = 0;
	if ( !Helper_ShuffleKey( Helper_ShuffleItem( szItemID ), Helper_LoadoutTeamFromString( szTeam ), key ) ) return 0;
	const LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	return list ? list->items.Count() : 0;
}

bool CUiComponent_Loadout::IsShuffleEnabled( const char *szItemID, const char *szTeam )
{
	uint32 key = 0;
	if ( !Helper_ShuffleKey( Helper_ShuffleItem( szItemID ), Helper_LoadoutTeamFromString( szTeam ), key ) ) return false;
	const LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	return list && list->enabled;
}

bool CUiComponent_Loadout::IsItemInShuffleForTeam( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID, true );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	if ( team < 0 )
		return IsItemInShuffleForTeam( szItemID, "ct" ) || IsItemInShuffleForTeam( szItemID, "t" ) ||
			IsItemInShuffleForTeam( szItemID, "noteam" );
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return false;
	const LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	return list && list->items.Find( item->GetItemID() ) != list->items.InvalidIndex();
}

bool CUiComponent_Loadout::SetShuffleEnabled( const char *szItemID, const char *szTeam, bool bEnabled )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return false;
	LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key, bEnabled );
	if ( list ) list->enabled = bEnabled;
	Helper_ShuffleChanged( item, team );
	return true;
}

bool CUiComponent_Loadout::AddItemToShuffle( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID, true );
	if ( !item ) return false;
	const int team = Helper_LoadoutTeamFromString( szTeam );
	if ( team < 0 )
	{
		bool changed = false;
		if ( item->GetStaticData()->CanBeUsedByTeam( TEAM_CT ) ) changed |= AddItemToShuffle( szItemID, "ct" );
		if ( item->GetStaticData()->CanBeUsedByTeam( TEAM_TERRORIST ) ) changed |= AddItemToShuffle( szItemID, "t" );
		if ( item->GetStaticData()->CanBeUsedByTeam( 0 ) ) changed |= AddItemToShuffle( szItemID, "noteam" );
		return changed;
	}
	uint32 key = 0;
	if ( !item->GetStaticData()->CanBeUsedByTeam( team ) || !Helper_ShuffleKey( item, team, key ) ) return false;
	LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key, true );
	if ( list->items.Find( item->GetItemID() ) != list->items.InvalidIndex() ) return false;
	list->items.AddToTail( item->GetItemID() );
	Helper_ShuffleChanged( item, team );
	return true;
}

bool CUiComponent_Loadout::RemoveItemFromShuffle( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID, true );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	if ( team < 0 )
	{
		const bool ct = RemoveItemFromShuffle( szItemID, "ct" );
		return RemoveItemFromShuffle( szItemID, "t" ) || ct;
	}
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return false;
	LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	if ( !list || !list->items.FindAndRemove( item->GetItemID() ) ) return false;
	Helper_ShuffleChanged( item, team );
	return true;
}

bool CUiComponent_Loadout::ClearShuffle( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return false;
	LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	if ( !list || !list->items.Count() ) return false;
	list->items.RemoveAll();
	Helper_ShuffleChanged( item, team );
	return true;
}

bool CUiComponent_Loadout::ShuffleAllForTeam( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return false;
	CUtlVector<itemid_t> items;
	Helper_ShuffleCandidates( item, team, items );
	LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key, items.Count() > 0 );
	bool changed = false;
	if ( list )
		FOR_EACH_VEC( items, i )
			if ( list->items.Find( items[i] ) == list->items.InvalidIndex() )
			{
				list->items.AddToTail( items[i] );
				changed = true;
			}
	if ( changed ) Helper_ShuffleChanged( item, team );
	return changed;
}

void CUiComponent_Loadout::ShuffleEquipmentInSlot( const char *szItemID, const char *szTeam )
{
	const CEconItemView *item = Helper_ShuffleItem( szItemID );
	const int team = Helper_LoadoutTeamFromString( szTeam );
	uint32 key = 0;
	if ( !Helper_ShuffleKey( item, team, key ) ) return;
	const LocalItemShuffle_t *list = g_LocalItemShuffles.Find( key );
	if ( !list || !list->enabled || !list->items.Count() ) return;
	CUtlVector<itemid_t> candidates;
	CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
	FOR_EACH_VEC( list->items, i )
	{
		const CEconItemView *candidate = inventory->GetInventoryItemByItemID( list->items[i] );
		uint32 candidateKey = 0;
		if ( candidate && candidate->GetStaticData() && candidate->GetStaticData()->CanBeUsedByTeam( team ) &&
			Helper_ShuffleKey( candidate, team, candidateKey ) && candidateKey == key )
			candidates.AddToTail( list->items[i] );
	}
	if ( candidates.Count() > 1 ) candidates.FindAndRemove( item->GetItemID() );
	if ( !candidates.Count() ) return;
	const itemid_t chosen = candidates[RandomInt( 0, candidates.Count() - 1 )];
	const int slot = item->GetStaticData()->GetDefaultLoadoutSlot();
	EquipItemInSlot( szTeam, CFmtStr( "%llu", chosen ), g_szLoadoutStringsSubPositions[slot] );
}
