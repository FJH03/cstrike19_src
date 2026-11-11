// Copyright Valve Corporation. All rights reserved.
#include "cbase.h"
#include "csgo_legacy_radials.h"
#include "c_cs_player.h"
#include "cstrike15_item_inventory.h"
#include "econ_item_view.h"
#include "weapon_csbase.h"
#include "input.h"
#include "panorama/iuisoundsystem.h"
#include "tier0/memdbgon.h"

using namespace panorama;
REGISTER_PANEL2D_FACTORY( CCSGO_RadialMenuBase, CCSGORadialMenuBase );
REGISTER_PANEL2D_FACTORY( CCSGO_QuickGrenadesRadial, CCSGOQuickGrenadesRadial );
REGISTER_PANEL2D_FACTORY( CCSGO_QuickUtilityItemRadial, CCSGOQuickUtilityItemRadial );
REGISTER_PANEL2D_FACTORY( CCSGO_QuickBuyRadial, CCSGOQuickBuyRadial );
REGISTER_PANEL2D_FACTORY( CCSGO_RadialRadio, CSGORadialRadio );

// Official effective v12 defaults are assigned by the Radio ctor at RVA
// 4F7D06..4F7E76 (the static registrations contain historical older defaults).
// Loading the configuration does not imply a 2023 chatwheel/ping backend.
#define RADIO_SETTING( tab, index, token ) static ConVar cl_radial_radio_tab_##tab##_text_##index( "cl_radial_radio_tab_" #tab "_text_" #index, "#Chatwheel_" token, FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
RADIO_SETTING( 0, 1, "requestspend" ) RADIO_SETTING( 0, 2, "requestweapon" )
RADIO_SETTING( 0, 3, "bplan" ) RADIO_SETTING( 0, 4, "followingyou" )
RADIO_SETTING( 0, 5, "midplan" ) RADIO_SETTING( 0, 6, "followme" )
RADIO_SETTING( 0, 7, "aplan" ) RADIO_SETTING( 0, 8, "requestecoround" )
RADIO_SETTING( 1, 1, "enemyspotted" ) RADIO_SETTING( 1, 2, "needbackup" )
RADIO_SETTING( 1, 3, "bplan" ) RADIO_SETTING( 1, 4, "bombcarrierspotted" )
RADIO_SETTING( 1, 5, "multipleenemieshere" ) RADIO_SETTING( 1, 6, "sniperspotted" )
RADIO_SETTING( 1, 7, "aplan" ) RADIO_SETTING( 1, 8, "inposition" )
RADIO_SETTING( 2, 1, "affirmative" ) RADIO_SETTING( 2, 2, "negative" )
RADIO_SETTING( 2, 3, "compliment" ) RADIO_SETTING( 2, 4, "thanks" )
RADIO_SETTING( 2, 5, "cheer" ) RADIO_SETTING( 2, 6, "peptalk" )
RADIO_SETTING( 2, 7, "sorry" ) RADIO_SETTING( 2, 8, "sectorclear" )
#undef RADIO_SETTING

static CUtlVector< CCSGO_RadialMenuBase * > s_RadialMenus;
static void SetRadialHeld( CCSGO_RadialMenuBase::Kind kind, bool held, const char *category = NULL, int tab = 0 )
{
	FOR_EACH_VEC( s_RadialMenus, i )
	{
		CCSGO_RadialMenuBase *menu = s_RadialMenus[ i ];
		if ( menu->GetKind() == kind && ( !category || !V_stricmp( category, menu->GetBuyCategory() ) ) ) menu->SetHeld( held, tab );
	}
}
#define RADIAL_COMMAND( symbol, command, ... ) static void symbol##_fn( const CCommand &args ) { __VA_ARGS__ } static ConCommand symbol( command, symbol##_fn, "Native selection radial.", FCVAR_CLIENTDLL );
RADIAL_COMMAND( quickgrenade_open, "+quickgrenaderadial", SetRadialHeld( CCSGO_RadialMenuBase::Grenades, true ); )
RADIAL_COMMAND( quickgrenade_close, "-quickgrenaderadial", SetRadialHeld( CCSGO_RadialMenuBase::Grenades, false ); )
RADIAL_COMMAND( quickbuy_open, "+quickbuyradial", if ( args.ArgC() > 1 ) SetRadialHeld( CCSGO_RadialMenuBase::Buy, true, args[ 1 ] ); )
RADIAL_COMMAND( quickbuy_close, "-quickbuyradial", SetRadialHeld( CCSGO_RadialMenuBase::Buy, false ); )
RADIAL_COMMAND( radialradio_open, "+radialradio", SetRadialHeld( CCSGO_RadialMenuBase::Radio, true, NULL, 0 ); )
RADIAL_COMMAND( radialradio_close, "-radialradio", SetRadialHeld( CCSGO_RadialMenuBase::Radio, false ); )
RADIAL_COMMAND( radialradio2_open, "+radialradio2", SetRadialHeld( CCSGO_RadialMenuBase::Radio, true, NULL, 1 ); )
RADIAL_COMMAND( radialradio2_close, "-radialradio2", SetRadialHeld( CCSGO_RadialMenuBase::Radio, false ); )
RADIAL_COMMAND( radialradio3_open, "+radialradio3", SetRadialHeld( CCSGO_RadialMenuBase::Radio, true, NULL, 2 ); )
RADIAL_COMMAND( radialradio3_close, "-radialradio3", SetRadialHeld( CCSGO_RadialMenuBase::Radio, false ); )
#undef RADIAL_COMMAND

