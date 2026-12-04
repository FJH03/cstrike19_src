// Copyright Valve Corporation. All rights reserved.
#include "cbase.h"
#include "csgo_legacy_crosshair.h"
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include "clientmode_csnormal.h"
#include "popups/csgo_settings_enum.h"
#include "panorama/ui_root.h"
#include "tier0/memdbgon.h"

using namespace panorama;
REGISTER_PANEL2D_FACTORY( CCSGO_Crosshair, CSGOCrosshair );
REGISTER_PANEL2D_FACTORY( CCSGO_CrosshairPreviewControls, CrosshairPreviewControls );
REGISTER_PANEL2D_FACTORY( CCSGO_HudPassiveItems, CSGOHudPassiveItems );

CCSGO_Crosshair::CCSGO_Crosshair( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id ), m_bPreview( false ), m_nPreviewMoveSpeed( 0 ), m_flPreviewShotTime( -1000.0 )
{
	// Official Legacy client.dll ctor RVA 4D6450 owns crosshair.xml and its
	// twelve pip/arc children. Gameplay still uses the real reticle calculations;
	// their lookup now follows this nested native layout instead of hudreticle.xml.
	RequireLoadLayout( "file://{resources}/layout/crosshair.xml" );
	for ( int i = 0; i < ARRAYSIZE( m_Bars ); ++i )
	{
		m_Bars[ i ] = new CPanel2D( this, CFmtStr( "CrosshairPreviewBar%d", i ) );
		m_Bars[ i ]->SetVisible( false );
	}
	RegisterForUnhandledEvent( CSGOFrameUpdate(), this, &CCSGO_Crosshair::FrameUpdate );
}

bool CCSGO_Crosshair::BSetProperties( const CUtlVector< ParsedPanelProperty_t > &properties )
{
	FOR_EACH_VEC( properties, i )
		if ( properties[ i ].m_symName == CPanoramaSymbol( "preview" ) ) m_bPreview = !V_stricmp( properties[ i ].m_pchValue, "true" );
	return true;
}

bool CCSGO_Crosshair::FrameUpdate()
{
	// Official Paint RVA 4D6C90 selects live weapon settings or preview settings.
	// This branch is for the settings editor; the live HUD is driven by
	// CCSGO_HudReticle and the existing custom-crosshair renderer.
	if ( !m_bPreview || !BIsVisible() ) return false;
	static ConVarRef size( "cl_crosshairsize" ), gap( "cl_crosshairgap" ), thickness( "cl_crosshairthickness" );
	static ConVarRef color( "cl_crosshaircolor" ), red( "cl_crosshaircolor_r" ), green( "cl_crosshaircolor_g" ), blue( "cl_crosshaircolor_b" );
	static ConVarRef alpha( "cl_crosshairalpha" ), useAlpha( "cl_crosshairusealpha" ), dot( "cl_crosshairdot" ), tStyle( "cl_crosshair_t" );
	static const char *parts[] = { "TopArc", "BottomArc", "LeftArc", "RightArc", "TopPip", "BottomPip", "LeftPip", "RightPip", "TopPipBlack", "BottomPipBlack", "LeftPipBlack", "RightPipBlack" };
	for ( int i = 0; i < ARRAYSIZE( parts ); ++i )
		if ( CPanel2D *p = FindChildInLayoutFile( parts[ i ] ) ) p->SetVisible( false );
	int r = red.GetInt(), g = green.GetInt(), b = blue.GetInt();
	static const int colors[][ 3 ] = { {255,0,0}, {0,255,0}, {255,255,0}, {0,0,255}, {0,255,255} };
	if ( color.GetInt() >= 0 && color.GetInt() < ARRAYSIZE( colors ) )
	{ r = colors[ color.GetInt() ][ 0 ]; g = colors[ color.GetInt() ][ 1 ]; b = colors[ color.GetInt() ][ 2 ]; }
	const float length = MAX( 1.0f, size.GetFloat() * 2.0f );
	const float width = MAX( 1.0f, thickness.GetFloat() * 2.0f );
	static ConVarRef style( "cl_crosshairstyle" );
	const bool dynamic = style.GetInt() != 1 && style.GetInt() != 4;
	const float shotAge = MAX( 0.0, Plat_FloatTime() - m_flPreviewShotTime );
	const float spread = dynamic ? m_nPreviewMoveSpeed * 3.0f + MAX( 0.0f, 1.0f - shotAge * 3.0f ) * 8.0f : 0.0f;
	const float distance = MAX( 0.0f, gap.GetFloat() + 4.0f + spread );
	const float cx = GetActualLayoutWidth() * 0.5f, cy = GetActualLayoutHeight() * 0.5f;
	const float x[] = { cx-width*.5f, cx-width*.5f, cx-distance-length, cx+distance, cx-width*.5f };
	const float y[] = { cy-distance-length, cy+distance, cy-width*.5f, cy-width*.5f, cy-width*.5f };
	for ( int i = 0; i < ARRAYSIZE( m_Bars ); ++i )
	{
		CPanel2D *bar = m_Bars[ i ].Get();
		if ( !bar ) continue;
		bar->SetVisible( i == 4 ? dot.GetBool() : !( i == 0 && tStyle.GetBool() ) );
		bar->SetPosition( CUILength( x[ i ], CUILength::k_EUILengthLength ), CUILength( y[ i ], CUILength::k_EUILengthLength ), CUILength( 0, CUILength::k_EUILengthLength ) );
		bar->AccessStyleDirty()->SetWidth( CUILength( i == 2 || i == 3 ? length : width, CUILength::k_EUILengthLength ) );
		bar->AccessStyleDirty()->SetHeight( CUILength( i < 2 ? length : width, CUILength::k_EUILengthLength ) );
		bar->AccessStyleDirty()->SetBackgroundColor( CFmtStr( "rgba(%d,%d,%d,%f)", r, g, b, useAlpha.GetBool() ? alpha.GetInt()/255.0f : 1.0f ) );
	}
	return false;
}

