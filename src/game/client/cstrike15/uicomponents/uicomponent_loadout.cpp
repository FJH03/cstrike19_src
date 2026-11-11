//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Loadout -- generated from _official_api_730/api_spec.json.
// JS global object: LoadoutAPI
//
//=============================================================================//

#include "cbase.h"

#include "uicomponent_loadout.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "cdll_client_int.h"
#include "cstrike15_item_inventory.h"
#include "cs_weapon_parse.h"
#include "cs_weapon_cache.h"
#include "c_cs_player.h"
#include "offline_inventory.h"
#include "offline_inventory_kit_types.h"
#include "inventory_name_codec.h"
#include "econ_item.h"
#include "tier1/utlstring.h"
#include "tier1/utlbuffer.h"
#include "steam/isteamremotestorage.h"
#include "uicomponent_inventory.h"
#include "panorama/csgo_panorama.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// Official build 730: constructor 0x1006E510, action gate 0x10550260.
ConVar cl_playerspray_auto_apply( "cl_playerspray_auto_apply", "1", FCVAR_ARCHIVE | FCVAR_RELEASE,
	"Automatically apply graffiti when graffiti menu closes" );
bool g_playerspray_menu_closing_by_user = false;
extern void PlayerDecalDataSendActionSprayToServer( int nSlot );

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_Loadout )
SF_COMPONENT_API_DEF_END( CUiComponent_Loadout )

PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_Loadout )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, CUiComponent_Loadout, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, CUiComponent_Loadout, description )
#include "uicomponent_loadout.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_Loadout )

UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_Loadout, Loadout, "Loadout (generated placeholders)" )

CUiComponent_Loadout::CUiComponent_Loadout()
{
}

CUiComponent_Loadout::~CUiComponent_Loadout()
{
}

//////////////////////////////////////////////////////////////////////////
// [CSGO2019] LoadoutAPI -- Route-A implementation.
//
// Official semantics (client_panorama.dll build 730, see _official_api_730/impl and
// SPEC_Loadout.md; the JS callbacks are sub_10551760 / sub_10551000 / sub_10551180 /
// sub_105512F0 / sub_10551460 / sub_105515E0):
//   * team strings: "t" -> 2, "ct" -> 3, "noteam" -> 0 (sub_10550390)
//   * slot strings: looked up in the loadout position table, i.e. exactly the names
//     g_szLoadoutStringsSubPositions[] holds ("rifle1", "flair0", "musickit", ...)
//     (sub_105502F0)
//   * item ids are handed to JS as "%llu" strings; base items report their combined
//     def+paint ("faux") id because their real item id is 0.
//////////////////////////////////////////////////////////////////////////
// Defined in the shared schema code (cstrike15_item_schema.cpp); declared here the same way
// csgo_loadout.cpp does it.
extern const char *g_szLoadoutStringsSubPositions[];

const char *CUiComponent_Loadout::GetLoadoutSlotNames( bool bIncludeAllSlots )
{
	// Official Legacy 105FA5B0 emits 25 weapon slots, or all 57 slots.
	static CUtlString results[2];
	CUtlString &json = results[bIncludeAllSlots ? 1 : 0];
	if ( json.IsEmpty() )
	{
		const int count = bIncludeAllSlots ? LOADOUT_POSITION_COUNT : MIN( 25, LOADOUT_POSITION_COUNT );
		json = "[";
		for ( int i = 0; i < count; ++i )
		{
			if ( i ) json += ",";
			json += "\"";
			json += g_szLoadoutStringsSubPositions[i];
			json += "\"";
		}
		json += "]";
	}
	return json.Get();
}

namespace
{
	int Helper_LoadoutTeamFromString( const char *szTeam )
	{
		if ( !szTeam || !*szTeam )
			return -1;
		if ( !V_stricmp( szTeam, "t" ) )
			return TEAM_TERRORIST;
		if ( !V_stricmp( szTeam, "ct" ) )
			return TEAM_CT;
		if ( !V_stricmp( szTeam, "noteam" ) )
			return 0;

		DevWarning( "LoadoutAPI called with an improper team string: %s\n", szTeam );
		return -1;
	}

	int Helper_LoadoutPositionFromString( const char *szSlot )
	{
		if ( !szSlot || !*szSlot )
			return -1;
		for ( int i = 0; i < LOADOUT_POSITION_COUNT; ++i )
		{
			if ( !V_stricmp( g_szLoadoutStringsSubPositions[ i ], szSlot ) )
				return i;
		}

		return -1;
	}

