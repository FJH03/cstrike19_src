//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: 
//=============================================================================//

#include "cbase.h"
#include "csgo_mainmenu.h"

#include "csgo_popup_manager.h"
#include "panorama/ui_context_menu_manager.h"
#include "panorama/uievents.h"
#include "csgo_ui_tooltip_manager.h"
#include "panorama/controls/movieplayer.h"
#include "panorama/popups/ui_popup_generic.h"
#include "csgo_teamselectmenu.h"

#include "IGameUIFuncs.h"
#include "cs_gamerules.h"
#include "clientmode_csnormal.h"
#include "c_cs_playerresource.h"

#include "uicomponents/uicomponent_settings.h"
#include "uicomponents/uicomponent_inventory.h"
#include "uicomponents/uicomponent_lobby.h"
#include "econ_item_view.h"
#include "gametypes/igametypes.h"
#include "sharedInterface.h"
#include <stdlib.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

REGISTER_PANEL2D_FACTORY( CCSGO_MainMenu, CSGOMainMenu )

//
// Panorama event declarations
//

DECLARE_PANORAMA_EVENT0( CSGOShowMainMenu );
DECLARE_PANORAMA_EVENT0( CSGOHideMainMenu );
DECLARE_PANORAMA_EVENT0( CSGOQuit );
DECLARE_PANORAMA_EVENT0( CSGOQuitConfirmed );

// Pause menu mode
DECLARE_PANORAMA_EVENT0( CSGOShowPauseMenu );
DECLARE_PANORAMA_EVENT0( CSGOHidePauseMenu );
DECLARE_PANORAMA_EVENT0( CSGOMainMenuResumeGame );
DECLARE_PANORAMA_EVENT0( CSGOMainMenuDisconnect );
DECLARE_PANORAMA_EVENT0( CSGOMainMenuDisconnectConfirmed );
DECLARE_PANORAMA_EVENT0( CSGOMainMenuSwitchTeams );


//
// Panorama event definitions
//

DEFINE_PANORAMA_EVENT( CSGOSettings );
DEFINE_PANORAMA_EVENT( CSGOShowMainMenu );
DEFINE_PANORAMA_EVENT( CSGOHideMainMenu );
DEFINE_PANORAMA_EVENT( CSGOQuit );
DEFINE_PANORAMA_EVENT( CSGOQuitConfirmed );
DEFINE_PANORAMA_EVENT( CSGOMainMenuUpdate );

DEFINE_PANORAMA_EVENT( CSGOShowPauseMenu );
DEFINE_PANORAMA_EVENT( CSGOHidePauseMenu );
DEFINE_PANORAMA_EVENT( CSGOMainMenuResumeGame );
DEFINE_PANORAMA_EVENT( CSGOMainMenuDisconnect );
DEFINE_PANORAMA_EVENT( CSGOMainMenuDisconnectConfirmed );
DEFINE_PANORAMA_EVENT( CSGOMainMenuSwitchTeams );


using namespace panorama;

// [CSGO2019] defined in uicomponents/uicomponent_mypersona.cpp (client_panorama only)
void NotifyMyPersonaInventoryUpdatedToUI();

//-----------------------------------------------------------------------------
// Static data members
//-----------------------------------------------------------------------------
/*static*/ CCSGO_MainMenu *CCSGO_MainMenu::s_pMainMenu = NULL;

