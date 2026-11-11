// Native controls recovered from official Legacy 1.38.8.1 client.dll (x86).
#include "cbase.h"
#include "csgo_legacy_ui_misc.h"
#include "panorama/controls/image.h"
#include "panorama/controls/label.h"
#include "panorama/ui_canvas.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "steam/steam_api.h"
#include "tier1/interface.h"
#if defined(_WIN32)
#include "winlite.h"
#endif
#include "tier0/memdbgon.h"

using namespace panorama;
REGISTER_PANEL2D_FACTORY( CCSGO_EndOfMatchCharactersPanel, CSGOEndOfMatchCharactersPanel )
REGISTER_PANEL2D_FACTORY( CCSGO_TripleMonitorBackground, CCSGOTripleMonitorBackground )
REGISTER_PANEL2D_FACTORY( CCSGO_SteamInputAction, CCSGOSteamInputAction )
REGISTER_PANEL2D_FACTORY( CCSGO_SteamInputActionLabel, CCSGOSteamInputActionLabel )
REGISTER_PANEL2D_FACTORY( CCSGO_SteamInputGlyph, CCSGOSteamInputGlyph )
REGISTER_PANEL2D_FACTORY( CCSGOStatsProgressGraph, CSGOStatsProgressGraph )

DECLARE_PANORAMA_EVENT0( StatsProgressGraph_Refresh );
DEFINE_PANORAMA_EVENT( StatsProgressGraph_Refresh );
DECLARE_PANORAMA_EVENT0( StatsProgressGraph_OnGraphUpdated );
DEFINE_PANORAMA_EVENT( StatsProgressGraph_OnGraphUpdated );

// Factory RVA 0x4DA680: the official class has no additional data or native
// match business logic. Its constructor requires this layout; the loaded JS
// owns collection, ranking and animation of the actual character lineup.
CCSGO_EndOfMatchCharactersPanel::CCSGO_EndOfMatchCharactersPanel( CPanel2D *p, const char *id )
	: CPanel2D(p,id)
{
	RequireLoadLayout( "file://{resources}/layout/endofmatch-characters.xml" );
}

// Official constructor/update RVAs 0x511250 / 0x5113F0. State 3 is MAINMENU,
// not an aspect-ratio or monitor-count test.
static CUtlVector<CCSGO_TripleMonitorBackground *> s_TripleMonitorPanels;
static void TripleMonitorModeChanged( IConVar *, const char *, float )
{
	FOR_EACH_VEC(s_TripleMonitorPanels,i)
		s_TripleMonitorPanels[i]->OnCSGOGameUIStateChange(CSGO_GAME_UI_STATE_INVALID,GameUI().GetGameUIState());
}
// Official client global initializer RVA 0x64BD0: default 0, flags 0x1000080.
static ConVar triple_monitor_mode("triple_monitor_mode","0",FCVAR_ARCHIVE|FCVAR_RELEASE,
	"Enable triple-monitor mode, restricting UI elements to the middle third of the display",
	TripleMonitorModeChanged);
CCSGO_TripleMonitorBackground::CCSGO_TripleMonitorBackground( CPanel2D *p, const char *id )
	: CUI_Root(p,id), m_LastVisible(false)
{
	SetAcceptsInput(false);
	s_TripleMonitorPanels.AddToTail(this);
	GameUI().RegisterGameUIStateListener(this);
	GetParentWindow()->SetVisible(false);
	UpdateWindow();
	UIEngine()->CallBeforeStyleAndLayout(UIPanel());
}
CCSGO_TripleMonitorBackground::~CCSGO_TripleMonitorBackground()
{
	GameUI().UnregisterGameUIStateListener(this);
	s_TripleMonitorPanels.FindAndRemove(this);
}
void CCSGO_TripleMonitorBackground::UpdateWindow()
{
	bool visible = triple_monitor_mode.GetBool() && GameUI().GetGameUIState() == CSGO_GAME_UI_STATE_MAINMENU;
	if ( visible != m_LastVisible )
	{
		GetParentWindow()->SetVisible(visible);
		m_LastVisible = visible;
	}
}
void CCSGO_TripleMonitorBackground::OnCSGOGameUIStateChange( CSGOGameUIState_t, CSGOGameUIState_t ) { UpdateWindow(); }
void CCSGO_TripleMonitorBackground::OnCallBeforeStyleAndLayout()
{
	UpdateWindow();
	UIEngine()->CallBeforeStyleAndLayout(UIPanel());
}