int CCSGO_Crosshair::CyclePreviewMoveSpeed()
{
	m_nPreviewMoveSpeed = ( m_nPreviewMoveSpeed + 1 ) % 3;
	return m_nPreviewMoveSpeed;
}

void CCSGO_Crosshair::FirePreviewShot()
{
	m_flPreviewShotTime = Plat_FloatTime();
}

CCSGO_CrosshairPreviewControls::CCSGO_CrosshairPreviewControls( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id )
{
	// Official factory/ctor RVA 4D63B0/4D5690. This is a native settings
	// control group, not an alias for an empty panel. Undo keeps the user's
	// opening values; Reset uses each existing ConVar's real default string.
	RequireLoadLayout( "file://{resources}/layout/crosshairpreview.xml" );
	static const char *settings[] = {
		"cl_crosshairstyle", "cl_crosshairsize", "cl_crosshairgap", "cl_crosshairthickness",
		"cl_crosshairalpha", "cl_crosshairusealpha", "cl_crosshaircolor", "cl_crosshaircolor_r",
		"cl_crosshaircolor_g", "cl_crosshaircolor_b", "cl_crosshairdot", "cl_crosshair_t",
		"cl_crosshair_drawoutline", "cl_crosshair_outlinethickness", "cl_fixedcrosshairgap",
		"cl_crosshairgap_useweaponvalue", "cl_crosshair_dynamic_splitdist",
		"cl_crosshair_dynamic_splitalpha_innermod", "cl_crosshair_dynamic_splitalpha_outermod",
		"cl_crosshair_dynamic_maxdist_splitratio", "cl_crosshair_recoil"
	};
	for ( int i = 0; i < ARRAYSIZE( settings ); ++i )
	{
		ConVar *variable = g_pCVar->FindVar( settings[ i ] );
		if ( !variable ) continue;
		Setting &setting = m_Settings[ m_Settings.AddToTail() ];
		setting.variable = variable;
		setting.original = variable->GetString();
	}
	RegisterEventHandler( panorama::Activated(), this, &CCSGO_CrosshairPreviewControls::Activated );
}