// Exercise the actual V8 bindings in a loaded menu without touching backend actions.
// Run from the console (or +csgo_ui_smoke); results are written to console.log.
CON_COMMAND( csgo_ui_smoke, "Check restored Panorama bindings; optional 'training' launches the training map through LobbyAPI." )
{
	CCSGO_MainMenu *pMenu = CCSGO_MainMenu::GetInstance();
	if ( !pMenu )
	{
		Warning( "[ui smoke] FAIL: main menu is not loaded\n" );
		return;
	}
	// The description and tags must follow edits to a view already queried by UI.
	CEconItemView cacheProbe;
	cacheProbe.Init( 7, AE_UNIQUE, AE_USE_SCRIPT_VALUE, 0 );
	char szOriginal[ 256 ], szRenamed[ 256 ], szRestored[ 256 ];
	cacheProbe.GetItemDisplayNameUtf8( szOriginal, sizeof( szOriginal ) );
	cacheProbe.SetCustomNameOverride( "panorama cache smoke" );
	cacheProbe.GetItemDisplayNameUtf8( szRenamed, sizeof( szRenamed ) );
	cacheProbe.SetCustomNameOverride( "" );
	cacheProbe.GetItemDisplayNameUtf8( szRestored, sizeof( szRestored ) );
	const bool bNameCache = V_strstr( szRenamed, "panorama cache smoke" ) && !V_strcmp( szOriginal, szRestored );
	cacheProbe.GetTags();
	cacheProbe.SetItemQualityOverride( AE_UNUSUAL );
	const bool bTagCache = cacheProbe.HasTag( "Quality", "unusual" );
	Msg( "[ui smoke] %s native name and tag cache invalidation\n", bNameCache && bTagCache ? "PASS" : "FAIL" );
	static const char *s_pszChecks = R"JS((function () {
    var passed = 0, failed = 0;
    function check(name, run) {
        try {
            if (!run()) throw new Error('unexpected result');
            ++passed;
            $.Msg('[ui smoke] PASS ' + name);
        } catch (e) {
            ++failed;
            $.Msg('[ui smoke] FAIL ' + name + ': ' + e);
        }
    }
    check('game mode lookup', function () { return GameTypesAPI.GetGameModeFromInts(0, 1) === 'competitive'; });
    check('play mode mappings', function () { return GameTypesAPI.GetGameModeFromInts(0, 2) === 'scrimcomp2v2' && GameTypesAPI.GetGameModeFromInts(1, 0) === 'gungameprogressive' && GameTypesAPI.GetGameModeFromInts(1, 1) === 'gungametrbomb' && GameTypesAPI.GetGameModeFromInts(1, 2) === 'deathmatch' && GameTypesAPI.GetGameModeFromInts(6, 0) === 'survival'; });
    check('play map configuration', function () { var c = GameTypesAPI.GetConfig(), m = c.gameTypes.classic.gameModes.competitive; return m.mapgroupsSP.hasOwnProperty('mg_de_mirage') && m.mapgroupsMP.hasOwnProperty('mg_de_mirage') && c.mapgroups.mg_de_mirage.maps.hasOwnProperty('de_mirage') && GameTypesAPI.GetMapByMapGroupAndIndex('mg_de_mirage', 1) === 'de_mirage'; });
    check('skirmish details type', function () { return typeof GameTypesAPI.GetSkirmishDetails(0) === 'string'; });
    check('official season sentinel', function () { return GameTypesAPI.GetActiveSeasionIndexValue() === -1 && GameTypesAPI.GetActiveSeasionCodeName() === ''; });
    check('overlay queries', function () { return typeof SteamOverlayAPI.IsEnabled() === 'boolean' && typeof SteamOverlayAPI.GetAppID() === 'number'; });
    check('friend list queries', function () { return FriendsListAPI.GetCount() >= 0 && FriendsListAPI.GetFriendRequestsNotificationNumber() <= FriendsListAPI.GetFriendRequestsCount(); });
    check('persona queries', function () { return MyPersonaAPI.GetMyClanCount() >= 0 && typeof MyPersonaAPI.GetFriendCode() === 'string' && typeof MyPersonaAPI.GetCompetitiveRankType() === 'string'; });
    check('offline news and stream defaults', function () { return NewsAPI.GetCurrentActiveAlertForUser() === '' && typeof NewsAPI.GetBlogText() === 'undefined' && StreamsAPI.GetMyTwitchTvState() === 'none' && StreamsAPI.GetMyTwitchTvChannel() === '' && typeof StreamsAPI.GetStreamViewersByName('__panorama_smoke_missing__') === 'undefined'; });
    check('embedded stream audio', function () { var n = EmbeddedStreamAPI.GetAudioVolume(); return typeof n === 'number' && n >= 0 && n <= 100; });
    check('lobby query bindings', function () { return typeof LobbyAPI.BIsHost() === 'boolean' && typeof LobbyAPI.GetHostSteamID() === 'string' && typeof LobbyAPI.GetSessionSettings().game === 'object'; });
    check('spray query bindings', function () { return LoadoutAPI.GetSprayCooldownSetting() === 45 && LoadoutAPI.GetSprayCooldownRemaining() >= 0 && typeof LoadoutAPI.GetSprayApplicationError() === 'string'; });
    check('match player counts', function () { var n = MatchStatsAPI.GetPlayerCount(); return n >= 0 && n <= 64 && MatchStatsAPI.GetHumanPlayerCount() <= n; });
    check('match index boundary', function () { return MatchStatsAPI.GetPlayerByIndex(-1) === -1 && typeof MatchStatsAPI.GetPlayerIndexForXUID('0') === 'number'; });
    check('match stat descriptors', function () { var n = MatchStatsAPI.GetSpecStatCount(); return n >= 0 && (n === 0 || typeof MatchStatsAPI.GetSpecStatNameByIndex(0) === 'string'); });
    check('match graph ranges', function () { return MatchStatsAPI.GetRangeCount() === 6 && MatchStatsAPI.GetRangeNameByIndex(0) === 'damage'; });
    check('match stats object', function () { var s = MatchStatsAPI.GetPlayerStatsJSO('0'); return s && typeof s.damage === 'number' && typeof s.kills === 'number' && typeof s.enemiesflashed === 'number'; });
    check('item definition description', function () { var s = ItemDataAPI.GetItemDescription(1); return typeof s === 'string' && s.length > 0; });
    check('definition icon and name', function () { return ItemDataAPI.GetItemInventoryImage(7).length > 0 && ItemDataAPI.GetItemName(7).length > 0; });
    check('definition slot and rarity', function () { return ItemDataAPI.GetSlot(7) === 'rifle' && ItemDataAPI.GetItemRarity(7) === 0 && ItemDataAPI.GetItemType(7).length > 0; });
    check('invalid item description', function () { return InventoryAPI.GetItemDescription('0') === ''; });
    check('invalid sticker and spray kits', function () { return [1209, 1348, 1349].every(function (def) { return ItemDataAPI.GetItemName(def, 2147483647) === '' && ItemDataAPI.GetItemDescription(def, 2147483647) === ''; }); });
    check('music kit metadata', function () { return InventoryAPI.GetMusicNameFromMusicID(3).length > 0 && InventoryAPI.GetItemInventoryImageFromMusicID(3).length > 0 && InventoryAPI.GetMusicNameFromMusicID(-1) === '' && InventoryAPI.GetItemInventoryImageFromMusicID(-1) === ''; });
    check('music kit description', function () {
        var id = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(1314, 3);
        var text = InventoryAPI.GetMusicDescription(null, id);
        $.Msg('[music description] ' + String(text));
        return text === '#musickit_danielsadowski_01_desc';
    });
    check('music preview restores volume', function () {
        var id = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(1314, 3);
        var master = GameInterfaceAPI.GetSettingString('snd_musicvolume_fixed'), menu = GameInterfaceAPI.GetSettingString('snd_menumusic_volume');
        try {
            InventoryAPI.PlayItemPreviewMusic(null, id);
            InventoryAPI.PlayItemPreviewMusic(null, id);
            InventoryAPI.StopItemPreviewMusic();
            var masterAfter = GameInterfaceAPI.GetSettingString('snd_musicvolume_fixed'), menuAfter = GameInterfaceAPI.GetSettingString('snd_menumusic_volume');
            $.Msg('[music restore] master ' + master + ' -> ' + masterAfter + ', menu ' + menu + ' -> ' + menuAfter);
            return Math.abs(parseFloat(masterAfter) - parseFloat(master)) < 0.000001 && Math.abs(parseFloat(menuAfter) - parseFloat(menu)) < 0.000001;
        } finally {
            InventoryAPI.StopItemPreviewMusic();
            GameInterfaceAPI.SetSettingString('snd_musicvolume_fixed', master);
            GameInterfaceAPI.SetSettingString('snd_menumusic_volume', menu);
        }
    });
    check('music volume settings', function () {
        var saved = GameInterfaceAPI.GetSettingString('snd_musicvolume_fixed');
        try {
            GameInterfaceAPI.SetSettingString('snd_musicvolume_fixed', '0.02');
            if (InventoryAPI.TestMusicVolume()) return false;
            GameInterfaceAPI.SetSettingString('snd_musicvolume_fixed', '0.04');
            if (!InventoryAPI.TestMusicVolume()) return false;
            InventoryAPI.SetDefaultMusicVolume();
            return Math.abs(parseFloat(GameInterfaceAPI.GetSettingString('snd_musicvolume_fixed')) - 0.7) < 0.001;
        } finally { GameInterfaceAPI.SetSettingString('snd_musicvolume_fixed', saved); }
    });
    check('inventory saved settings', function () { return typeof InventoryAPI.GetSavedSortMethod() === 'string' && typeof InventoryAPI.GetSavedFilterMethod() === 'string'; });
    check('inventory sort methods', function () { return InventoryAPI.GetSortMethodsCount() === 6 && InventoryAPI.GetSortMethodByIndex(2) === 'inv_sort_alpha'; });
    try {
        InventoryAPI.SetInventorySortAndFilters('inv_sort_age', false, 'all', '', '');
        var all = InventoryAPI.GetInventoryCount(), first = InventoryAPI.GetInventoryItemIDByIndex(0);
        check('inventory list and IDs', function () { return all > 0 && typeof first === 'string' && /^[0-9]+$/.test(first) && InventoryAPI.IsValidItemID(first); });
        check('inventory description', function () { for (var i = 0; i < all; ++i) { var s = InventoryAPI.GetItemDescription(InventoryAPI.GetInventoryItemIDByIndex(i)); if (typeof s === 'string' && s.length > 0) return true; } return false; });
        check('inventory metadata', function () { return InventoryAPI.GetItemType(first).length > 0 && typeof InventoryAPI.GetItemTypeFromEnum(first) === 'string' && InventoryAPI.IsItemDefault(first) === true && InventoryAPI.IsItemUnusual(first) === false; });
        check('stock item tool boundaries', function () { return InventoryAPI.CanUseStattTrakSwap(first, first) === false && InventoryAPI.GetSprayTintColorCode(first) === '' && typeof InventoryAPI.GetSprayChargesAsBaseline(first) === 'undefined'; });
        check('inventory tag roundtrip', function () { var tags = InventoryAPI.BuildItemTagsObject(first), keys = Object.keys(tags); return keys.length > 0 && keys.every(function (key) { var tag = tags[key], category = Object.keys(tag)[0]; return InventoryAPI.HasTag(first, category, tag[category]) && typeof InventoryAPI.GetTag(first, category) === 'string' && typeof InventoryAPI.GetTagString(tag[category]) === 'string'; }); });
        check('inventory image panels', function () {
            var panel = $.CreatePanel('ItemImage', $.GetContextPanel(), 'PanoramaSmokeItemImage');
            panel.visible = false;
            try { for (var i = 0; i < all; ++i) panel.itemid = InventoryAPI.GetInventoryItemIDByIndex(i); }
            finally { panel.DeleteAsync(0); }
            return true;
        });
        InventoryAPI.SetInventorySortAndFilters('inv_sort_rarity', false, 'rifle', '', '');
        check('inventory category filter', function () { var n = InventoryAPI.GetInventoryCount(); return n > 0 && n < all; });
        InventoryAPI.SetInventorySortAndFilters('inv_sort_alpha', false, 'all', '', '__panorama_smoke_no_such_item__');
        check('inventory name filter', function () { return InventoryAPI.GetInventoryCount() === 0 && InventoryAPI.GetInventoryItemIDByIndex(0) === ''; });
    } catch (e) {
        ++failed;
        $.Msg('[ui smoke] FAIL inventory queries: ' + e);
    }
    $.Msg('[ui smoke] COMPLETE passed=' + passed + ' failed=' + failed);
})())JS";
	// Restore the active query, including an unsaved name filter, even if script
	// execution exits early. Saved console variables can differ from this state.
	class CScopedInventoryQuerySettings
	{
	public:
		explicit CScopedInventoryQuerySettings( CUiComponent_Inventory *pInventory ) : m_pInventory( pInventory )
		{
			if ( m_pInventory )
				m_pInventory->CopyInventoryQuerySettings( m_sort, m_filters, m_name );
		}
		~CScopedInventoryQuerySettings()
		{
			if ( m_pInventory )
				m_pInventory->RestoreInventoryQuerySettings( m_sort.String(), m_filters.String(), m_name.String() );
		}
	private:
		CUiComponent_Inventory *m_pInventory;
		CUtlString m_sort, m_filters, m_name;
	} restoreInventoryQuery( CUiComponent_Inventory::GetInstance() );
	UIEngine()->RunScript( pMenu->UIPanel(), s_pszChecks, "csgo_ui_smoke", 0, 0, false, false );
	if ( args.ArgC() > 1 && !V_stricmp( args[ 1 ], "training" ) )
	{
		if ( CUiComponent_Lobby *pLobby = CUiComponent_Lobby::GetInstance() )
		{
			Msg( "[ui smoke] launching training through LobbyAPI\n" );
			pLobby->LaunchTrainingMap();
		}
	}
}

// IDs stay decimal strings through the same InventoryAPI bindings used by UI.
static bool InventorySmokeIsItemID( const char *pszID, bool bAllowZero )
{
	const int nLength = V_strlen( pszID );
	if ( !nLength || nLength > 20 )
		return false;
	bool bNonZero = false;
	for ( const char *p = pszID; *p; ++p )
	{
		if ( *p < '0' || *p > '9' )
			return false;
		bNonZero = bNonZero || *p != '0';
	}
	return ( bAllowZero || bNonZero ) &&
		( nLength < 20 || V_strcmp( pszID, "18446744073709551615" ) <= 0 );
}

static bool InventorySmokeIsTemporaryGame()
{
	const char *pszTemp = getenv( "TEMP" );
	if ( !pszTemp || !*pszTemp ) return false;
	char szGame[MAX_PATH], szAllowed[MAX_PATH];
	V_strncpy( szGame, engine->GetGameDirectory(), sizeof( szGame ) );
	V_snprintf( szAllowed, sizeof( szAllowed ), "%s/csgo2019_work/", pszTemp );
	V_FixSlashes( szGame, '/' );
	V_FixSlashes( szAllowed, '/' );
	V_RemoveDotSlashes( szGame );
	V_RemoveDotSlashes( szAllowed );
	return !V_strnicmp( szGame, szAllowed, V_strlen( szAllowed ) );
}

