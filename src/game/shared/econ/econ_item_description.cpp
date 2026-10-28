
#include "cbase.h"
#include "econ_item_description.h"
#include "econ_item_interface.h"
//#include "econ_holidays.h"
#include "vgui/ILocalize.h"
#include "localization_provider.h"
#include <time.h>

#if defined( DOTA_DLL ) || defined( DOTA_GC_DLL )
#include "dota_sharedfuncs.h"
#endif

	#ifndef EXTERNALTESTS_DLL
		#include "econ_item_inventory.h"
	#endif

#ifdef PROJECT_TF
	#include "tf_duel_summary.h"
	#include "econ_contribution.h"
	#include "tf_player_info.h"
#endif

#ifdef VPROF_ENABLED
	static const char *g_pszEconDescriptionVprofGroup = _T("Econ Description");
#endif

char *(g_pchWearAmountStrings[]) =
{
	"#SFUI_InvTooltip_Wear_Amount_0",
	"#SFUI_InvTooltip_Wear_Amount_1",
	"#SFUI_InvTooltip_Wear_Amount_2",
	"#SFUI_InvTooltip_Wear_Amount_3",
	"#SFUI_InvTooltip_Wear_Amount_4"
};

char *( g_pchQuestOperationalPoints[] ) =
{
	"", // 1-based
	"#Quest_OperationalPoints_1",	
	"#Quest_OperationalPoints_2",	
	"#Quest_OperationalPoints_3",	
};

ConVar cl_show_quest_info( "cl_show_quest_info", "0", FCVAR_DEVELOPMENTONLY );

// --------------------------------------------------------------------------
// Purpose:
// --------------------------------------------------------------------------
void IEconItemDescription::YieldingFillOutEconItemDescription( IEconItemDescription *out_pDescription, CLocalizationProvider *pLocalizationProvider, const IEconItemInterface *pEconItem )
{
	VPROF_BUDGET( "IEconItemDescription::YieldingFillOutEconItemDescription()", g_pszEconDescriptionVprofGroup );

	Assert( out_pDescription );
	Assert( pLocalizationProvider );
	Assert( pEconItem );

	out_pDescription->YieldingCacheDescriptionData( pLocalizationProvider, pEconItem );
	out_pDescription->GenerateDescriptionLines( pLocalizationProvider, pEconItem );
}

// --------------------------------------------------------------------------
// Purpose:
// --------------------------------------------------------------------------
const econ_item_description_line_t *IEconItemDescription::GetFirstLineWithMetaType( uint32 unMetaTypeSearchFlags ) const
{
	for ( unsigned int i = 0; i < GetLineCount(); i++ )
	{
		const econ_item_description_line_t& pLine = GetLine(i);
		if ( (pLine.unMetaType & unMetaTypeSearchFlags) == unMetaTypeSearchFlags )
			return &pLine;
	}

	return NULL;
}


#if defined( CLIENT_DLL )
extern bool Helper_IsSticker( const CEconItemDefinition *pDefinition );
extern bool Helper_IsSpray( const CEconItemDefinition *pDefinition );

namespace
{
	void AppendDescriptionText( locchar_t *pOutput, int nOutputChars, const locchar_t *pText )
	{
		if ( !pOutput || nOutputChars <= 0 || !pText )
			return;
		int nLength = 0;
		while ( nLength < nOutputChars - 1 && pOutput[ nLength ] )
			++nLength;
		while ( nLength < nOutputChars - 1 && *pText )
			pOutput[ nLength++ ] = *pText++;
		pOutput[ nLength ] = 0;
	}

	void LocalizeDescriptionText( CLocalizationProvider *pProvider, const char *pszText, locchar_t *pOutput, int nOutputChars )
	{
		pOutput[ 0 ] = 0;
		if ( !pszText || !*pszText )
			return;
		if ( const locchar_t *pLocalized = pProvider->Find( pszText ) )
			AppendDescriptionText( pOutput, nOutputChars, pLocalized );
		else
			pProvider->ConvertUTF8ToLocchar( pszText, pOutput, nOutputChars * sizeof( locchar_t ) );
	}