	const char *Helper_FormatItemID( itemid_t unItemID )
	{
		static char s_szItemID[ 32 ];
		V_snprintf( s_szItemID, sizeof( s_szItemID ), "%llu", unItemID );
		return s_szItemID;
	}

	itemid_t Helper_GetItemViewID( const CEconItemView *pItem )
	{
		if ( !pItem )
			return 0;

		return pItem->GetItemID() ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex();
	}

	const char *Helper_LoadoutTeamToString( int nTeam )
	{
		if ( nTeam == 0 )
			return "noteam";
		if ( nTeam == TEAM_TERRORIST )
			return "t";
		if ( nTeam == TEAM_CT )
			return "ct";

		return NULL;
	}

	bool Helper_AppendLoadoutSpray( const CEconItemView *pItem, CUtlString &command )
	{
		static CSchemaItemDefHandle sprayPaint( "spraypaint" );
		static CSchemaAttributeDefHandle tintAttr( "spray tint id" ), chargesAttr( "sprays remaining" );
		const CSchemaAttributeDefHandle &kitAttr = GetStickerAttributeDefHandle( 0, k_EStickerAttribute_ID );
		if ( !sprayPaint || pItem->GetItemIndex() != sprayPaint->GetDefinitionIndex()
			|| !kitAttr || kitAttr->IsStoredAsFloat() || !tintAttr || tintAttr->IsStoredAsFloat()
			|| !chargesAttr || chargesAttr->IsStoredAsFloat() ) return false;
		const uint32 kitID = pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 );
		const CStickerKit *kit = kitID && kitID <= 65535 ? GetItemSchema()->GetStickerKitDefinition( kitID ) : NULL;
		uint32 tint = 0, charges = 0;
		pItem->FindAttribute( tintAttr, &tint );
		if ( !OfflineInventoryIsGraffitiKit( kit )
			|| !pItem->FindAttribute( chargesAttr, &charges )
			|| ( tint & 0xe0000000u )
			|| ( tint && ( !uint8( tint ) || !GetItemSchema()->GetGraffitiTintDefinitionByID( uint8( tint ) ) ) ) ) return false;
		// Graffiti uses slot 0's kit without weapon-sticker scale/wear/rotation.
		// Preserve packed HSV tint bits and stacked charge counts, including zero.
		command += CFmtStr( " spray %u %u %u", kitID, tint, charges );
		return command.Length() < CCommand::MaxCommandLength();
	}

	bool Helper_AppendLoadoutStickers( const CEconItemView *pItem, CUtlString &command )
	{
		const int count = pItem->GetNumSupportedStickerSlots();
		if ( count == 0 ) return true;
		if ( count < 0 || count > g_nNumStickerAttrs ) return false;
		// Send empty slots as well: scraping off the last sticker must clear the
		// corresponding server attribute, including after reconnecting.
		command += CFmtStr( " stickers %d", count );
		for ( int slot = 0; slot < count; ++slot )
		{
			const uint32 kitID = pItem->GetStickerAttributeBySlotIndexInt( slot, k_EStickerAttribute_ID, 0 );
			float wear = 0, scale = 1, rotation = 0;
			if ( kitID )
			{
				const CStickerKit *kit = kitID <= 65535 ? GetItemSchema()->GetStickerKitDefinition( kitID ) : NULL;
				if ( !kit || OfflineInventoryIsGraffitiKit( kit ) ) return false;
				wear = pItem->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Wear, 0 );
				scale = pItem->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Scale, 1 );
				rotation = pItem->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Rotation, 0 );
				if ( !IsFinite( wear ) || wear < 0 || wear > 1 || !IsFinite( rotation ) || rotation < -360 || rotation > 360
					|| !IsFinite( scale ) || scale <= 0 || !IsFinite( kit->flScaleMax ) || !IsFinite( kit->flScaleMin )
					|| kit->flScaleMax <= 0 || kit->flScaleMax > kit->flScaleMin
					|| ( scale != 1 && ( scale < kit->flScaleMax || scale > kit->flScaleMin ) ) ) return false;
			}
			// Nine significant digits preserve every stored float on the wire.
			command += CFmtStr( " %u %.9g %.9g %.9g", kitID, wear, scale, rotation );
		}
		return command.Length() < CCommand::MaxCommandLength();
	}

	bool Helper_AppendLoadoutProvenance( const CEconItemView *pItem, bool stattrak, CUtlString &command )
	{
		if ( pItem->GetQuality() != AE_TOURNAMENT ) return true;
		if ( stattrak || pItem->GetItemIndex() >= 500 || pItem->GetCustomPaintKitIndex() <= 0 ) return false;
		const char *names[] = { "tournament event id", "tournament event stage id", "tournament event team0 id",
			"tournament event team1 id", "tournament mvp account id" };
		uint32 mask = 0, values[5] = {};
		for ( int i = 0; i < ARRAYSIZE( names ); ++i )
		{
			const CSchemaAttributeDefHandle attribute( names[i] );
			if ( !attribute || !attribute->IsStoredAsInteger() || !attribute->GetAttributeType() ) return false;
			if ( pItem->FindAttribute( attribute, &values[i] ) ) mask |= 1u << i;
		}
		// Keep absent fields distinct from explicit zeroes, including a full
		// uint32 MVP account ID. Initial souvenir stickers use the normal slots.
		command += CFmtStr( " provenance %u %u %u %u %u %u %u", uint32( AE_TOURNAMENT ), mask,
			values[0], values[1], values[2], values[3], values[4] );
		return command.Length() < CCommand::MaxCommandLength();
	}

	bool Helper_AppendLoadoutName( const CEconItem *pData, CUtlString &command )
	{
		const char *name = pData->GetCustomName();
		if ( !name ) name = "";
		char encoded[2 * MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE];
		if ( !InventoryNameEncodeHex( name, V_strlen( name ), encoded, sizeof( encoded ) ) ) return false;
		command += CFmtStr( " nameh %s", encoded );
		return command.Length() < CCommand::MaxCommandLength();
	}

	// [CSGO2019] Route-A: report one slot's locally stored choice to the server (see the
	// csgo2019_loadout_set command in the server's cs_player.cpp).
	void Helper_SendLoadoutSlotToServer( const char *szTeam, int nTeam, int nSlot )
	{
		if ( !engine || !CSInventoryManager() )
			return;

		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		if ( !pInventory )
			return;

		const CEconItemView *pItem = pInventory->GetItemInLoadout( nTeam, nSlot );
		if ( !pItem || !pItem->IsValid() || !pItem->GetItemDefinition() || !pItem->GetItemIndex() )
		{
			// Empty cosmetic slots must still remove their server-side item.
			engine->ServerCmd(CFmtStr("csgo2019_loadout_set %s %s 0",szTeam,g_szLoadoutStringsSubPositions[nSlot]));
			return;
		}

		const CEconItem *pData = pInventory->GetSOCDataForItem(pItem->GetItemID());
		if ( pData )
		{
			float seed=0, wear=0.01f;
			uint32 kills=0, music=0;
			static CSchemaAttributeDefHandle seedAttr("set item texture seed"), wearAttr("set item texture wear"), killAttr("kill eater"), musicAttr("music id");
			FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pItem,seedAttr,&seed);
			FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pItem,wearAttr,&wear);
			bool stattrak=pItem->FindAttribute(killAttr,&kills);
			pItem->FindAttribute(musicAttr,&music);
			CUtlString command(CFmtStr("csgo2019_loadout_set %s %s %llu %d %d %.6f %.0f %d %u %u",szTeam,
				g_szLoadoutStringsSubPositions[nSlot],pItem->GetItemID(),pItem->GetItemIndex(),
				pItem->GetCustomPaintKitIndex(),wear,seed,stattrak ? 1 : 0,kills,music));
			const bool valid = nTeam == 0 && nSlot == LOADOUT_POSITION_SPRAY0
				? Helper_AppendLoadoutSpray( pItem, command ) : Helper_AppendLoadoutStickers( pItem, command );
			if ( valid && Helper_AppendLoadoutProvenance( pItem, stattrak, command )
				&& Helper_AppendLoadoutName( pData, command ) ) engine->ServerCmd( command.Get() );
			else Warning( "[offline inventory] invalid cosmetic loadout for item %llu\n", pItem->GetItemID() );
		}
		else
			engine->ServerCmd(CFmtStr("csgo2019_loadout_set %s %s %llu",szTeam,g_szLoadoutStringsSubPositions[nSlot],Helper_GetItemViewID(pItem)));
	}

	class CLoadoutNetworkSync : public CAutoGameSystemPerFrame
	{
	public:
		CLoadoutNetworkSync() : CAutoGameSystemPerFrame("LocalLoadoutNetworkSync"), m_flNextSend(0)
		{
			V_memset(m_Pending,0,sizeof(m_Pending));
		}
		void Mark( int team, int slot )
		{
			if ( team>=0 && team<LOADOUT_COUNT && slot>=0 && slot<LOADOUT_POSITION_COUNT ) m_Pending[team][slot]=true;
		}
		virtual void LevelInitPostEntity() OVERRIDE
		{
			// Start before team selection, even if the server's spawn request was lost.
			for ( int team=0; team<LOADOUT_COUNT; ++team )
				for ( int slot=0; slot<LOADOUT_POSITION_COUNT; ++slot ) Mark(team,slot);
			m_flNextSend=0;
		}
		virtual void LevelShutdownPostEntity() OVERRIDE { V_memset(m_Pending,0,sizeof(m_Pending)); }
		virtual void Update( float ) OVERRIDE
		{
			if ( !engine->IsInGame() || engine->IsPlayingDemo() || !OfflineInventoryReadyForLoadout()
				|| Plat_FloatTime()<m_flNextSend ) return;
			CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
			// Let the server finish the initial join with the right weapons. Until
			// team selection reaches us, report both teams (CT first) before cosmetics
			// and the rest of the buy wheel, still at one command per 100ms.
			const C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
			const int firstTeam = player && player->GetTeamNumber() == TEAM_TERRORIST ? TEAM_TERRORIST : TEAM_CT;
			const int spawnSlots[] = { LOADOUT_POSITION_CLOTHING_CUSTOMPLAYER, LOADOUT_POSITION_SECONDARY0, LOADOUT_POSITION_MELEE, LOADOUT_POSITION_CLOTHING_HANDS };
			for ( int teamPass=0; teamPass<2; ++teamPass )
			{
				const int team = teamPass ? ( firstTeam == TEAM_CT ? TEAM_TERRORIST : TEAM_CT ) : firstTeam;
				for ( int i=0; i<ARRAYSIZE(spawnSlots); ++i )
					if ( TrySendSlot(inventory,team,spawnSlots[i],false) ) return;
			}
			// One command every 100ms keeps both the net buffer and per-frame command limit safe.
			// After the spawn slots, owned items retain priority over stock items.
			for ( int pass=0; pass<2; ++pass )
				for ( int team=0; team<LOADOUT_COUNT; ++team )
					for ( int slot=0; slot<LOADOUT_POSITION_COUNT; ++slot )
						if ( TrySendSlot(inventory,team,slot,pass==0) ) return;
		}
	private:
		bool TrySendSlot( CCSPlayerInventory *inventory, int team, int slot, bool ownedOnly )
		{
			if ( !m_Pending[team][slot] ) return false;
			const char *name=Helper_LoadoutTeamToString(team);
			if ( !name ) { m_Pending[team][slot]=false; return false; }
			const CEconItemView *item=inventory->GetItemInLoadout(team,slot);
			const bool empty = !item || !item->IsValid() || !item->GetItemIndex();
			// An explicit empty hand slot completes the initial join handshake and
			// also removes an old wearable. Stock music can have no valid item view.
			const bool sendEmptySpray = team == 0 && slot == LOADOUT_POSITION_SPRAY0;
			if ( empty && slot!=LOADOUT_POSITION_MUSICKIT && slot!=LOADOUT_POSITION_CLOTHING_HANDS
				&& slot!=LOADOUT_POSITION_CLOTHING_CUSTOMPLAYER && !sendEmptySpray )
			{
				m_Pending[team][slot]=false;
				return false;
			}
			if ( ownedOnly && (empty || !item->GetItemID()) ) return false;
			m_Pending[team][slot]=false;
			Helper_SendLoadoutSlotToServer(name,team,slot);
			m_flNextSend=Plat_FloatTime()+0.1;
			return true;
		}
		bool m_Pending[LOADOUT_COUNT][LOADOUT_POSITION_COUNT];
		double m_flNextSend;
	};
	CLoadoutNetworkSync g_LoadoutNetworkSync;

	void Helper_SendWholeLoadoutToServer()
	{
		if ( !CSInventoryManager() )
			return;

		for ( int nTeam = 0; nTeam < LOADOUT_COUNT; ++nTeam )
		{
			const char *szTeam = Helper_LoadoutTeamToString( nTeam );
			if ( !szTeam )
				continue;

			for ( int nSlot = 0; nSlot < LOADOUT_POSITION_COUNT; ++nSlot )
				g_LoadoutNetworkSync.Mark(nTeam,nSlot);
		}
	}
}

