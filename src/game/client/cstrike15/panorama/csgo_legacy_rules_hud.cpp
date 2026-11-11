#include "cbase.h"
#include "csgo_legacy_rules_hud.h"
#include "c_cs_player.h"
#include "weapon_csbase.h"
#include "cs_gamerules.h"
#include "cstrike15_item_schema.h"
#include "panorama/controls/progressbar.h"
#include "panorama/uievents.h"
#include "panorama/uijsregistration.h"
#include "tier0/memdbgon.h"

using namespace panorama;

REGISTER_PANEL2D_FACTORY( CCSGO_ShieldDamageAlert, CSGOShieldDamageAlert );
REGISTER_PANEL2D_FACTORY( CCSGORetakeBombSiteAnimLabel, CCSGORetakeBombSiteAnimLabel );
REGISTER_PANEL2D_FACTORY( CCSGO_RetakePanel, CSGORetakePanel );
REGISTER_PANEL2D_FACTORY( CCSGO_RetakeLoadout, CSGORetakeLoadout );
DEFINE_PANORAMA_EVENT( EventOpenRetakeLoadoutMenu );
DEFINE_PANORAMA_EVENT( EventCloseRetakeLoadoutMenu );

extern ConVar cl_drawhud;
extern ConVar cl_draw_only_deathnotices;
extern ConVar sv_skirmish_id;

// Read optional gameplay state through its receive-table definition. The 2019
// server has no WeaponShield/Retakes send tables; their absence is an empty
// state, never a fabricated shield health or Retakes offering.
static int FindLegacyHudProperty( RecvTable *table, const char *name, SendPropType type, int depth = 0 )
{
	if ( !table || depth > 16 ) return -1;
	for ( int i = 0; i < table->GetNumProps(); ++i )
	{
		RecvProp *prop = table->GetProp( i );
		if ( prop->GetOffset() < 0 ) continue;
		if ( prop->GetType() == type && !V_strcmp( prop->GetName(), name ) ) return prop->GetOffset();
		// Only the standard embedded-table proxy guarantees object + offset.
		// Pointer/custom proxies may decode into a different allocation entirely.
		if ( prop->GetType() == DPT_DataTable &&
			prop->GetDataTableProxyFn() == DataTableRecvProxy_StaticDataTable )
		{
			int offset = FindLegacyHudProperty( prop->GetDataTable(), name, type, depth + 1 );
			if ( offset >= 0 ) return prop->GetOffset() + offset;
		}
	}
	return -1;
}

static bool HasRetakeState()
{
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
	const CSkirmishModeDefinition *mode = GetItemSchema()->GetSkirmishModeDefinitionByName( "retakes" );
	if ( !player || !CSGameRules() || !mode || sv_skirmish_id.GetInt() != (int)mode->GetID() ) return false;
	ClientClass *type = player->GetClientClass();
	return type && FindLegacyHudProperty( type->m_pRecvTable, "m_iRetakesOffering", DPT_Int ) >= 0;
}

// Official Legacy client.dll: ctor 0x104F3240, visibility 0x104F32B0,
// health query 0x104F32F0, Think 0x104F33E0 (image base 0x10000000).
CCSGO_ShieldDamageAlert::CCSGO_ShieldDamageAlert( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id ), CPanoramaHudElement( "CCSGO_ShieldDamageAlert", this ), m_flLastHealth( 0 )
{
	RequireLoadLayout( "file://{resources}/layout/shielddamagealert.xml" );
	Reset();
}

bool CCSGO_ShieldDamageAlert::ShouldDraw()
{
	return cl_drawhud.GetBool() && !cl_draw_only_deathnotices.GetBool() && CPanoramaHudElement::ShouldDraw();
}

void CCSGO_ShieldDamageAlert::Reset()
{
	m_flLastHealth = -1.0f;
	SetVisible( false );
}

float CCSGO_ShieldDamageAlert::GetShieldHealthFraction() const
{
	C_CSPlayer *local = C_CSPlayer::GetLocalCSPlayer();
	if ( !local || ( !local->IsAlive() && ( local->GetObserverMode() != OBS_MODE_IN_EYE ||
		local->GetObserverInterpState() == C_CSPlayer::OBSERVER_INTERP_TRAVELING ) ) ) return -1.0f;
	C_CSPlayer *player = ToCSPlayer( CHudElement::GetLocalOrObservedPlayer( 0 ) );
	CWeaponCSBase *weapon = player && player->IsAlive() ? player->GetActiveCSWeapon() : NULL;
	ClientClass *type = weapon ? weapon->GetClientClass() : NULL;
	if ( !type || V_strcmp( type->m_pNetworkName, "CWeaponShield" ) ) return -1.0f;
	int offset = FindLegacyHudProperty( type->m_pRecvTable, "m_flDisplayHealth", DPT_Float );
	if ( offset < 0 ) return -1.0f;
	float health;
	V_memcpy( &health, (const byte *)weapon + offset, sizeof(health) );
	return health;
}

