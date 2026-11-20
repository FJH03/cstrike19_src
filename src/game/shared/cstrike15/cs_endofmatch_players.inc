static bool AddEndOfMatchItem( CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData &player, const CEconItemView *item )
{
	if ( !item || !item->IsValid() || !item->GetStaticData() )
		return false;

	CEconItemPreviewDataBlock *preview = player.add_items();
	const uint16 defIndex = item->GetItemIndex();
	const uint16 paintIndex = item->GetCustomPaintKitIndex();
	preview->set_itemid( item->GetItemID() ? item->GetItemID() : CombinedItemIdMakeFromDefIndexAndPaint( defIndex, paintIndex ) );
	preview->set_defindex( defIndex );
	preview->set_paintindex( paintIndex );
	preview->set_quality( item->GetQuality() );
	preview->set_rarity( item->GetRarity() );
	if ( item->GetOrigin() >= 0 )
		preview->set_origin( item->GetOrigin() );
	const float wear = item->GetCustomPaintKitWear();
	if ( wear > 0.0f )
	{
		uint32 wearBits;
		V_memcpy( &wearBits, &wear, sizeof( wearBits ) );
		preview->set_paintwear( wearBits );
	}
	const int seed = item->GetCustomPaintKitSeed();
	if ( seed )
		preview->set_paintseed( seed );
	const char *name = item->GetCustomName();
	if ( name && name[0] )
		preview->set_customname( name );
	static CSchemaAttributeDefHandle killEater( "kill eater" ), scoreType( "kill eater score type" );
	uint32 count, type;
	if ( killEater && scoreType && item->FindAttribute( killEater, &count ) && item->FindAttribute( scoreType, &type ) )
	{
		preview->set_killeaterscoretype( type );
		preview->set_killeatervalue( count );
	}
	for ( int slot = 0; slot < item->GetStaticData()->GetNumSupportedStickerSlots(); ++slot )
	{
		const uint32 id = item->GetStickerAttributeBySlotIndexInt( slot, k_EStickerAttribute_ID, 0 );
		if ( !id )
			continue;
		CEconItemPreviewDataBlock::Sticker *sticker = preview->add_stickers();
		sticker->set_slot( slot );
		sticker->set_sticker_id( id );
		sticker->set_wear( item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Wear, 0.0f ) );
		sticker->set_scale( item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Scale, 1.0f ) );
		sticker->set_rotation( item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Rotation, 0.0f ) );
	}
	return true;
}

static void AddEndOfMatchLoadout( CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData &data, CCSPlayer &player )
{
	const CCSPlayerInventory *inventory = player.Inventory();
	const int team = player.GetTeamNumber();
	const CEconItemView *agent = inventory ? inventory->GetItemInLoadout( team, LOADOUT_POSITION_CLOTHING_CUSTOMPLAYER ) : NULL;
	if ( !agent || !agent->GetStaticData() || agent->GetStaticData()->IsDefaultSlotItem() || !AddEndOfMatchItem( data, agent ) )
	{
		if ( const int agentDef = player.GetCharacterDefIndex() )
		{
			CEconItemPreviewDataBlock *preview = data.add_items();
			preview->set_itemid( CombinedItemIdMakeFromDefIndexAndPaint( uint16( agentDef ), 0 ) );
			preview->set_defindex( agentDef );
		}
	}
	CEconItemView botGloves;
	const CEconItemView *gloves = NULL;
	if ( player.IsBot() || player.IsControllingBot() )
		gloves = player.GetGloveLoadoutItem( botGloves );
	else if ( inventory )
		gloves = inventory->GetItemInLoadout( team, LOADOUT_POSITION_CLOTHING_HANDS );
	AddEndOfMatchItem( data, gloves );

	if ( !inventory )
		return;
	const CBaseCombatWeapon *weapon = player.IsAlive() ? player.Weapon_GetSlot( GEAR_SLOT_RIFLE ) : NULL;
	if ( !AddEndOfMatchItem( data, weapon ? weapon->GetEconItemView() : NULL ) )
	{
		const CBaseCombatWeapon *pistol = player.IsAlive() ? player.Weapon_GetSlot( GEAR_SLOT_PISTOL ) : NULL;
		if ( !pistol || !AddEndOfMatchItem( data, pistol->GetEconItemView() ) )
		{
			const CEconItemView *defaultPistol = inventory->GetItemInLoadout( team, LOADOUT_POSITION_SECONDARY0 );
			// Keep the equipped pistol available when the player has no live weapon snapshot.
			if ( !defaultPistol || !defaultPistol->GetStaticData() || defaultPistol->GetStaticData()->IsDefaultSlotItem()
				|| !AddEndOfMatchItem( data, defaultPistol ) )
			{
				CUtlVector<const CEconItemView *> choices;
				for ( int slot = LOADOUT_POSITION_FIRST_WHEEL_WEAPON; slot <= LOADOUT_POSITION_LAST_WHEEL_WEAPON; ++slot )
				{
					if ( slot == LOADOUT_POSITION_SECONDARY5 || slot == LOADOUT_POSITION_SMG5 || slot == LOADOUT_POSITION_HEAVY5 )
						continue;
					const CEconItemView *item = inventory->GetItemInLoadout( team, slot );
					if ( item && item->IsValid() )
						choices.AddToTail( item );
				}
				if ( choices.Count() )
					AddEndOfMatchItem( data, choices[RandomInt( 0, choices.Count() - 1 )] );
			}
		}
	}
	AddEndOfMatchItem( data, inventory->GetItemInLoadout( team, LOADOUT_POSITION_MELEE ) );
}

