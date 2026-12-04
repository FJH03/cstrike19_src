//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: 
//=============================================================================//

#include "cbase.h"
#include "csgo_popup_manager.h"

#include "csgo_mainmenu.h"
#include "engine/ilocalplayeravatar.h"
#include "panorama/controls/button.h"
#include "panorama/controls/textentry.h"
#include "panorama/ui_popup.h"
#include "panorama/uievents.h"
#include "panorama/uijsregistration.h"
#include "vstdlib/vstrtools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


//-----------------------------------------------------------------------------
//
// CCSGO_PopupManager Panel / events
//
//-----------------------------------------------------------------------------

REGISTER_PANEL2D_FACTORY( CCSGO_PopupManager, CSGOPopupManager )


//-----------------------------------------------------------------------------
//
// CCSGO_PopupManager Methods
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
CCSGO_PopupManager::CCSGO_PopupManager( panorama::CPanel2D *pParent, const char *pchID )
:
	CUI_PopupManager( pParent, pchID )
{
	//RegisterForUnhandledEvent( UIShowPopupMessage(), this, &CCSGO_PopupManager::EventShowPopupMessage );
}

//-----------------------------------------------------------------------------
CCSGO_PopupManager::~CCSGO_PopupManager()
{

}

namespace
{
using namespace panorama;

const char k_szProfileEditorID[] = "CSGOProfileEditor";

const char k_szProfileEditorLayout[] = R"LAYOUT(
<root>
	<styles>
		<include src="file://{resources}/styles/gamestyles.css" />
		<include src="file://{resources}/styles/popups/popups_shared.css" />
	</styles>
	<Panel class="PopupPanel Hidden" style="width: 570px;" defaultfocus="ProfileName" popupbackground="dim">
		<Label class="PopupTitle" text="#tooltip_editprofile" />
		<Panel style="width: 100%; flow-children: down; padding: 0px 28px;">
			<Label text="#Label_Name" style="margin-bottom: 4px;" />
			<TextEntry id="ProfileName" style="width: 100%;" />
			<Label id="ProfileLevelLabel" allowrawtext="true" style="margin-top: 14px; margin-bottom: 4px;" />
			<TextEntry id="ProfileLevel" textmode="numeric" style="width: 84px;" />
			<Label id="ProfileAvatarLabel" allowrawtext="true" style="margin-top: 14px; margin-bottom: 4px;" />
			<TextEntry id="ProfileAvatar" style="width: 100%;" />
			<Panel style="flow-children: right; margin-top: 4px;">
				<Button id="ProfileAvatarBrowse" class="PopupButton"><Label allowrawtext="true" style="margin: 7px 10px;" /></Button>
				<Button id="ProfileAvatarSteam" class="PopupButton"><Label text="Steam" allowrawtext="true" style="margin: 7px 10px;" /></Button>
				<Button id="ProfileAvatarDefault" class="PopupButton"><Label allowrawtext="true" style="margin: 7px 10px;" /></Button>
			</Panel>
			<Label id="ProfileError" allowrawtext="true" style="width: 100%; color: #ff9a89; font-size: 16px; margin-top: 8px;" />
		</Panel>
		<Panel class="PopupButtonRow" style="margin-top: 12px;">
			<Button id="ProfileCancel" class="PopupButton"><Label text="#UI_Cancel" /></Button>
			<Button id="ProfileSave" class="PopupButton"><Label text="#GameUI_Save" /></Button>
		</Panel>
	</Panel>
</root>
)LAYOUT";

struct ProfileEditorText
{
	const char *m_pLevel;
	const char *m_pAvatar;
	const char *m_pBrowse;
	const char *m_pDefault;
	const char *m_pInvalidName;
	const char *m_pInvalidLevel;
	const char *m_pInvalidAvatar;
	const char *m_pUnavailable;
	const char *m_pPastePath;
};

