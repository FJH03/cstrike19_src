// Native controls recovered from the local official Legacy client.dll.
#pragma once
#include "panorama/csgo_panorama.h"
#include "panorama/ui_root.h"
#include "gameui_interface.h"
#include "tier1/utlstring.h"

class CCSGO_EndOfMatchCharactersPanel : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_EndOfMatchCharactersPanel, panorama::CPanel2D );
public:
	CCSGO_EndOfMatchCharactersPanel( panorama::CPanel2D *, const char * );
};

class CCSGO_TripleMonitorBackground : public CUI_Root, public ICSGOGameUIStateListener
{
	DECLARE_PANEL2D( CCSGO_TripleMonitorBackground, CUI_Root );
public:
	CCSGO_TripleMonitorBackground( panorama::CPanel2D *, const char * );
	virtual ~CCSGO_TripleMonitorBackground();
	virtual void OnCSGOGameUIStateChange( CSGOGameUIState_t, CSGOGameUIState_t ) OVERRIDE;
	virtual void OnCallBeforeStyleAndLayout() OVERRIDE;
private:
	void UpdateWindow();
	bool m_LastVisible;
};

class CCSGO_SteamInputGlyph : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_SteamInputGlyph, panorama::CPanel2D );
public:
	CCSGO_SteamInputGlyph( panorama::CPanel2D *, const char * );
	virtual bool BSetProperties( const CUtlVector<panorama::ParsedPanelProperty_t> & ) OVERRIDE;
	virtual bool BSetProperty( panorama::CPanoramaSymbol, const char * ) OVERRIDE;
	void SetOrigin( int origin, int flags, bool svg, int size );
private:
	void UpdateGlyph();
	int m_Origin, m_ControllerType, m_Size, m_Style;
	bool m_SVG;
};

class CCSGO_SteamInputAction : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGO_SteamInputAction, panorama::CPanel2D );
public:
	CCSGO_SteamInputAction( panorama::CPanel2D *, const char * );
	virtual bool BSetProperties( const CUtlVector<panorama::ParsedPanelProperty_t> & ) OVERRIDE;
	virtual bool BSetProperty( panorama::CPanoramaSymbol, const char * ) OVERRIDE;
	virtual void OnCallBeforeStyleAndLayout() OVERRIDE;
protected:
	CCSGO_SteamInputAction( panorama::CPanel2D *, const char *, bool label );
	void UpdateAction();
	CUtlString m_Action, m_ActionSet, m_Separator;
	CUtlVector<int> m_LastOrigins;
	int m_Size, m_Style, m_ControllerNumber;
	bool m_SVG, m_Label, m_Dirty;
	double m_NextUpdate;
};

class CCSGO_SteamInputActionLabel : public CCSGO_SteamInputAction
{
	DECLARE_PANEL2D( CCSGO_SteamInputActionLabel, CCSGO_SteamInputAction );
public:
	CCSGO_SteamInputActionLabel( panorama::CPanel2D *p, const char *id ) : CCSGO_SteamInputAction(p,id,true) {}
};

class CCSGOStatsProgressGraph : public panorama::CPanel2D
{
	DECLARE_PANEL2D( CCSGOStatsProgressGraph, panorama::CPanel2D );
public:
	CCSGOStatsProgressGraph( panorama::CPanel2D *, const char * );
	virtual bool BSetProperty( panorama::CPanoramaSymbol, const char * ) OVERRIDE;
	virtual void SetupJavascriptObjectTemplate() OVERRIDE;
	int GetDays() const { return m_Days; }
	int GetGameMode() const { return m_GameMode; }
	void SetDays( int );
	void SetGameMode( int );
	v8::Local<v8::Array> GetGraphMins();
	v8::Local<v8::Array> GetGraphMaxs();
	bool Refresh();
private:
	int m_Days, m_GameMode;
};