	// Official client_panorama.dll 10607E80 and 10737330.
	void FormatDescriptionDate( CLocalizationProvider *pProvider, uint32 unTime, bool bDateOnlyGMT, locchar_t *pOutput, int nOutputChars )
	{
		const locchar_t *pFormat = pProvider->Find( bDateOnlyGMT ? "#Econ_DateFormat_GMT_DateOnly" : "#Econ_DateFormat" );
		if ( !pFormat )
			return;
		tm date = {};
		if ( bDateOnlyGMT )
			Platform_gmtime( unTime, &date );
		else
		{
			time_t timestamp = unTime;
			if ( !Plat_localtime( &timestamp, &date ) )
				return;
		}

		char szToken[ 64 ], szValue[ 64 ];
		KeyValues *pTokens = new KeyValues( "DateTokens" );
		pTokens->SetInt( "year", date.tm_year + 1900 );
		strftime( szValue, sizeof( szValue ), "%b %d", &date );
		pTokens->SetString( "day", szValue );
		V_snprintf( szToken, sizeof( szToken ), "#MonthName%02d_Short", date.tm_mon + 1 );
		const locchar_t *pMonth = pProvider->Find( szToken );
		pTokens->SetWString( "monthshort", pMonth ? pMonth : L"" );
		V_snprintf( szToken, sizeof( szToken ), "#MonthName%02d_Long", date.tm_mon + 1 );
		pMonth = pProvider->Find( szToken );
		pTokens->SetWString( "monthlong", pMonth ? pMonth : L"" );
		pTokens->SetInt( "mday", date.tm_mday );
		V_snprintf( szValue, sizeof( szValue ), "%02u", date.tm_mday );
		pTokens->SetString( "mmday", szValue );
		pTokens->SetInt( "hour", date.tm_hour );
		V_snprintf( szValue, sizeof( szValue ), "%02u", date.tm_min );
		pTokens->SetString( "min", szValue );
		V_snprintf( szValue, sizeof( szValue ), "%02u", date.tm_sec );
		pTokens->SetString( "sec", szValue );
		pProvider->ConstructString( pOutput, nOutputChars * sizeof( locchar_t ), pFormat, pTokens );
		pTokens->deleteThis();
	}

	struct VisibleDescriptionAttribute_t
	{
		const CEconItemAttributeDefinition *pDefinition;
		attrib_value_t unValue;
	};

	class CVisibleDescriptionAttributes : public IEconItemAttributeIterator
	{
	public:
		virtual bool OnIterateAttributeValue( const CEconItemAttributeDefinition *pDefinition, attrib_value_t unValue ) OVERRIDE
		{
			if ( !pDefinition->IsHidden() )
			{
				VisibleDescriptionAttribute_t attribute = { pDefinition, unValue };
				m_vecAttributes.AddToTail( attribute );
			}
			return true;
		}
		virtual bool OnIterateAttributeValue( const CEconItemAttributeDefinition *pDefinition, float flValue ) OVERRIDE
		{
			attrib_value_t unValue;
			V_memcpy( &unValue, &flValue, sizeof( unValue ) );
			return OnIterateAttributeValue( pDefinition, unValue );
		}
		virtual bool OnIterateAttributeValue( const CEconItemAttributeDefinition *, const CAttribute_String & ) OVERRIDE { return true; }
		virtual bool OnIterateAttributeValue( const CEconItemAttributeDefinition *, const Vector & ) OVERRIDE { return true; }
		CUtlVector< VisibleDescriptionAttribute_t > m_vecAttributes;
	};

	int __cdecl CompareDescriptionAttributes( const VisibleDescriptionAttribute_t *pA, const VisibleDescriptionAttribute_t *pB )
	{
		const int nEffect = pA->pDefinition->GetEffectType() - pB->pDefinition->GetEffectType();
		return nEffect ? nEffect : int( pA->pDefinition->GetDefinitionIndex() ) - int( pB->pDefinition->GetDefinitionIndex() );
	}