CCSGO_RadialMenuBase::CCSGO_RadialMenuBase( CPanel2D *parent, const char *id, Kind kind )
	: CPanel2D( parent, id ), CPanoramaHudElement( id, this ), m_Kind( kind ), m_bHeld( false ), m_nSelected( -1 ), m_nRadioTab( 0 ),
	m_Capture( this, "RadialMenu", k_EGameInputCaptureMouse, false )
{
	RequireLoadLayout( "file://{resources}/layout/radialmenubase.xml" );
	SetHitTestEnabled( true );
	SetHitTestChildrenEnabled( false );
	SetVisible( false );
	s_RadialMenus.AddToTail( this );
}

CCSGO_RadialMenuBase::~CCSGO_RadialMenuBase()
{
	m_Capture.Disable();
	UIInputEngine()->ReleaseInputCapture( this );
	s_RadialMenus.FindAndRemove( this );
	DestroySegments();
}

bool CCSGO_RadialMenuBase::BSetProperties( const CUtlVector< ParsedPanelProperty_t > &properties )
{
	FOR_EACH_VEC( properties, i )
	{
		const ParsedPanelProperty_t &p = properties[ i ];
		if ( p.m_symName == CPanoramaSymbol( "buy_menu" ) ) m_BuyCategory = p.m_pchValue;
		else if ( p.m_symName == CPanoramaSymbol( "sound_rollover" ) ) m_RolloverSound = p.m_pchValue;
		else if ( p.m_symName == CPanoramaSymbol( "sound_click" ) ) m_ClickSound = p.m_pchValue;
	}
	return true;
}

bool CCSGO_RadialMenuBase::ShouldDraw()
{
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
	return m_bHeld && player && player->IsAlive() && !player->IsObserver() &&
		( m_Kind != Buy || player->CanPlayerBuy( false ) ) && CHudElement::ShouldDraw();
}

void CCSGO_RadialMenuBase::SetHeld( bool held, int tab )
{
	if ( m_bHeld && !held && BIsVisible() ) ActivateSelection();
	m_bHeld = held;
	m_nRadioTab = clamp( tab, 0, 2 );
	Think();
}

void CCSGO_RadialMenuBase::Think()
{
	const bool visible = ShouldDraw();
	if ( visible == BIsVisible() ) return;
	if ( visible )
	{
		Populate();
		BuildSegments();
		m_Capture.Enable();
		UIInputEngine()->SetInputCapture( this );
	}
	else
	{
		m_Capture.Disable();
		UIInputEngine()->ReleaseInputCapture( this );
	}
	SetVisible( visible );
}

void CCSGO_RadialMenuBase::DestroySegments()
{
	FOR_EACH_VEC( m_Entries, i ) if ( m_Entries[ i ].panel.Get() ) delete m_Entries[ i ].panel.Get();
	m_Entries.RemoveAll();
	m_nSelected = -1;
}

void CCSGO_RadialMenuBase::AddItem( const CEconItemView *item, C_BaseCombatWeapon *weapon, int slot, bool enabled )
{
	if ( !item || !item->GetStaticData() ) return;
	Entry &entry = m_Entries[ m_Entries.AddToTail() ];
	entry.weapon = weapon;
	entry.slot = slot;
	entry.enabled = enabled;
	char name[ 512 ];
	item->GetItemDisplayNameUtf8( name, sizeof( name ) );
	entry.text = name;
	const char *definition = item->GetStaticData()->GetDefinitionName();
	const char *separator = strchr( definition, '_' );
	entry.icon = CFmtStr( "file://{images}/icons/equipment/%s.svg", separator ? separator + 1 : definition );
}