namespace
{
// The 2019 SDK only declares SteamController003. Query the actual public
// SteamInput006 interface and its flat API instead of calling newer slots on
// that older vtable. An unavailable interface means no controller glyph data.
void *SteamInputSymbol( const char *name )
{
#if defined(PLATFORM_64BITS)
	HMODULE module = GetModuleHandleA("steam_api64" DLL_EXT_STRING);
#else
	HMODULE module = GetModuleHandleA("steam_api" DLL_EXT_STRING);
#endif
	return module ? reinterpret_cast<void *>(GetProcAddress(module,name)) : NULL;
}
void *SteamInputInterface()
{
#if !defined(NO_STEAM)
	if ( !SteamInputSymbol("SteamAPI_ISteamInput_GetConnectedControllers") ) return NULL;
	typedef void *(__cdecl *Getter)();
	Getter getter = reinterpret_cast<Getter>(SteamInputSymbol("SteamAPI_SteamInput_v006"));
	if ( getter ) return getter();
	if ( steamapicontext && steamapicontext->SteamClient() )
		return steamapicontext->SteamClient()->GetISteamGenericInterface(
			SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), "SteamInput006" );
#endif
	return NULL;
}
template<typename T> T SteamInputMethod( const char *name )
{
	return reinterpret_cast<T>(SteamInputSymbol(name));
}
bool BooleanProperty( const char *value ) { return !V_stricmp(value,"true") || V_atoi(value) != 0; }
int GlyphSize( const char *value )
{
	if ( !V_stricmp(value,"small") ) return 0;
	if ( !V_stricmp(value,"medium") ) return 1;
	if ( !V_stricmp(value,"large") ) return 2;
	return 3;
}
void SetGlyphStyle( int &flags, const char *value )
{
	int style = !V_stricmp(value,"light") ? 1 : !V_stricmp(value,"dark") ? 2 : 0;
	flags = (flags & ~3) | style;
}
struct ControllerName { int type; const char *name; };
// Official table VA 0x10C611F8.
const ControllerName s_Controllers[] = {
	{0,"controller_unknown"}, {1,"controller_steamcontroller_gordon"}, {2,"controller_xbox360"},
	{3,"controller_xboxone"}, {4,"controller_generic"}, {5,"controller_ps4"}, {7,"controller_android"},
	{8,"controller_switch_joycon_pair"}, {9,"controller_switch_joycon_single"}, {10,"controller_switch_pro"},
	{11,"controller_mobile_touch"}, {12,"controller_ps3"}, {13,"controller_ps5"}, {14,"controller_neptune"} };
// Official table VA 0x10C612B0: generic action origins are contiguous 332..385.
const char *s_Buttons[] = {
	"button_unknown","button_a","button_b","button_x","button_y","button_lb","button_rb","button_start","button_back",
	"leftpad_touch","leftpad_swipe","leftpad_click","leftpad_north","leftpad_south","leftpad_west","leftpad_east",
	"rightpad_touch","rightpad_swipe","rightpad_click","rightpad_north","rightpad_south","rightpad_west","rightpad_east",
	"left_trigger_soft","left_trigger_full","right_trigger_soft","right_trigger_full",
	"leftstick_move","leftstick_click","leftstick_north","leftstick_south","leftstick_west","leftstick_east","leftstick_touch",
	"rightstick_move","rightstick_click","rightstick_north","rightstick_south","rightstick_west","rightstick_east","rightstick_touch",
	"button_l4","button_r4","button_l5","button_r5","dpad_move","dpad_north","dpad_south","dpad_west","dpad_east",
	"gyro_move","gyro_pitch","gyro_yaw","gyro_roll" };

