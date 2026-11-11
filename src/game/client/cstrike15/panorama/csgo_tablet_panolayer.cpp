// Copyright Valve Corporation. All rights reserved.
#include "cbase.h"
#include "csgo_tablet_panolayer.h"
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include "cs_gamerules_survival.h"
#include "dangerzone_controller.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"

#include "tier0/memdbgon.h"

using namespace panorama;

REGISTER_PANEL2D_FACTORY( CCSGO_TabletPanoLayer, CCSGOTabletPanoLayer );
DEFINE_PANORAMA_EVENT( TabletPanoLayerUpdate );

// Index by this engine's networked tablet_notification_t, not Legacy's expanded
// enum. Existing servers continue sending the 2019 notification IDs.
static const char *s_TabletNotificationNames[ TABLET_NOTIFICATION_COUNT ] =
{
	"Unset", "UpgradeHighRes", "UpgradeZone", "UpgradeDrone", "HostageTransit",
	"IncomingDelivery", "AccessBuymenu", "ReturnToSafeArea", "SatelliteSignalLost",
	"HighlightedSectors", "ExplorationPayment", "BombPlanted", "BombDetonated",
	"PurchaseConfirmation", "BombWaveMoney", "ParadropsAllowed"
};

#include "weapon_tablet_buymenu.inc"

CCSGO_TabletPanoLayer::CCSGO_TabletPanoLayer( CPanel2D *pParent, const char *pchID )
	: CPanel2D( pParent, pchID ), CPanoramaHudElement( "CCSGO_TabletPanoLayer", this )
{
	// Official ctor RVA 50B1C0: native HUD element, the real layout and eight
	// notification labels. The HUD XML requests an offscreen composition layer.
	RequireLoadLayout( "file://{resources}/layout/tablet_panolayer.xml" );
	FindNotificationPanels();
	RegisterForUnhandledEvent( TabletPanoLayerUpdate(), this, &CCSGO_TabletPanoLayer::EventUpdate );
	Update( false );
}

CCSGO_TabletPanoLayer::~CCSGO_TabletPanoLayer()
{
	UpdateMaterial( false );
}

void CCSGO_TabletPanoLayer::FindNotificationPanels()
{
	for ( int i = 0; i < TABLET_NOTIFICATION_ARRAYSIZE; ++i )
	{
		m_nNotificationIds[ i ] = TABLET_NOTIFICATION_UNSET;
		m_Notifications[ i ] = panel_cast< CLabel * >( FindChildInLayoutFile( CFmtStr( "Notification%d", i ) ) );
		if ( m_Notifications[ i ].Get() )
			m_Notifications[ i ]->SwitchClass( "tablet_notification", "tablet_notify_Unset" );
	}
}

void CCSGO_TabletPanoLayer::OnLayoutReloaded()
{
	BaseClass::OnLayoutReloaded();
	FindNotificationPanels();
	Update( ShouldDraw() );
}

CTablet *CCSGO_TabletPanoLayer::GetDisplayedTablet()
{
	// Official helper RVA 50B100: alive local/in-eye HUD player, active tablet,
	// excluding its buy-menu skin and dormant players.
	C_CSPlayer *pPlayer = GetHudPlayer();
	C_CSPlayer *pLocal = C_CSPlayer::GetLocalCSPlayer();
	if ( !pPlayer || !pLocal || !pPlayer->IsAlive() || pPlayer->IsDormant() )
		return NULL;
	if ( pPlayer != pLocal && pLocal->GetObserverMode() != OBS_MODE_IN_EYE )
		return NULL;
	CWeaponCSBase *pWeapon = pPlayer->GetActiveCSWeapon();
	if ( !pWeapon || pWeapon->GetCSWeaponID() != WEAPON_TABLET )
		return NULL;
	CTablet *pTablet = static_cast< CTablet * >( pWeapon );
	return pTablet->GetTabletSkinState() == TABLET_SKIN_STATE_BUYMENU ? NULL : pTablet;
}

bool CCSGO_TabletPanoLayer::ShouldDraw()
{
	// Official RVA 50C6C0 additionally requires game type 6 / mode 0.
	return CSGameRules() && CSGameRules()->IsPlayingSurvival() && GetDisplayedTablet() && CHudElement::ShouldDraw();
}

void CCSGO_TabletPanoLayer::SetActive( bool bActive )
{
	Update( bActive );
	CHudElement::SetActive( bActive );
}

void CCSGO_TabletPanoLayer::Think()
{
	Update( ShouldDraw() );
}

bool CCSGO_TabletPanoLayer::EventUpdate()
{
	Update( ShouldDraw() );
	return false;
}