bool CCSGO_CrosshairPreviewControls::BSetProperties( const CUtlVector< ParsedPanelProperty_t > &properties )
{
	FOR_EACH_VEC( properties, i )
		if ( properties[ i ].m_symName == CPanoramaSymbol( "crosshair" ) ) m_PreviewId = properties[ i ].m_pchValue;
	return true;
}

CCSGO_Crosshair *CCSGO_CrosshairPreviewControls::GetPreview()
{
	CPanel2D *parent = GetParent();
	if ( !parent ) return NULL;
	if ( CCSGO_Crosshair *preview = panel_cast< CCSGO_Crosshair * >( parent ) ) return preview;
	return m_PreviewId.Length() ? panel_cast< CCSGO_Crosshair * >( parent->FindChildTraverse( m_PreviewId.Get() ) ) : NULL;
}

bool CCSGO_CrosshairPreviewControls::Activated( const CPanelPtr< IUIPanel > &panel, EPanelEventSource_t source )
{
	if ( !panel.Get() ) return false;
	const char *id = panel->GetID();
	// Official Activated handler RVA 4D6100 routes Undo/Copy/Reset; the modern
	// Copy button has its own XML popup handler, which is left to that handler.
	if ( !V_strcmp( id, "Undo" ) || !V_strcmp( id, "Reset" ) )
	{
		const bool reset = !V_strcmp( id, "Reset" );
		FOR_EACH_VEC( m_Settings, i ) m_Settings[ i ].variable->SetValue( reset ? m_Settings[ i ].variable->GetDefault() : m_Settings[ i ].original.Get() );
		if ( CPanel2D *pSettings = FindAncestor( "SettingsCrosshair" ) )
		{
			if ( CCSGO_SettingsEnumDropDown *pFollowRecoil = panel_cast< CCSGO_SettingsEnumDropDown * >( pSettings->FindChildTraverse( "XhairFollowRecoilDropdown" ) ) )
				pFollowRecoil->RefreshDisplay();
		}
		return true;
	}
	CCSGO_Crosshair *preview = GetPreview();
	if ( !preview ) return false;
	if ( !V_strcmp( id, "CycleMoveSpeed" ) )
	{
		const int speed = preview->CyclePreviewMoveSpeed();
		static const char *labels[] = { "#GameUI_Stationary", "#GameUI_Walking", "#GameUI_Running" };
		CLabel *label = panel_cast< CLabel * >( FindChildInLayoutFile( "MoveSpeedLabel" ) );
		if ( label ) label->SetText( labels[ speed ] );
		return true;
	}
	if ( !V_strcmp( id, "TestSpread" ) )
	{
		preview->FirePreviewShot();
		return true;
	}
	return false;
}

CCSGO_HudPassiveItems::CCSGO_HudPassiveItems( CPanel2D *parent, const char *id )
	: CPanel2D( parent, id ), CPanoramaHudElement( id, this )
{
	// Official ctor RVA 4DD5C0; ShouldDraw/Update RVA 4DD680/4DD730.
	RequireLoadLayout( "file://{resources}/layout/hud/hudpassiveitems.xml" );
	SetVisible( false );
}

bool CCSGO_HudPassiveItems::ShouldDraw()
{
	C_CSPlayer *player = GetHudPlayer();
	const bool alive = player && player->IsAlive() && CSGameRules() && CSGameRules()->IsPlayingSurvival();
	const bool parachute = alive && player->m_bHasParachute.Get();
	if ( CPanel2D *p = FindChildInLayoutFile( "PassiveItemParachute" ) ) p->SetHasClass( "hudpassiveitems-hidden", !parachute );
	// The 2019 player has no ExoJump receive property. Preserve the official
	// no-item branch instead of inventing player equipment or network state.
	if ( CPanel2D *p = FindChildInLayoutFile( "PassiveItemExoJump" ) ) p->SetHasClass( "hudpassiveitems-hidden", true );
	return parachute && CHudElement::ShouldDraw();
}

void CCSGO_HudPassiveItems::Think()
{
	SetVisible( ShouldDraw() );
}