const char *OriginName( void *input, int origin )
{
	typedef const char *(__cdecl *Fn)(void *,int);
	Fn fn = SteamInputMethod<Fn>("SteamAPI_ISteamInput_GetStringForActionOrigin");
	const char *text = input && fn ? fn(input,origin) : NULL;
	return text ? text : "";
}
CUtlString GlyphURL( void *input, int origin, int flags, bool svg, int size )
{
	CUtlString url;
	if ( !input || !origin || origin == 406 ) return url; // Official no-glyph sentinel.
	const char *path = NULL;
	if ( svg )
	{
		typedef const char *(__cdecl *Fn)(void *,int,uint32);
		Fn fn = SteamInputMethod<Fn>("SteamAPI_ISteamInput_GetGlyphSVGForActionOrigin");
		if ( fn ) path = fn(input,origin,flags);
	}
	else
	{
		typedef const char *(__cdecl *Fn)(void *,int,int,uint32);
		Fn fn = SteamInputMethod<Fn>("SteamAPI_ISteamInput_GetGlyphPNGForActionOrigin");
		if ( fn ) path = fn(input,origin,size,flags);
	}
	if ( path && *path )
	{
		url.Format( "%s%s", V_strstr(path,"://") ? "" : "file://", path );
	}
	return url;
}
uint64 ActionHandle( void *input, const char *method, const char *name )
{
	typedef uint64(__cdecl *Fn)(void *,const char *);
	Fn fn = SteamInputMethod<Fn>(method);
	return input && fn && name && *name ? fn(input,name) : 0;
}
}

CCSGO_SteamInputGlyph::CCSGO_SteamInputGlyph( CPanel2D *p, const char *id )
	: CPanel2D(p,id), m_Origin(0), m_ControllerType(14), m_Size(0), m_Style(0), m_SVG(true)
{
	RequireLoadLayout("file://{resources}/layout/steaminputglyphs/steaminputglyphs.xml");
}
bool CCSGO_SteamInputGlyph::BSetProperties( const CUtlVector<ParsedPanelProperty_t> &props )
{
	bool ok = BaseClass::BSetProperties(props);
	UpdateGlyph();
	return ok;
}
bool CCSGO_SteamInputGlyph::BSetProperty( CPanoramaSymbol name, const char *value )
{
	if ( name == "button_or_axis_name" )
	{
		m_Origin = 0;
		for ( int i=0; i<ARRAYSIZE(s_Buttons); ++i ) if ( !V_stricmp(value,s_Buttons[i]) ) { m_Origin=332+i; break; }
	}
	else if ( name == "controller_type" )
	{
		m_ControllerType=0;
		for ( int i=0; i<ARRAYSIZE(s_Controllers); ++i ) if ( !V_stricmp(value,s_Controllers[i].name) ) { m_ControllerType=s_Controllers[i].type; break; }
	}
	else if ( name == "glyphsize" ) m_Size=GlyphSize(value);
	else if ( name == "glyphstyle" ) SetGlyphStyle(m_Style,value);
	else if ( name == "svg" ) m_SVG=BooleanProperty(value);
	else if ( name == "solid" ) m_Style=(m_Style&~32)|(BooleanProperty(value)?32:0);
	else if ( name == "neutral_colors" ) m_Style=(m_Style&~16)|(BooleanProperty(value)?16:0);
	else return BaseClass::BSetProperty(name,value);
	return true;
}
void CCSGO_SteamInputGlyph::SetOrigin( int origin, int flags, bool svg, int size )
{
	m_Origin=origin; m_ControllerType=0; m_Style=flags; m_SVG=svg; m_Size=size;
	UpdateGlyph();
}
void CCSGO_SteamInputGlyph::UpdateGlyph()
{
	void *input=SteamInputInterface();
	int origin=m_Origin;
	if ( input && origin && m_ControllerType )
	{
		typedef int(__cdecl *Fn)(void *,int,int);
		Fn translate=SteamInputMethod<Fn>("SteamAPI_ISteamInput_TranslateActionOrigin");
		if ( translate ) origin=translate(input,m_ControllerType,origin);
	}
	CUtlString url=GlyphURL(input,origin,m_Style,m_SVG,m_Size);
	CImagePanel *image=dynamic_cast<CImagePanel *>(FindChildInLayoutFile("ButtonGlyph"));
	CLabel *label=dynamic_cast<CLabel *>(FindChildInLayoutFile("NameOfButton"));
	if ( image ) image->SetImage(url.Get());
	if ( label ) label->SetText(OriginName(input,origin));
}