const ProfileEditorText &GetProfileEditorText()
{
	static const ProfileEditorText english = {
		"XP level (1-40)", "Avatar (local PNG, JPG or BMP)", "Browse", "Default",
		"Enter a name up to 127 bytes without quotation marks or control characters.",
		"Enter a whole XP level from 1 to 40.",
		"Couldn't load the avatar. Check the local PNG, JPG or BMP path.",
		"This profile setting is unavailable.",
		"Paste a local image path while connected to a server.",
	};
	static const ProfileEditorText simplified = {
		u8"XP \u7B49\u7EA7 (1-40)", u8"\u5934\u50CF (\u672C\u5730 PNG\u3001JPG \u6216 BMP)",
		u8"\u6D4F\u89C8", u8"\u9ED8\u8BA4",
		u8"\u8BF7\u8F93\u5165\u4E0D\u8D85\u8FC7 127 \u5B57\u8282\u7684\u6635\u79F0\uFF0C\u4E0D\u80FD\u5305\u542B\u5F15\u53F7\u6216\u63A7\u5236\u5B57\u7B26\u3002",
		u8"\u8BF7\u8F93\u5165 1 \u5230 40 \u4E4B\u95F4\u7684\u6574\u6570\u7B49\u7EA7\u3002",
		u8"\u65E0\u6CD5\u52A0\u8F7D\u5934\u50CF\u3002\u8BF7\u68C0\u67E5\u672C\u5730\u56FE\u7247\u8DEF\u5F84\u3002",
		u8"\u6B64\u4E2A\u4EBA\u8D44\u6599\u8BBE\u7F6E\u4E0D\u53EF\u7528\u3002",
		u8"\u8FDE\u63A5\u670D\u52A1\u5668\u65F6\u8BF7\u7C98\u8D34\u672C\u5730\u56FE\u7247\u8DEF\u5F84\u3002",
	};
	static const ProfileEditorText traditional = {
		u8"XP \u7B49\u7D1A (1-40)", u8"\u982D\u50CF (\u672C\u6A5F PNG\u3001JPG \u6216 BMP)",
		u8"\u700F\u89BD", u8"\u9810\u8A2D",
		u8"\u8ACB\u8F38\u5165\u4E0D\u8D85\u904E 127 \u500B\u4F4D\u5143\u7D44\u7684\u66B1\u7A31\uFF0C\u4E0D\u80FD\u5305\u542B\u5F15\u865F\u6216\u63A7\u5236\u5B57\u5143\u3002",
		u8"\u8ACB\u8F38\u5165 1 \u5230 40 \u4E4B\u9593\u7684\u6574\u6578\u7B49\u7D1A\u3002",
		u8"\u7121\u6CD5\u8F09\u5165\u982D\u50CF\u3002\u8ACB\u6AA2\u67E5\u672C\u6A5F\u5716\u7247\u8DEF\u5F91\u3002",
		u8"\u6B64\u500B\u4EBA\u8CC7\u6599\u8A2D\u5B9A\u7121\u6CD5\u4F7F\u7528\u3002",
		u8"\u9023\u7DDA\u4F3A\u670D\u5668\u6642\u8ACB\u8CBC\u4E0A\u672C\u6A5F\u5716\u7247\u8DEF\u5F91\u3002",
	};

	char szLanguage[32];
	engine->GetUILanguage( szLanguage, sizeof( szLanguage ) );
	if ( !V_stricmp( szLanguage, "schinese" ) )
		return simplified;
	if ( !V_stricmp( szLanguage, "tchinese" ) )
		return traditional;
	return english;
}

class CCSGO_ProfileEditor : public CUI_Popup
{
public:
	explicit CCSGO_ProfileEditor( CUI_PopupManager *pManager )
		: CUI_Popup( pManager, k_szProfileEditorID, nullptr )
		, m_Text( GetProfileEditorText() )
	{
	}

	bool Initialize()
	{
		if ( !BLoadLayoutFromString( k_szProfileEditorLayout ) )
			return false;

		m_pName = panel_cast< CTextEntry * >( FindChildInLayoutFile( "ProfileName" ) );
		m_pLevel = panel_cast< CTextEntry * >( FindChildInLayoutFile( "ProfileLevel" ) );
		m_pAvatar = panel_cast< CTextEntry * >( FindChildInLayoutFile( "ProfileAvatar" ) );
		m_pError = panel_cast< CLabel * >( FindChildInLayoutFile( "ProfileError" ) );
		panel_cast< CLabel * >( FindChildInLayoutFile( "ProfileLevelLabel" ) )->SetText( m_Text.m_pLevel );
		panel_cast< CLabel * >( FindChildInLayoutFile( "ProfileAvatarLabel" ) )->SetText( m_Text.m_pAvatar );
		SetError( "" );

		ConVarRef name( "name", true );
		ConVarRef level( "cl_profile_level", true );
		ConVarRef avatar( "cl_avatarfile", true );
		m_pName->SetText( name.IsValid() ? name.GetString() : "" );
		m_pName->SetMaxChars( MAX_PLAYER_NAME_LENGTH - 1 );
		m_pLevel->SetText( CFmtStr( "%d", level.IsValid() ? level.GetInt() : 40 ).Access() );
		const char *pAvatar = avatar.IsValid() ? avatar.GetString() : "";
		m_pAvatar->SetText( *pAvatar ? pAvatar : "steam" );
		m_pAvatar->SetMaxChars( 4095 );

		auto bindButton = [this]( const char *pID, const char *pCaption,
			bool (CCSGO_ProfileEditor::*pHandler)( const CPanelPtr< IUIPanel > &, EPanelEventSource_t ) )
		{
			CPanel2D *pButton = FindChildInLayoutFile( pID );
			if ( pCaption )
				panel_cast< CLabel * >( pButton->GetFirstChild() )->SetText( pCaption );
			RegisterEventHandlerOnPanel( Activated(), pButton->UIPanel(), this, pHandler );
		};
		bindButton( "ProfileAvatarBrowse", m_Text.m_pBrowse, &CCSGO_ProfileEditor::OnBrowse );
		bindButton( "ProfileAvatarSteam", nullptr, &CCSGO_ProfileEditor::OnSteam );
		bindButton( "ProfileAvatarDefault", m_Text.m_pDefault, &CCSGO_ProfileEditor::OnDefault );
		bindButton( "ProfileSave", nullptr, &CCSGO_ProfileEditor::OnSave );
		FindChildInLayoutFile( "ProfileCancel" )->SetOnActivateEvent( UIPopupButtonClicked::MakeEvent( this, "" ) );
		return true;
	}

private:
	void SetError( const char *pText )
	{
		m_pError->SetText( pText );
		m_pError->SetVisible( *pText != '\0' );
	}