// Only commands actually handled by the 2019 server are enabled. New location,
// ping and contextual chatwheel commands remain visible as unavailable data.
static const char *GetRadioCommand( const char *token )
{
	static const struct { const char *token, *command; } commands[] = {
		{ "followme", "followme" }, { "gogogo", "go" }, { "fallback", "fallback" },
		{ "sticktogether", "sticktog" }, { "enemyspotted", "enemyspot" }, { "holdposition", "holdpos" },
		{ "inposition", "inposition" }, { "coveringyou", "coverme" }, { "needbackup", "needbackup" },
		{ "sectorclear", "sectorclear" }, { "thanks", "thanks" }, { "cheer", "cheer" },
		{ "compliment", "compliment" }, { "negative", "negative" }, { "affirmative", "roger" }
	};
	for ( int i = 0; i < ARRAYSIZE( commands ); ++i ) if ( !V_stricmp( token, CFmtStr( "#Chatwheel_%s", commands[ i ].token ) ) ) return commands[ i ].command;
	return "";
}

void CCSGO_RadialMenuBase::Populate()
{
	DestroySegments();
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
	if ( !player ) return;
	if ( m_Kind == Radio )
	{
		for ( int i = 1; i <= 8; ++i )
		{
			ConVarRef setting( CFmtStr( "cl_radial_radio_tab_%d_text_%d", m_nRadioTab, i ) );
			Entry &entry = m_Entries[ m_Entries.AddToTail() ];
			entry.text = setting.GetString();
			entry.command = GetRadioCommand( entry.text.Get() );
			entry.enabled = entry.command.Length() > 0;
			const char *suffix = V_stristr( entry.text.Get(), "#Chatwheel_" );
			if ( suffix ) entry.icon = CFmtStr( "file://{images}/icons/ui/chatwheel_%s.svg", suffix + 11 );
		}
		return;
	}
	if ( m_Kind == Buy )
	{
		static const struct { const char *name; int first, last; } categories[] = {
			{ "pistols", LOADOUT_POSITION_SECONDARY0, LOADOUT_POSITION_SECONDARY4 },
			{ "heavyweapons", LOADOUT_POSITION_HEAVY0, LOADOUT_POSITION_HEAVY4 },
			{ "smgs", LOADOUT_POSITION_SMG0, LOADOUT_POSITION_SMG4 },
			{ "rifles", LOADOUT_POSITION_RIFLE0, LOADOUT_POSITION_RIFLE5 },
			{ "gear", LOADOUT_POSITION_EQUIPMENT0, LOADOUT_POSITION_EQUIPMENT3 },
			{ "grenades", LOADOUT_POSITION_GRENADE0, LOADOUT_POSITION_GRENADE4 }
		};
		CCSPlayerInventory *inventory = CSInventoryManager()->GetLocalCSInventory();
		if ( !inventory ) return;
		for ( int i = 0; i < ARRAYSIZE( categories ); ++i ) if ( !V_stricmp( m_BuyCategory.Get(), categories[ i ].name ) )
			for ( int slot = categories[ i ].first; slot <= categories[ i ].last; ++slot )
			{
				const CEconItemView *item = inventory->GetItemInLoadout( player->GetTeamNumber(), (loadout_positions_t)slot );
				if ( item && item->IsValid() ) AddItem( item, NULL, slot, player->CanAcquire( item, AcquireMethod::Buy ) == AcquireResult::Allowed );
			}
		return;
	}
	for ( int i = 0; i < MAX_WEAPONS; ++i )
	{
		CWeaponCSBase *weapon = static_cast< CWeaponCSBase * >( player->GetWeapon( i ) );
		if ( !weapon ) continue;
		const CSWeaponType type = weapon->GetWeaponType();
		const bool utility = type == WEAPONTYPE_EQUIPMENT || type == WEAPONTYPE_STACKABLEITEM || type == WEAPONTYPE_C4 || type == WEAPONTYPE_TASER || type == WEAPONTYPE_BREACHCHARGE || type == WEAPONTYPE_TABLET;
		if ( m_Kind == Grenades && type != WEAPONTYPE_GRENADE ) continue;
		if ( m_Kind == Utility && !utility ) continue;
		AddItem( weapon->GetEconItemView(), weapon, -1, true );
	}
}

