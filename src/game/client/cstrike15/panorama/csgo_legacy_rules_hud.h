#pragma once

#include "panorama/csgo_panorama.h"
#include "panorama/hud/csgo_hud.h"
#include "panorama/controls/label.h"

DECLARE_PANORAMA_EVENT0( EventOpenRetakeLoadoutMenu );
DECLARE_PANORAMA_EVENT0( EventCloseRetakeLoadoutMenu );

class CCSGO_ShieldDamageAlert : public panorama::CPanel2D, public CPanoramaHudElement
{
	DECLARE_PANEL2D( CCSGO_ShieldDamageAlert, panorama::CPanel2D );
public:
	CCSGO_ShieldDamageAlert( panorama::CPanel2D *parent, const char *id );
	virtual bool ShouldDraw() OVERRIDE;
	virtual void Reset() OVERRIDE;
	virtual void Think() OVERRIDE;
private:
	float GetShieldHealthFraction() const;
	float m_flLastHealth;
};

class CCSGORetakeBombSiteAnimLabel : public panorama::CLabel
{
	DECLARE_PANEL2D( CCSGORetakeBombSiteAnimLabel, panorama::CLabel );
public:
	CCSGORetakeBombSiteAnimLabel( panorama::CPanel2D *parent, const char *id );
	void ResetAnimation();
private:
	bool OnAnimationEnd( const panorama::CPanelPtr< panorama::IUIPanel > &panel, panorama::CPanoramaSymbol animation );
	panorama::CPanoramaSymbol m_Animation;
	int m_nIterations;
};

class CCSGO_RetakePanel : public panorama::CPanel2D, public CPanoramaHudElement
{
	DECLARE_PANEL2D( CCSGO_RetakePanel, panorama::CPanel2D );
public:
	CCSGO_RetakePanel( panorama::CPanel2D *parent, const char *id );
	virtual bool ShouldDraw() OVERRIDE;
	virtual void Reset() OVERRIDE;
	virtual void Think() OVERRIDE;
};

class CCSGO_RetakeLoadout : public panorama::CPanel2D, public CPanoramaHudElement
{
	DECLARE_PANEL2D( CCSGO_RetakeLoadout, panorama::CPanel2D );
public:
	CCSGO_RetakeLoadout( panorama::CPanel2D *parent, const char *id );
	virtual bool ShouldDraw() OVERRIDE;
	virtual void Reset() OVERRIDE;
	virtual void Think() OVERRIDE;
private:
	bool OnOpen();
	bool OnClose();
	bool m_bRequested;
};