void CCSGO_TabletPanoLayer::UpdateMaterial( bool bVisible )
{
	// Official RVA 50C59C binds the panel's composition render target to the
	// tablet material, falling back to its dummy alpha texture until it exists.
	IMaterial *pMaterial = materials->FindMaterial( "models/weapons/v_models/tablet/tablet_panolayer", TEXTURE_GROUP_OTHER, false );
	if ( !pMaterial || pMaterial->IsErrorMaterial() )
		return;
	bool bFound = false;
	IMaterialVar *pValid = pMaterial->FindVar( "$pano_valid", &bFound, false );
	if ( !bFound ) return;
	IMaterialVar *pBaseTexture = pMaterial->FindVar( "$basetexture", &bFound, false );
	if ( !bFound ) return;
	const char *pTargetName = bVisible ? UIPanel()->GetCompositionLayerRenderTargetName() : NULL;
	ITexture *pTexture = pTargetName ? materials->FindTexture( pTargetName, TEXTURE_GROUP_OTHER, false ) : NULL;
	const bool bValid = pTexture && !pTexture->IsError();
	if ( bValid ) pBaseTexture->SetTextureValue( pTexture );
	else pBaseTexture->SetTextureValue( materials->FindTexture( "models/weapons/v_models/tablet/tablet_panolayer", TEXTURE_GROUP_MODEL, false ) );
	pValid->SetIntValue( bValid ? 1 : 0 );
}

void CCSGO_TabletPanoLayer::Update( bool bVisible )
{
	CTablet *pTablet = bVisible ? GetDisplayedTablet() : NULL;
	bVisible = pTablet != NULL;
	SetVisible( bVisible );
	UpdateMaterial( bVisible );
	if ( !pTablet ) return;

	// Official RVA 50BA9C reads the danger-zone controller's next-wave clock.
	CDangerZoneController *pZone = GetDangerZoneController();
	const float flRemaining = pZone && pZone->IsMasterDangerZoneEnabled() ? pZone->GetTimeUntilNextWave() : 0.0f;
	SetDialogVariable( "zonebombtimer", flRemaining > 0.0f ? CFmtStr( " %d:%02d ", int( flRemaining ) / 60, int( flRemaining ) % 60 ).Get() : "" );
	static ConVarRef exploration( "sv_dz_exploration_payment_amount" );
	static ConVarRef survival( "sv_dz_zone_bombdrop_money_reward" );
	static ConVarRef bundle( "sv_dz_cash_bundle_size" );
	SetDialogVariable( "exploreprice", exploration.GetInt() * bundle.GetInt() );
	SetDialogVariable( "surviveprice", survival.GetInt() * bundle.GetInt() );
	SetDialogVariable( "explorebonus", 0 );
	SetDialogVariable( "survivebonus", 0 );
	for ( int i = 0; i < ARRAYSIZE( s_TabletBuyMenu ); ++i )
		if ( s_TabletBuyMenu[ i ].nUniqueIndex == pTablet->m_nLastPurchaseIndex.Get() )
			SetDialogVariableLocString( "lastpurchase", s_TabletBuyMenu[ i ].szLocalizedToken );

	// Retain labels for IDs that survive server compaction, so CSS transitions
	// do not restart whenever a different notification expires (RVA 50BD36).
	for ( int slot = 0; slot < TABLET_NOTIFICATION_ARRAYSIZE; ++slot )
	{
		bool bPresent = false;
		for ( int j = 0; j < TABLET_NOTIFICATION_ARRAYSIZE; ++j )
			bPresent |= m_nNotificationIds[ slot ] != TABLET_NOTIFICATION_UNSET && m_nNotificationIds[ slot ] == pTablet->m_vecNotificationIds.Get( j );
		if ( !bPresent )
		{
			m_nNotificationIds[ slot ] = TABLET_NOTIFICATION_UNSET;
			if ( m_Notifications[ slot ].Get() ) m_Notifications[ slot ]->SwitchClass( "tablet_notification", "tablet_notify_Unset" );
		}
	}
	for ( int j = 0; j < TABLET_NOTIFICATION_ARRAYSIZE; ++j )
	{
		const int nId = pTablet->m_vecNotificationIds.Get( j );
		if ( nId <= TABLET_NOTIFICATION_UNSET || nId >= TABLET_NOTIFICATION_COUNT ) continue;
		int slot = -1;
		for ( int i = 0; i < TABLET_NOTIFICATION_ARRAYSIZE; ++i )
			if ( m_nNotificationIds[ i ] == nId ) { slot = i; break; }
		if ( slot < 0 )
			for ( int i = 0; i < TABLET_NOTIFICATION_ARRAYSIZE; ++i )
				if ( m_nNotificationIds[ i ] == TABLET_NOTIFICATION_UNSET ) { slot = i; break; }
		if ( slot < 0 || !m_Notifications[ slot ].Get() ) continue;
		m_nNotificationIds[ slot ] = nId;
		m_Notifications[ slot ]->SwitchClass( "tablet_notification", CFmtStr( "tablet_notify_%s", s_TabletNotificationNames[ nId ] ) );
		m_Notifications[ slot ]->SetTextWithDialogVariables( CFmtStr( "#TabletNotification_%s", s_TabletNotificationNames[ nId ] ) );
	}
}