	// Official client_panorama.dll 1060D850: schema format, raw 32-bit storage,
	// localized template, then effect color. String/vector attributes are ignored.
	void AddDescriptionAttribute( CEconItemDescription *pDescription, CLocalizationProvider *pProvider, const VisibleDescriptionAttribute_t &attribute )
	{
		const CEconItemAttributeDefinition *pDefinition = attribute.pDefinition;
		const char *pszFormat = pDefinition->GetDescriptionString();
		const locchar_t *pFormat = pszFormat ? pProvider->Find( pszFormat ) : NULL;
		if ( !pFormat )
			return;

		float flValue;
		V_memcpy( &flValue, &attribute.unValue, sizeof( flValue ) );
		locchar_t wszValue[ 512 ] = {};
		switch ( pDefinition->GetDescriptionFormat() )
		{
		case ATTDESCFORM_VALUE_IS_PERCENTAGE:
		case ATTDESCFORM_VALUE_IS_INVERTED_PERCENTAGE:
			flValue = pDefinition->GetDescriptionFormat() == ATTDESCFORM_VALUE_IS_INVERTED_PERCENTAGE && flValue < 1.0f
				? ( 1.0f - flValue ) * 100.0f : flValue * 100.0f - 100.0f;
			AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), CLocalizedStringArg< float >( flValue ).GetLocArg() );
			break;
		case ATTDESCFORM_VALUE_IS_ADDITIVE:
		case ATTDESCFORM_VALUE_IS_REPLACE:
			if ( flValue == 0.0f && pDefinition->GetDefinitionIndex() != 80 )
				return;
			if ( pDefinition->IsStoredAsInteger() )
				AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), CLocalizedStringArg< uint32 >( attribute.unValue ).GetLocArg() );
			else
				AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), CLocalizedStringArg< float >( flValue ).GetLocArg() );
			break;
		case ATTDESCFORM_VALUE_IS_ADDITIVE_PERCENTAGE:
			AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), CLocalizedStringArg< float >( flValue * 100.0f ).GetLocArg() );
			break;
		case ATTDESCFORM_VALUE_IS_OR:
		case ATTDESCFORM_VALUE_IS_ACCOUNT_ID:
			// The official client's account-name cache contains empty names.
			break;
		case ATTDESCFORM_VALUE_IS_DATE:
			{
				static CSchemaAttributeDefHandle hDeploymentDate( "deployment date" ), hIssueDate( "issue date" );
				FormatDescriptionDate( pProvider, attribute.unValue, pDefinition == hDeploymentDate || pDefinition == hIssueDate, wszValue, ARRAYSIZE( wszValue ) );
			}
			break;
		case ATTDESCFORM_VALUE_IS_PARTICLE_INDEX:
			{
				char szToken[ 64 ];
				V_snprintf( szToken, sizeof( szToken ), "#Attrib_Particle%i", int( flValue ) );
				AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), pProvider->Find( szToken ) );
			}
			break;
		case ATTDESCFORM_VALUE_IS_COLOR:
			{
				const uint32 unColor = uint32( flValue );
				const CConstructLocalizedString color( pProvider, pProvider->Find( "#Econ_Color" ),
					uint32( ( unColor >> 16 ) & 255 ), uint32( ( unColor >> 8 ) & 255 ), uint32( unColor & 255 ) );
				AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), color );
			}
			break;
		case ATTDESCFORM_VALUE_IS_GAME_TIME:
			{
				const int nSeconds = int( flValue );
				const uint32 unSeconds = nSeconds < 0 ? uint32( -int64( nSeconds ) ) : uint32( nSeconds );
				V_snwprintf( wszValue, ARRAYSIZE( wszValue ), L"%ls%02u:%02u", nSeconds < 0 ? L"-" : L"", unSeconds / 60, unSeconds % 60 );
			}
			break;
		case ATTDESCFORM_VALUE_IS_MINS_AS_HOURS:
			{
				const int nMinutes = pDefinition->IsStoredAsInteger() ? int( attribute.unValue ) : int( flValue );
				if ( nMinutes <= 1 )
					return;
				const CConstructLocalizedString duration( pProvider,
					pProvider->Find( nMinutes > 120 ? "#Attrib_TimeLocalization_Hours" : "#Attrib_TimeLocalization_Minutes" ),
					uint32( nMinutes > 120 ? nMinutes / 60 : nMinutes ) );
				AppendDescriptionText( wszValue, ARRAYSIZE( wszValue ), duration );
			}
			break;
		case ATTDESCFORM_VALUE_IS_ITEM_DEF:
		default:
			return;
		}

		locchar_t wszLine[ 512 ] = {};
		pProvider->ConstructString( wszLine, sizeof( wszLine ), pFormat, 1, wszValue );
		const attrib_colors_t eColor = pDefinition->GetEffectType() == ATTRIB_EFFECT_POSITIVE ? ATTRIB_COL_POSITIVE
			: pDefinition->GetEffectType() == ATTRIB_EFFECT_NEGATIVE ? ATTRIB_COL_NEGATIVE : ATTRIB_COL_NEUTRAL;
		pDescription->AddLine( wszLine, eColor, kDescLineFlag_Attribute );
	}
}