void CCSGO_RadialMenuBase::BuildSegments()
{
	const float width = m_Entries.Count() ? 360.0f / m_Entries.Count() : 360.0f;
	FOR_EACH_VEC( m_Entries, i )
	{
		Entry &entry = m_Entries[ i ];
		CPanel2D *panel = new CPanel2D( this, CFmtStr( "RadialSegment%d", i ) );
		panel->RequireLoadLayoutSnippet( "RadialSegment" );
		entry.panel = panel;
		panel->SetEnabled( entry.enabled );
		panel->SetHasClass( "RadialSegment--canSelect", entry.enabled );
		panel->SetOpacitySimple( entry.enabled ? 1.0f : 0.35f );
		CUILength center( 50.0f, CUILength::k_EUILengthPercent );
		panel->AccessStyleDirty()->SetRadialClip( true, center, center, i * width + width * 0.5f - 0.8f, 360.0f - width + 1.6f );
		CPanel2D *data = panel->FindChildTraverse( "segment-data" );
		if ( data ) data->SetPosition( CUILength( 50.0f + sinf( DEG2RAD( i * width ) ) * 33.0f, CUILength::k_EUILengthPercent ), CUILength( 50.0f - cosf( DEG2RAD( i * width ) ) * 33.0f, CUILength::k_EUILengthPercent ), CUILength( 0, CUILength::k_EUILengthLength ) );
		CImagePanel *image = panel_cast< CImagePanel * >( panel->FindChildTraverse( "item-image-image" ) );
		if ( image && entry.icon.Length() ) image->SetImageJS( entry.icon.Get() );
		CLabel *label = panel_cast< CLabel * >( panel->FindChildTraverse( "item-text" ) );
		if ( label ) label->SetText( entry.text.Get() );
		CPanel2D *count = panel->FindChildTraverse( "item-count" );
		if ( count ) count->SetVisible( false );
	}
}

bool CCSGO_RadialMenuBase::OnCapturedMouseMove( IUIPanel *panel, float x, float y )
{
	if ( panel != UIPanel() || !m_Entries.Count() ) return false;
	const float dx = x - GetActualLayoutWidth() * 0.5f, dy = y - GetActualLayoutHeight() * 0.5f;
	int selected = -1;
	if ( dx * dx + dy * dy > Square( GetActualLayoutHeight() * 0.05f ) )
	{
		const float width = 360.0f / m_Entries.Count();
		selected = int( fmodf( RAD2DEG( atan2f( dx, -dy ) ) + 360.0f + width * 0.5f, 360.0f ) / width );
		if ( !m_Entries[ selected ].enabled ) selected = -1;
	}
	if ( selected != m_nSelected )
	{
		if ( m_nSelected >= 0 )
		{
			m_Entries[ m_nSelected ].panel->RemoveClass( "RadialSegment--hover" );
			m_Entries[ m_nSelected ].panel->RemoveClass( "QuickInventorySegment--hover" );
		}
		m_nSelected = selected;
		const char *name = selected >= 0 ? m_Entries[ selected ].text.Get() : "";
		SetDialogVariableLocString( "SelectedSegment--name", name );
		SetDialogVariableLocString( "WeaponIconSelected--name", name );
		if ( selected >= 0 )
		{
			m_Entries[ selected ].panel->AddClass( "RadialSegment--hover" );
			m_Entries[ selected ].panel->AddClass( "QuickInventorySegment--hover" );
			if ( m_RolloverSound.Length() ) UIEngine()->UISoundSystem()->PlaySound( m_RolloverSound.Get(), NULL, k_ESoundType_Effects, 1, 0.5f, 0 );
		}
	}
	return false;
}

void CCSGO_RadialMenuBase::ActivateSelection()
{
	if ( m_nSelected < 0 || m_nSelected >= m_Entries.Count() ) return;
	const Entry &entry = m_Entries[ m_nSelected ];
	if ( !entry.enabled ) return;
	if ( entry.weapon.Get() ) input->MakeWeaponSelection( entry.weapon.Get() );
	else if ( m_Kind == Buy && entry.slot >= 0 ) engine->ClientCmd( CFmtStr( "buy unused %d", entry.slot ) );
	else if ( m_Kind == Radio && entry.command.Length() ) engine->ClientCmd( entry.command.Get() );
	if ( m_ClickSound.Length() ) UIEngine()->UISoundSystem()->PlaySound( m_ClickSound.Get(), NULL, k_ESoundType_Effects, 1, 0.5f, 0 );
}

bool CCSGO_RadialMenuBase::OnCapturedMouseButtonUp( IUIPanel *, const MouseData_t &mouse )
{
	if ( mouse.m_MouseCode == panorama::MouseCode::MOUSE_LEFT ) SetHeld( false );
	else if ( mouse.m_MouseCode == panorama::MouseCode::MOUSE_RIGHT ) { m_nSelected = -1; SetHeld( false ); }
	return false;
}