CCSGO_SteamInputAction::CCSGO_SteamInputAction( CPanel2D *p, const char *id )
	: CCSGO_SteamInputAction(p,id,false) {}
CCSGO_SteamInputAction::CCSGO_SteamInputAction( CPanel2D *p, const char *id, bool label )
	: CPanel2D(p,id), m_Size(0), m_Style(0), m_ControllerNumber(1), m_SVG(true), m_Label(label), m_Dirty(true), m_NextUpdate(0)
{
	RequireLoadLayout(label ? "file://{resources}/layout/steaminputglyphs/steaminputactionlabel.xml"
		: "file://{resources}/layout/steaminputglyphs/steaminputaction.xml");
	UIEngine()->CallBeforeStyleAndLayout(UIPanel());
}
bool CCSGO_SteamInputAction::BSetProperties( const CUtlVector<ParsedPanelProperty_t> &props )
{
	bool ok=BaseClass::BSetProperties(props);
	UpdateAction();
	return ok;
}
bool CCSGO_SteamInputAction::BSetProperty( CPanoramaSymbol name, const char *value )
{
	if ( name == "action" ) m_Action=value;
	else if ( name == "actionset" ) m_ActionSet=value;
	else if ( name == "separatortext" ) m_Separator=value;
	else if ( name == "controllernumber" ) m_ControllerNumber=MAX(1,V_atoi(value));
	else if ( name == "glyphsize" ) m_Size=GlyphSize(value);
	else if ( name == "glyphstyle" ) SetGlyphStyle(m_Style,value);
	else if ( name == "svg" ) m_SVG=BooleanProperty(value);
	else if ( name == "solid" ) m_Style=(m_Style&~32)|(BooleanProperty(value)?32:0);
	else if ( name == "neutral_colors" ) m_Style=(m_Style&~16)|(BooleanProperty(value)?16:0);
	else return BaseClass::BSetProperty(name,value);
	m_Dirty=true;
	return true;
}
void CCSGO_SteamInputAction::OnCallBeforeStyleAndLayout()
{
	if ( m_Dirty || Plat_FloatTime() >= m_NextUpdate )
	{
		UpdateAction();
		m_NextUpdate=Plat_FloatTime()+0.25;
	}
	UIEngine()->CallBeforeStyleAndLayout(UIPanel());
}
void CCSGO_SteamInputAction::UpdateAction()
{
	void *input=SteamInputInterface();
	uint64 digital=ActionHandle(input,"SteamAPI_ISteamInput_GetDigitalActionHandle",m_Action.Get());
	if ( m_Label )
	{
		typedef const char *(__cdecl *Fn)(void *,uint64);
		Fn fn=SteamInputMethod<Fn>("SteamAPI_ISteamInput_GetStringForDigitalActionName");
		const char *text=input && digital && fn ? fn(input,digital) : "";
		CLabel *label=dynamic_cast<CLabel *>(FindChildInLayoutFile("ActionLabel"));
		if ( label ) label->SetText(text ? text : "");
		m_Dirty=false;
		return;
	}
	int origins[8]={};
	int count=0;
	typedef int(__cdecl *ControllersFn)(void *,uint64 *);
	typedef int(__cdecl *OriginsFn)(void *,uint64,uint64,uint64,int *);
	ControllersFn controllers=SteamInputMethod<ControllersFn>("SteamAPI_ISteamInput_GetConnectedControllers");
	uint64 handles[16]={};
	int connected=input && controllers ? clamp(controllers(input,handles),0,16) : 0;
	if ( m_ControllerNumber<=connected )
	{
		uint64 set=ActionHandle(input,"SteamAPI_ISteamInput_GetActionSetHandle",m_ActionSet.Get());
		OriginsFn get=SteamInputMethod<OriginsFn>("SteamAPI_ISteamInput_GetDigitalActionOrigins");
		if ( get && digital && set ) count=clamp(get(input,handles[m_ControllerNumber-1],set,digital,origins),0,8);
		if ( !count )
		{
			uint64 analog=ActionHandle(input,"SteamAPI_ISteamInput_GetAnalogActionHandle",m_Action.Get());
			get=SteamInputMethod<OriginsFn>("SteamAPI_ISteamInput_GetAnalogActionOrigins");
			if ( get && analog && set ) count=clamp(get(input,handles[m_ControllerNumber-1],set,analog,origins),0,8);
		}
	}
	bool changed=m_Dirty || count!=m_LastOrigins.Count();
	for ( int i=0; !changed && i<count; ++i ) changed=origins[i]!=m_LastOrigins[i];
	if ( !changed ) return;
	CUtlVector<CPanel2D *> containers;
	FindChildrenWithClassTraverse("action-container",&containers);
	if ( !containers.Count() ) return;
	CPanel2D *container=containers[0];
	container->RemoveAndDeleteChildren();
	m_LastOrigins.RemoveAll();
	for ( int i=0; i<count; ++i )
	{
		if ( i && m_Separator.Length() )
		{
			CLabel *separator=new CLabel(container,CFmtStr("ActionSeparator%d",i));
			separator->SetText(m_Separator.Get());
		}
		CCSGO_SteamInputGlyph *glyph=new CCSGO_SteamInputGlyph(container,CFmtStr("ActionGlyph%d",i));
		glyph->SetOrigin(origins[i],m_Style,m_SVG,m_Size);
		m_LastOrigins.AddToTail(origins[i]);
	}
	m_Dirty=false;
}

