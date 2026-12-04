//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: 
//=============================================================================//

#include "cbase.h"

#include "panorama/csgo_panorama.h"
#include "csgo_settings_enum.h"
#include "panorama/controls/label.h"
#include "panorama/controls/button.h"
#include "panorama/controls/textentry.h"
#include "panorama/uievents.h"
#include "csgo_limits.h"
#include "vstdlib/vstrtools.h"
#include "panorama/uijsregistration.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

REGISTER_PANEL2D_FACTORY( CCSGO_SettingsEnum, CSGOSettingsEnum );
REGISTER_PANEL2D_FACTORY( CCSGO_SettingsEnumDropDown, CSGOSettingsEnumDropDown )

using namespace panorama;

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CCSGO_SettingsEnum::CCSGO_SettingsEnum( CPanel2D *pParent, const char *pchID )
: CPanel2D( pParent, pchID ), m_ConVar( "", true ), m_pButtonPanel( NULL )
{
	DbgVerify( BLoadLayout( "file://{resources}/layout/settings/settings_enum.xml" ) );

	RegisterEventHandler( Activated(), this, &CCSGO_SettingsEnum::EventButtonClicked );
	m_pLabel = panorama::panel_cast< CLabel * > ( FindChildInLayoutFile( "title" ) );
	m_pButtonPanel = FindChildInLayoutFile( "values" );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CCSGO_SettingsEnum::~CCSGO_SettingsEnum( )
{
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CCSGO_SettingsEnum::BSetProperty( CPanoramaSymbol symName, const char *pchValue )
{
	static CPanoramaSymbol symConVarName( "convar" );
	static CPanoramaSymbol symText( "text" );
	if ( symName == symConVarName )
	{
		m_ConVar.Init( pchValue, false );
		if ( !m_ConVar.IsValid() )
			return false;
	}
	else if ( symName == symText )
	{
		m_pLabel->SetText( pchValue );
		return true;
	}

	OnShow();

	return BaseClass::BSetProperty( symName, pchValue );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnum::OnShow()
{
	if ( !m_pButtonPanel )
		return;

	const char *pValAsString = nullptr;
	if ( m_ConVar.IsValid() )
	{
		pValAsString = m_ConVar.GetString();
	}

	if ( !pValAsString )
		return;

	int nCount = m_pButtonPanel->GetChildCount();
	for ( int i = 0; i < nCount; ++i )
	{
		CPanel2D* pChild = m_pButtonPanel->GetChild( i );
		const char *pVal = pChild->GetAttribute( "value", nullptr );
		if ( pVal && !V_stricmp( pVal, pValAsString ) )
		{
			CRadioButton* pChildRB = panorama::panel_cast< CRadioButton* >( pChild );
			pChildRB->SetSelected( true );
		}
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CCSGO_SettingsEnum::EventButtonClicked( const CPanelPtr< IUIPanel > &pPanel, EPanelEventSource_t eSource )
{
	if ( pPanel->GetPanelType() == CRadioButton::GetPanelSymbol() )
	{
		if ( m_ConVar.IsValid() )
		{
			m_ConVar.SetValue( pPanel->GetAttribute( "value", m_ConVar.GetDefault() ) );
		}
	}
	return false; // we always return false so that the root button class handles interactions as well
}

//-----------------------------------------------------------------------------
// Purpose: Called after our panel has been created (and children added from layout file)
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnum::OnInitializedFromLayout( )
{
	while ( GetChildCount() > 2 ) // label + container panel
	{
		CPanel2D *pChild = GetChild( 0 );
		int i = 1;
		while ( pChild == m_pButtonPanel || pChild == m_pLabel )
		{
			pChild = GetChild( i++ );
		}
		
		pChild->SetParent( m_pButtonPanel );
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CCSGO_SettingsEnumDropDown::CCSGO_SettingsEnumDropDown( panorama::CPanel2D *pParent, const char *pchID ) : 
	CDropDown( pParent, pchID ), m_ConVar( "", true )
{
	RegisterEventHandler( DropDownSelectionChanged(), this, &CCSGO_SettingsEnumDropDown::EventDropdownSelectionChanged );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CCSGO_SettingsEnumDropDown::~CCSGO_SettingsEnumDropDown()
{
	if ( CTextEntry *pEntry = m_pClanTagEntry.Get() )
	{
		UnregisterEventHandlerOnPanel( TextEntrySubmit(), pEntry->UIPanel(), this, &CCSGO_SettingsEnumDropDown::EventClanTagSubmitted );
		UnregisterEventHandlerOnPanel( InputFocusLost(), pEntry->UIPanel(), this, &CCSGO_SettingsEnumDropDown::EventClanTagFocusLost );
		pEntry->DeleteAsync();
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnumDropDown::SetupJavascriptObjectTemplate()
{
	BaseClass::SetupJavascriptObjectTemplate();

	RegisterJSMethod( "OnShow", PANORAMA_DELEGATE( &CCSGO_SettingsEnumDropDown::OnShow ) );
	RegisterJSMethod( "RefreshDisplay", PANORAMA_DELEGATE( &CCSGO_SettingsEnumDropDown::RefreshDisplay ) );
	RegisterJSMethod( "RestoreCVarDefault", PANORAMA_DELEGATE( &CCSGO_SettingsEnumDropDown::RestoreCVarDefault ) );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CCSGO_SettingsEnumDropDown::BSetProperty( panorama::CPanoramaSymbol symName, const char *pchValue )
{
	static CPanoramaSymbol symConVarName( "convar" );
	if ( symName == symConVarName )
	{
		m_bLocalClanTag = V_strcmp( GetID(), "ClanTagsEnum" ) == 0 && V_strcmp( pchValue, "cl_clanid" ) == 0;
		m_ConVar.Init( m_bLocalClanTag ? "cl_clantag" : pchValue, false );
		if ( !m_ConVar.IsValid() )
			return false;
	}

	return BaseClass::BSetProperty( symName, pchValue );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnumDropDown::OnShow()
{
	RefreshDisplay();
}

static void AddCrosshairFollowRecoilSetting( CPanel2D *pCenterDotRow )
{
	CPanel2D *pSettings = pCenterDotRow->GetParent();
	if ( !pSettings || pSettings->FindChild( "XhairFollowRecoil" ) )
		return;

	if ( !pSettings->BCreateChildren( R"(
		<Panel id="XhairFollowRecoil" class="SettingsMenuDropdownContainer">
			<Label id="XhairFollowRecoilTitle" class="half-width"/>
			<CSGOSettingsEnumDropDown id="XhairFollowRecoilDropdown" class="PopupButton White" convar="cl_crosshair_recoil">
				<Label id="XhairFollowRecoilYes" text="#GameUI_Yes" value="1"/>
				<Label id="XhairFollowRecoilNo" text="#GameUI_No" value="0"/>
			</CSGOSettingsEnumDropDown>
		</Panel>
		<Panel id="XhairFollowRecoilSeparator" class="horizontal-separator"/>
	)" ) )
		return;

	CPanel2D *pFollowRecoilRow = pSettings->FindChild( "XhairFollowRecoil" );
	CPanel2D *pSeparator = pSettings->FindChild( "XhairFollowRecoilSeparator" );
	if ( !pFollowRecoilRow || !pSeparator )
		return;

	pSettings->MoveChildBefore( pFollowRecoilRow, pCenterDotRow );
	pSettings->MoveChildBefore( pSeparator, pCenterDotRow );

	if ( CLabel *pTitle = panel_cast< CLabel * >( pFollowRecoilRow->FindChild( "XhairFollowRecoilTitle" ) ) )
	{
		char szLanguage[32];
		engine->GetUILanguage( szLanguage, sizeof( szLanguage ) );
		const char *pCaption = "Follow Recoil";
		if ( !V_stricmp( szLanguage, "schinese" ) )
			pCaption = u8"\u8DDF\u968F\u540E\u5750\u529B";
		else if ( !V_stricmp( szLanguage, "tchinese" ) )
			pCaption = u8"\u8DDF\u96A8\u5F8C\u5EA7\u529B";
		pTitle->SetText( pCaption, CLabel::k_ETextTypeUnlocalized );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnumDropDown::OnInitializedFromLayout()
{
	BaseClass::OnInitializedFromLayout();

	CPanel2D *pRow = GetParent();
	if ( pRow && !V_strcmp( pRow->GetID(), "XhairCenterDot" ) && m_ConVar.IsValid() &&
		!V_strcmp( m_ConVar.GetBaseName(), "cl_crosshairdot" ) )
	{
		AddCrosshairFollowRecoilSetting( pRow );
	}

	if ( m_bLocalClanTag && m_ConVar.IsValid() && !m_pClanTagEntry && pRow )
	{
		CLabel *pTitle = panel_cast< CLabel * >( pRow->GetChild( 0 ) );
		char szLanguage[32];
		engine->GetUILanguage( szLanguage, sizeof( szLanguage ) );
		if ( pTitle && pTitle->BHasClass( "half-width" ) && V_stricmp( szLanguage, "schinese" ) == 0 )
			pTitle->SetText( u8"\u6218\u961F\u6807\u7B7E", CLabel::k_ETextTypeUnlocalized );

		// The bundled settings script still looks up the dropdown by ID.
		CTextEntry *pEntry = new CTextEntry( pRow, "LocalClanTagEntry" );
		m_pClanTagEntry = pEntry;
		pEntry->UIPanel()->BSetProperty( "style",
			"horizontal-align: right; vertical-align: middle; width: 176px; margin: 4px; padding: 5px 8px; "
			"font-family: Stratum2, notosans, 'Arial Unicode MS'; font-size: 20px; font-weight: bold; "
			"border: 2px solid #cccccc25; background-color: #00000019;" );
		pEntry->SetMaxChars( MAX_CLAN_TAG_LENGTH - 1 );
		pEntry->SetPlaceholderText( "#SFUI_Settings_ClanTag_None" );
		if ( IUIPanel *pPlaceholder = pEntry->UIPanel()->FindChild( "PlaceholderText" ) )
			pPlaceholder->BSetProperty( "style", "color: #ffffff80;" );
		RegisterEventHandlerOnPanel( TextEntrySubmit(), pEntry->UIPanel(), this, &CCSGO_SettingsEnumDropDown::EventClanTagSubmitted );
		RegisterEventHandlerOnPanel( InputFocusLost(), pEntry->UIPanel(), this, &CCSGO_SettingsEnumDropDown::EventClanTagFocusLost );
		SetAcceptsFocus( false );
		SetVisible( false );
	}

	// Must call OnShow here, as it's only at this point that the labels that are children of CSGOSettingsEnumDropDown
	// are set up, so we can scan their values to set initial state depending on the value of the convar
	OnShow();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSGO_SettingsEnumDropDown::RefreshDisplay()
{
	if ( m_bLocalClanTag )
	{
		CTextEntry *pEntry = m_pClanTagEntry.Get();
		if ( pEntry && m_ConVar.IsValid() && !pEntry->BHasKeyFocus() &&
			V_strcmp( pEntry->PchGetText(), m_ConVar.GetString() ) )
		{
			pEntry->SetText( m_ConVar.GetString() );
		}
		return;
	}

	if ( !m_ConVar.IsValid() )
		return;

	const bool bFollowRecoil = !V_strcmp( m_ConVar.GetBaseName(), "cl_crosshair_recoil" );
	const char *pszConValue = m_ConVar.GetString();
	if ( bFollowRecoil )
		pszConValue = m_ConVar.GetFloat() > 0.0f ? "1" : "0";
	if ( !pszConValue )
		return;

	int nChildCount = GetMenu()->GetChildCount( );
	for ( int i = 0; i < nChildCount; i++ )
	{
		CPanel2D *pPanel = GetMenu()->GetChild( i );
		if ( V_strcmp( pszConValue, pPanel->GetAttribute( "value", "" ) ) == 0 )
		{
			// Keep fractional recoil settings intact when reading the current value.
			SetSelected( pPanel->GetID( ), !bFollowRecoil );
			InvalidateOptions( true ); // force reload of the panel
			return;
		}
	}
}

void CCSGO_SettingsEnumDropDown::RestoreCVarDefault()
{
	if ( m_bLocalClanTag && m_ConVar.IsValid() )
	{
		SetLocalClanTag( m_ConVar.GetDefault() );
		return;
	}

	RestoreDefault();
	RefreshDisplay();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CCSGO_SettingsEnumDropDown::EventDropdownSelectionChanged( const panorama::CPanelPtr< panorama::IUIPanel > &pPanel )
{
	if ( m_bLocalClanTag )
		return true;

	CPanel2D *pSelected = GetSelected();
	if ( pSelected )
	{
		if ( m_ConVar.IsValid() )
		{
			m_ConVar.SetValue( pSelected->GetAttribute( "value", m_ConVar.GetDefault() ) );
			return true;
		}
	}
	return false;
}

bool CCSGO_SettingsEnumDropDown::EventClanTagSubmitted( const CPanelPtr< IUIPanel > &pPanel, const char *pchText )
{
	SetLocalClanTag( pchText );
	return true;
}

bool CCSGO_SettingsEnumDropDown::EventClanTagFocusLost( const CPanelPtr< IUIPanel > &pPanel )
{
	if ( CTextEntry *pEntry = m_pClanTagEntry.Get() )
		SetLocalClanTag( pEntry->PchGetText() );
	return false;
}

void CCSGO_SettingsEnumDropDown::SetLocalClanTag( const char *pchText )
{
	if ( !m_ConVar.IsValid() )
		return;

	char szTag[MAX_CLAN_TAG_LENGTH];
	V_UTF8_strncpy( szTag, pchText ? pchText : "", sizeof( szTag ) );

	// Archived convars are written as quoted strings without escaping.
	char *pWrite = szTag;
	for ( const char *pRead = szTag; *pRead; ++pRead )
	{
		const unsigned char ch = static_cast< unsigned char >( *pRead );
		if ( ch >= ' ' && ch != '"' && ch != 0x7f )
			*pWrite++ = *pRead;
	}
	*pWrite = '\0';
	V_StrTrim( szTag );

	m_ConVar.SetValue( szTag );
	if ( !szTag[0] )
	{
		ConVarRef varClanName( "cl_clanname", true );
		if ( varClanName.IsValid() )
			varClanName.SetValue( "" );
	}

	if ( CTextEntry *pEntry = m_pClanTagEntry.Get() )
	{
		if ( V_strcmp( pEntry->PchGetText(), szTag ) )
			pEntry->SetText( szTag );
	}
}