CON_COMMAND( csgo_inventory_smoke, "Observe InventoryAPI: status | categories-ui | loot <crateID> | loot-result-ui <previewID> | wear <itemID> [compareID] | stickers <itemID> | sticker-ui <toolID> <subjectID> | sticker-preview-ui <slot> | sticker-apply-ui | scrape-ui <subjectID> | scrape-slot-ui <slot> | sticker-confirm-ui <0|1> | new-items-ui | continue-ui | close-ui | preview-ui <itemID> | key-menu/key-open-ui/key-open-ui-quiet <keyID> <crateID> | open/open-ui <crateID> [keyID] | craft <10 item IDs> | ack <rewardID>. Open/craft actions consume selected items. Sticker UI tests require a game under TEMP/csgo2019_work; apply consumes the selected sticker, scrape wears/removes the selected slot; confirm 0 accepts removal, 1 cancels." )
{
	const char *pszOperation = args.ArgC() > 1 ? args[ 1 ] : "";
	const bool bStatus = !V_strcmp( pszOperation, "status" ) && args.ArgC() == 2;
	const bool bCategories = !V_strcmp( pszOperation, "categories-ui" ) && args.ArgC() == 2;
	const bool bOpen = ( !V_strcmp( pszOperation, "open" ) || !V_strcmp( pszOperation, "open-ui" ) ) &&
		( args.ArgC() == 3 || args.ArgC() == 4 );
	const bool bCraft = !V_strcmp( pszOperation, "craft" ) && args.ArgC() == 12;
	const bool bAck = !V_strcmp( pszOperation, "ack" ) && args.ArgC() == 3;
	const bool bWear = !V_strcmp( pszOperation, "wear" ) && ( args.ArgC() == 3 || args.ArgC() == 4 );
	const bool bLoot = !V_strcmp( pszOperation, "loot" ) && args.ArgC() == 3;
	const bool bLootResultUI = !V_strcmp( pszOperation, "loot-result-ui" ) && args.ArgC() == 3;
	const bool bKeyMenu = ( !V_strcmp( pszOperation, "key-menu" ) || !V_strcmp( pszOperation, "key-open-ui" ) ||
		!V_strcmp( pszOperation, "key-open-ui-quiet" ) ) && args.ArgC() == 4;
	const bool bPreviewUI = !V_strcmp( pszOperation, "preview-ui" ) && args.ArgC() == 3;
	const bool bCloseUI = !V_strcmp( pszOperation, "close-ui" ) && args.ArgC() == 2;
	const bool bNewItemsUI = !V_strcmp( pszOperation, "new-items-ui" ) && args.ArgC() == 2;
	const bool bContinueUI = !V_strcmp( pszOperation, "continue-ui" ) && args.ArgC() == 2;
	const bool bStickers = !V_strcmp( pszOperation, "stickers" ) && args.ArgC() == 3;
	const bool bStickerUI = !V_strcmp( pszOperation, "sticker-ui" ) && args.ArgC() == 4;
	const bool bStickerPreviewUI = !V_strcmp( pszOperation, "sticker-preview-ui" ) && args.ArgC() == 3;
	const bool bStickerApplyUI = !V_strcmp( pszOperation, "sticker-apply-ui" ) && args.ArgC() == 2;
	const bool bScrapeUI = !V_strcmp( pszOperation, "scrape-ui" ) && args.ArgC() == 3;
	const bool bScrapeSlotUI = !V_strcmp( pszOperation, "scrape-slot-ui" ) && args.ArgC() == 3;
	const bool bStickerConfirmUI = !V_strcmp( pszOperation, "sticker-confirm-ui" ) && args.ArgC() == 3;
	const bool bStickerSlotUI = bStickerPreviewUI || bScrapeSlotUI;
	if ( !bStatus && !bCategories && !bOpen && !bCraft && !bAck && !bWear && !bLoot && !bLootResultUI && !bKeyMenu && !bPreviewUI && !bCloseUI && !bNewItemsUI && !bContinueUI && !bStickers && !bStickerUI && !bStickerPreviewUI && !bStickerApplyUI && !bScrapeUI && !bScrapeSlotUI && !bStickerConfirmUI )
	{
		Warning( "[inventory smoke] usage: status | categories-ui | loot <crateID> | loot-result-ui <previewID> | wear <itemID> [compareID] | stickers <itemID> | sticker-ui <toolID> <subjectID> | sticker-preview-ui <slot> | sticker-apply-ui | scrape-ui <subjectID> | scrape-slot-ui <slot> | sticker-confirm-ui <0|1> | new-items-ui | continue-ui | close-ui | preview-ui <itemID> | key-menu/key-open-ui/key-open-ui-quiet <keyID> <crateID> | open/open-ui <crateID> [keyID] | craft <10 item IDs> | ack <rewardID>\n" );
		return;
	}
	if ( ( bStickerUI || bStickerSlotUI || bStickerApplyUI || bScrapeUI || bStickerConfirmUI ) && !InventorySmokeIsTemporaryGame() )
	{
		Warning( "[inventory smoke] sticker UI tests require a temporary game under TEMP/csgo2019_work\n" );
		return;
	}
	if ( bStickerConfirmUI )
	{
		if ( V_strlen( args[ 2 ] ) != 1 || ( args[ 2 ][ 0 ] != '0' && args[ 2 ][ 0 ] != '1' ) )
		{
			Warning( "[inventory smoke] sticker-confirm-ui expects 0 (remove) or 1 (cancel)\n" );
			return;
		}
		CUI_PopupManager *pManager = GetTopmostPopupManager();
		bool bScrapePopup = false;
		if ( pManager ) for ( int i = 0; i < pManager->GetChildCount(); ++i )
		{
			CUI_Popup *pPopup = dynamic_cast< CUI_Popup * >( pManager->GetChild( i ) );
			if ( pPopup && pManager->IsPopupVisible( pPopup ) &&
				!V_strncmp( pPopup->GetAttribute( "sticker-and-itemtosticker", "" ), "remove,", 7 ) ) bScrapePopup = true;
		}
		if ( bScrapePopup ) for ( int i = pManager->GetChildCount() - 1; i >= 0; --i )
		{
			CUI_Popup *pPopup = dynamic_cast< CUI_Popup * >( pManager->GetChild( i ) );
			if ( !pPopup || !pManager->IsPopupVisible( pPopup ) ) continue;
			CUI_Popup_Generic *pGeneric = dynamic_cast< CUI_Popup_Generic * >( pPopup );
			panorama::CPanel2D *pButton = pGeneric ? pGeneric->FindChildTraverse( args[ 2 ][ 0 ] == '0' ? "Button0" : "Button1" ) : NULL;
			if ( pButton && pButton->BIsVisible() && pButton->IsEnabled() )
			{
				Msg( "[inventory smoke] CALL original sticker removal confirmation Button%s\n", args[ 2 ] );
				panorama::DispatchEvent( panorama::Activated(), pButton, panorama::k_ePanelEventSourceProgram );
				return;
			}
			break; // Never activate a generic popup covered by another visible popup.
		}
		Warning( "[inventory smoke] original sticker removal confirmation/button unavailable\n" );
		return;
	}
	CUtlString ids;
	for ( int i = 2; i < args.ArgC(); ++i )
	{
		if ( bStickerSlotUI ? ( V_strlen( args[ i ] ) != 1 || args[ i ][ 0 ] < '0' || args[ i ][ 0 ] > '4' ) :
			!InventorySmokeIsItemID( args[ i ], bOpen && i == 3 ) )
		{
			Warning( "[inventory smoke] invalid argument %d: expected %s\n", i, bStickerSlotUI ? "sticker slot 0..4" : "decimal uint64 item ID" );
			return;
		}
		if ( i > 2 )
			ids += ",";
		ids += "'";
		ids += args[ i ];
		ids += "'";
	}
	if ( bStickers )
	{
		const CEconItemView *pItem = CEconItemView::FindOrCreateEconItemViewForItemID( Q_atoui64( args[ 2 ] ) );
		if ( !pItem || !pItem->IsValid() )
		{
			Warning( "[inventory smoke] unknown sticker subject %s\n", args[ 2 ] );
			return;
		}
		const int nSlots = pItem->GetNumSupportedStickerSlots();
		Msg( "[inventory smoke] STICKERS id=%s def=%d slots=%d cache=%s\n", args[ 2 ], pItem->GetItemIndex(), nSlots,
			const_cast< CEconItemView * >( pItem )->GenerateCachedInventoryImageName() );
		// A standalone sticker stores its kit in slot zero despite having no model slots.
		for ( int nSlot = 0; nSlot < ( pItem->GetItemIndex() == 1209 ? MAX( nSlots, 1 ) : nSlots ); ++nSlot )
			Msg( "[inventory smoke] STICKER id=%s slot=%d kit=%u wear=%.9g scale=%.9g rotation=%.9g\n", args[ 2 ], nSlot,
				pItem->GetStickerAttributeBySlotIndexInt( nSlot, k_EStickerAttribute_ID, 0 ),
				pItem->GetStickerAttributeBySlotIndexFloat( nSlot, k_EStickerAttribute_Wear, 0.0f ),
				pItem->GetStickerAttributeBySlotIndexFloat( nSlot, k_EStickerAttribute_Scale, 1.0f ),
				pItem->GetStickerAttributeBySlotIndexFloat( nSlot, k_EStickerAttribute_Rotation, 0.0f ) );
	}
	if ( bWear && args.ArgC() == 4 )
	{
		const CEconItemView *pLeft = CEconItemView::FindOrCreateEconItemViewForItemID( Q_atoui64( args[ 2 ] ) );
		const CEconItemView *pRight = CEconItemView::FindOrCreateEconItemViewForItemID( Q_atoui64( args[ 3 ] ) );
		if ( pLeft && pRight )
		{
			Msg( "[inventory smoke] WEAR COMPARE left=%s right=%s result=%d reverse=%d\n", args[ 2 ], args[ 3 ],
				CUiComponent_Inventory::SortFunc_Helper( &pLeft, &pRight, ( InventorySort )6 ),
				CUiComponent_Inventory::SortFunc_Helper( &pRight, &pLeft, ( InventorySort )6 ) );
		}
	}
	CCSGO_MainMenu *pMenu = CCSGO_MainMenu::GetInstance();
	if ( !pMenu )
	{
		Warning( "[inventory smoke] main menu is not loaded\n" );
		return;
	}
	if ( bCategories )
	{
		CPlayerInventory::CClientInventoryViewTier *pRoot = CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView();
		FOR_EACH_VEC( pRoot->m_vecChildren, i )
		{
			CPlayerInventory::CClientInventoryViewTier *pCategory = pRoot->m_vecChildren[ i ];
			FOR_EACH_VEC( pCategory->m_vecChildren, j )
			{
				CPlayerInventory::CClientInventoryViewTier *pLeaf = pCategory->m_vecChildren[ j ];
				Msg( "[inventory categories] TIER %s/%s count=%d\n", pCategory->GetName(), pLeaf->GetName(), pLeaf->m_Items.Count() );
				CUtlString itemIDs;
				int nBatch = 0;
				FOR_EACH_MAP( pLeaf->m_Items, k )
				{
					const CEconItemView *pItem = pLeaf->m_Items.Key( k );
					if ( itemIDs.Length() ) itemIDs += ",";
					itemIDs += CFmtStr( "%llu", pItem->GetItemID() ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex() );
					if ( ++nBatch == 40 )
					{
						Msg( "[inventory categories] ITEMS %s/%s ids=%s\n", pCategory->GetName(), pLeaf->GetName(), itemIDs.Get() );
						itemIDs = "";
						nBatch = 0;
					}
				}
				if ( nBatch ) Msg( "[inventory categories] ITEMS %s/%s ids=%s\n", pCategory->GetName(), pLeaf->GetName(), itemIDs.Get() );
			}
		}
	}
	if ( bStickerSlotUI || bStickerApplyUI )
	{
		panorama::IUIPanel *pRoot = pMenu->UIPanel();
		while ( pRoot->GetParent() ) pRoot = pRoot->GetParent();
		panorama::IUIPanel *pPopup = pRoot->FindChildTraverse( "CanStickerItemModel" );
		while ( pPopup && !*pPopup->GetAttribute( "sticker-and-itemtosticker", "" ) ) pPopup = pPopup->GetParent();
		if ( !pPopup )
		{
			Warning( "[inventory smoke] open an original sticker popup first\n" );
			return;
		}
		// Use original button handlers in their own popup context. Selecting a
		// position does not submit a tool; only apply/scrape activate those actions.
		CFmtStrN< 8192 > stickerScript( R"JS((function(operation, slot) {
            try {
                var popup = $.GetContextPanel();
                var pair = popup.GetAttributeString('sticker-and-itemtosticker', '').split(',');
                var removing = pair[0] === 'remove';
                function button(id) {
                    var p = popup.FindChildTraverse(id);
                    if (!p || !p.visible || !p.enabled || p.BHasClass('hidden')) throw new Error('original button unavailable: ' + id);
                    return p;
                }
                function activate(p) { $.DispatchEvent('Activated', p, 'mouse'); }
                if (operation === 'scrape-slot-ui') {
                    if (!removing) throw new Error('not a scrape popup');
                    var list = popup.FindChildInLayoutFile('StickersToRemove');
                    var occupied = [], count = InventoryAPI.GetItemStickerSlotCount(pair[1]);
                    for (var i = 0; i < count; ++i)
                        if (InventoryAPI.GetItemStickerImageBySlot(pair[1], i)) occupied.push(i);
                    var index = occupied.indexOf(slot), children = list && list.Children();
                    if (index < 0 || !children || children.length !== occupied.length) throw new Error('occupied slot/button mismatch');
                    var scrape = children[index];
                    if (!scrape.visible || !scrape.enabled) throw new Error('scrape button unavailable');
                    $.Msg('[inventory smoke] CALL original scrape button subject=' + pair[1] + ' slot=' + slot);
                    activate(scrape);
                } else {
                    if (removing) throw new Error('not an apply popup');
                    if (operation === 'sticker-preview-ui') {
                        if (slot >= InventoryAPI.GetItemStickerSlotCount(pair[1]) || InventoryAPI.GetItemStickerImageBySlot(pair[1], slot))
                            throw new Error('requested slot is not empty/supported');
                        // Continue records the private active index using the original handler.
                        activate(button('CanStickerContinue'));
                        for (var n = 0; popup.GetAttributeString('selectedstickerslot', '') !== String(slot) && n < 5; ++n) {
                            activate(button('CanStickerNextPos'));
                            activate(button('CanStickerContinue'));
                        }
                        if (popup.GetAttributeString('selectedstickerslot', '') !== String(slot)) throw new Error('original position switch failed');
                        $.Msg('[inventory smoke] UI original sticker preview subject=' + pair[1] + ' slot=' + slot);
                    } else {
                        if (!popup.GetAttributeString('selectedstickerslot', '')) activate(button('CanStickerContinue'));
                        $.Msg('[inventory smoke] CALL original sticker apply tool=' + pair[0] + ' subject=' + pair[1] + ' slot=' + popup.GetAttributeString('selectedstickerslot', ''));
                        activate(button('AsyncItemWorkAcceptConfirm'));
                    }
                }
            } catch (e) { $.Msg('[inventory smoke] FAIL ' + operation + ': ' + e); }
        })('%s', %d);)JS", pszOperation, bStickerSlotUI ? atoi( args[ 2 ] ) : -1 );
		UIEngine()->RunScript( pPopup, stickerScript.Get(), "csgo_inventory_sticker_ui", 0, 0, false, false );
		return;
	}
	if ( bStatus || bStickers || bStickerUI || bScrapeUI )
	{
		// Keep this separate from the general smoke script: MSVC limits each
		// individual string constant to 16 KB, irrespective of CFmtStr capacity.
		static const char *s_pszStickerSmoke = R"JS((function(operation, ids) {
            try {
                if (operation === 'stickers') {
                    var slots = [];
                    for (var i = 0; i < InventoryAPI.GetItemStickerSlotCount(ids[0]); ++i)
                        slots.push({ slot: i, image: InventoryAPI.GetItemStickerImageBySlot(ids[0], i) });
                    $.Msg('[inventory smoke] STICKER IMAGES ' + JSON.stringify({ id: ids[0], slots: slots }));
                } else if (operation === 'sticker-ui' || operation === 'scrape-ui') {
                    var remove = operation === 'scrape-ui', subject = ids[remove ? 0 : 1];
                    var count = InventoryAPI.GetItemStickerSlotCount(subject);
                    if (!InventoryAPI.IsItemInfoValid(subject) || !count) throw new Error('sticker subject has no supported slots');
                    var occupied = 0;
                    for (var i = 0; i < count; ++i)
                        if (InventoryAPI.GetItemStickerImageBySlot(subject, i)) ++occupied;
                    if (remove ? !occupied : occupied === count)
                        throw new Error(remove ? 'subject has no stickers' : 'subject has no empty sticker slot');
                    if (!remove && (!InventoryAPI.IsItemInfoValid(ids[0]) || !ItemInfo.ItemMatchDefName(ids[0], 'sticker')))
                        throw new Error('invalid sticker tool');
                    UiToolkitAPI.ShowCustomLayoutPopupParameters('',
                        'file://{resources}/layout/popups/popup_capability_can_sticker.xml',
                        'sticker-and-itemtosticker=' + (remove ? 'remove' : ids[0]) + ',' + subject +
                        '&asyncworktype=' + (remove ? 'remove_sticker' : 'can_sticker'));
                    $.Msg('[inventory smoke] UI original ' + operation + ' subject=' + subject);
                }
                var root = $.GetContextPanel();
                while (root.GetParent()) root = root.GetParent();
                var model = root.FindChildTraverse('CanStickerItemModel'), popup = model;
                while (popup && !popup.GetAttributeString('sticker-and-itemtosticker', '')) popup = popup.GetParent();
                var list = popup && popup.FindChildTraverse('StickersToRemove');
                $.Msg('[inventory smoke] STICKER STATUS ' + JSON.stringify({
                    popup: !!popup,
                    pair: popup ? popup.GetAttributeString('sticker-and-itemtosticker', '') : '',
                    selectedSlot: popup ? popup.GetAttributeString('selectedstickerslot', '') : '',
                    modelSubject: model ? String(model.Data().id || '') : '',
                    scrapeButtons: list ? list.Children().length : 0
                }));
            } catch (e) { $.Msg('[inventory smoke] FAIL ' + operation + ': ' + e); }
        }))JS";
		CFmtStrN< 8192 > stickerScript( "%s('%s',[%s]);", s_pszStickerSmoke, pszOperation, ids.String() );
		UIEngine()->RunScript( pMenu->UIPanel(), stickerScript.Get(), "csgo_inventory_sticker_smoke", 0, 0, false, false );
		if ( !bStatus ) return;
	}
	if ( bLootResultUI )
	{
		panorama::IUIPanel *pRoot = pMenu->UIPanel();
		while ( pRoot->GetParent() ) pRoot = pRoot->GetParent();
		panorama::IUIPanel *pPopup = pRoot->FindChildTraverse( "DecodableItemsScroll" );
		while ( pPopup && !*pPopup->GetAttribute( "key-and-case", "" ) ) pPopup = pPopup->GetParent();
		if ( !pPopup )
		{
			Warning( "[inventory smoke] open a crate preview first; no items were consumed\n" );
			return;
		}
		// Exercise only the original presentation functions. Close before their
		// reveal timer can acknowledge an item; never submit UseTool or a reward event.
		CFmtStrN< 2048 > previewScript( R"JS((function(id) {
            var p = $.GetContextPanel(), scroll = p.FindChildInLayoutFile('DecodableItemsScroll');
            if (!scroll.BHasClass('hidden') || !InventoryAPI.IsValidItemID(id)) return;
            var pair = p.GetAttributeString('key-and-case', '').split(',');
            var count = InventoryAPI.GetLootListItemsCount(pair[1]);
            if (typeof count !== 'number' || count <= 1) return;
            var bar = p.FindChildInLayoutFile('PopUpInspectAsyncBar');
            var accept = p.FindChildInLayoutFile('AsyncItemWorkAcceptConfirm');
            if (!bar || bar.BHasClass('hidden') || !accept || !accept.visible || !accept.enabled) return;
            accept.enabled = false;
            CapabilityDecodable.UpdateScrollResultTile(0, 'crate_unlock', id);
            CapabilityDecodable.ShowUnlockAnimation();
            var remaining = 60;
            function watch() {
                if (scroll.BHasClass('hidden')) {
                    if (--remaining > 0) $.Schedule(0.05, watch);
                    else CapabilityDecodable.ClosePopUp();
                    return;
                }
                $.Msg('[inventory smoke] UI preview only, no unlock request: ' + id);
                $.Schedule(4.5, CapabilityDecodable.ClosePopUp);
            }
            watch();
        })('%s');)JS", args[ 2 ] );
		UIEngine()->RunScript( pPopup, previewScript.Get(), "csgo_inventory_loot_preview", 0, 0, false, false );
		return;
	}
	// Observation starts only when this diagnostic is explicitly invoked. Keep
	// handlers on the menu context so later status calls do not register duplicates.
	static const char *s_pszInventorySmoke = R"JS((function (operation, ids) {
    var panel = $.GetContextPanel(), state = panel._inventorySmoke;
    if (!state) {
        state = panel._inventorySmoke = { rewards: 0, events: {}, lastReward: '' };
        function observe(name, onEvent) {
            state.events[name] = 0;
            $.RegisterForUnhandledEvent(name, function () {
                ++state.events[name];
                var values = Array.prototype.slice.call(arguments);
                onEvent(values);
                $.Msg('[inventory smoke] EVENT ' + name + ' ' + JSON.stringify(values));
            });
        }
        if (operation !== 'key-open-ui-quiet') {
            observe('PanoramaComponent_Inventory_ItemCustomizationNotification', function (a) {
                ++state.rewards; state.lastReward = String(a[2] || '');
            });
            // CrateOpened/CrateOpenError handlers select backend delivery branches;
            // observing them here would suppress the normal popup fallback.
            observe('ShowAcknowledgePopup', function (a) {
                if (a[1]) { ++state.rewards; state.lastReward = String(a[1]); }
            });
            observe('PanoramaComponent_MyPersona_InventoryUpdated', function () {});
            observe('InventoryItemPreview', function (a) { state.lastPreview = String(a[0] || ''); });
            $.Msg('[inventory smoke] observers installed');
        }
    }
    function status() {
        var root = panel;
        while (root.GetParent()) root = root.GetParent();
        var carousel = root.FindChildTraverse('AcknowledgeItemsCarousel');
        var loot = root.FindChildTraverse('DecodableLootlist');
        var acknowledgeItems = [];
        if (carousel) carousel.Children().forEach(function (slot) {
            slot.Children().forEach(function (item) { if (/^[0-9]+$/.test(item.id)) acknowledgeItems.push(item.id); });
        });
        $.Msg('[inventory smoke] STATUS ' + JSON.stringify({
            rewardEvents: state.rewards, events: state.events, lastReward: state.lastReward,
            popupCount: root.FindChildrenWithClassTraverse('PopupPanel').length,
            cratePopup: !!root.FindChildTraverse('DecodableItemsScroll'),
            unusualLootTiles: loot ? loot.Children().filter(function (p) { return p.GetAttributeString('itemid', '') === '0'; }).length : 0,
            unusualScrollTiles: ['ScrollList', 'ScrollListMagnified'].map(function (id) {
                var list = root.FindChildTraverse(id);
                return list ? list.FindChildrenWithClassTraverse('popup-decodable-wash-color-unusual').length : 0;
            }),
            acknowledgePopup: !!root.FindChildTraverse('AcknowledgeItemsCarousel'),
            acknowledgeItems: acknowledgeItems,
            lastPreview: state.lastPreview || '',
            popups: root.FindChildrenWithClassTraverse('PopupPanel').map(function (p) {
                return { id: p.id, visible: p.visible, enabled: p.enabled,
                    hidden: p.BHasClass('Hidden'), item: p.GetAttributeString('itemid', ''),
                    pair: p.GetAttributeString('key-and-case', ''),
                    inspect: !!p.FindChildTraverse('InspectItemDesc'),
                    acknowledge: !!p.FindChildTraverse('AcknowledgeItemsCarousel') };
            }),
            inventoryViewCount: InventoryAPI.GetInventoryCount(),
            unacknowledgedCount: InventoryAPI.GetUnacknowledgeItemsCount(),
            craftIngredientCount: InventoryAPI.GetCraftIngredientCount()
        }));
    }
    try {
        if (operation === 'categories-ui') {
            $.DispatchEvent('OpenInventory');
            $.Schedule(0.5, function () {
                try {
                    var root = panel;
                    while (root.GetParent()) root = root.GetParent();
                    InventoryAPI.GetCategories().split(',').filter(Boolean).forEach(function (group) {
                        var category = root.FindChildTraverse(group);
                        var list = category && category.FindChildTraverse(group + '-List');
                        if (!list) throw new Error('missing original inventory lister: ' + group);
                        var leaves = InventoryAPI.GetSubCategories(group).split(',').filter(Boolean);
                        leaves.forEach(function (leaf) {
                            var meta = JSON.parse(InventoryAPI.GetInventoryStructureJSON(group, leaf, ''));
                            var button = category.FindChildTraverse(leaf + 'Btn');
                            var labels = button ? button.Children().filter(function (p) { return typeof p.text === 'string'; }).map(function (p) { return p.text; }) : [];
                            $.DispatchEvent('SetInventoryFilter', list, group, leaf, 'any', 'inv_sort_age', '', '');
                            $.Msg('[inventory categories] UI ' + JSON.stringify({ group: group, leaf: leaf, metadata: meta, labels: labels, count: list.count }));
                        });
                        $.DispatchEvent('SetInventoryFilter', list, group, 'any', 'any', 'inv_sort_age', '', '');
                    });
                    $.Msg('[inventory categories] COMPLETE');
                } catch (e) { $.Msg('[inventory categories] FAIL ' + e); }
            });
        } else if (operation === 'loot') {
            var count = InventoryAPI.GetLootListItemsCount(ids[0]), entries = [];
            for (var i = 0; i < count; ++i) entries.push(InventoryAPI.GetLootListItemIdByIndex(ids[0], i));
            $.Msg('[inventory smoke] LOOT ' + JSON.stringify({
                id: ids[0], count: count, entries: entries,
                unusualImage: InventoryAPI.GetLootListUnusualItemImage(ids[0]),
                unusualName: InventoryAPI.GetLootListUnusualItemName(ids[0]),
                before: InventoryAPI.GetLootListItemIdByIndex(ids[0], -1),
                after: InventoryAPI.GetLootListItemIdByIndex(ids[0], count)
            }));
        } else if (operation === 'wear') {
            ids.forEach(function (id) {
                var certificate = InventoryAPI.GetItemCertificateInfo(id);
                $.Msg('[inventory smoke] WEAR ' + JSON.stringify({
                    id: id, type: typeof certificate, certificate: certificate,
                    wear: InventoryAPI.GetItemAttributeValue(id, 'set item texture wear'),
                    seed: InventoryAPI.GetItemAttributeValue(id, 'set item texture seed'),
                    category: InventoryAPI.GetWear(id)
                }));
            });
        } else if (operation === 'key-menu' || operation === 'key-open-ui' || operation === 'key-open-ui-quiet') {
            var root = panel;
            while (root.GetParent()) root = root.GetParent();
            function waitFor(description, find, next) {
                var remaining = 100;
                function poll() {
                    try {
                        var found = find();
                        if (found) { next(found); return; }
                        if (--remaining <= 0) throw new Error(description + ' unavailable');
                        $.Schedule(0.1, poll);
                    } catch (e) { $.Msg('[inventory smoke] FAIL key-menu: ' + e); }
                }
                poll();
            }
            function tileFor(parent, id) {
                var tiles = parent.FindChildrenWithClassTraverse('item-tile');
                for (var i = 0; i < tiles.length; ++i)
                    if (tiles[i].GetAttributeString('itemid', '') === id) return tiles[i];
                return null;
            }
            function tileButton(tile) {
                var children = tile.Children();
                for (var i = 0; i < children.length; ++i)
                    if (children[i].BHasClass('full-width') && children[i].BHasClass('full-height')) return children[i];
                // The installed 2019 layout handles clicks on the tile itself;
                // another original layout revision has a full-size child Button.
                return tile;
            }
            $.Msg('[inventory smoke] CLASSIFY key=' + InventoryAPI.IsTool(ids[0]) + ' crate=' + InventoryAPI.IsTool(ids[1]));
            if (!InventoryAPI.IsTool(ids[0]) || InventoryAPI.IsTool(ids[1]))
                throw new Error('key/crate tool classification');
            if (operation === 'key-open-ui-quiet') UiToolkitAPI.CloseAllVisiblePopups();
            $.DispatchEvent('OpenInventory');
            waitFor('key tile', function () { return tileFor(root, ids[0]); }, function (tile) {
                $.DispatchEvent('ContextMenu', tileButton(tile), 'mouse');
                waitFor('original open_package menu entry', function () {
                    var menus = root.FindChildrenWithClassTraverse('ContextMenuItem');
                    var token = '#inv_context_open_package', text = $.Localize(token);
                    for (var i = 0; i < menus.length; ++i) {
                        if (menus[i].GetAttributeString('itemid', '') !== ids[0]) continue;
                        var buttons = menus[i].Children();
                        for (var j = 0; j < buttons.length; ++j) {
                            var labels = buttons[j].Children();
                            if (labels.length && (labels[0].text === text || labels[0].text === token)) return buttons[j];
                        }
                    }
                    return null;
                }, function (entry) {
                    $.Msg('[inventory smoke] CALL original key context menu ' + entry.id);
                    $.DispatchEvent('Activated', entry, 'mouse');
                    waitFor('compatible crate tile', function () {
                        var list = root.FindChildTraverse('ItemListForCapability');
                        return list && tileFor(list, ids[1]);
                    }, function (crate) {
                        var list = root.FindChildTraverse('ItemListForCapability');
                        var candidates = list.FindChildrenWithClassTraverse('item-tile').map(function (p) {
                            return p.GetAttributeString('itemid', '');
                        });
                        $.Msg('[inventory smoke] KEY CANDIDATES ' + JSON.stringify(candidates));
                        $.DispatchEvent('Activated', tileButton(crate), 'mouse');
                        waitFor('original decodable popup', function () {
                            var scroll = root.FindChildTraverse('DecodableItemsScroll');
                            if (!scroll) return null;
                            var popup = scroll;
                            while (popup && !popup.GetAttributeString('key-and-case', '')) popup = popup.GetParent();
                            return popup;
                        }, function (popup) {
                            var pair = popup.GetAttributeString('key-and-case', '');
                            if (pair !== ids[0] + ',' + ids[1]) throw new Error('reversed key-and-case=' + pair);
                            $.Msg('[inventory smoke] PASS original key selection key-and-case=' + pair);
                            if (operation === 'key-menu') return;
                            waitFor('original unlock button', function () {
                                var bar = popup.FindChildTraverse('PopUpInspectAsyncBar');
                                var accept = popup.FindChildTraverse('AsyncItemWorkAcceptConfirm');
                                return bar && !bar.BHasClass('hidden') && accept && accept.visible && accept.enabled ? accept : null;
                            }, function (accept) {
                                $.Msg('[inventory smoke] CALL original unlock after key selection ' + pair);
                                $.DispatchEvent('Activated', accept, 'mouse');
                            });
                        });
                    });
                });
            });
        } else if (operation === 'open-ui') {
            var key = ids[1] && !/^0+$/.test(ids[1]) ? ids[1] : '';
            var popup = UiToolkitAPI.ShowCustomLayoutPopupParameters(
                'popup-inspect-' + ids[0],
                'file://{resources}/layout/popups/popup_capability_decodable.xml',
                'key-and-case=' + key + ',' + ids[0] + '&asyncworktype=decodeable');
            // Activate the original button: its handler submits UseTool and
            // starts the animation before the original reward listener runs.
            $.Schedule(0.25, function () {
                try {
                    if (!popup || !popup.IsValid()) throw new Error('decodable popup unavailable');
                    var bar = popup.FindChildTraverse('PopUpInspectAsyncBar');
                    var accept = popup.FindChildTraverse('AsyncItemWorkAcceptConfirm');
                    if (!bar || bar.BHasClass('hidden') || !accept || !accept.visible || !accept.enabled)
                        throw new Error('original unlock button unavailable');
                    $.Msg('[inventory smoke] CALL original unlock button key=' + key + ' crate=' + ids[0]);
                    $.DispatchEvent('Activated', accept, 'mouse');
                    status();
                } catch (e) { $.Msg('[inventory smoke] FAIL open-ui: ' + e); }
            });
        } else if (operation === 'preview-ui') {
            $.DispatchEvent('InventoryItemPreview', ids[0]);
        } else if (operation === 'close-ui') {
            UiToolkitAPI.CloseAllVisiblePopups();
        } else if (operation === 'new-items-ui') {
            // Enter the original inventory page; its normal scan decides
            // whether there are new items to display. Do not force a popup.
            $.DispatchEvent('OpenInventory');
        } else if (operation === 'continue-ui') {
            var root = panel;
            while (root.GetParent()) root = root.GetParent();
            var accept = root.FindChildTraverse('AcknowledgeItemBtn');
            if (!accept || !accept.visible || !accept.enabled) throw new Error('new-item Continue button unavailable');
            $.DispatchEvent('Activated', accept, 'mouse');
        } else if (operation === 'open') {
            $.Msg('[inventory smoke] CALL UseTool key=' + (ids[1] || '0') + ' crate=' + ids[0]);
            InventoryAPI.UseTool(ids[1] || '0', ids[0]);
        } else if (operation === 'craft') {
            InventoryAPI.SetCraftTarget(-3);
            InventoryAPI.ClearCraftIngredients();
            try {
                ids.forEach(function (id) {
                    if (!InventoryAPI.AddCraftIngredient(id)) throw new Error('ingredient rejected: ' + id);
                });
                if (!InventoryAPI.IsCraftReady()) throw new Error('craft ingredients are not ready');
                $.Msg('[inventory smoke] CALL CraftIngredients ' + JSON.stringify(ids));
                InventoryAPI.CraftIngredients();
            } finally {
                InventoryAPI.ClearCraftIngredients();
            }
        } else if (operation === 'ack') {
            $.Msg('[inventory smoke] CALL AcknowledgeNewItembyItemID ' + ids[0]);
            InventoryAPI.AcknowledgeNewItembyItemID(ids[0]);
        }
        status();
    } catch (e) {
        $.Msg('[inventory smoke] FAIL ' + operation + ': ' + e);
    }
}))JS";
	CFmtStrN< 24576 > script( "%s('%s',[%s]);", s_pszInventorySmoke, pszOperation, ids.String() );
	UIEngine()->RunScript( pMenu->UIPanel(), script.Get(), "csgo_inventory_smoke", 0, 0, false, false );
}

