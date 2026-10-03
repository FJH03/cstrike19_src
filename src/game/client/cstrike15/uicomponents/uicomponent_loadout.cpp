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

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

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

	// [CSGO2019] The context-menu "equip" entries call LoadoutAPI.EquipItemInSlot( team, itemid )
	// without a slot; the official implementation takes it from the item's own
	// "item_sub_position", which is what we do here.
	int Helper_LoadoutPositionFromItemID( itemid_t unItemID )
	{
		if ( !unItemID )
			return -1;

		const CEconItemView *pItem = CEconItemView::FindOrCreateEconItemViewForItemID( unItemID );
		const GameItemDefinition_t *pDef = pItem ? pItem->GetStaticData() : NULL;
		if ( !pDef )
			return -1;

		KeyValues *pKV = pDef->GetRawDefinition();
		if ( !pKV )
			return -1;

		return Helper_LoadoutPositionFromString( pKV->GetString( "item_sub_position", NULL ) );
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

	// [CSGO2019] Route-A: report one slot's locally stored choice to the server (see the
	// csgo2019_loadout_set command in the server's cs_player.cpp).
	void Helper_SendLoadoutSlotToServer( const char *szTeam, int nTeam, int nSlot )
	{
		if ( !engine || !CSInventoryManager() )
			return;

		CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
		if ( !pInventory )
			return;

		const CEconItemView *pItem = pInventory->FindDefaultEquippedDefinitionItemBySlot( nTeam, nSlot );
		if ( !pItem || !pItem->GetItemDefinition() )
			return;

		// [CSGO2019] Send the def+paint id: the server stores the same view, and the weapon it
		// hands out is generated from it - dropping the paint kit here would equip the base weapon.
		engine->ServerCmd( CFmtStr( "csgo2019_loadout_set %s %s %llu", szTeam, g_szLoadoutStringsSubPositions[ nSlot ],
									pItem->GetFauxItemIDFromDefinitionIndex() )
							   .Get() );
	}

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
				Helper_SendLoadoutSlotToServer( szTeam, nTeam, nSlot );
		}
	}
}

// The server asks for this on (re)spawn - see CCSPlayer::Spawn().
CON_COMMAND( csgo2019_loadout_report, "Report the locally stored loadout to the server (Route-A sync)." )
{
	Helper_SendWholeLoadoutToServer();
}

//-----------------------------------------------------------------------------
// [CSGO2019] Diagnostic: print what every slot of a team's local loadout resolves to, i.e.
// exactly what the loadout wheel / item image panels read.
//-----------------------------------------------------------------------------
static void Helper_DumpLocalLoadout( const char *szTeam )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	if ( nTeam < 0 || !CSInventoryManager() )
	{
		Msg( "[equip test] bad team '%s'\n", szTeam ? szTeam : "" );
		return;
	}

	CCSPlayerInventory *pInventory = CSInventoryManager()->GetLocalCSInventory();
	if ( !pInventory )
		return;

	for ( int i = 0; i < LOADOUT_POSITION_COUNT; ++i )
	{
		const CEconItemView *pItem = pInventory->GetItemInLoadout( nTeam, i );
		const GameItemDefinition_t *pDef = ( pItem && pItem->IsValid() ) ? pItem->GetStaticData() : NULL;
		if ( !pDef )
			continue;

		Msg( "[equip test]   %-12s def %-24s paint %5d id %llu\n",
			 g_szLoadoutStringsSubPositions[ i ], pDef->GetDefinitionName(), pItem->GetCustomPaintKitIndex(),
			 ( unsigned long long )( pItem->GetItemID() ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex() ) );
	}
}

// Drives the same entry point the item context menu uses (LoadoutAPI.EquipItemInSlot) so the
// outfit path can be tested from the console or the command line:
//     csgo.exe -condebug +csgo2019_equip_test ct 3998035 secondary0
CON_COMMAND( csgo2019_equip_test, "csgo2019_equip_test <t|ct|noteam> <itemid> [slot] : equip locally and dump the loadout" )
{
	if ( args.ArgC() < 3 )
	{
		Msg( "usage: csgo2019_equip_test <t|ct|noteam> <itemid> [slot]\n" );
		return;
	}

	const char *szTeam = args.Arg( 1 );
	const char *szItemID = args.Arg( 2 );
	const char *szSlot = ( args.ArgC() > 3 ) ? args.Arg( 3 ) : NULL;

	Msg( "[equip test] EquipItemInSlot( team='%s', item='%s', slot='%s' )\n", szTeam, szItemID, szSlot ? szSlot : "" );
	const bool bEquipped = CUiComponent_Loadout::GetInstance()->EquipItemInSlot( szTeam, szItemID, szSlot );
	Msg( "[equip test] EquipItemInSlot returned %d\n", bEquipped ? 1 : 0 );

	Helper_DumpLocalLoadout( szTeam );
}

// team + slot -> the item id currently equipped in that loadout slot ("" when empty)
const char * CUiComponent_Loadout::GetItemID( const char *szTeam, const char *szSlot )
{
	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	const int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
		return "";

	const CEconItemView *pItem = CSInventoryManager()->GetLocalCSInventory()->GetItemInLoadout( nTeam, nSlot );
	if ( !pItem || !pItem->IsValid() )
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
	if ( !szTeam || !*szTeam || !szItemID || !*szItemID )
		return false;

	const itemid_t unItemID = Q_atoui64( szItemID );

	// The "equip" context-menu entries pass no slot - fall back to the item's own sub position.
	int nSlot = Helper_LoadoutPositionFromString( szSlot );
	if ( nSlot < 0 )
		nSlot = Helper_LoadoutPositionFromItemID( unItemID );

	const int nTeam = Helper_LoadoutTeamFromString( szTeam );
	if ( nTeam < 0 || nSlot < 0 || !CSInventoryManager() )
	{
		Msg( "[equip test]   EquipItemInSlot: rejected team '%s' (%d) slot '%s' (%d), inv mgr %p\n",
			 szTeam ? szTeam : "", nTeam, szSlot ? szSlot : "", nSlot, CSInventoryManager() );
		return false;
	}

	// bSwap = true mirrors the official call.
	Msg( "[equip test]   EquipItemInSlot: team %d slot %d item %llu -> EquipItemInLoadout\n", nTeam, nSlot, ( unsigned long long )unItemID );
	const bool bEquipped = CSInventoryManager()->EquipItemInLoadout( nTeam, nSlot, unItemID, true );

	if ( bEquipped && engine )
	{
		// [CSGO2019] Route-A: the server cannot learn about the choice through the GC (there is
		// none in this build), so hand it over directly - otherwise the buy menu shows the
		// equipped weapon while the server keeps giving the slot's schema default.
		engine->ServerCmd( CFmtStr( "csgo2019_loadout_set %s %s %llu", szTeam, g_szLoadoutStringsSubPositions[ nSlot ], unItemID ).Get() );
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

// [TODO RE]
float CUiComponent_Loadout::GetSprayCooldownSetting(  )
{
	return 0.0f; // [TODO RE]
}

// [TODO RE]
float CUiComponent_Loadout::GetSprayCooldownRemaining(  )
{
	return 0.0f; // [TODO RE]
}

// [TODO RE]
const char * CUiComponent_Loadout::GetSprayApplicationError(  )
{
	return ""; // [TODO RE]
}

// [TODO RE]
void CUiComponent_Loadout::ActionSpray( int arg0 )
{
	// [TODO RE] placeholder body
}
