//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: 
//=============================================================================//

#include "cbase.h"
#include "csgo_mainmenu.h"

#include "csgo_popup_manager.h"
#include "panorama/ui_context_menu_manager.h"
#include "csgo_ui_tooltip_manager.h"
#include "panorama/controls/movieplayer.h"
#include "panorama/popups/ui_popup_generic.h"
#include "csgo_teamselectmenu.h"

#include "IGameUIFuncs.h"
#include "cs_gamerules.h"
#include "clientmode_csnormal.h"
#include "c_cs_playerresource.h"
#include "player_avatar_identity.h"

#include "uicomponents/uicomponent_settings.h"
#include "uicomponents/uicomponent_inventory.h"
#include "uicomponents/uicomponent_lobby.h"
#include "econ_item_view.h"
#include "gametypes/igametypes.h"
#include "sharedInterface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

REGISTER_PANEL2D_FACTORY( CCSGO_MainMenu, CSGOMainMenu )

//
// Panorama event declarations
//

DECLARE_PANORAMA_EVENT0( CSGOShowMainMenu );
DECLARE_PANORAMA_EVENT0( CSGOMainInitBackgroundMovie );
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
// Official Legacy client.dll RVA 4EA450: zero arguments.
DEFINE_PANORAMA_EVENT( CSGOMainInitBackgroundMovie );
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
void SetMyPersonaInventoryUILayoutReady( bool bReady );
void DispatchPendingMyPersonaInventoryUpdate();

//-----------------------------------------------------------------------------
// Static data members
//-----------------------------------------------------------------------------
/*static*/ CCSGO_MainMenu *CCSGO_MainMenu::s_pMainMenu = NULL;