// Exercises the same settings update and start bindings used by mainmenu_play.js.
// Without 'launch', the previous selection is restored after the checks.
CON_COMMAND( csgo_lobby_smoke, "Check lobby selection: <official|listen> <mode> <mapgroups> [launch], or status." )
{
	CCSGO_MainMenu *pMenu = CCSGO_MainMenu::GetInstance();
	CUiComponent_Lobby *pLobby = CUiComponent_Lobby::GetInstance();
	if ( pMenu && pLobby && args.ArgC() == 2 && !V_strcmp( args[ 1 ], "status" ) )
	{
		UIEngine()->RunScript( pMenu->UIPanel(),
			"$.Msg('[lobby smoke] CURRENT '+JSON.stringify(LobbyAPI.GetSessionSettings()));",
			"csgo_lobby_smoke_status", 0, 0, false, false );
		return;
	}
	if ( !pMenu || !pLobby || args.ArgC() < 4 ||
		( V_strcmp( args[ 1 ], "official" ) && V_strcmp( args[ 1 ], "listen" ) ) )
	{
		Warning( "[lobby smoke] unavailable or invalid arguments: menu=%p lobby=%p argc=%d command=%s\n",
			pMenu, pLobby, args.ArgC(), args.GetCommandString() );
		Warning( "[lobby smoke] usage: csgo_lobby_smoke <official|listen> <mode> <mapgroups> [launch]\n" );
		return;
	}
	// Keep command arguments literal when embedding them in the diagnostic script.
	for ( int i = 2; i <= 3; ++i )
	{
		if ( !*args[ i ] || V_strlen( args[ i ] ) > 1024 )
			return;
		for ( const char *p = args[ i ]; *p; ++p )
		{
			if ( !V_isalnum( *p ) && *p != '_' && *p != '-' && *p != ',' && *p != '@' && *p != '/' )
				return;
		}
	}
	const bool bLaunch = args.ArgC() > 4 && !V_strcmp( args[ 4 ], "launch" );
	pMenu->UIPanel()->SetAttribute( "lobby_smoke_ok", 0 );
	CFmtStrN< 4096 > script(
		"(function(){ var p=$.GetContextPanel(); p._lobbySmokePrevious=LobbyAPI.GetSessionSettings();"
		"var mode='%s', groups='%s', server='%s'; var type=GameTypesAPI.GetGameModeType(mode);"
		"if(!type) throw new Error('unknown game mode');"
		"var game={type:type,mode:mode,mapgroupname:groups};"
		"if(groups.indexOf('random_')===0){var choices=Object.keys(GameTypesAPI.GetConfig().gameTypes[type].gameModes[mode].mapgroupsSP); game.map=choices[1].substring(3);}"
		"LobbyAPI.UpdateSessionSettings({update:{Options:{action:'custommatch',server:server},Game:game}});"
		"function verify(){var s=LobbyAPI.GetSessionSettings();"
		"if(s.options.server!==server||s.game.type!==type||s.game.mode!==mode||s.game.mapgroupname!==groups)"
		"throw new Error('selection changed: '+JSON.stringify(s));}"
		"verify(); LobbyAPI.CloseSession(); LobbyAPI.CreateSession(); verify();"
		"p.SetAttributeInt('lobby_smoke_ok',1);"
		"$.Msg('[lobby smoke] PASS selection and session recreation '+server+' '+mode+' '+groups); })()",
		args[ 2 ], args[ 3 ], args[ 1 ] );
	UIEngine()->RunScript( pMenu->UIPanel(), script.Get(), "csgo_lobby_smoke", 0, 0, false, false );

	bool bValid = pMenu->UIPanel()->GetAttribute( "lobby_smoke_ok", 0 ) == 1, bVaried = false;
	int nCandidates = 0;
	CUtlString firstMap;
	for ( int i = 0; bValid && i < 64; ++i )
	{
		KeyValues *pLaunch = pLobby->BuildOfflineLaunchSettings( &nCandidates );
		if ( !pLaunch )
		{
			bValid = false;
			break;
		}
		const char *pszMap = pLaunch->GetString( "game/map" );
		const char *pszGroup = pLaunch->GetString( "game/mapgroupname" );
		const bool bMapInSelection = !V_strnicmp( pszGroup, "random_", 7 ) ?
			g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", pszMap ), "GAME" ) :
			( g_pGameTypes && g_pGameTypes->IsValidMapInMapGroup( pszGroup, pszMap ) );
		bValid = bValid && *pszMap && !V_strcmp( pLaunch->GetString( "system/network" ), "offline" ) &&
			!V_strcmp( pLaunch->GetString( "options/server" ), "listen" ) &&
			bMapInSelection;
		if ( !V_strcmp( args[ 2 ], "skirmish" ) && !V_strcmp( args[ 3 ], "mg_skirmish_flyingscoutsman" ) )
			bValid = bValid && pLaunch->GetInt( "game/skirmishmode" ) == 3 &&
				!V_strcmp( pLaunch->GetString( "game/type" ), "classic" ) &&
				!V_strcmp( pLaunch->GetString( "game/mode" ), "casual" );
		if ( i == 0 )
		{
			firstMap = pszMap;
			Msg( "[lobby smoke] resolved type=%s mode=%s group=%s map=%s candidates=%d skirmish=%d\n",
				pLaunch->GetString( "game/type" ), pLaunch->GetString( "game/mode" ), pszGroup, pszMap,
				nCandidates, pLaunch->GetInt( "game/skirmishmode" ) );
		}
		else if ( V_strcmp( firstMap.String(), pszMap ) )
			bVaried = true;
		pLaunch->deleteThis();
	}
	Msg( "[lobby smoke] %s offline resolution candidates=%d varied=%d\n", bValid ? "PASS" : "FAIL", nCandidates, bVaried );
	if ( bLaunch && bValid )
	{
		const bool bStarted = pLobby->StartMatchmaking( "", "", "", "" );
		Msg( "[lobby smoke] %s local start\n", bStarted ? "PASS" : "FAIL" );
	}
	else
	{
		UIEngine()->RunScript( pMenu->UIPanel(),
			"(function(){var p=$.GetContextPanel(); if(p._lobbySmokePrevious) {"
			"LobbyAPI.UpdateSessionSettings({update:p._lobbySmokePrevious}); delete p._lobbySmokePrevious;}})()",
			"csgo_lobby_smoke_restore", 0, 0, false, false );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CCSGO_MainMenu::CCSGO_MainMenu(CPanel2D *pParent, const char *pchID)
:
	CUI_Root( pParent, pchID ),
	m_hDenyInputToGame( 0 )
{
	Assert(s_pMainMenu == NULL);
	s_pMainMenu = this;

	RequireLoadLayout( "file://{resources}/layout/mainmenu.xml" );

	// [CSGO2019] The offline build has no GC: nothing pushes "inventory arrived" like the official SO
	// cache does after logon. Fire it here - mainmenu.js has just run with IsInventoryValid()==false
	// (so its IIFE finished, sidebar init included) and every include of the layout, notably
	// common/characteranims.js, has been evaluated. The JS InventoryUpdated handler then re-runs
	// MainMenu.InitVanity() with all globals in place.
	NotifyMyPersonaInventoryUpdatedToUI();

	// Tell the root about these controls
	SetPopupManager( panorama::panel_cast<CCSGO_PopupManager *>( RequireChildInLayoutFile( "PopupManager" ), true ) );
	SetTooltipManager( panorama::panel_cast<CCSGO_UI_TooltipManager *>( RequireChildInLayoutFile( "TooltipManager" ), true ) );
	SetContextMenuManager( panorama::panel_cast<CUI_ContextMenuManager *>( RequireChildInLayoutFile( "ContextMenuManager" ), true ) );

	/*
	CPanel2D* pBrowser = RequireChildInLayoutFile("CSGOBlogPanel");
	if ( pBrowser )
	{
		pBrowser->SetAcceptsInput(true);
		pBrowser->SetAcceptsFocus(true);
	}
	*/

	m_bIsInGame = false;

	m_pSteamNotificationsPlaceholderPanel = RequireChildInLayoutFile( "SteamNotificationsPlaceholder" );
	m_pMainMenuMovieParent = RequireChildInLayoutFile( "MainMenuMovieParent" );
	m_pMainMenuMovie = nullptr;
	m_pVanityPanelParent = RequireChildInLayoutFile( "MainMenuVanityParent" );
	m_pVanityPanel = nullptr;
	m_pInputPanel = RequireChildInLayoutFile( "MainMenuInput" );

	m_pInputPanel->SetAcceptsInput( true );
	m_pInputPanel->SetAcceptsFocus( true );
	m_pInputPanel->SetInputNamespace( "CSGO_mainmenu" );

	// set up events
	RegisterEventHandler(CSGOQuit(), this, &CCSGO_MainMenu::EventQuitClicked);
	RegisterEventHandler(CSGOQuitConfirmed(), this, &CCSGO_MainMenu::EventOnQuitConfirmed);

	RegisterEventHandler( SetPopupBackgroundBlur(), this, &CCSGO_MainMenu::EventSetPopupBackgroundBlur );

	RegisterEventHandler( CSGOMainMenuResumeGame(), this, &CCSGO_MainMenu::EventResumeGame );
	RegisterEventHandler( CSGOMainMenuDisconnect(), this, &CCSGO_MainMenu::EventDisconnect );
	RegisterEventHandler( CSGOMainMenuDisconnectConfirmed(), this, &CCSGO_MainMenu::EventDisconnectConfirmed );
	RegisterEventHandler( CSGOMainMenuSwitchTeams(), this, &CCSGO_MainMenu::EventSwitchTeams );

	GameUI().RegisterGameUIStateListener( this );
	OnCSGOGameUIStateChange( CSGO_GAME_UI_STATE_INVALID, GameUI().GetGameUIState() );

	// FIXME: This allows deferred commands such as item preview or match download to start, but we may not have those panels loaded and listening for events yet. 
	extern float g_flReadyToCheckForPCBootInvite;
	g_flReadyToCheckForPCBootInvite = Plat_FloatTime();

	m_bInitialDisplay = true;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CCSGO_MainMenu::~CCSGO_MainMenu()
{
	if ( m_hDenyInputToGame )
	{
		gameuifuncs->PanoramaReleaseDenyAllInputToGame( m_hDenyInputToGame );
		m_hDenyInputToGame = 0;
	}

	GameUI().UnregisterGameUIStateListener( this );

	Assert(s_pMainMenu == this);
	s_pMainMenu = NULL;
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::Update(void)
{
	IUIWindow *pWindow = GetParentWindow();
	if ( pWindow && pWindow->BIsVisible() )
	{
		DispatchEvent(CSGOMainMenuUpdate(), NULL);

		if ( m_bInitialDisplay )
		{
			RemoveClass( "InitialDisplay" );
			m_bInitialDisplay = false;
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::OnCSGOGameUIStateChange( CSGOGameUIState_t nOldState, CSGOGameUIState_t nNewState )
{
	bool bWasVisible = GetParentWindow()->BIsVisible();
	DevMsg( "CCSGO_MainMenu - bWasVisible=%s\n", ( bWasVisible ? "true" : "false" ) );
	bool bVisible = false;

	// Hide main menu panel if previous state was CSGO_GAME_UI_STATE_MAINMENU or CSGO_GAME_UI_STATE_PAUSEMENU

	if ( nOldState == CSGO_GAME_UI_STATE_MAINMENU )
	{
		bVisible = false;
		DispatchEvent( CSGOHideMainMenu(), NULL );

		UnloadVanityPanel();
		UnloadBackgroundMovie();
	}
	else if ( nOldState == CSGO_GAME_UI_STATE_PAUSEMENU )
	{
		bVisible = false;
		DispatchEvent( CSGOHidePauseMenu(), NULL );
	}

	// Show main menu panel is the new state is CSGO_GAME_UI_STATE_MAINMENU or CSGO_GAME_UI_STATE_PAUSEMENU

	if ( nNewState == CSGO_GAME_UI_STATE_MAINMENU )
	{
		bVisible = true;
		LoadBackgroundMovie();
		LoadVanityPanel();

		// first time we show main menu we want to make sure to update user keybindings (like scaleform did)
		UTIL_UpdateKeyBindings();

		DispatchEvent( CSGOShowMainMenu(), NULL );
	}
	else if ( nNewState == CSGO_GAME_UI_STATE_PAUSEMENU )
	{
		bVisible = true;
		DispatchEvent( CSGOShowPauseMenu(), NULL );
	}

	if ( bVisible != bWasVisible )
	{
		if ( bVisible )
		{
			AssertMsgAlways( !m_hDenyInputToGame, "MainMenu - Make sure to call PanoramaReleaseDenyAllInputToGame before calling PanoramaAddDenyAllInputToGame again\n" );
			m_hDenyInputToGame = gameuifuncs->PanoramaAddDenyAllInputToGame( this->UIPanel(), "MainMenu" );
			m_pInputPanel->SetFocus();
		}
		else
		{
			// HACK - Calling SetInputFocusContext( NULL ) to clear hover data.
			// Artificially reseting mouse position to (0, 0) in order to avoid using 
			// last mouse position when the main menu top level window becomes 
			// visible again 
			// (JIRA CSGO-1325 tooltips persisting across pause menu dismissal)
			GetParentWindow()->UIWindowInput()->SetInputFocusContext( NULL );
			GetParentWindow()->UIWindowInput()->OnMouseMove( 0.0f, 0.0f );
			
			GetParentWindow()->UIWindowInput()->SetInputFocus( NULL, false, false );
			if ( m_hDenyInputToGame )
			{
				gameuifuncs->PanoramaReleaseDenyAllInputToGame( m_hDenyInputToGame );
				m_hDenyInputToGame = 0;
			}
		}

		GetParentWindow()->SetVisible( bVisible );
	}
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOQuitConfirmed" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventOnQuitConfirmed(void)
{
	// do not explicitly abandon the lobby ( if we were connected to one ), the user may be restarting the client.

#ifdef CSGO_PORT
	g_pHostStateMgr->RequestHS_Quit();
#else
	engine->ClientCmd_Unrestricted("quit");
#endif

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOQuit" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventQuitClicked(void)
{
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "SetPopupBackgroundBlur" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventSetPopupBackgroundBlur( bool bEnable )
{
	SetHasClass( "PopupBackgroundBlur", bEnable );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOMainMenuResumeGame" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventResumeGame()
{
	GameUI().HideGameUI();
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOMainMenuDisconnect" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventDisconnect()
{
	// Open Disconnection confirmation dialog box

	CUI_PopupManager *pPopupManager = GetPopupManager();
	bool bGameIsOver = ( !CSGameRules() || ( CSGameRules()->GetGamePhase() == GAMEPHASE_MATCH_ENDED ) );
	if ( pPopupManager && !bGameIsOver )
	{
		char const *szTitle = "#SFUI_PauseMenu_ExitGameConfirmation_Title";
		char const *szMessageDefault = "#SFUI_PauseMenu_ExitGameConfirmation_Message";
		char const *szMessage = szMessageDefault;
		if ( engine->IsHLTV() || engine->IsPlayingDemo() )
		{
			szTitle = "#SFUI_PauseMenu_ExitGameConfirmation_TitleWatch";
			szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageWatch";

			if ( engine->GetDemoPlaybackParameters() && engine->GetDemoPlaybackParameters()->m_bAnonymousPlayerIdentity )
			{
				szTitle = "#SFUI_PauseMenu_ExitGameConfirmation_TitleOverwatch";
				szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageOverwatch";
			}
		}
		else if ( CSGameRules() && CSGameRules()->IsQueuedMatchmaking() )
		{
			szTitle = "#SFUI_PauseMenu_ExitGameConfirmation_TitleQueuedMatchmaking";
			szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageQueuedMatchmaking";

			if ( CSGameRules()->IsPlayingCooperativeGametype() )
			{
				szTitle = "#SFUI_PauseMenu_ExitGameConfirmation_TitleQueuedGuardian";
				szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageQueuedGuardian";
			}
		}

		if ( ( szMessage == szMessageDefault ) && CSGameRules() && CSGameRules()->IsQuestEligible()
			&& ( CSGameRules()->GetGamePhase() != GAMEPHASE_MATCH_ENDED )
			&& !CSGameRules()->IsWarmupPeriod() )
		{
			// See if we have a mission progress?
			bool bMissionProgress = false;
			for ( uint32 i = ClientModeCSNormal::sm_mapQuestProgressUncommitted.FirstInorder();
				i != ClientModeCSNormal::sm_mapQuestProgressUncommitted.InvalidIndex();
				i = ClientModeCSNormal::sm_mapQuestProgressUncommitted.NextInorder( i ) )
			{
				if ( ClientModeCSNormal::sm_mapQuestProgressUncommitted.Element( i ).m_numNormalPoints > 0 )
				{
					bMissionProgress = true;
					break;
				}
			}

			if ( bMissionProgress )
			{
				szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageMission";
			}
			else
			{
				// Check if local user has non-zero score?
				C_CSPlayer *pLocalPlayer = C_CSPlayer::GetLocalCSPlayer();
				C_CS_PlayerResource *cs_PR = static_cast<C_CS_PlayerResource *>( g_PR );
				if ( pLocalPlayer && cs_PR )
				{
					if ( cs_PR->GetScore( pLocalPlayer->entindex() ) > 0 )
					{
						szMessage = "#SFUI_PauseMenu_ExitGameConfirmation_MessageXP";
					}
				}
			}
		}

		CUI_Popup_Generic *pPopup = new CUI_Popup_Generic( pPopupManager, nullptr, this );
		pPopup->SetDisplayYesNo( szTitle, szMessage, "CSGOMainMenuDisconnectConfirmed()", nullptr );
		pPopupManager->ShowPopup( pPopup );

		// Keep track of the open popup so that we can close it if we are getting
		// the "cs_game_disconnected" game event
		m_pDisconnectPopup = pPopup;
	}
	else
	{
		EventDisconnectConfirmed();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOMainMenuDisconnectConfirmed" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventDisconnectConfirmed()
{
	m_pDisconnectPopup = nullptr;

// 	extern ConVar gotv_theater_container;	// Disconnecting from a game stops GOTV theater
// 	gotv_theater_container.SetValue( "" );

	engine->ClientCmd_Unrestricted( "disconnect" );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: "CSGOMainMenuSwitchTeams" event handler
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::EventSwitchTeams()
{
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();
	if ( pPlayer && pPlayer->CanShowTeamMenu() )
	{

		// delay team select until after we close pause menu so that the DenyInputToGame calls don't overlap
		panorama::DispatchEventAsync( 0.1f, CSGOShowTeamSelectMenu(), ( const panorama::IUIPanelClient* )nullptr, true );

		GameUI().HideGameUI();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::FireGameEvent(IGameEvent *event)
{
	BaseClass::FireGameEvent( event );

	if ( !V_stricmp( event->GetName(), "cs_game_disconnected" ) )
	{
		CUI_Popup *pDisconnectPopup = panorama::panel_cast<CUI_Popup*>( m_pDisconnectPopup.Get() );
		CUI_PopupManager *pPopupManager = GetPopupManager();
		if ( pDisconnectPopup && pPopupManager )
		{
			pPopupManager->CloseIfVisible( pDisconnectPopup, true );
			m_pDisconnectPopup = nullptr;
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Expose JS members
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::SetupJavascriptObjectTemplate()
{
	BaseClass::SetupJavascriptObjectTemplate();

	RegisterJSMethod( "IsMultiplayer", PANORAMA_DELEGATE( &CCSGO_MainMenu::IsMultiplayer ) );
	RegisterJSMethod( "IsTraining", PANORAMA_DELEGATE( &CCSGO_MainMenu::IsTraining ) );
	RegisterJSMethod( "IsGotvSpectating", PANORAMA_DELEGATE( &CCSGO_MainMenu::IsGotvSpectating ) );
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::IsMultiplayer()
{
	bool bMultiplayer = engine->IsInGame() && !engine->IsHLTV();
	if ( bMultiplayer &&
		engine->IsClientLocalToActiveServer() && ( !g_pMatchFramework ||
			!g_pMatchFramework->GetMatchSession() ||
			V_stricmp( g_pMatchFramework->GetMatchSession()->GetSessionSettings()->GetString( "system/network" ), "LIVE" ) )
		)
	{
		bMultiplayer = false;
	}

	return bMultiplayer;
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::IsTraining()
{
	bool bTraining = CSGameRules() && CSGameRules()->IsPlayingTraining();

	return bTraining;
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CCSGO_MainMenu::IsGotvSpectating()
{
	bool bQ = ( engine->IsHLTV() || engine->IsPlayingDemo() );

	return bQ;
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::LoadBackgroundMovie()
{
	m_pMainMenuMovieParent->RequireLoadLayoutSnippet( "MainMenuMovieSnippet" );
	m_pMainMenuMovie = panorama::panel_cast<CMoviePlayer *>(m_pMainMenuMovieParent->FindChildInLayoutFile( "MainMenuMovie" ));
	if ( m_pMainMenuMovie )
	{
		m_pMainMenuMovie->Play();
	}
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::UnloadBackgroundMovie()
{
	if ( m_pMainMenuMovie )
	{
		m_pMainMenuMovie->Stop();

		// RemoveAndDeleteChildren below used to be DeleteAsync, but that breaks if state toggles from 
		// game->main, main->game, game->main all in the same frame (which can happen if client becomes
		// unresponsive on team select)
		m_pMainMenuMovieParent->RemoveAndDeleteChildren();	
		m_pMainMenuMovie = nullptr;
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::LoadVanityPanel()
{
	m_pVanityPanelParent->RequireLoadLayoutSnippet( "MainMenuVanitySnippet" );
	m_pVanityPanel = m_pVanityPanelParent->FindChildInLayoutFile( "JsMainmenu_Vanity" );
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSGO_MainMenu::UnloadVanityPanel()
{
	if ( m_pVanityPanel )
	{
		// RemoveAndDeleteChildren below used to be DeleteAsync, see comment in UnloadBackgroundMovie
		m_pVanityPanelParent->RemoveAndDeleteChildren();
		m_pVanityPanel = nullptr;

	}
}

