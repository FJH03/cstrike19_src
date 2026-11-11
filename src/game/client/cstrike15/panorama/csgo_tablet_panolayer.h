// Copyright Valve Corporation. All rights reserved.
#pragma once

#include "panorama/hud/csgo_hud.h"
#include "weapon_tablet.h"

DECLARE_PANORAMA_EVENT0( TabletPanoLayerUpdate );

// Legacy client.dll: factory RVA 50B0A0, ctor 50B1C0, update 50B9A0.
class CCSGO_TabletPanoLayer : public panorama::CPanel2D, public CPanoramaHudElement
{
	DECLARE_PANEL2D( CCSGO_TabletPanoLayer, panorama::CPanel2D );
public:
	CCSGO_TabletPanoLayer( panorama::CPanel2D *pParent, const char *pchID );
	virtual ~CCSGO_TabletPanoLayer();
	virtual bool ShouldDraw() OVERRIDE;
	virtual void SetActive( bool bActive ) OVERRIDE;
	virtual void Think() OVERRIDE;
	virtual void OnLayoutReloaded() OVERRIDE;

private:
	bool EventUpdate();
	void Update( bool bVisible );
	void UpdateMaterial( bool bVisible );
	void FindNotificationPanels();
	static CTablet *GetDisplayedTablet();
	panorama::CPanelPtr< panorama::CLabel > m_Notifications[ TABLET_NOTIFICATION_ARRAYSIZE ];
	int m_nNotificationIds[ TABLET_NOTIFICATION_ARRAYSIZE ];
};