void CEconItemDescription::AddLine( const locchar_t *pText, attrib_colors_t eColor, uint32 unMetaType )
{
	if ( !pText || !*pText )
		return;
	econ_item_description_line_t line;
	line.eColor = eColor;
	line.unMetaType = unMetaType;
	line.sText = pText;
	line.un64FauxItemId = INVALID_ITEM_ID;
	line.bOwned = false;
	m_vecDescLines.AddToTail( line );
}

void CEconItemDescription::AddEmptyLine()
{
	if ( m_vecDescLines.Count() && m_vecDescLines.Tail().unMetaType != kDescLineFlag_Empty )
		AddLine( L" ", ATTRIB_COL_NEUTRAL, kDescLineFlag_Empty );
}

void CEconItemDescription::AddLocalizedLine( CLocalizationProvider *pProvider, const char *pszToken, attrib_colors_t eColor, uint32 unMetaType )
{
	if ( !pszToken || !*pszToken )
		return;
	const locchar_t *pText = pProvider->Find( pszToken );
	if ( pText && *pText )
		AddLine( pText, eColor, unMetaType );
	else if ( *pszToken != '#' )
	{
		CUtlConstStringBase< locchar_t > text;
		pProvider->ConvertUTF8ToLocchar( pszToken, &text );
		AddLine( text.Get(), eColor, unMetaType );
	}
}