void CCSGO_ShieldDamageAlert::Think()
{
	float health = clamp( GetShieldHealthFraction(), 0.0f, 1.0f );
	bool visible = ShouldDraw() && health > 0.0f && health < 0.9f;
	if ( visible && health != m_flLastHealth )
	{
		m_flLastHealth = health;
		CProgressBar *bar = panel_cast< CProgressBar * >( FindChildInLayoutFile( "ShieldDamage" ) );
		if ( bar ) bar->SetValue( health * 100.0f );
	}
	if ( BIsVisible() != visible ) SetVisible( visible );
}

// Official ctor 0x10530980 and AnimationEnd handler 0x10530A00.
CCSGORetakeBombSiteAnimLabel::CCSGORetakeBombSiteAnimLabel( CPanel2D *parent, const char *id )
	: CLabel( parent, id ), m_nIterations( 0 )
{
	RegisterEventHandler( AnimationEnd(), this, &CCSGORetakeBombSiteAnimLabel::OnAnimationEnd );
}

void CCSGORetakeBombSiteAnimLabel::ResetAnimation()
{
	const CPanoramaSymbol animation = m_Animation;
	m_Animation = CPanoramaSymbol();
	m_nIterations = 0;
	if ( animation.IsValid() ) RemoveClass( animation );
}

bool CCSGORetakeBombSiteAnimLabel::OnAnimationEnd( const CPanelPtr< IUIPanel > &panel, CPanoramaSymbol animation )
{
	if ( animation == m_Animation && --m_nIterations <= 0 ) ResetAnimation();
	return true;
}

// Official constructors 0x10530A50 / 0x104FE560 load these layouts even
// outside Retakes. Their visible branches require the Retakes game rules and
// server-provided offering state, which this 2019 ruleset does not send.
CCSGO_RetakePanel::CCSGO_RetakePanel( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id ), CPanoramaHudElement( "HudRetake", this )
{
	RequireLoadLayout( "file://{resources}/layout/hud/hudretake.xml" );
	AddClass( "hud-retake-bombsite" );
	Reset();
}

bool CCSGO_RetakePanel::ShouldDraw()
{
	return HasRetakeState() && cl_drawhud.GetBool() && !cl_draw_only_deathnotices.GetBool() &&
		CPanoramaHudElement::ShouldDraw();
}

void CCSGO_RetakePanel::Reset()
{
	CCSGORetakeBombSiteAnimLabel *label = panel_cast< CCSGORetakeBombSiteAnimLabel * >( FindChildInLayoutFile( "BombSite-Flash" ) );
	if ( label ) label->ResetAnimation();
	SetVisible( false );
}

void CCSGO_RetakePanel::Think()
{
	bool visible = ShouldDraw();
	if ( BIsVisible() != visible ) SetVisible( visible );
}

CCSGO_RetakeLoadout::CCSGO_RetakeLoadout( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id ), CPanoramaHudElement( "CCSGO_RetakeLoadout", this ), m_bRequested( false )
{
	RequireLoadLayout( "file://{resources}/layout/retakeloadout.xml" );
	RegisterForUnhandledEvent( EventOpenRetakeLoadoutMenu(), this, &CCSGO_RetakeLoadout::OnOpen );
	RegisterForUnhandledEvent( EventCloseRetakeLoadoutMenu(), this, &CCSGO_RetakeLoadout::OnClose );
	SetVisible( false );
}

bool CCSGO_RetakeLoadout::ShouldDraw()
{
	return m_bRequested && HasRetakeState() &&
		( CSGameRules()->IsFreezePeriod() || CSGameRules()->IsWarmupPeriod() ) && CPanoramaHudElement::ShouldDraw();
}

bool CCSGO_RetakeLoadout::OnOpen()
{
	m_bRequested = HasRetakeState();
	return m_bRequested;
}

bool CCSGO_RetakeLoadout::OnClose() { Reset(); return true; }
void CCSGO_RetakeLoadout::Reset() { m_bRequested = false; SetVisible( false ); }
void CCSGO_RetakeLoadout::Think()
{
	bool visible = ShouldDraw();
	if ( BIsVisible() != visible ) SetVisible( visible );
}
