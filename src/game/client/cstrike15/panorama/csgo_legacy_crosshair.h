// Copyright Valve Corporation. All rights reserved.
#pragma once
#include "panorama/hud/csgo_hud.h"

class CCSGO_Crosshair : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_Crosshair, panorama::CPanel2D );
public:
	CCSGO_Crosshair( panorama::CPanel2D *parent, const char *id );
	virtual bool BSetProperties( const CUtlVector< panorama::ParsedPanelProperty_t > &properties ) OVERRIDE;
	int CyclePreviewMoveSpeed();
	void FirePreviewShot();
private:
	bool FrameUpdate();
	bool m_bPreview;
	int m_nPreviewMoveSpeed;
	double m_flPreviewShotTime;
	panorama::CPanelPtr< panorama::CPanel2D > m_Bars[ 5 ];
};

class CCSGO_CrosshairPreviewControls : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_CrosshairPreviewControls, panorama::CPanel2D );
public:
	CCSGO_CrosshairPreviewControls( panorama::CPanel2D *parent, const char *id );
	virtual bool BSetProperties( const CUtlVector< panorama::ParsedPanelProperty_t > &properties ) OVERRIDE;
private:
	bool Activated( const panorama::CPanelPtr< panorama::IUIPanel > &panel, panorama::EPanelEventSource_t source );
	CCSGO_Crosshair *GetPreview();
	struct Setting { ConVar *variable; CUtlString original; };
	CUtlVector< Setting > m_Settings;
	CUtlString m_PreviewId;
};

class CCSGO_HudPassiveItems : public panorama::CPanel2D, public CPanoramaHudElement
{
	DECLARE_PANEL2D( CCSGO_HudPassiveItems, panorama::CPanel2D );
public:
	CCSGO_HudPassiveItems( panorama::CPanel2D *parent, const char *id );
	virtual bool ShouldDraw() OVERRIDE;
	virtual void Think() OVERRIDE;
};