void CEconItemDescription::GenerateBaseDescription( CLocalizationProvider *pProvider, const IEconItemInterface *pItem )
{
	// Official client_panorama.dll 10609E50: custom text overrides this section.
	const char *pszCustom = pItem->GetCustomDesc();
	if ( pszCustom && *pszCustom && pItem->GetQuality() != AE_TOURNAMENT )
	{
		locchar_t wszCustom[ 256 ] = {}, wszQuoted[ 256 ] = {};
		pProvider->ConvertUTF8ToLocchar( pszCustom, wszCustom, sizeof( wszCustom ) );
		AppendDescriptionText( wszQuoted, ARRAYSIZE( wszQuoted ), L"''" );
		AppendDescriptionText( wszQuoted, ARRAYSIZE( wszQuoted ), wszCustom );
		AppendDescriptionText( wszQuoted, ARRAYSIZE( wszQuoted ), L"''" );
		AddLine( wszQuoted, ATTRIB_COL_NEUTRAL, kDescLineFlag_Desc );
		return;
	}

	const CEconItemDefinition *pDefinition = pItem->GetItemDefinition();
	if ( !pDefinition )
		return;
	locchar_t wszDescription[ 2048 ] = {};
	LocalizeDescriptionText( pProvider, pDefinition->GetItemDesc(), wszDescription, ARRAYSIZE( wszDescription ) );
	if ( pItem->GetCustomPaintKitIndex() > 0 )
	{
		if ( const CPaintKit *pPaint = GetItemSchema()->GetPaintKitDefinition( pItem->GetCustomPaintKitIndex() ) )
		{
			locchar_t wszPaint[ 2048 ] = {};
			LocalizeDescriptionText( pProvider, pPaint->sDescriptionString.String(), wszPaint, ARRAYSIZE( wszPaint ) );
			AppendDescriptionText( wszDescription, ARRAYSIZE( wszDescription ), L" " );
			AppendDescriptionText( wszDescription, ARRAYSIZE( wszDescription ), wszPaint );
		}
	}
	if ( wszDescription[ 0 ] )
	{
		AddLine( wszDescription, ATTRIB_COL_NEUTRAL, kDescLineFlag_Desc );
		AddEmptyLine();
	}

	if ( Helper_IsSticker( pDefinition ) || Helper_IsSpray( pDefinition ) )
	{
		const uint32 unSticker = pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 );
		if ( const CStickerKit *pSticker = unSticker ? GetItemSchema()->GetStickerKitDefinition( unSticker ) : NULL )
		{
			AddLine( pProvider->Find( pSticker->sDescriptionString.String() ), ATTRIB_COL_NEUTRAL, kDescLineFlag_Desc );
			AddEmptyLine();
		}
	}
	static CSchemaItemDefHandle hMusicKit( "musickit" ), hMusicKitDefault( "musickit_default" );
	static CSchemaAttributeDefHandle hMusicID( "music id" );
	uint32 unMusicID = 0;
	if ( ( pDefinition == hMusicKit || pDefinition == hMusicKitDefault ) && pItem->FindAttribute( hMusicID, &unMusicID ) )
	{
		if ( const CEconMusicDefinition *pMusic = GetItemSchema()->GetMusicDefinition( unMusicID ) )
		{
			AddLine( pProvider->Find( pMusic->GetDescription() ), ATTRIB_COL_NEUTRAL, kDescLineFlag_Desc );
			AddEmptyLine();
		}
	}
}

