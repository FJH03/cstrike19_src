// Copyright Valve Corporation. All rights reserved.
#pragma once
#include "panorama/hud/csgo_hud.h"
#include "panorama/uiinputcapture.h"

// Legacy client.dll: RadialMenuBase ctor RVA 4FA990; specialized factories
// 4F4740 (buy), 4F57B0 (grenades), 4F7700 (utility), 4F7A10 (radio).
class CCSGO_RadialMenuBase : public panorama::CPanel2D, public CPanoramaHudElement, public panorama::CDefaultInputCapture
{
	DECLARE_PANEL2D( CCSGO_RadialMenuBase, panorama::CPanel2D );
public:
	enum Kind { Generic, Grenades, Utility, Buy, Radio };
	CCSGO_RadialMenuBase( panorama::CPanel2D *pParent, const char *pchID, Kind kind = Generic );
	virtual ~CCSGO_RadialMenuBase();
	virtual bool ShouldDraw() OVERRIDE;
	virtual void Think() OVERRIDE;
	virtual bool BSetProperties( const CUtlVector< panorama::ParsedPanelProperty_t > &properties ) OVERRIDE;
	virtual bool OnCapturedMouseMove( panorama::IUIPanel *, float x, float y ) OVERRIDE;
	virtual bool OnCapturedMouseButtonUp( panorama::IUIPanel *, const panorama::MouseData_t & ) OVERRIDE;
	void SetHeld( bool held, int tab = 0 );
	Kind GetKind() const { return m_Kind; }
	const char *GetBuyCategory() const { return m_BuyCategory.Get(); }
private:
	struct Entry
	{
		panorama::CPanelPtr< panorama::CPanel2D > panel;
		CHandle< C_BaseCombatWeapon > weapon;
		CUtlString text, icon, command;
		int slot;
		bool enabled;
		Entry() : slot( -1 ), enabled( true ) {}
	};
	void Populate();
	void DestroySegments();
	void BuildSegments();
	void ActivateSelection();
	void AddItem( const class CEconItemView *item, C_BaseCombatWeapon *weapon, int slot, bool enabled );
	Kind m_Kind;
	bool m_bHeld;
	int m_nSelected, m_nRadioTab;
	CUtlString m_BuyCategory, m_RolloverSound, m_ClickSound;
	CUtlVector< Entry > m_Entries;
	panorama::CGameInputCapture m_Capture;
};

#define DECLARE_LEGACY_RADIAL( name, kind ) \
class name : public CCSGO_RadialMenuBase { \
	DECLARE_PANEL2D( name, CCSGO_RadialMenuBase ); \
public: name( panorama::CPanel2D *parent, const char *id ) : CCSGO_RadialMenuBase( parent, id, kind ) {} \
};
DECLARE_LEGACY_RADIAL( CCSGO_QuickGrenadesRadial, Grenades )
DECLARE_LEGACY_RADIAL( CCSGO_QuickUtilityItemRadial, Utility )
DECLARE_LEGACY_RADIAL( CCSGO_QuickBuyRadial, Buy )
#undef DECLARE_LEGACY_RADIAL

class CCSGO_RadialRadio : public CCSGO_RadialMenuBase
{
	DECLARE_PANEL2D( CCSGO_RadialRadio, CCSGO_RadialMenuBase );
public:
	CCSGO_RadialRadio( panorama::CPanel2D *parent, const char *id )
		: CCSGO_RadialMenuBase( parent, id, Radio )
	{
		// Official RVA 4F7BC0 uses the base's radialmenubase.xml; the retained
		// radialradio.xml is not loaded by the modern native radio control.
	}
};