	bool OnBrowse( const CPanelPtr< IUIPanel > &, EPanelEventSource_t )
	{
		if ( !g_pLocalPlayerAvatar )
			SetError( m_Text.m_pUnavailable );
		else if ( engine->IsConnected() )
			SetError( m_Text.m_pPastePath );
		else
		{
			char szPath[4096];
			if ( g_pLocalPlayerAvatar->PickFile( szPath, sizeof( szPath ) ) )
				SetPendingAvatar( szPath );
		}
		return true;
	}

	void SetPendingAvatar( const char *pSource )
	{
		m_pAvatar->SetText( pSource );
		SetError( "" );
	}

	bool OnSteam( const CPanelPtr< IUIPanel > &, EPanelEventSource_t )
	{
		SetPendingAvatar( "steam" );
		return true;
	}

	bool OnDefault( const CPanelPtr< IUIPanel > &, EPanelEventSource_t )
	{
		SetPendingAvatar( "default" );
		return true;
	}

	bool OnSave( const CPanelPtr< IUIPanel > &, EPanelEventSource_t )
	{
		ConVarRef name( "name", true );
		ConVarRef level( "cl_profile_level", true );
		ConVarRef avatar( "cl_avatarfile", true );
		if ( !name.IsValid() || !level.IsValid() )
		{
			SetError( m_Text.m_pUnavailable );
			return true;
		}

		const char *pName = m_pName->PchGetText();
		char szName[MAX_PLAYER_NAME_LENGTH];
		V_UTF8_strncpy( szName, pName, sizeof( szName ) );
		V_StrTrim( szName );
		if ( !szName[0] || V_strlen( pName ) >= sizeof( szName ) || !V_stricmp( szName, "#empty" ) )
		{
			SetError( m_Text.m_pInvalidName );
			m_pName->SetFocus();
			return true;
		}
		for ( const unsigned char *p = reinterpret_cast< const unsigned char * >( szName ); *p; ++p )
		{
			if ( *p < ' ' || *p == '"' || *p == 0x7f )
			{
				SetError( m_Text.m_pInvalidName );
				m_pName->SetFocus();
				return true;
			}
		}

		const char *pLevel = m_pLevel->PchGetText();
		const size_t nLevelDigits = strspn( pLevel, "0123456789" );
		const int nLevel = nLevelDigits <= 2 ? V_atoi( pLevel ) : 0;
		if ( pLevel[nLevelDigits] || nLevel < 1 || nLevel > 40 )
		{
			SetError( m_Text.m_pInvalidLevel );
			m_pLevel->SetFocus();
			return true;
		}

		const char *pAvatar = m_pAvatar->PchGetText();
		if ( !V_stricmp( pAvatar, "steam" ) )
			pAvatar = "";
		if ( V_strcmp( pAvatar, avatar.IsValid() ? avatar.GetString() : "" ) )
		{
			if ( !g_pLocalPlayerAvatar || !g_pLocalPlayerAvatar->SetSource( pAvatar ) )
			{
				SetError( g_pLocalPlayerAvatar ? m_Text.m_pInvalidAvatar : m_Text.m_pUnavailable );
				m_pAvatar->SetFocus();
				return true;
			}
		}

		name.SetValue( szName );
		level.SetValue( nLevel );
		CloseAndDeleteAsync( 0.5f );
		return true;
	}

	const ProfileEditorText &m_Text;
	CTextEntry *m_pName = nullptr;
	CTextEntry *m_pLevel = nullptr;
	CTextEntry *m_pAvatar = nullptr;
	CLabel *m_pError = nullptr;
};
}

void CSGO_ShowProfileEditor( panorama::CPanel2D *pContext )
{
	CUI_PopupManager *pManager = CUI_PopupManager::GetPanelPopupManager( pContext );
	if ( !pManager )
	{
		CCSGO_MainMenu *pMenu = CCSGO_MainMenu::GetInstance();
		pManager = pMenu ? pMenu->GetPopupManager() : nullptr;
	}
	if ( !pManager )
		return;

	CUI_Popup *pExisting = dynamic_cast< CUI_Popup * >( pManager->FindChild( k_szProfileEditorID ) );
	if ( pExisting && pManager->IsPopupVisible( pExisting ) )
		return;

	CCSGO_ProfileEditor *pPopup = new CCSGO_ProfileEditor( pManager );
	if ( pPopup->Initialize() )
		pManager->ShowPopup( pPopup );
	else
		pPopup->DeleteAsync( 0.0f );
}