void CEconItemDescription::GenerateName( CLocalizationProvider *pProvider, const IEconItemInterface *pItem )
{
	// Official client_panorama.dll 10609030 / 10609790 and variant helpers 10608C10..10608D70.
	const CEconItemDefinition *pDefinition = pItem->GetItemDefinition();
	locchar_t wszBase[ 128 ] = {}, wszQuality[ 128 ] = {}, wszCraft[ 128 ] = {}, wszName[ 128 ] = {};
	const char *pszBaseToken = pDefinition->GetItemBaseName();
	LocalizeDescriptionText( pProvider, pszBaseToken ? pszBaseToken : "Unknown Item", wszBase, ARRAYSIZE( wszBase ) );
	const EEconItemQuality eQuality = EEconItemQuality( pItem->GetQuality() );
	if ( eQuality != AE_NORMAL )
	{
		const char *pszQualityToken = EconQuality_GetLocalizationString( eQuality );
		if ( eQuality == AE_UNIQUE )
		{
			if ( pDefinition->HasProperName() )
				AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), pProvider->Find( "TF_Unique_Prepend_Proper" ) );
		}
		else if ( pszQualityToken )
			AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), pProvider->Find( pszQualityToken ) );

		static CSchemaAttributeDefHandle hScoreType( "kill eater score type" );
		uint32 unScoreType = ~uint32( 0 );
		if ( pItem->FindAttribute( hScoreType, &unScoreType ) && unScoreType != ~uint32( 0 ) )
		{
			if ( const locchar_t *pStatTrak = pProvider->Find( "#KillEaterRank0" ) )
			{
				if ( eQuality == AE_UNUSUAL )
					AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), L" " );
				else
					wszQuality[ 0 ] = 0;
				AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), pStatTrak );
			}
		}
	}

	static CSchemaAttributeDefHandle hCraftIndex( "unique craft index" );
	uint32 unCraftIndex = 0;
	const locchar_t *pCraftFormat = pProvider->Find( "ItemNameCraftNumberFormat" );
	if ( pCraftFormat && pItem->FindAttribute( hCraftIndex, &unCraftIndex ) && unCraftIndex >= 1 && unCraftIndex <= 100 )
	{
		locchar_t wszNumber[ 16 ];
		V_snwprintf( wszNumber, ARRAYSIZE( wszNumber ), L"%u", unCraftIndex );
		pProvider->ConstructString( wszCraft, sizeof( wszCraft ), pCraftFormat, 1, wszNumber );
	}
	const locchar_t *pNameFormat = pProvider->Find( eQuality == AE_NORMAL || eQuality == AE_UNIQUE ? "ItemNameUniqueFormat" : "ItemNameWithQualityFormat" );
	if ( pNameFormat )
		pProvider->ConstructString( wszName, sizeof( wszName ), pNameFormat, 3, wszQuality, wszBase, wszCraft );
	else
		AppendDescriptionText( wszName, ARRAYSIZE( wszName ), L"Unknown Item" );

	const char *pszVariant = NULL;
	const locchar_t *pDefaultMusicVariant = NULL;
	const bool bStickerOrSpray = Helper_IsSticker( pDefinition ) || Helper_IsSpray( pDefinition );
	uint32 unStickerID = 0;
	if ( bStickerOrSpray )
	{
		unStickerID = pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 );
		if ( const CStickerKit *pSticker = unStickerID ? GetItemSchema()->GetStickerKitDefinition( unStickerID ) : NULL )
			pszVariant = pSticker->sItemName.String();
	}
	else
	{
		static CSchemaItemDefHandle hMusicKit( "musickit" ), hMusicKitDefault( "musickit_default" );
		static CSchemaAttributeDefHandle hMusicID( "music id" );
		if ( pDefinition == hMusicKit || pDefinition == hMusicKitDefault )
		{
			uint32 unMusicID = 0;
			if ( pItem->FindAttribute( hMusicID, &unMusicID ) )
				if ( const CEconMusicDefinition *pMusic = GetItemSchema()->GetMusicDefinition( unMusicID ) )
				{
					pszVariant = pMusic->GetNameLocToken();
					// Local 2019 localization lacks the second default recording token.
					if ( !V_strcmp( pMusic->GetName(), "valve_csgo_01" ) ) pDefaultMusicVariant = L"CS:GO (2012)";
					else if ( !V_strcmp( pMusic->GetName(), "valve_csgo_02" ) ) pDefaultMusicVariant = L"CS:GO (2014)";
				}
		}
		else if ( pItem->GetCustomPaintKitIndex() > 0 )
		{
			if ( const CPaintKit *pPaint = GetItemSchema()->GetPaintKitDefinition( pItem->GetCustomPaintKitIndex() ) )
				pszVariant = pPaint->sDescriptionTag.String();
		}
	}
	if ( pszVariant )
	{
		locchar_t wszPrevious[ 128 ];
		V_wcsncpy( wszPrevious, wszName, sizeof( wszPrevious ) );
		const locchar_t *pVariant = pDefaultMusicVariant ? pDefaultMusicVariant : pProvider->Find( pszVariant );
		pProvider->ConstructString( wszName, sizeof( wszName ), L"%s1 | %s2", 2, wszPrevious, pVariant ? pVariant : L"" );
	}
	if ( bStickerOrSpray && unStickerID )
	{
		static CSchemaAttributeDefHandle hSprayTint( "spray tint id" );
		uint32 unTint = 0;
		if ( pItem->FindAttribute( hSprayTint, &unTint ) && unTint )
		{
			char szToken[ 64 ];
			V_snprintf( szToken, sizeof( szToken ), "#Attrib_SprayTintValue_%u", uint8( unTint ) );
			locchar_t wszPrevious[ 128 ];
			V_wcsncpy( wszPrevious, wszName, sizeof( wszPrevious ) );
			const locchar_t *pTint = pProvider->Find( szToken );
			pProvider->ConstructString( wszName, sizeof( wszName ), L"%s1 (%s2)", 2, wszPrevious, pTint ? pTint : L"" );
		}
	}
	AddLine( wszName, ATTRIB_COL_LEVEL, kDescLineFlag_NameUncustomized );
	const char *pszCustomName = pItem->GetCustomName();
	if ( pszCustomName && *pszCustomName )
	{
		locchar_t wszCustom[ 128 ] = {};
		pProvider->ConvertUTF8ToLocchar( pszCustomName, wszCustom, sizeof( wszCustom ) );
		wszName[ 0 ] = 0;
		AppendDescriptionText( wszName, ARRAYSIZE( wszName ), L"''" );
		AppendDescriptionText( wszName, ARRAYSIZE( wszName ), wszCustom );
		AppendDescriptionText( wszName, ARRAYSIZE( wszName ), L"''" );
	}
	AddLine( wszName, ATTRIB_COL_LEVEL, kDescLineFlag_Name );
}