struct EndOfMatchCandidate
{
	CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData *player;
	float value;
	int position;
	float score;
};

struct EndOfMatchAccolade
{
	int id;
	int priority;
	float minValue, maxValue;
	bool perRound;
};

static float GetEndOfMatchAccoladeValue( CCSPlayer &player, int id, int rounds )
{
	const StatsCollection_t &stats = CCS_GameStats.FindPlayerStats( &player ).statsCurrentMatch;
	const int kills = player.m_iMatchStats_Kills_Total;
	switch ( id )
	{
	case 7: return float( kills );
	case 8: return float( player.m_iMatchStats_Damage_Total );
	case 9: return float( player.m_iMatchStats_Damage_Total ) / rounds;
	case 10: return rounds == 1 ? float( player.GetNumMVPs() ) : 0.0f;
	case 11: return float( player.m_iMatchStats_Assists_Total );
	case 12: return kills > 0 ? 100.0f * player.m_iMatchStats_HeadShotKills_Total / kills : 0.0f;
	case 16: return float( player.m_iMatchStats_HeadShotKills_Total );
	case 18: return float( player.m_iMatchStats_UtilityDamage_Total );
	case 19: return float( player.m_iMatchStats_EnemiesFlashed_Total );
	case 20: return rounds == 1 ? float( player.m_iMatchStats_Objective_Total ) : 0.0f;
	case 21: return float( player.GetScore() );
	case 22: return float( player.m_iMatchStats_LiveTime_Total );
	case 23: return float( player.m_iMatchStats_Deaths_Total );
	case 30: return float( stats[CSSTAT_KILLS_AWP] + stats[CSSTAT_KILLS_SCAR20] + stats[CSSTAT_KILLS_G3SG1] + stats[CSSTAT_KILLS_SSG08] );
	case 33: return float( stats[CSSTAT_KILLS_WHILE_BLINDED] );
	default: return 0.0f;
	}
}

static void SetEndOfMatchAccolade( CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData &player, int id, float value, int position )
{
	CCSUsrMsg_EndOfMatchAllPlayersData::Accolade *nomination = player.mutable_nomination();
	nomination->set_eaccolade( id );
	nomination->set_value( value );
	nomination->set_position( position );
}