// The server asks for this on (re)spawn - see CCSPlayer::Spawn().
CON_COMMAND_F( csgo2019_loadout_report, "Report the locally stored loadout to the server (Route-A sync).", FCVAR_SERVER_CAN_EXECUTE )
{
	Helper_SendWholeLoadoutToServer();
}

void NotifyOfflineInventoryStatTrakChanged( uint64 first, uint64 second )
{
	if ( !engine || !engine->IsInGame() || engine->IsPlayingDemo() || !CSInventoryManager()
		|| !steamapicontext || !steamapicontext->SteamUser() ) return;
	CCSPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
	if ( !inventory ) return;
	const uint32 account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
	static CSchemaAttributeDefHandle killEater( "kill eater" ), killEaterType( "kill eater score type" );
	if ( !killEater || !killEaterType || !killEater->IsStoredAsInteger() || !killEaterType->IsStoredAsInteger() ) return;
	const uint64 ids[] = { first, second };
	for ( int i=0; i<ARRAYSIZE( ids ); ++i )
	{
		if ( !ids[i] || CombinedItemIdIsDefIndexAndPaint(ids[i]) || (i && ids[i]==ids[0]) ) continue;
		const CEconItem *item=inventory->GetSOCDataForItem(ids[i]);
		uint32 count=0, scoreType=0;
		if ( !item || item->GetAccountID()!=account || !item->FindAttribute(killEater,&count)
			|| !item->FindAttribute(killEaterType,&scoreType) || scoreType>1 ) continue;
		// Only the two confirmed swap items are reported. A weapon may still be
		// held after its ID was replaced in the loadout, so a slot report misses it.
		engine->ServerCmd(CFmtStr("csgo2019_inventory_stattrak_update %llu %u %u %u",ids[i],
			uint32(item->GetDefinitionIndex()),count,scoreType));
	}
}