void CEconItemDescription::GenerateTypeAndStatTrak( CLocalizationProvider *pProvider, const IEconItemInterface *pItem )
{
	// Official client_panorama.dll 106098B0. The explanatory StatTrak lines are
	// Misc, visible in the normal tooltip; these are not the separate scorecard block.
	const CEconItemDefinition *pDefinition = pItem->GetItemDefinition();
	const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinition( pItem->GetRarity() );
	const EEconItemQuality eQuality = EEconItemQuality( pItem->GetQuality() );
	const CEconItemQualityDefinition *pQuality = GetItemSchema()->GetQualityDefinition( eQuality );
	if ( !pRarity || !pQuality )
		return;
	const locchar_t *pType = pProvider->Find( pDefinition->GetItemTypeName() );
	if ( !pType )
		pType = pProvider->Find( "Unknown_Item_Type" );
	const locchar_t *pRarityName = pProvider->Find( StringHasPrefix( pDefinition->GetDefinitionName(), "weapon_" ) ? pRarity->GetWepLocKey() : pRarity->GetLocKey() );
	locchar_t wszLine[ 512 ] = {};
	if ( eQuality == AE_NORMAL || eQuality == AE_UNIQUE )
	{
		if ( const locchar_t *pFormat = pProvider->Find( "RarityTypeDesc" ) )
			pProvider->ConstructString( wszLine, sizeof( wszLine ), pFormat, 2, pRarityName ? pRarityName : L"", pType ? pType : L"" );
		AddLine( wszLine, pRarity->GetAttribColor(), kDescLineFlag_Type );
		return;
	}

	locchar_t wszQuality[ 256 ] = {};
	AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), pProvider->Find( pQuality->GetName() ) );
	static CSchemaAttributeDefHandle hScoreType( "kill eater score type" ), hScore( "kill eater" );
	uint32 unScoreType = ~uint32( 0 );
	const locchar_t *pStatTrak = pProvider->Find( "#KillEaterRank0" );
	const bool bStatTrak = pItem->FindAttribute( hScoreType, &unScoreType ) && unScoreType != ~uint32( 0 ) && pStatTrak;
	if ( bStatTrak )
	{
		if ( eQuality == AE_UNUSUAL )
			AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), L" " );
		else
			wszQuality[ 0 ] = 0;
		AppendDescriptionText( wszQuality, ARRAYSIZE( wszQuality ), pStatTrak );
	}
	if ( const locchar_t *pFormat = pProvider->Find( "ItemTypeDescKillEater" ) )
		pProvider->ConstructString( wszLine, sizeof( wszLine ), pFormat, 3, wszQuality, pRarityName ? pRarityName : L"", pType ? pType : L"" );
	AddLine( wszLine, pRarity->GetAttribColor(), kDescLineFlag_Type );
	if ( !bStatTrak )
		return;
	AddLocalizedLine( pProvider, "Attrib_KillEater", ATTRIB_COL_POSITIVE, kDescLineFlag_Misc );
	AddEmptyLine();
	uint32 unScore = 0;
	pItem->FindAttribute( hScore, &unScore );
	const char *pszEvent = GetItemSchema()->GetKillEaterScoreTypeLocString( unScoreType );
	if ( pszEvent )
	{
		char szToken[ 128 ];
		V_snprintf( szToken, sizeof( szToken ), unScore ? "#KillEaterEventType_%s" : "#KillEaterDescriptionNotice_%s", pszEvent );
		const locchar_t *pEvent = pProvider->Find( szToken );
		if ( unScore )
		{
			const CConstructLocalizedString scoreLine( pProvider, pProvider->Find( "ItemTypeDescKillEaterAlt" ), unScore, pEvent ? pEvent : L"" );
			AddLine( scoreLine, ATTRIB_COL_STRANGE, kDescLineFlag_Misc );
		}
		else
			AddLine( pEvent, ATTRIB_COL_STRANGE, kDescLineFlag_Misc );
	}
	AddEmptyLine();
}