static void NominateEndOfMatchPlayers( CCSUsrMsg_EndOfMatchAllPlayersData &message, int team, int rounds )
{
	static const EndOfMatchAccolade accolades[] = {
		{ 7, 1, 0.02f, 1.0f, true }, { 8, 1, 2.0f, 100.0f, true }, { 9, 1, 2.0f, 100.0f, false },
		{ 10, 1, 0.0f, 1.0f, true }, { 11, 2, 0.02f, 1.0f, true }, { 12, 2, 10.0f, 100.0f, false },
		{ 16, 1, 0.02f, 1.0f, true }, { 18, 2, 1.0f, 10.0f, true }, { 19, 2, 0.02f, 1.0f, true },
		{ 20, 2, 0.10f, 1.0f, true }, { 21, 2, 0.20f, 3.0f, true }, { 22, 3, 30.0f, 180.0f, true },
		{ 23, 3, 0.85f, 1.0f, true }, { 30, 2, 0.02f, 0.40f, true }, { 33, 3, 0.02f, 0.06f, true }
	};
	const int playerCount = message.allplayerdata_size();
	CUtlVector<EndOfMatchCandidate> candidates;
	CUtlVector<EndOfMatchCandidate> perPlayer[MAX_PLAYERS];
	for ( int award = 0; award < ARRAYSIZE( accolades ); ++award )
	{
		const EndOfMatchAccolade &accolade = accolades[award];
		candidates.RemoveAll();
		for ( int i = 0; i < playerCount; ++i )
		{
			CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData *data = message.mutable_allplayerdata( i );
			if ( team != TEAM_UNASSIGNED && data->teamnumber() != team )
				continue;
			CCSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( data->entindex() ) );
			const float value = player ? GetEndOfMatchAccoladeValue( *player, accolade.id, rounds ) : 0.0f;
			if ( value > 0.0f )
			{
				EndOfMatchCandidate candidate = { data, value, i, 0.0f };
				candidates.AddToTail( candidate );
			}
		}
		candidates.Sort( []( const EndOfMatchCandidate *a, const EndOfMatchCandidate *b ) {
			if ( a->value != b->value )
				return a->value > b->value ? -1 : 1;
			return a->position - b->position;
		} );
		for ( int i = 0; i < candidates.Count() && i < 3; ++i )
		{
			EndOfMatchCandidate candidate = candidates[i];
			const int playerIndex = candidate.position;
			candidate.position = i + 1;
			if ( i == 0 && candidates.Count() > 1 && candidates[1].value == candidate.value )
				candidate.position = 2;
			static const int priorityWeights[3][3] = { { 8, 7, 4 }, { 6, 5, 3 }, { 2, 1, 0 } };
			const float value = accolade.perRound ? candidate.value / rounds : candidate.value;
			const float score = clamp( ( value - accolade.minValue ) / ( accolade.maxValue - accolade.minValue ), 0.0f, 1.0f );
			candidate.score = score * ( 10.0f * priorityWeights[accolade.priority - 1][candidate.position - 1] );
			if ( candidate.score > 0.0f )
			{
				// Store the accolade index with its score and position for the two nomination passes.
				candidate.player = NULL;
				candidate.position |= award << 8;
				perPlayer[playerIndex].AddToTail( candidate );
			}
		}
	}
	for ( int i = 0; i < playerCount; ++i )
		perPlayer[i].Sort( []( const EndOfMatchCandidate *a, const EndOfMatchCandidate *b ) {
			return a->score > b->score ? -1 : a->score < b->score ? 1 : a->position - b->position;
		} );
	uint64 used = 0;
	for ( int pass = 0; pass < 2; ++pass )
	{
		for ( int i = 0; i < playerCount; ++i )
		{
			CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData *player = message.mutable_allplayerdata( pass == 0 ? i : playerCount - i - 1 );
			if ( player->has_nomination() || ( team != TEAM_UNASSIGNED && player->teamnumber() != team ) )
				continue;
			const CUtlVector<EndOfMatchCandidate> &choices = perPlayer[pass == 0 ? i : playerCount - i - 1];
			FOR_EACH_VEC( choices, choice )
			{
				const EndOfMatchCandidate &candidate = choices[choice];
				const int award = accolades[candidate.position >> 8].id;
				const int position = candidate.position & 0xff;
				const uint64 bit = uint64( 1 ) << award;
				if ( pass == 0 ? position != 1 : ( used & bit ) != 0 )
					continue;
				SetEndOfMatchAccolade( *player, award, candidate.value, position );
				used |= bit;
				break;
			}
			if ( pass == 1 && !player->has_nomination() )
			{
				int unused[6], count = 0;
				for ( int award = 1; award <= 6; ++award )
					if ( !( used & ( uint64( 1 ) << award ) ) )
						unused[count++] = award;
				if ( count )
				{
					const int award = unused[RandomInt( 0, count - 1 )];
					SetEndOfMatchAccolade( *player, award, 0.0f, 1 );
					used |= uint64( 1 ) << award;
				}
			}
		}
	}
}

static void SendEndOfMatchPlayers( const CCSGameRules &rules )
{
	CCSUsrMsg_EndOfMatchAllPlayersData message;
	for ( int index = 1; index <= MIN( gpGlobals->maxClients, MAX_PLAYERS ); ++index )
	{
		CCSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( index ) );
		if ( !player || ( player->GetTeamNumber() != TEAM_CT && player->GetTeamNumber() != TEAM_TERRORIST ) )
			continue;

		CCSUsrMsg_EndOfMatchAllPlayersData::PlayerData *data = message.add_allplayerdata();
		const bool bot = player->IsFakeClient() || player->IsBot();
		CSteamID steamID;
		data->set_entindex( index );
		data->set_xuid( !bot && player->GetSteamID( &steamID ) && steamID.IsValid() ? steamID.ConvertToUint64() : index );
		data->set_name( player->GetPlayerName() );
		data->set_teamnumber( player->GetTeamNumber() );
		data->set_isbot( bot );
		if ( CCSPlayerResource *resource = CSPlayerResource() )
		{
			const int color = resource->GetCompTeammateColor( index );
			if ( color >= 0 )
				data->set_playercolor( color );
		}
		AddEndOfMatchLoadout( *data, *player );
	}
	const int gameType = g_pGameTypes->GetCurrentGameType();
	const int gameMode = g_pGameTypes->GetCurrentGameMode();
	const bool ffa = ( gameType == CS_GameType_GunGame && ( gameMode == CS_GameMode::GunGame_Progressive || gameMode == CS_GameMode::GunGame_Deathmatch ) )
		|| ( gameType == CS_GameType_FreeForAll && gameMode == CS_GameMode::FreeForAll_Survival ) || gameMode == 2;
	const int rounds = ( gameType == CS_GameType_Classic || ( gameType == CS_GameType_GunGame && gameMode == CS_GameMode::GunGame_Bomb ) )
		&& mp_maxrounds.GetInt() > 1 ? MAX( 1, rules.GetTotalRoundsPlayed() ) : 1;
	if ( ffa )
		NominateEndOfMatchPlayers( message, TEAM_UNASSIGNED, rounds );
	else
	{
		NominateEndOfMatchPlayers( message, TEAM_CT, rounds );
		NominateEndOfMatchPlayers( message, TEAM_TERRORIST, rounds );
	}
	CReliableBroadcastRecipientFilter filter;
	SendUserMessage( filter, CS_UM_EndOfMatchAllPlayersData, message );
}