CON_COMMAND( csgo2019_avatar_ui_status, "Check connected human avatar identities through the actual Panorama bindings." )
{
	CCSGO_MainMenu *pMenu = CCSGO_MainMenu::GetInstance();
	if ( !pMenu || !engine || !engine->IsConnected() )
	{
		Warning( "[avatar ui] Join a game before checking player avatars.\n" );
		return;
	}
	CUtlString expected;
	int nHumans = 0;
	for ( int i = 1; i <= MAX_PLAYERS; ++i )
	{
		player_info_t info;
		const uint64 xuid = PlayerAvatar_GetDisplayXuid( i );
		if ( !xuid || !engine->GetPlayerInfo( i, &info ) ) continue;
		expected += CFmtStr( "%d:'%llu',", i, xuid );
		++nHumans;
		Msg( "[avatar ui] player=%d userid=%d steamid=%llu display=%llu name=%s\n",
			i, info.userID, info.xuid, xuid, info.name );
	}
	CFmtStrN<16384> script;
	script.Format( R"JS((function () {
    try {
        var expected = {%s}, data = GameStateAPI.GetPlayerDataJSO(), seen = {}, found = {};
        for (var team in data) for (var index in data[team]) {
            if (expected[index] === undefined) continue;
            var xuid = data[team][index];
            if (String(xuid) !== expected[index]) throw new Error('player identity mismatch: ' + index);
            if (seen[xuid]) throw new Error('duplicate human identity: ' + xuid);
            seen[xuid] = true; found[index] = true;
            $.Msg('[avatar ui] name=' + GameStateAPI.GetPlayerName(xuid) + ' xuid=' + xuid);
        }
        for (var index in expected) if (!found[index]) throw new Error('missing human: ' + index);
        $.Msg('[avatar ui] PASS humans=%d local=' + GameStateAPI.GetLocalPlayerXuid());
    } catch (e) { $.Msg('[avatar ui] FAIL ' + e); }
})())JS", expected.String(), nHumans );
	UIEngine()->RunScript( pMenu->UIPanel(), script.Get(), "csgo2019_avatar_ui_status", 0, 0, false, false );
}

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
	if ( args.ArgC() >= 3 && !V_stricmp( args[1], "loadout" ) )
	{
		const char *slot = args[2];
		if ( V_strcmp( slot, "spray0" ) && V_strcmp( slot, "musickit" ) && V_strcmp( slot, "flair0" )
			&& V_strcmp( slot, "customplayer" ) && V_strcmp( slot, "melee" ) && V_strcmp( slot, "clothing_hands" ) ) return;
		const int team = args.ArgC() > 3 && atoi( args[3] ) == TEAM_TERRORIST ? TEAM_TERRORIST : TEAM_CT;
		CFmtStrN<8192> script;
		script.Format( R"JS((function () {
    var root = $.GetContextPanel(), slot = '%s', team = %d, tries = 0;
    $.DispatchEvent('OpenInventory');
    function select() {
        var tabs = root.FindChildTraverse('LoadoutSlotSelectionRadios');
        if (!tabs) {
            if (++tries < 30) $.Schedule(0.2, select);
            else $.Msg('[loadout page] FAIL missing loadout');
            return;
        }
        var ct = root.FindChildTraverse('LoadoutTeamCt'), t = root.FindChildTraverse('LoadoutTeamT');
        if (ct && t) { ct.checked = team === 3; t.checked = team === 2; }
        $.DispatchEvent('ShowLoadoutForItem', slot === 'spray0' ? 'spray' : slot, slot, team);
        $.Schedule(1.0, function () {
            var list = root.FindChildTraverse('LoadoutItemList');
            var model = root.FindChildTraverse('LoadoutSingleItemModel');
            var label = root.FindChildTraverse('LoadoutSingleItemLabel');
            var slotTeam = slot === 'spray0' || slot === 'musickit' || slot === 'flair0' ? 'noteam' : team === 2 ? 't' : 'ct';
            var selected = tabs.Children().filter(function (tab) { return tab.checked; });
            var rarities = {}, rarityColors = {}, rarityTypes = {};
            if (slot === 'customplayer' && list) for (var i = 0; i < list.count; ++i) {
                var item = list.GetItem(i), rarity = InventoryAPI.GetItemRarity(item);
                if (!InventoryAPI.IsFauxItemID(item)) {
                    rarities[rarity] = (rarities[rarity] || 0) + 1;
                    rarityColors[rarity] = InventoryAPI.GetItemRarityColor(item);
                    rarityTypes[rarity] = InventoryAPI.GetItemType(item);
                }
            }
            $.Msg('[loadout page] ' + JSON.stringify({slot:slot, team:slotTeam,
                selected:selected.length ? selected[0].GetAttributeString('data-slot','') : '', rarities:rarities, rarityColors:rarityColors, rarityTypes:rarityTypes,
                id:LoadoutAPI.GetItemID(slotTeam, slot), count:list ? list.count : -1,
                preview:model ? model.visible : false, title:label ? label.text : '',
                shuffleQuery:typeof LoadoutAPI.IsShuffleEnabled}));
        });
    }
    $.Schedule(0.3, select);
})())JS", slot, team );
		UIEngine()->RunScript( pMenu->UIPanel(), script.Get(), "csgo_ui_smoke_loadout", 0, 0, false, false );
		return;
	}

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

	SetMyPersonaInventoryUILayoutReady( false );
	RequireLoadLayout( "file://{resources}/layout/mainmenu.xml" );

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
	// Both the layout scripts and the offline inventory must be ready before
	// the first vanity animation chooses its weapon.
	SetMyPersonaInventoryUILayoutReady( true );
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CCSGO_MainMenu::~CCSGO_MainMenu()
{
	SetMyPersonaInventoryUILayoutReady( false );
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
	DispatchPendingMyPersonaInventoryUpdate();
	if ( m_pMainMenuMovie )
	{
		ConVarRef moviePreference( "ui_mainmenu_bkgnd_movie_CC4ECB9", true );
		if ( moviePreference.IsValid() && V_strcmp( m_sBackgroundMoviePreference.Get(), moviePreference.GetString() ) )
		{
			m_sBackgroundMoviePreference = moviePreference.GetString();
			DispatchEvent( CSGOMainInitBackgroundMovie(), NULL );
		}
	}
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
		// Legacy's snippet has an empty src; its handler reads the user's real
		// ui_mainmenu_bkgnd_movie preference and initializes movie + ambient sound.
		ConVarRef moviePreference( "ui_mainmenu_bkgnd_movie_CC4ECB9", true );
		if ( moviePreference.IsValid() ) m_sBackgroundMoviePreference = moviePreference.GetString();
		DispatchEvent( CSGOMainInitBackgroundMovie(), NULL );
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