CON_COMMAND( csgo2019_inventory_weapon_status_client, "Print the active weapon's received econ attributes and materials." )
{
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
	C_BaseCombatWeapon *weapon = player ? player->GetActiveWeapon() : NULL;
	const CEconItemView *item = weapon ? weapon->GetEconItemView() : NULL;
	if ( !item ) return;
	float wear=0, seed=0; uint32 kills=0;
	static CSchemaAttributeDefHandle wearAttr("set item texture wear"), seedAttr("set item texture seed"), killAttr("kill eater");
	FindAttribute_UnsafeBitwiseCast<attrib_value_t>(item,wearAttr,&wear);
	FindAttribute_UnsafeBitwiseCast<attrib_value_t>(item,seedAttr,&seed);
	const bool stattrak=item->FindAttribute(killAttr,&kills);
	Msg("[offline weapon client] entity=%d id=%llu def=%d paint=%d account=%u soc=%d wear=%.6f seed=%.0f stattrak=%d kills=%u materials=%d clip=%d reserve=%d\n",
		weapon->entindex(),item->GetItemID(),item->GetItemIndex(),item->GetCustomPaintKitIndex(),item->GetAccountID(),
		item->GetSOCData()!=NULL,wear,seed,stattrak,kills,weapon->GetCustomMaterialCount(),weapon->Clip1(),weapon->GetReserveAmmoCount(AMMO_POSITION_PRIMARY));
	for ( int slot = 0; slot < item->GetNumSupportedStickerSlots() && slot < g_nNumStickerAttrs; ++slot )
		Msg( "[offline weapon client sticker] slot=%d kit=%u wear=%.9g scale=%.9g rotation=%.9g\n", slot,
			item->GetStickerAttributeBySlotIndexInt( slot, k_EStickerAttribute_ID, 0 ),
			item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Wear, 0 ),
			item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Scale, 1 ),
			item->GetStickerAttributeBySlotIndexFloat( slot, k_EStickerAttribute_Rotation, 0 ) );
}