// Constructor RVA 0x569720; base properties RVA 0x56E1D0. Historical points
// come from the newer DeepStats provider, not from DataGraphAPI's 2019 stubs.
// Preserve the actual empty-data branch until that provider returns a dataset.
CCSGOStatsProgressGraph::CCSGOStatsProgressGraph( CPanel2D *p, const char *id )
	: CPanel2D(p,id), m_Days(0), m_GameMode(0)
{
	RequireLoadLayout("file://{resources}/layout/stats/playerstats_linegraph.xml");
	RegisterEventHandler(StatsProgressGraph_Refresh(),this,&CCSGOStatsProgressGraph::Refresh);
	Refresh();
}
bool CCSGOStatsProgressGraph::BSetProperty( CPanoramaSymbol name, const char *value )
{
	if ( name == "days" ) { int n=V_atoi(value); if ( n<=0 ) return false; SetDays(n); return true; }
	if ( name == "gamemode" ) { int n=V_atoi(value); if ( !n ) return false; SetGameMode(n); return true; }
	return BaseClass::BSetProperty(name,value);
}
void CCSGOStatsProgressGraph::SetupJavascriptObjectTemplate()
{
	BaseClass::SetupJavascriptObjectTemplate();
	RegisterJSAccessor("timerangeindays",PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::GetDays),PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::SetDays));
	RegisterJSAccessor("gamemode",PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::GetGameMode),PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::SetGameMode));
	RegisterJSAccessorReadOnly("graphmins",PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::GetGraphMins));
	RegisterJSAccessorReadOnly("graphmaxs",PANORAMA_DELEGATE(&CCSGOStatsProgressGraph::GetGraphMaxs));
}
void CCSGOStatsProgressGraph::SetDays( int n ) { if ( m_Days!=n ) { m_Days=n; Refresh(); } }
void CCSGOStatsProgressGraph::SetGameMode( int n ) { if ( m_GameMode!=n ) { m_GameMode=n; Refresh(); } }
v8::Local<v8::Array> CCSGOStatsProgressGraph::GetGraphMins() { return v8::Array::New(UIEngine()->GetV8Isolate(),0); }
v8::Local<v8::Array> CCSGOStatsProgressGraph::GetGraphMaxs() { return v8::Array::New(UIEngine()->GetV8Isolate(),0); }
bool CCSGOStatsProgressGraph::Refresh()
{
	CUI_Canvas *a=dynamic_cast<CUI_Canvas *>(FindChildInLayoutFile("Graph1"));
	CUI_Canvas *b=dynamic_cast<CUI_Canvas *>(FindChildInLayoutFile("Graph2"));
	if ( a ) a->Clear(Color(0,0,0,0));
	if ( b ) b->Clear(Color(0,0,0,0));
	CPanel2D *container=FindChildInLayoutFile("id-linegraph__container");
	if ( container ) container->SetVisible(false);
	return true;
}