void CEconItemDescription::GenerateDescriptionLines( CLocalizationProvider *pProvider, const IEconItemInterface *pItem )
{
	m_vecDescLines.RemoveAll();
	if ( !pItem || !pItem->GetItemDefinition() || !pItem->GetItemDefinition()->GetDefinitionIndex() )
		return;
	GenerateName( pProvider, pItem );
	GenerateTypeAndStatTrak( pProvider, pItem );
	GenerateBaseDescription( pProvider, pItem );
	CVisibleDescriptionAttributes attributes;
	pItem->IterateAttributes( &attributes );
	attributes.m_vecAttributes.Sort( CompareDescriptionAttributes );
	if ( attributes.m_vecAttributes.Count() )
		AddEmptyLine();
	FOR_EACH_VEC( attributes.m_vecAttributes, i )
		AddDescriptionAttribute( this, pProvider, attributes.m_vecAttributes[ i ] );

	// Still missing official specialized sections: quest-specific names, scorecards,
	// collections/sets, loot lists, quests, restrictions and tournament provenance.
	// Keep them as missing sections rather than fabricating text or ownership.
}

void FormatEconItemDescriptionHTML( const IEconItemDescription &description, locchar_t *pOutput, int nOutputChars, uint32 unMetaMask )
{
	if ( !pOutput || nOutputChars <= 0 )
		return;
	pOutput[ 0 ] = 0;
	bool bStarted = false;
	for ( uint32 i = 0; i < description.GetLineCount(); ++i )
	{
		const econ_item_description_line_t &line = description.GetLine( i );
		if ( !( line.unMetaType & unMetaMask ) || ( line.unMetaType & ( kDescLineFlag_Name | kDescLineFlag_Type | kDescLineFlag_NameUncustomized ) )
			|| ( ( line.unMetaType & kDescLineFlag_Scorecard ) && !( unMetaMask & kDescLineFlag_Scorecard ) ) )
			continue;
		const locchar_t *pText = line.sText.Get();
		if ( !bStarted )
		{
			const locchar_t *pFirst = pText;
			while ( *pFirst == L' ' || *pFirst == L'\t' || *pFirst == L'\r' || *pFirst == L'\n' )
				++pFirst;
			if ( !*pFirst )
				continue;
			bStarted = true;
		}
		locchar_t wszColor[ 32 ] = {};
		GLocalizationProvider()->ConvertUTF8ToLocchar( GetHexColorForAttribColor( line.eColor ), wszColor, sizeof( wszColor ) );
		AppendDescriptionText( pOutput, nOutputChars, L"<font color='" );
		AppendDescriptionText( pOutput, nOutputChars, wszColor );
		AppendDescriptionText( pOutput, nOutputChars, L"'>" );
		AppendDescriptionText( pOutput, nOutputChars, pText );
		// Official client_panorama.dll 10530AA0 retains this closing bold tag.
		AppendDescriptionText( pOutput, nOutputChars, L"</font></b><br>" );
	}
}
#endif // CLIENT_DLL