// team + slot -> equipped item ID; a valid empty slot is the string "0".
const char * CUiComponent_Loadout::GetItemID( const char *szTeam, const char *szSlot )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	const int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
		return "";

	const CEconItemView *pItem = CSInventoryManager()->GetLocalCSInventory()->GetItemInLoadout( nTeam, nSlot );
	if ( !pItem )
		return "";

	return Helper_FormatItemID( Helper_GetItemViewID( pItem ) );
}

// team + slot -> the stock ("base") item of that slot, as def+paint id
const char * CUiComponent_Loadout::GetDefaultItem( const char *szTeam, const char *szSlot )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	const int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
		return "";

	const CEconItemView *pBaseItem = CSInventoryManager()->GetBaseItemForTeam( nTeam, nSlot );
	if ( !pBaseItem || !pBaseItem->IsValid() )
		return "";

	return Helper_FormatItemID( Helper_GetItemViewID( pBaseItem ) );
}

bool CUiComponent_Loadout::EquipItemInSlot( const char *szTeam, const char *szItemID, const char *szSlot )
{
	if ( !szTeam || !*szTeam || !szSlot || !*szSlot )
		return false;

	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	const int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
		return false;

	// bSwap = true mirrors the official call.
	const itemid_t unItemID = Q_atoui64( szItemID && *szItemID ? szItemID : "0" );
	const bool bEquipped = CSInventoryManager()->EquipItemInLoadout( nTeam, nSlot, unItemID, true );

	if ( bEquipped && engine )
	{
		OfflineInventoryEquip(unItemID,nTeam,nSlot);
		g_LoadoutNetworkSync.Mark(nTeam,nSlot);
	}

	return bEquipped;
}

bool CUiComponent_Loadout::CleanupDuplicateBaseItems( const char *szTeam )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	if ( nTeam < 0 || !CSInventoryManager() )
		return false;

	return CSInventoryManager()->CleanupDuplicateBaseItems( nTeam );
}

// Buy-menu price of the weapon sitting in that loadout slot (used by item tooltips).
int CUiComponent_Loadout::GetItemGamePrice( const char *szTeam, const char *szSlot )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	const int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
		return 0;

	const CEconItemView *pItem = CSInventoryManager()->GetLocalCSInventory()->GetItemInLoadout( nTeam, nSlot );
	if ( !pItem || !pItem->IsValid() )
		return 0;

	const CCSWeaponInfo *pWeaponInfo = GetWeaponInfoFromItem( pItem );
	return pWeaponInfo ? pWeaponInfo->GetWeaponPrice( pItem ) : 0;
}

bool CUiComponent_Loadout::IsLoadoutAllowed(  )
{
	// Official (sub_10550200): "GC client missing || GC connected". This build has no GC
	// client at all (see AGENTS 6.14) and the loadout is served from the local schema and
	// local base items, so it is always editable.
	return GetItemSchema() != NULL && CSInventoryManager() != NULL && CSInventoryManager()->GetLocalCSInventory() != NULL;
}

float CUiComponent_Loadout::GetSprayCooldownSetting(  )
{
	// Official build-730 client_panorama.dll: 0x105502E0.
	return 45.0f;
}

float CUiComponent_Loadout::GetSprayCooldownRemaining(  )
{
	// Official build-730 client_panorama.dll: 0x10550290.
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();
	return pPlayer ? MAX( 0.0f, pPlayer->GetNextDecalTime() - gpGlobals->curtime ) : 0.0f;
}

const char * CUiComponent_Loadout::GetSprayApplicationError(  )
{
	// Official build-730 client_panorama.dll: 0x10550220.
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();
	if ( !pPlayer )
		return "#SFUI_Notice_SprayPaint_NotAlive";
	const char *szError = pPlayer->IsAbleToApplySpray( NULL, NULL, NULL );
	return szError ? szError : "";
}

void CUiComponent_Loadout::ActionSpray( int nSlot )
{
	// Automatic application must be caused by releasing the spray-menu binding.
	// Other panel closes (death, level change, clicking to spray) must not spray again.
	if ( cl_playerspray_auto_apply.GetBool() )
	{
		if ( !g_playerspray_menu_closing_by_user )
			return;
		g_playerspray_menu_closing_by_user = false;
	}
	if ( nSlot >= 0 && nSlot < 4 && steamapicontext && steamapicontext->SteamUser() )
		PlayerDecalDataSendActionSprayToServer( nSlot );
}

#include "uicomponent_loadout_shuffle.inc"
