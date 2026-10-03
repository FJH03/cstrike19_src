//========= Copyright � 1996-2003, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "econ_item_inventory.h"
#include "vgui/ILocalize.h"
#include "tier3/tier3.h"
#include "econ_item_system.h"
#include "econ_item.h"
#include "econ_gcmessages.h"
#include "shareddefs.h"
#include "filesystem.h"
#include "econ/econ_coupons.h"
#include "econ/econ_item_view_helpers.h"
#include "cdll_int.h"

#include "cs_econ_item_string_table.h"
#include "econ_game_account_client.h"

#ifdef CLIENT_DLL
#include <igameevents.h>
#include "ienginevgui.h"
#include "clientmode_csnormal.h"
#else
#include "props_shared.h"
#include "basemultiplayerplayer.h"
#endif

#if defined( CSTRIKE15 )
#include "cs_gamerules.h"
#endif

#if defined(TF_CLIENT_DLL) || defined(TF_DLL)
#include "tf_gcmessages.h"
#include "tf_duel_summary.h"
#include "econ_contribution.h"
#include "tf_player_info.h"
#include "econ/econ_claimcode.h"
#endif

#if defined(TF_DLL) && defined(GAME_DLL)
#include "tf_gc_api.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

#ifdef _DEBUG
ConVar item_inventory_debug( "item_inventory_debug", "0", FCVAR_REPLICATED | FCVAR_CHEAT );
#endif

#ifdef CLIENT_DLL
extern ConVar econ_debug_loadout_ui;
#endif

#ifdef USE_DYNAMIC_ASSET_LOADING
//extern ConVar item_dynamicload;
#endif

#ifdef _DEBUG
#ifdef CLIENT_DLL
ConVar item_debug_clientacks( "item_debug_clientacks", "0", FCVAR_CLIENTDLL );
#endif
#endif // _DEBUG

// Result codes strings for GC results.
const char* GCResultString[8] =
{
	"k_EGCMsgResponseOK",			// Request succeeded
	"k_EGCMsgResponseDenied",		// Request denied
	"k_EGCMsgResponseServerError",	// Request failed due to a temporary server error
	"k_EGCMsgResponseTimeout",		// Request timed out
	"k_EGCMsgResponseInvalid",		// Request was corrupt
	"k_EGCMsgResponseNoMatch",		// No item definition matched the request
	"k_EGCMsgResponseUnknownError",	// Request failed with an unknown error
	"k_EGCMsgResponseNotLoggedOn",	// Client not logged on to steam
};


#ifdef CLIENT_DLL

extern char g_szGeneratingTradingIconPath[ MAX_PATH ];
int g_nGeneratingTradingIconSpew = -1;

void CInventoryItemUpdateManager::Update( float frametime )
{
		// Update items that need fixup
	m_fixupListMutex.Lock();

	FOR_EACH_VEC_BACK( m_fixupList, i )
	{
		CEconItemView &item = *m_fixupList[ i ];
		item.FinishLoadCachedInventoryImage( item.m_inventoryImageRgba.Base(), item.m_nNumAsyncReadBytes, item.m_asyncStatus );
		m_fixupList.Remove( i );
	}

	m_fixupListMutex.Unlock();

	// If we're not generating new trading icons, process all items needing an update now instead of one every 30-100ms or so.
	if ( StringIsEmpty( g_szGeneratingTradingIconPath ) )
	{
		FOR_EACH_VEC_BACK( m_ManagedItems, i )
		{
			CEconItemView *pItemView = m_ManagedItems[ i ];
			if ( pItemView->Update() == false )
				m_ManagedItems.Remove( i );
		}
	}
	else
	{
		int nTail = m_ManagedItems.Count() - 1;
		if ( nTail < 0 )
		{
			g_nGeneratingTradingIconSpew = -1;
			return;
		}

		CEconItemView *pItemView = m_ManagedItems[ nTail ];

		const CPaintKit *pPaintKit = pItemView->GetCustomPaintKit();
		if ( pPaintKit )
		{
			if ( g_nGeneratingTradingIconSpew == -1 || g_nGeneratingTradingIconSpew > m_ManagedItems.Count() )
			{
				g_nGeneratingTradingIconSpew = m_ManagedItems.Count();
				DevMsg( "Generating icon [%s]%s, %i remaining!\n", pPaintKit->sName.Get(), pItemView->GetItemDefinition()->GetDefinitionName(), m_ManagedItems.Count() );
			}
		}

		m_ManagedItems.Remove( nTail );

		pItemView->Update();
	}
}

CInventoryItemUpdateManager g_InventoryItemUpdateManager;


#endif // #ifdef CLIENT_DLL

// Inventory Less function.
// Used to sort the inventory items into their positions.
bool CInventoryListLess::Less( CEconItemView* const &src1, CEconItemView *const &src2, void *pCtx )
{
	int iPos1 = src1->GetInventoryPosition();
	int iPos2 = src2->GetInventoryPosition();

	// Context can be specified to point to a func that extracts the position from the backend position.
	// Necessary if your inventory packs a bunch of info into the position instead of using it just as a position.
	if ( pCtx )
	{
		CPlayerInventory *pInv = (CPlayerInventory*)pCtx;
		iPos1 = pInv->ExtractInventorySortPosition( iPos1 );
		iPos2 = pInv->ExtractInventorySortPosition( iPos2 );
	}

	if ( iPos1 < iPos2 )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CInventoryManager::CInventoryManager( void )
#ifdef CLIENT_DLL
	: m_mapPersonaNamesCache( DefLessFunc( uint32 ) ),
	  m_mapPredictedFilledSlots( DefLessFunc( uint32 ) )
#endif
{
#ifdef CLIENT_DLL
	m_iPredictedDiscards = 0;
	m_bIsBatchingPositions = false;
#endif
}

//-----------------------------------------------------------------------------
CInventoryManager::~CInventoryManager()
{
	m_pTempReferenceItems.PurgeAndDeleteElements();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::RegisterPlayerInventory( CPlayerInventory *pInventory, IInventoryUpdateListener *pListener /* = NULL */, CSteamID* pSteamID )
{
	// If we haven't seen this inventory before, register it
	bool bFound = false;
	for ( int i = 0; i < m_pInventories.Count(); i++ )
	{
		if ( m_pInventories[i].pInventory == pInventory )
		{
			bFound = true;
			break;
		}
	}

	if ( !bFound )
	{
		int iIdx = m_pInventories.AddToTail();
		m_pInventories[iIdx].pInventory = pInventory;
		m_pInventories[iIdx].pListener = pListener;

		if ( pSteamID )
		{
			SOID_t ownerSOID = GetSOIDFromSteamID( *pSteamID );
			pInventory->SetOwner( ownerSOID );
		}

		if ( pListener )
		{
			pInventory->AddListener( pListener );
		}
	}	
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::SteamRequestInventory( CPlayerInventory *pInventory, CSteamID pSteamID, IInventoryUpdateListener *pListener )
{
	RegisterPlayerInventory( pInventory, pListener, &pSteamID );

	pInventory->RequestInventory( pSteamID );	
}


//-----------------------------------------------------------------------------
// Purpose: Called when a gameserver connects to steam.
//-----------------------------------------------------------------------------
void CInventoryManager::GameServerSteamAPIActivated()
{
#if defined(TF_DLL) && defined(GAME_DLL)
	GameCoordinator_NotifyGameState();
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CPlayerInventory *CInventoryManager::GetInventoryForAccount( uint32 iAccountID )
{
	FOR_EACH_VEC( m_pInventories, i )
	{
		CPlayerInventory* pInventory = m_pInventories[i].pInventory;
		if ( GetSteamIDFromSOID( pInventory->GetOwner() ).GetAccountID() == iAccountID )
			return m_pInventories[i].pInventory;
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::DeregisterInventory( CPlayerInventory *pInventory )
{
	int iCount = m_pInventories.Count();
	for ( int i = iCount-1; i >= 0; i-- )
	{
		if ( m_pInventories[i].pInventory == pInventory )
		{
			m_pInventories.Remove(i);
		}
	}
}


#ifdef CLIENT_DLL

void CInventoryManager::DestroyPlayerInventoryObject( CPlayerInventory *pPlayerInventory ) const
{
	if ( pPlayerInventory )
	{
		pPlayerInventory->Shutdown();
	}

	delete pPlayerInventory;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::UpdateLocalInventory( void )
{
	if ( steamapicontext->SteamUser() && GetLocalInventory() )
	{
		CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();
		SteamRequestInventory( GetLocalInventory(), steamID );
	}	
}
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CInventoryManager::Init( void )
{
	REG_SHARED_OBJECT_SUBCLASS( CEconItem );
	REG_SHARED_OBJECT_SUBCLASS( CEconDefaultEquippedDefinitionInstanceClient );
	REG_SHARED_OBJECT_SUBCLASS( CEconPersonaDataPublic );

#if defined (CLIENT_DLL)
	REG_SHARED_OBJECT_SUBCLASS( CEconGameAccountClient );

	REG_SHARED_OBJECT_SUBCLASS( CEconCoupon );

	// Make sure the cache directory exists
	g_pFullFileSystem->CreateDirHierarchy( ECON_ITEM_GENERATED_ICON_DIR, "DEFAULT_WRITE_PATH" );
#endif

#if defined(GAME_DLL)
	// CEconPersonaDataPublic used to be only for game servers, but now sent to owner too
#endif

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::PostInit( void )
{
	// Initialize the item system.
	ItemSystem()->Init();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::PreInitGC()
{
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::PostInitGC()
{
#ifdef CLIENT_DLL
	// The client immediately loads the local player's inventory
	UpdateLocalInventory();
#endif
}


//-----------------------------------------------------------------------------
void CInventoryManager::Shutdown()
{
	int nInventoryCount = m_pInventories.Count();
	for ( int iInventory = 0; iInventory < nInventoryCount; ++iInventory )
	{
		CPlayerInventory *pInventory = m_pInventories[iInventory].pInventory;
		if ( pInventory )
		{
			pInventory->SOClear();
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::LevelInitPreEntity()
{
	// Throw out any testitem definitions
	for ( int i = 0; i < TESTITEM_DEFINITIONS_COUNT; i++ )
	{
		int iNewDef = TESTITEM_DEFINITIONS_BEGIN_AT + i;
		ItemSystem()->GetItemSchema()->ItemTesting_DiscardTestDefinition( iNewDef );
	}

	// Precache all item models we've got
#ifdef GAME_DLL
	CUtlVector<const char *> vecPrecacheStrings;
#endif // GAME_DLL
	const CEconItemSchema::ItemDefinitionMap_t& mapItemDefs = ItemSystem()->GetItemSchema()->GetItemDefinitionMap();
	FOR_EACH_MAP_FAST( mapItemDefs, iterDefs )
	{
		CEconItemDefinition *pData = mapItemDefs[ iterDefs ];

		pData->SetHasBeenLoaded( true );

#ifdef GAME_DLL
		bool bDynamicLoad = false;

#ifdef USE_DYNAMIC_ASSET_LOADING
		bDynamicLoad = true;//item_dynamicload.GetBool();
#endif // USE_DYNAMIC_ASSET_LOADING

		// Robin: Don't precache all assets up front.
		bDynamicLoad = true;

		pData->GeneratePrecacheModelStrings( bDynamicLoad, &vecPrecacheStrings );

		// Precache the models and the gibs for everything the definition requested.
		FOR_EACH_VEC( vecPrecacheStrings, i )
		{
			// Ignore any objects which requested an empty precache string for whatever reason.
			if ( vecPrecacheStrings[i] && vecPrecacheStrings[i][0] )
			{
				int iModelIndex = CBaseEntity::PrecacheModel( vecPrecacheStrings[i] );
				PrecacheGibsForModel( iModelIndex );
			}
		}

		vecPrecacheStrings.RemoveAll();

		pData->GeneratePrecacheSoundStrings( &vecPrecacheStrings );

		// Precache the sounds for everything
		FOR_EACH_VEC( vecPrecacheStrings, i )
		{
			// Ignore any objects which requested an empty precache string for whatever reason.
			if ( vecPrecacheStrings[i] && vecPrecacheStrings[i][0] )
			{
				CBaseEntity::PrecacheScriptSound( vecPrecacheStrings[i] );
			}
		}

		vecPrecacheStrings.RemoveAll();

		pData->GeneratePrecacheEffectStrings( &vecPrecacheStrings );

		// Precache the sounds for everything
		FOR_EACH_VEC( vecPrecacheStrings, i )
		{
			// Ignore any objects which requested an empty precache string for whatever reason.
			if ( vecPrecacheStrings[i] && vecPrecacheStrings[i][0] )
			{
				PrecacheParticleSystem( vecPrecacheStrings[i] );
			}
		}

		vecPrecacheStrings.RemoveAll();
#endif //#ifdef GAME_DLL

#if defined(CSTRIKE15) && ( defined( CLIENT_DLL ) || defined( GAME_DLL ) )
		const char *szSlot = pData->GetRawDefinition()->GetString("item_slot");
		if ( szSlot && (
			!V_stricmp( szSlot, "secondary" ) ||
			!V_stricmp( szSlot, "smg" ) ||
			!V_stricmp( szSlot, "heavy" ) ||
			!V_stricmp( szSlot, "rifle" )
			) )
		{
			extern void GenerateWeaponRecoilPatternForItemDefinition( item_definition_index_t idx );
			GenerateWeaponRecoilPatternForItemDefinition( pData->GetDefinitionIndex() );
		}
#endif
	}

	// We reset the cached attribute class strings, since it's invalidated by level changes
	ItemSystem()->ResetAttribStringCache();

#ifdef GAME_DLL
	ItemSystem()->ReloadWhitelist();
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::LevelShutdownPostEntity()
{
	// We reset the cached attribute class strings, since it's invalidated by level changes
	ItemSystem()->ResetAttribStringCache();
}

#ifdef CLIENT_DLL

void CInventoryManager::ClearLocalInventoryImages( const CCommand &args )
{
	CPlayerInventory *pInventory = GetLocalInventory();
	if ( !pInventory )
		return;

	for ( int i = 0; i < pInventory->GetItemCount(); i++ )
	{
		CEconItemView *pItem = pInventory->GetItem(i);
		if ( pItem )
		{
			pItem->ClearInventoryImageRgba();
		}
	}
}

void CInventoryManager::InsertMaterialGenerationJob( CEconItemView *pItemView )
{
	g_InventoryItemUpdateManager.AddItemView( pItemView );
}

void CInventoryManager::OnDestroyEconItemView( CEconItemView *pItemView )
{
	g_InventoryItemUpdateManager.RemoveItemView( pItemView );
}

#endif


//-----------------------------------------------------------------------------
// Purpose: Lets the client know that we're now connected to the GC
//-----------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CInventoryManager::SendGCConnectedEvent( void )
{
	IGameEvent *event = gameeventmanager->CreateEvent( "gc_connected" );
	if ( event )
	{
		gameeventmanager->FireEventClientSide( event );
	}
}
#endif
 
CEconItemView* CInventoryManager::LeakyCreateReferenceEconItem( item_definition_index_t iDefIndex, int iPaintIndex, uint8 ub1 )
{
	int iNewItem = m_pTempReferenceItems.AddToTail( new CEconItemView );
	CEconItemView *pItemView = m_pTempReferenceItems[iNewItem];

	pItemView->Init( iDefIndex, AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );

#ifdef CLIENT_DLL
	static CSchemaItemDefHandle hItemDefSticker( "sticker" );
	static CSchemaItemDefHandle hItemDefSpray( "spray" );
	static CSchemaItemDefHandle hItemDefSprayPaint( "spraypaint" );

	static CSchemaItemDefHandle hItemDefQuest( "quest" );
	static CSchemaAttributeDefHandle pAttr_QuestID( "quest id" );

	static CSchemaItemDefHandle hItemDefMusicKit( "musickit" );
	static CSchemaAttributeDefHandle pAttr_MusicID( "music id" );
#endif

	if ( !pItemView->IsValid() )
		return NULL;

	if ( iPaintIndex > 0 )
	{
#ifdef CLIENT_DLL
		if ( ( hItemDefSticker && iDefIndex == hItemDefSticker->GetDefinitionIndex() )
			|| ( hItemDefSpray && iDefIndex == hItemDefSpray->GetDefinitionIndex() )
			|| ( hItemDefSprayPaint && iDefIndex == hItemDefSprayPaint->GetDefinitionIndex() ) )
		{
			float flStickerID = *( ( float* )&iPaintIndex );
			pItemView->SetOrAddAttributeValueByName( "sticker slot 0 id", flStickerID );

			if ( ub1 )
			{
				uint32 ub1_32 = ub1;
				float flub1_fl = *( ( float* )&ub1_32 );
				pItemView->SetOrAddAttributeValueByName( "spray tint id", flub1_fl );
			}

			const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( iDefIndex );
			const CStickerKit *pStickerKit = GetItemSchema()->GetStickerKitDefinition( iPaintIndex );

			pItemView->SetItemRarityOverride( EconRarity_CombinedItemAndPaintRarity( pItemDef->GetRarity(), pStickerKit->nRarity ) );
		}
		// QUESTS ( the paint index is the quest id )
		else if ( hItemDefQuest && pAttr_QuestID && iDefIndex == hItemDefQuest->GetDefinitionIndex() )
		{
			int iQuestID = iPaintIndex;

			if ( iQuestID )
			{
				// NOTE: Only works for non-event quests (which always have cycle index 0)
				// TODO: If we care about cycle index, we could cram it into ub1 for our caller?
				uint32 numPointsRemaining = 0;
				uint32 numPointsUncommitted = 0;
				if ( BGetPlayerQuestIdPointsRemaining( iQuestID, /* 0, */ numPointsRemaining, numPointsUncommitted ) && numPointsRemaining )
				{
					float flPointsRemaining = *( ( float* )&numPointsRemaining );
					pItemView->SetOrAddAttributeValueByName( "quest points remaining", flPointsRemaining );

					float flPointsUncommitted = *( ( float* )&numPointsUncommitted );
					pItemView->SetOrAddAttributeValueByName( "operation points", flPointsUncommitted );
				}

				float flQuestID = *( ( float* )&iQuestID );
				pItemView->SetOrAddAttributeValueByName( "quest id", flQuestID );
			}

			pItemView->SetItemRarityOverride( 1 ); // TODO: different missions rarity?
		}
		else if ( hItemDefMusicKit && pAttr_MusicID && iDefIndex == hItemDefMusicKit->GetDefinitionIndex() )
		{
			if ( iPaintIndex )
			{
				float flMusicID = *( ( float* )&iPaintIndex );
				pItemView->SetOrAddAttributeValueByName( "music id", flMusicID );

				if ( ub1 )
				{	// This is how StatTrak Music Kits are made
					Assert( ub1 == AE_STRANGE );
					pItemView->SetItemQualityOverride( ub1 );
				}
			}
		}
		else
		{
			pItemView->SetOrAddAttributeValueByName( "set item texture prefab", iPaintIndex );

			const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( iDefIndex );

			AssertMsg1( pItemDef, "Failed to get item definition for index: %i\n", iDefIndex );
			if ( !pItemDef )
				return NULL;

			const CPaintKit *pPaintKit = GetItemSchema()->GetPaintKitDefinition( iPaintIndex );

			AssertMsg1( pPaintKit, "Failed to get paintkit definition for index: %i\n", iPaintIndex );
			if ( !pPaintKit )
				return NULL;

			pItemView->SetItemRarityOverride( EconRarity_CombinedItemAndPaintRarity( pItemDef->GetRarity(), pPaintKit->nRarity ) );
		}

		InsertMaterialGenerationJob( pItemView );
#else // !CLIENTDLL
		return NULL; // no painted reference objects on server
#endif // #ifdef CLIENT_DLL
	}
	else
	{
#ifdef CLIENT_DLL
		if ( pItemView->GetItemDefinition() && !pItemView->GetItemDefinition()->IsBaseItem() )
		{
			pItemView->SetItemRarityOverride( pItemView->GetItemDefinition()->GetRarity() );

			// Genuine collectibles will force the item quality
			uint8 unDefinitionQuality = pItemView->GetItemDefinition()->GetQuality();
			if ( unDefinitionQuality == AE_GENUINE )
			{
				pItemView->SetItemQualityOverride( unDefinitionQuality );
			}
		}
		else
		{
			pItemView->SetItemRarityOverride( 0 /* default aka stock */ );
		}
#endif
	}

	return pItemView;
}

void CInventoryManager::UnsafeRemoveReferenceEconItem( item_definition_index_t iDefIndex, int iPaintIndex, uint8 ub1 )
{
	static CSchemaItemDefHandle hItemDefSticker( "sticker" );
	static CSchemaItemDefHandle hItemDefSpray( "spray" );
	static CSchemaItemDefHandle hItemDefSprayPaint( "spraypaint" );
	static CSchemaAttributeDefHandle pAttr_SprayTintID( "spray tint id" );

	static CSchemaItemDefHandle hItemDefQuest( "quest" );
	static CSchemaAttributeDefHandle pAttr_QuestID( "quest id" );

	static CSchemaItemDefHandle hItemDefMusicKit( "musickit" );
	static CSchemaAttributeDefHandle pAttr_MusicID( "music id" );

	static CSchemaItemDefHandle hItemDefWearable( "wearable" );

	FOR_EACH_VEC( m_pTempReferenceItems, i )
	{
		CEconItemView *pItem = m_pTempReferenceItems[i];

		if ( pItem->GetItemIndex() == iDefIndex )
		{
			if ( ( hItemDefSticker && iDefIndex == hItemDefSticker->GetDefinitionIndex() )
				|| ( hItemDefSpray && iDefIndex == hItemDefSpray->GetDefinitionIndex() )
				|| ( hItemDefSprayPaint && iDefIndex == hItemDefSprayPaint->GetDefinitionIndex() ) )
			{
				uint32 unTintID = 0;
				if ( ( pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 ) == uint32( iPaintIndex ) ) &&
					pAttr_SprayTintID && ( pItem->FindAttribute( pAttr_SprayTintID, &unTintID ), ( unTintID == ub1 ) )
					)
				{
					m_pTempReferenceItems.Remove( i );
					return;
				}
			}
			else if ( hItemDefQuest && pAttr_QuestID && iDefIndex == hItemDefQuest->GetDefinitionIndex() )
			{
				uint32 unQuestID = 0;
				if ( pItem->FindAttribute( pAttr_QuestID, &unQuestID ) && ( unQuestID == uint32( iPaintIndex ) ) )
				{
					m_pTempReferenceItems.Remove( i );
					return;
				}
			}
			else if ( hItemDefMusicKit && pAttr_MusicID && iDefIndex == hItemDefMusicKit->GetDefinitionIndex() )
			{
				uint32 unMusicID = 0;
				if ( pItem->FindAttribute( pAttr_MusicID, &unMusicID ) && ( unMusicID == uint32( iPaintIndex ) ) )
				{	// Music Kits can be regular or StatTrak
					int iQualityNeeded = ub1 ? ub1 : AE_UNIQUE;
					if ( iQualityNeeded == pItem->GetQuality() )
					{
						m_pTempReferenceItems.Remove( i );
						return;
					}
				}
			}
			else // code is currently valid for both wearables and weapons with paint kits
			{
				if ( pItem->GetCustomPaintKitIndex() == iPaintIndex )
				{
					m_pTempReferenceItems.Remove( i );
					return;
				}
			}
		}
	}
}

void CInventoryManager::UnsafePurgeAllReferenceEconItems()
{
	m_pTempReferenceItems.PurgeAndDeleteElements();
}

CEconItemView* CInventoryManager::FindReferenceEconItem( item_definition_index_t iDefIndex, int iPaintIndex, uint8 ub1 )
{
	static CSchemaItemDefHandle hItemDefSticker( "sticker" );
	static CSchemaItemDefHandle hItemDefSpray( "spray" );
	static CSchemaItemDefHandle hItemDefSprayPaint( "spraypaint" );
	static CSchemaAttributeDefHandle pAttr_SprayTintID( "spray tint id" );

	static CSchemaItemDefHandle hItemDefQuest( "quest" );
	static CSchemaAttributeDefHandle pAttr_QuestID( "quest id" );

	static CSchemaItemDefHandle hItemDefMusicKit( "musickit" );
	static CSchemaAttributeDefHandle pAttr_MusicID( "music id" );

	static CSchemaItemDefHandle hItemDefWearable( "wearable" );

	FOR_EACH_VEC( m_pTempReferenceItems, i )
	{
		CEconItemView *pItem = m_pTempReferenceItems[i];

		if ( pItem->GetItemIndex() == iDefIndex )
		{
#ifdef CLIENT_DLL
			if ( ( hItemDefSticker && iDefIndex == hItemDefSticker->GetDefinitionIndex() )
				|| ( hItemDefSpray && iDefIndex == hItemDefSpray->GetDefinitionIndex() )
				|| ( hItemDefSprayPaint && iDefIndex == hItemDefSprayPaint->GetDefinitionIndex() ) )
			{
				uint32 unTintID = 0;
				if ( ( pItem->GetStickerAttributeBySlotIndexInt( 0, k_EStickerAttribute_ID, 0 ) == uint32( iPaintIndex ) ) &&
					pAttr_SprayTintID && ( pItem->FindAttribute( pAttr_SprayTintID, &unTintID ), ( unTintID == ub1 ) )
					)
				{
					return pItem;
				}
			}
			else if ( hItemDefQuest && pAttr_QuestID && iDefIndex == hItemDefQuest->GetDefinitionIndex() )
			{
				uint32 unQuestID = 0;
				if ( pItem->FindAttribute( pAttr_QuestID, &unQuestID ) && ( unQuestID == uint32( iPaintIndex ) ) )
				{
					// Ensure that the points remaining attribute is correct, just always stomp it
					// NOTE: Only works for non-event quests (which always have cycle index 0)
					// TODO: If we care about cycle index, we could cram it into ub1 for our caller?
					uint32 numPointsRemaining = 0;
					uint32 numPointsUncommitted = 0;
					if ( BGetPlayerQuestIdPointsRemaining( unQuestID, /* 0, */ numPointsRemaining, numPointsUncommitted ) && numPointsRemaining )
					{
						float flPointsRemaining = *( ( float* )&numPointsRemaining );
						pItem->SetOrAddAttributeValueByName( "quest points remaining", flPointsRemaining );

						float flPointsUncommitted = *( ( float* )&numPointsUncommitted );
						pItem->SetOrAddAttributeValueByName( "operation points", flPointsUncommitted );
					}
					return pItem;
				}
			}
			else if ( hItemDefMusicKit && pAttr_MusicID && iDefIndex == hItemDefMusicKit->GetDefinitionIndex() )
			{
				uint32 unMusicID = 0;
				if ( pItem->FindAttribute( pAttr_MusicID, &unMusicID ) && ( unMusicID == uint32( iPaintIndex ) ) )
				{	// Music Kits can be regular or StatTrak
					int iQualityNeeded = ub1 ? ub1 : AE_UNIQUE;
					if ( iQualityNeeded == pItem->GetQuality() )
						return pItem;
				}
			}
			else   // code is currently valid for both wearables and weapons with paint kits
#endif
			{
				if ( pItem->GetCustomPaintKitIndex() == iPaintIndex )
				{
					return pItem;
				}
			}
		}
	}

	return NULL;
}

const CEconItemView* CInventoryManager::GetReferenceEconItem( item_definition_index_t iDefIndex, int iPaintIndex, uint8 ub1 )
{
	CEconItemView *pItem = FindReferenceEconItem( iDefIndex, iPaintIndex, ub1 );

	if ( !pItem )
	{
		// Note: not leaky here, as we only create each item once at most.
		pItem = LeakyCreateReferenceEconItem( iDefIndex, iPaintIndex, ub1 );
	}

	return pItem;
}


const CEconItemView* CInventoryManager::GetReferenceEconItem( itemid_t ullFauxItemId )
{
	if ( !CombinedItemIdIsDefIndexAndPaint( ullFauxItemId ) )
	{
		Assert( 0 );
		return NULL;
	}

	item_definition_index_t nDefIndex = CombinedItemIdGetDefIndex( ullFauxItemId );
	uint16 nPaintIndex = CombinedItemIdGetPaint( ullFauxItemId );
	uint8 ub1 = CombinedItemIdGetUB1( ullFauxItemId );

	return GetReferenceEconItem( nDefIndex, nPaintIndex, ub1 );
}

#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::DeleteItem( itemid_t iItemID, bool bRecycle )
{
	/** Removed for partner depot **/
}

//-----------------------------------------------------------------------------
// Purpose: Delete any items we can't find static data for. This can happen when we're testing
//			internally, and then remove an item. Shouldn't ever happen in the wild.
//-----------------------------------------------------------------------------
int	CInventoryManager::DeleteUnknowns( CPlayerInventory *pInventory )
{
	// We need to manually walk the main inventory's SOC, because unknown items won't be in the inventory
	GCSDK::CGCClientSharedObjectCache *pSOC = pInventory->GetSOC();
	if ( pSOC )
	{
		int iBadItems = 0;
		CGCClientSharedObjectTypeCache *pTypeCache = pSOC->FindTypeCache( CEconItem::k_nTypeID );
		if( pTypeCache )
		{
			for( uint32 unItem = 0; unItem < pTypeCache->GetCount(); unItem++ )
			{
				CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( unItem );
				if ( pItem )
				{
					const CEconItemDefinition *pData = ItemSystem()->GetStaticDataForItemByDefIndex( pItem->GetDefinitionIndex() );
					if ( !pData )
					{
						DeleteItem( pItem->GetItemID() );
						iBadItems++;
					}
				}
			}
		}
		return iBadItems;
	}		

	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Tries to move the specified item into the player's backpack.
//			FAILS if the backpack is full. Returns false in that case.
//-----------------------------------------------------------------------------
bool CInventoryManager::SetItemBackpackPosition( CEconItemView *pItem, uint32 iPosition, bool bForceUnequip, bool bAllowOverflow )
{
	CPlayerInventory *pInventory = GetLocalInventory();
	if ( !pInventory )
		return false;

	const int iMaxItems = pInventory->GetMaxItemCount();
	if ( !iPosition )
	{
		// Build a list of empty slots. We track extra slots beyond the backpack for overflow.
		CUtlVector< bool > bFilledSlots;
		bFilledSlots.SetSize( iMaxItems * 2 );
		for ( int i = 0; i < bFilledSlots.Count(); ++i )
		{
			bFilledSlots[i] = false;
		}
		for ( int i = 0; i < pInventory->GetItemCount(); i++ )
		{
			CEconItemView *pTmpItem = pInventory->GetItem(i);
			// Ignore the item we're moving.
			if ( pTmpItem == pItem )
				continue;

			int iBackpackPos = GetBackpackPositionFromBackend( pTmpItem->GetInventoryPosition() );
			if ( iBackpackPos >= 0 && iBackpackPos < bFilledSlots.Count() )
			{
				bFilledSlots[iBackpackPos] = true;
			}
		}

		// Add predicted filled slots
		for ( int i = m_mapPredictedFilledSlots.FirstInorder(); i != m_mapPredictedFilledSlots.InvalidIndex(); i = m_mapPredictedFilledSlots.NextInorder( i ) )
		{
			uint32 iBackpackPos = m_mapPredictedFilledSlots.Key( i );
			uint64 ullItemID = m_mapPredictedFilledSlots.Element( i );

			if ( ullItemID == pItem->GetItemID() )
			{
				// We already predicted the location of this item.
				return !(iBackpackPos > (uint32)iMaxItems);
			}

			if ( iBackpackPos < (uint32) bFilledSlots.Count() )
			{
				bFilledSlots[iBackpackPos] = true;
			}
		}

		// Now find an empty slot
		for ( int i = 1; i < bFilledSlots.Count(); i++ )
		{
			if ( !bFilledSlots[i] )
			{
				iPosition = i;
				break;
			}
		}

		if ( !iPosition )
			return false;
	}

	if ( !bAllowOverflow && iPosition > (uint32)iMaxItems )
		return false;

	//Warning("Moved item %llu to backpack slot: %d\n", pItem->GetItemID(), iPosition );

	uint32 iBackendPosition = bForceUnequip ? 0 : pItem->GetInventoryPosition();
	SetBackpackPosition( &iBackendPosition, iPosition );
	UpdateInventoryPosition( pInventory, pItem->GetItemID(), iBackendPosition );

	m_mapPredictedFilledSlots.Insert( iPosition, pItem->GetItemID() );
	return true;
}

void CInventoryManager::PredictedBackpackPosFilled( int iBackpackPos )
{
	int idx = m_mapPredictedFilledSlots.Find( iBackpackPos );
	if ( m_mapPredictedFilledSlots.IsValidIndex( idx ) )
	{
		m_mapPredictedFilledSlots.Remove( iBackpackPos );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::MoveItemToBackpackPosition( CEconItemView *pItem, int iBackpackPosition )
{
	CEconItemView *pOldItem = GetItemByBackpackPosition( iBackpackPosition );
	if ( pOldItem )
	{
		// Move the item in the new spot to our current spot
		SetItemBackpackPosition( pOldItem, GetBackpackPositionFromBackend(pItem->GetInventoryPosition()) );

		//Warning("Moved OLD item %llu to backpack slot: %d\n", pOldItem->GetItemID(), GetBackpackPositionFromBackend(iBackendPosition) );
	}

	// Move the item to the new spot
	SetItemBackpackPosition( pItem, iBackpackPosition );

	//Warning("Moved item %llu to backpack slot: %d\n", pItem->GetItemID(), iBackpackPosition );
}

#ifdef TF_DLL
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CWaitForBackpackSortFinishDialog : public CGenericWaitingDialog
{
public:
	CWaitForBackpackSortFinishDialog( vgui::Panel *pParent ) : CGenericWaitingDialog( pParent )
	{
	}

protected:
	virtual void OnTimeout()
	{
		InventoryManager()->SortBackpackFinished();
	}
};
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::SortBackpackBy( uint32 iSortType )
{
	/** Removed for partner depot **/
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::SortBackpackFinished( void )
{
	m_bInBackpackSort = false;

	GetLocalInventory()->SendInventoryUpdateEvent();
}

//-----------------------------------------------------------------------------
void CInventoryManager::BeginBackpackPositionTransaction()
{
	Assert( !m_bIsBatchingPositions );

	m_itemPositions.Clear();
	m_bIsBatchingPositions = true;
}

//-----------------------------------------------------------------------------
void CInventoryManager::EndBackpackPositionTransaction()
{
	/** Removed for partner depot **/
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::UpdateInventoryPosition( CPlayerInventory *pInventory, uint64 ulItemID, uint32 unNewInventoryPos )
{
	/** Removed for partner depot **/
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::UpdateInventoryEquippedState( CPlayerInventory *pInventory, uint64 ulItemID, equipped_class_t unClass, equipped_slot_t unSlot, bool bSwap /*= false*/ )
{
	C_EconItemView *pItem = pInventory->GetInventoryItemByItemID( ulItemID );

	bool bIsBaseItem = false;

	const CEconItemDefinition *pItemDef = NULL;

	// The Item isn't in the inventory, test for base item.
	if ( !pItem )
	{
		//Warning("Attempt to update equipped state failure: %s.\n", "could not find matching item ID");
		if ( !CombinedItemIdIsDefIndexAndPaint( ulItemID ) )
			return;

		pItemDef = GetItemSchema()->GetItemDefinition( CombinedItemIdGetDefIndex( ulItemID ) ) ; 
		if ( !pItemDef )
			return;

		bIsBaseItem = pItemDef->IsBaseItem();
	}

	if ( !bIsBaseItem && !pInventory->GetSOCDataForItem( ulItemID ) )
	{
		//Warning("Attempt to update equipped state failure: %s\n", "could not find SOC data for item");
		return;
	}

#ifdef CLIENT_DLL
	// If this is a set item, other owned items in the set need their descriptions updated

	if ( pItem )
	{
		int nSetIndex = pItem->GetItemSetIndex();
		if ( nSetIndex >= 0 )
		{
			const CEconItemSetDefinition *pItemSetDef = GetItemSchema()->GetItemSetByIndex( nSetIndex );
			if ( pItemSetDef && !pItemSetDef->m_bIsCollection )
			{
				pInventory->MarkSetItemDescriptionsDirty( nSetIndex );
			}
		}
	}
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CInventoryManager::ShowItemsPickedUp( bool bForce, bool bReturnToGame, bool bNoPanel )
{
	/** Removed for partner depot **/
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CInventoryManager::CheckForRoomAndForceDiscard( void )
{
	/** Removed for partner depot **/
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEconItemView *CInventoryManager::GetItemByBackpackPosition( int iBackpackPosition )
{
	CPlayerInventory *pInventory = GetLocalInventory();
	if ( !pInventory )
		return NULL;

	// Backpack positions start from 1
	if ( iBackpackPosition <= 0 || iBackpackPosition >= pInventory->GetMaxItemCount() )
	{
		return NULL;
	}

	for ( int i = 0; i < pInventory->GetItemCount(); i++ )
	{
		CEconItemView *pItem = pInventory->GetItem(i);
		if ( GetBackpackPositionFromBackend( pItem->GetInventoryPosition() ) == iBackpackPosition )
			return pItem;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CInventoryManager::HasBeenAckedByClient( CEconItemView *pItem )
{
	return ( m_rbItemIdsClientAck.Find( pItem->GetItemID() ) != m_rbItemIdsClientAck.InvalidIndex() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::SetAckedByClient( CEconItemView *pItem )
{
	m_rbItemIdsClientAck.InsertIfNotFound( pItem->GetItemID() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CInventoryManager::SetAckedByGC( CEconItemView *pItem, bool bSave )
{
	m_rbItemIdsClientAck.Remove( pItem->GetItemID() );
}

bool CInventoryManager::BGetPlayerQuestIdPointsRemaining( uint16 unQuestID, /* uint16 unCycleIndex, */ uint32 &numPointsRemaining, uint32 &numPointsUncommitted )
{
	/** Removed for partner depot **/
	return true;
}

#endif // CLIENT_DLL


//=======================================================================================================================
// PLAYER INVENTORY
//=======================================================================================================================
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CPlayerInventory::CPlayerInventory( void )
{
	m_bGotItemsFromSteamAtLeastOnce = false;
	m_bCurrentlySubscribedToSteam = false;
	
	m_pSOCache = NULL;
	m_nTargetRecipe = -1;

#ifdef CLIENT_DLL
	( void ) CClientInventoryViewTier::GetClientInventoryView();
#endif // CLIENT_DLL
}

#ifdef CLIENT_DLL

// [CSGO2019] Route-A inventory view.
//
// The official client builds this tree from the *shipped* scripts/inventory_structure.txt (see
// _official_api_730\impl\InventoryViewBuilder_730.c). The file's own root is "inventory" and it
// marks a nested "inventory_structure" key as the "required root name"; every child key below
// it becomes a tier and a child called "_metadata" is that node's metadata block (skipped).
//
// The shipped file describes groups (any / inv_group_equipment / inv_graphic_art /
// inv_container_and_tools / inv_display_slot) and uses the placeholder tier
// "<GroupEquipmentSlot>", which the client expands into one child per item slot ("rifle",
// "secondary", ...) - that is what the loadout UI addresses (csgo_loadout.cpp / loadout.js pass
// "inv_group_equipment" plus a class name or a "rifle1"-style filter).
//
// Items normally arrive from the GC's shared object cache; this build has no GC client at all
// (AGENTS 6.14), so the schema's stock items are attached below instead, using the same group
// and leaf names as the data file.
CPlayerInventory::CClientInventoryViewTier *CPlayerInventory::CClientInventoryViewTier::m_pClientInventoryView = NULL;

// Set once the schema's stock items have been attached (see GetClientInventoryView()).
static bool s_bLocalItemsAttached = false;
// Set once the painted items (weapon/knife skins + music kits) have been attached below.
static bool s_bPaintItemsAttached = false;

bool CPlayerInventory::CClientInventoryViewTier::CClientInventoryViewLess::RecursiveLess( const CEconItemView * const pItem1, const CEconItemView * const pItem2, int nSortPriority )
{
	// [CSGO2019] The official comparator sorts by the requested inventory sort method; the
	// source for that was removed with the rest of the view code. Keep a deterministic order
	// (definition index, then pointer) so the map stays stable and the UI does not care.
	if ( pItem1 == pItem2 )
		return false;
	if ( !pItem1 )
		return true;
	if ( !pItem2 )
		return false;

	const item_definition_index_t nDef1 = pItem1->GetItemDefinition() ? pItem1->GetItemDefinition()->GetDefinitionIndex() : 0;
	const item_definition_index_t nDef2 = pItem2->GetItemDefinition() ? pItem2->GetItemDefinition()->GetDefinitionIndex() : 0;
	if ( nDef1 != nDef2 )
		return nDef1 < nDef2;

	return pItem1 < pItem2;
}

//-----------------------------------------------------------------------------
// Recursively turn a KeyValues node into tiers (official sub_105FD270 semantics).
//-----------------------------------------------------------------------------
static void Helper_BuildInventoryTierFromKV( KeyValues *pKV, CPlayerInventory::CClientInventoryViewTier *pParent, int nDepth )
{
	if ( !pKV || !pParent )
		return;

	for ( KeyValues *pChild = pKV->GetFirstSubKey(); pChild; pChild = pChild->GetNextKey() )
	{
		// "_metadata" describes the parent node; it is not a child tier.
		if ( !V_stricmp( pChild->GetName(), "_metadata" ) )
			continue;

		CPlayerInventory::CClientInventoryViewTier *pTier = new CPlayerInventory::CClientInventoryViewTier();
		pTier->m_nDepth = ( CPlayerInventory::CClientInventoryViewTier::ViewDepth_t )nDepth;
		pTier->m_pParent = pParent;
		pTier->m_strName = pChild->GetName();
		pTier->m_strLocalizationToken = pChild->GetString( "loc_token", pChild->GetName() );

		if ( KeyValues *pMetadata = pChild->FindKey( "_metadata" ) )
		{
			for ( KeyValues *pEntry = pMetadata->GetFirstSubKey(); pEntry; pEntry = pEntry->GetNextKey() )
				pTier->m_kvMetaData.SetString( pEntry->GetName(), pEntry->GetString() );
		}

		pParent->m_vecChildren.AddToTail( pTier );
		Helper_BuildInventoryTierFromKV( pChild, pTier, nDepth + 1 );
	}
}

//-----------------------------------------------------------------------------
// [CSGO2019] Most items name their inventory slot in "item_slot". A few (the "hands" prefab, i.e.
// the default gloves) only carry "item_sub_position", which is the same loadout slot - without
// this fallback those items get dropped on the floor and their category (手套) comes up empty.
//-----------------------------------------------------------------------------
static const char *Helper_GetItemSlotName( KeyValues *pKV )
{
	if ( !pKV )
		return NULL;

	const char *szSlot = pKV->GetString( "item_slot", NULL );
	if ( szSlot && *szSlot )
		return szSlot;

	szSlot = pKV->GetString( "item_sub_position", NULL );
	if ( szSlot && *szSlot && V_stricmp( szSlot, "none" ) )
		return szSlot;

	return NULL;
}

//-----------------------------------------------------------------------------
// Expand the shipped file's "<GroupEquipmentSlot>" placeholder tier into one child per item
// slot (the official client does the same at load time - it is how "rifle", "secondary", ...
// come to exist even though the data file only spells the placeholder out).
//-----------------------------------------------------------------------------
static void Helper_ExpandGroupEquipmentSlotTiers( CPlayerInventory::CClientInventoryViewTier *pTier )
{
	if ( !pTier )
		return;

	FOR_EACH_VEC( pTier->m_vecChildren, i )
	{
		CPlayerInventory::CClientInventoryViewTier *pChild = pTier->m_vecChildren[ i ];
		if ( !pChild )
			continue;

		if ( V_stricmp( pChild->GetName(), "<GroupEquipmentSlot>" ) )
		{
			Helper_ExpandGroupEquipmentSlotTiers( pChild );
			continue;
		}

		CUtlVector< CUtlString > vecSlots;
		if ( CEconItemSchema *pSchema = GetItemSchema() )
		{
			const CEconItemSchema::ItemDefinitionMap_t &mapDefs = pSchema->GetItemDefinitionMap();
			FOR_EACH_MAP_FAST( mapDefs, iDef )
			{
				const CEconItemDefinition *pDef = mapDefs[ iDef ];
				KeyValues *pKV = pDef ? pDef->GetRawDefinition() : NULL;
				if ( !pKV || ( !pKV->GetBool( "default_slot_item" ) && !pKV->GetBool( "baseitem" ) ) || pKV->GetBool( "hidden" ) )
					continue;

				const char *szSlot = Helper_GetItemSlotName( pKV );
				if ( !szSlot )
					continue;

				bool bKnown = false;
				FOR_EACH_VEC( vecSlots, iSlot )
				{
					if ( !V_stricmp( vecSlots[ iSlot ].String(), szSlot ) )
					{
						bKnown = true;
						break;
					}
				}
				if ( !bKnown )
					vecSlots.AddToTail( szSlot );
			}
		}

		FOR_EACH_VEC( vecSlots, iSlot )
		{
			// The data file spells some slots out explicitly (e.g. "musickit" next to the
			// placeholder) - keep those instead of creating a duplicate.
			if ( pTier->Find( vecSlots[ iSlot ].String() ) )
				continue;

			CPlayerInventory::CClientInventoryViewTier *pNewTier = new CPlayerInventory::CClientInventoryViewTier();
			pNewTier->m_nDepth = pChild->m_nDepth;
			pNewTier->m_pParent = pChild->m_pParent;
			pNewTier->m_strName = vecSlots[ iSlot ];
			pNewTier->m_strLocalizationToken = pChild->m_strLocalizationToken;

			// Copy the template's metadata ("nameprefix" "LoadoutSlot_") so the labels resolve
			// to #LoadoutSlot_<slot>.
			for ( KeyValues *pEntry = pChild->m_kvMetaData.GetFirstSubKey(); pEntry; pEntry = pEntry->GetNextKey() )
				pNewTier->m_kvMetaData.SetString( pEntry->GetName(), pEntry->GetString() );

			pTier->m_vecChildren.AddToTail( pNewTier );
		}

		// Drop the placeholder itself - but only once we know the slots: the view is built before
		// CEconItemSystem::Init() has parsed the schema, so the first pass usually sees none and
		// has to be retried (see GetClientInventoryView()).
		if ( vecSlots.Count() > 0 )
		{
			pTier->m_vecChildren.Remove( i );
			--i;
		}
	}
}

//-----------------------------------------------------------------------------
// Attach the schema's stock items to the tiers the shipped data file defines.
//
// [CSGO2019] The schema flags stock items in two ways: the slot's default weapon carries
// "default_slot_item" (and usually "baseitem"), while the alternatives that share its equip
// slot ("item_shares_equip_slot", e.g. M4A1-S / USP-S / CZ75-Auto / R8 / MP5-SD) only carry
// "baseitem". Every player owns both, so attach the union.
//
// Placement follows the official groups: weapons/knives/grenades/equipment/gloves under
// "inv_group_equipment" (+ the per-slot children), display items under "inv_display_slot",
// graphic art under "inv_graphic_art", containers/tools under "inv_container_and_tools", and
// everything additionally under the root "any"/"any" tier that the search panel filters with.
//-----------------------------------------------------------------------------
static void Helper_AttachInventoryItemToTier( CPlayerInventory::CClientInventoryViewTier *pRoot, const char *szGroup, const char *szLeaf, const CEconItemView *pItemView )
{
	if ( !pRoot || !szGroup || !szLeaf || !pItemView )
		return;

	CPlayerInventory::CClientInventoryViewTier *pGroup = pRoot->Find( szGroup );
	if ( !pGroup )
		return;

	CPlayerInventory::CClientInventoryViewTier *pLeaf = pGroup->Find( szLeaf );
	if ( !pLeaf )
		return;

	// InsertOrReplace: the map does not treat equal keys as an error on Insert, and a duplicate
	// entry is a duplicate tile in the UI - keep every item in the tier exactly once.
	pLeaf->m_Items.InsertOrReplace( pItemView, CPlayerInventory::CClientInventoryViewTier::Unused() );
}

static void Helper_AttachLocalItemsToInventoryView( CPlayerInventory::CClientInventoryViewTier *pRoot )
{
	CEconItemSchema *pSchema = GetItemSchema();
	if ( !pRoot || !pSchema )
		return;

	int nAttached = 0;

	const CEconItemSchema::ItemDefinitionMap_t &mapDefs = pSchema->GetItemDefinitionMap();
	FOR_EACH_MAP_FAST( mapDefs, i )
	{
		const CEconItemDefinition *pDef = mapDefs[ i ];
		if ( !pDef || pDef->GetDefinitionIndex() == 0 )
			continue;

		KeyValues *pKV = pDef->GetRawDefinition();
		if ( !pKV || ( !pKV->GetBool( "default_slot_item" ) && !pKV->GetBool( "baseitem" ) ) || pKV->GetBool( "hidden" ) )
			continue;

		const char *szSlot = pKV->GetString( "item_slot", NULL );
		if ( !szSlot || !*szSlot )
			szSlot = Helper_GetItemSlotName( pKV );
		if ( !szSlot )
			continue;

		// Reference item views live for the lifetime of the inventory manager.
		const CEconItemView *pItemView = InventoryManager()->GetReferenceEconItem( pDef->GetDefinitionIndex(), 0 );
		if ( !pItemView )
			continue;

		// Weapons / knives / grenades / equipment / gloves - both under the group's per-slot
		// child and its "any" child (the latter is what loadout.js lists from).
		Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", szSlot, pItemView );
		Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", "any", pItemView );

		// Display group (medals, music kits); the data file lists "musickit" in both groups.
		if ( !V_stricmp( szSlot, "flair0" ) || !V_stricmp( szSlot, "musickit" ) )
		{
			// [CSGO2019] "musickit" is a child of both groups in the shipped data file, and the
			// 音乐盒 tab of the 武器装备 page lists inv_group_equipment/musickit - attach to both
			// or that tab stays empty.
			Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", szSlot, pItemView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_display_slot", szSlot, pItemView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_display_slot", "any", pItemView );
		}

		// Graphic art / containers (the shipped tier names differ from the item slot for
		// stickers and containers, so map them explicitly).
		if ( !V_stricmp( szSlot, "sticker" ) )
			Helper_AttachInventoryItemToTier( pRoot, "inv_graphic_art", "sticker", pItemView );
		else if ( !V_stricmp( szSlot, "spray" ) || !V_stricmp( szSlot, "graffiti" ) )
			Helper_AttachInventoryItemToTier( pRoot, "inv_graphic_art", "graffiti", pItemView );
		else if ( !V_stricmp( szSlot, "weapon_case" ) )
			Helper_AttachInventoryItemToTier( pRoot, "inv_container_and_tools", "weapon_case", pItemView );
		else if ( !V_stricmp( szSlot, "tool" ) )
			Helper_AttachInventoryItemToTier( pRoot, "inv_container_and_tools", "tool", pItemView );

		// "Everything" / search: the root's own "any"/"any" tier.
		Helper_AttachInventoryItemToTier( pRoot, "any", "any", pItemView );

		++nAttached;
	}

	if ( nAttached > 0 )
		s_bLocalItemsAttached = true;
}

//-----------------------------------------------------------------------------
// [CSGO2019] Route-A: painted items (weapon/knife skins + music kits).
//
// The shipped items_game.txt ties every skin to its weapon through crate/collection keys of
// the form "[<paint kit name>]weapon_<weapon>" (music kits use "[<music kit name>]musickit").
// The main "paint_kits" section only holds the pre-2015 kits - later ones are defined inside
// the crate sections - so walk the whole tree first, collect every kit name, then attach a
// def+paint reference item (GetReferenceEconItem) for every pair, exactly like the stock
// items above.
//-----------------------------------------------------------------------------
static void Helper_CollectSkinData( KeyValues *pKV,
									CUtlVector< CUtlString > &vecKitNames, CUtlVector< int > &vecKitIDs,
									CUtlVector< CUtlString > &vecMusicNames, CUtlVector< int > &vecMusicIDs,
									CUtlVector< CUtlString > &vecItemPairs,
									CUtlDict< int, int > &dictPairsSeen )
{
	if ( !pKV )
		return;

	const char *szSectionName = pKV->GetName();
	const bool bPaint = !V_stricmp( szSectionName, "paint_kits" );
	const bool bMusic = !V_stricmp( szSectionName, "music_definitions" );

	if ( bPaint || bMusic )
	{
		for ( KeyValues *pEntry = pKV->GetFirstTrueSubKey(); pEntry; pEntry = pEntry->GetNextTrueSubKey() )
		{
			const char *szName = pEntry->GetString( "name", NULL );
			const int nID = V_atoi( pEntry->GetName() );
			if ( !szName || !*szName || nID <= 0 )
				continue;

			if ( bPaint )
			{
				vecKitNames.AddToTail( szName );
				vecKitIDs.AddToTail( nID );
			}
			else
			{
				vecMusicNames.AddToTail( szName );
				vecMusicIDs.AddToTail( nID );
			}
		}
	}

	for ( KeyValues *pSub = pKV->GetFirstSubKey(); pSub; pSub = pSub->GetNextKey() )
	{
		const char *szKey = pSub->GetName();

		if ( szKey[ 0 ] == '[' )
		{
			// A skin is usually listed by several collections/crates, so the same "[kit]weapon"
			// key shows up more than once. Each copy used to attach the same item view again and
			// CUtlMap::Insert does not replace equal keys, so the UI listed the skin twice.
			if ( dictPairsSeen.Find( szKey ) == dictPairsSeen.InvalidIndex() )
			{
				dictPairsSeen.Insert( szKey, 1 );
				vecItemPairs.AddToTail( szKey );
			}
			continue;
		}

		if ( pSub->GetFirstSubKey() )
			Helper_CollectSkinData( pSub, vecKitNames, vecKitIDs, vecMusicNames, vecMusicIDs, vecItemPairs, dictPairsSeen );
	}
}

//-----------------------------------------------------------------------------
// [CSGO2019] Knife (and a few weapon) finishes are NOT listed anywhere in items_game - the crate
// / collection keys only cover weapon skins and music kits, knives come from the GC. The CDN icon
// table does spell every def+kit combination out though:
//     "alternate_icons2" -> "weapon_icons" -> "<id>" -> "icon_path"
//     "econ/default_generated/weapon_knife_karambit_am_doppler_phase1_light"
// so walk it and attach a def+paint reference item for every combination we can resolve.
//-----------------------------------------------------------------------------
static void Helper_AttachIconTableItemsToInventoryView( CPlayerInventory::CClientInventoryViewTier *pRoot,
														KeyValues *pKV, CEconItemSchema *pSchema,
														CUtlVector< CUtlString > &vecKitNames, CUtlVector< int > &vecKitIDs,
														int &nAttached )
{
	if ( !pRoot || !pKV || !pSchema )
		return;

	KeyValues *pIcons = pKV->FindKey( "alternate_icons2/weapon_icons" );
	if ( !pIcons )
	{
		Msg( "[CSGO2019] icon table: alternate_icons2/weapon_icons not found\n" );
		return;
	}

	static const char *szWearSuffixes[] = { "_light", "_medium", "_heavy" };

	// Collect every "<def>_<kit>" combination the icon table knows about (its file names strip the
	// wear suffix), then intersect that with the schema's paintable definitions - no name lookup
	// needed (GetItemDefinitionByName is unreliable while the schema is still initialising).
	CUtlDict< int, int > dictIconCombos;

	FOR_EACH_TRUE_SUBKEY( pIcons, pEntry )
	{
		const char *szPath = pEntry->GetString( "icon_path", NULL );
		if ( !szPath || !*szPath )
			continue;

		const char *szBase = strrchr( szPath, '/' );
		szBase = szBase ? szBase + 1 : szPath;

		char szName[ 256 ];
		V_strncpy( szName, szBase, sizeof( szName ) );

		for ( int iWear = 0; iWear < V_ARRAYSIZE( szWearSuffixes ); ++iWear )
		{
			const int nLen = V_strlen( szName );
			const int nSuffixLen = V_strlen( szWearSuffixes[ iWear ] );
			if ( nLen > nSuffixLen && !V_stricmp( szName + nLen - nSuffixLen, szWearSuffixes[ iWear ] ) )
			{
				szName[ nLen - nSuffixLen ] = 0;
				break;
			}
		}

		if ( szName[ 0 ] && dictIconCombos.Find( szName ) == dictIconCombos.InvalidIndex() )
			dictIconCombos.Insert( szName, 1 );
	}

	int nCombos = 0;

	const CEconItemSchema::ItemDefinitionMap_t &mapDefs = pSchema->GetItemDefinitionMap();
	FOR_EACH_MAP_FAST( mapDefs, iDef )
	{
		const GameItemDefinition_t *pGameDef = dynamic_cast< const GameItemDefinition_t * >( mapDefs[ iDef ] );
		if ( !pGameDef || pGameDef->GetDefinitionIndex() == 0 || !pGameDef->GetPaintData() || pGameDef->GetPaintData()->Count() == 0 )
			continue;

		const char *szDefName = pGameDef->GetDefinitionName();
		if ( !szDefName || !*szDefName )
			continue;

		FOR_EACH_VEC( vecKitNames, k )
		{
			char szCombo[ 320 ];
			V_snprintf( szCombo, sizeof( szCombo ), "%s_%s", szDefName, vecKitNames[ k ].String() );
			if ( dictIconCombos.Find( szCombo ) == dictIconCombos.InvalidIndex() )
				continue;

			const CEconItemView *pItemView = InventoryManager()->GetReferenceEconItem( pGameDef->GetDefinitionIndex(), vecKitIDs[ k ] );
			if ( !pItemView )
				continue;

			// Same placement as the crate driven skins.
			const char *szSlot = Helper_GetItemSlotName( pGameDef->GetRawDefinition() );
			if ( szSlot )
			{
				Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", szSlot, pItemView );
				Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", "any", pItemView );
			}

			Helper_AttachInventoryItemToTier( pRoot, "any", "any", pItemView );
			++nAttached;
			++nCombos;
		}
	}

	Msg( "[CSGO2019] icon table: %d combinations, %d matched paintable defs\n", dictIconCombos.Count(), nCombos );
}

static void Helper_AttachPaintKitItemsToInventoryView( CPlayerInventory::CClientInventoryViewTier *pRoot )
{
	if ( !pRoot || s_bPaintItemsAttached )
		return;

	CEconItemSchema *pSchema = GetItemSchema();
	if ( !pSchema || pSchema->GetItemDefinitionCount() == 0 )
		return;

	KeyValues *pKV = new KeyValues( "items_game" );
	if ( !pKV->LoadFromFile( g_pFullFileSystem, "scripts/items/items_game.txt", "GAME" ) )
	{
		pKV->deleteThis();
		return;
	}

	CUtlVector< CUtlString > vecKitNames, vecMusicNames, vecPairs;
	CUtlVector< int > vecKitIDs, vecMusicIDs;
	CUtlDict< int, int > dictPairsSeen;
	Helper_CollectSkinData( pKV, vecKitNames, vecKitIDs, vecMusicNames, vecMusicIDs, vecPairs, dictPairsSeen );

	static CSchemaItemDefHandle hMusicKit( "musickit" );

	int nAttached = 0;

	FOR_EACH_VEC( vecPairs, i )
	{
		const char *szPair = vecPairs[ i ].String();
		const char *szEnd = strchr( szPair, ']' );
		if ( !szEnd || szEnd == szPair + 1 )
			continue;

		char szKitName[ 128 ];
		const int nKitNameLen = ( int )( szEnd - szPair - 1 );
		if ( nKitNameLen <= 0 || nKitNameLen >= ( int )sizeof( szKitName ) )
			continue;
		V_memcpy( szKitName, szPair + 1, nKitNameLen );
		szKitName[ nKitNameLen ] = 0;

		const char *szWeaponName = szEnd + 1;

		// Music kits: "[<music kit name>]musickit".
		if ( !V_stricmp( szWeaponName, "musickit" ) )
		{
			if ( !hMusicKit )
				continue;

			int nMusicID = 0;
			FOR_EACH_VEC( vecMusicNames, m )
			{
				if ( !V_stricmp( vecMusicNames[ m ].String(), szKitName ) )
				{
					nMusicID = vecMusicIDs[ m ];
					break;
				}
			}
			if ( nMusicID <= 0 )
				continue;

			const CEconItemView *pMusicView = InventoryManager()->GetReferenceEconItem( hMusicKit->GetDefinitionIndex(), nMusicID );
			if ( !pMusicView )
				continue;

			// Both groups list "musickit" - the 音乐盒 tab of the 武器装备 page reads the
			// equipment group, the 展示品 page reads the display group.
			Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", "musickit", pMusicView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", "any", pMusicView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_display_slot", "musickit", pMusicView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_display_slot", "any", pMusicView );
			Helper_AttachInventoryItemToTier( pRoot, "any", "any", pMusicView );
			++nAttached;
			continue;
		}

		// Weapon / knife skins: "[<paint kit name>]weapon_<weapon>".
		if ( V_strncmp( szWeaponName, "weapon_", 7 ) )
			continue;

		int nKitID = 0;
		FOR_EACH_VEC( vecKitNames, k )
		{
			if ( !V_stricmp( vecKitNames[ k ].String(), szKitName ) )
			{
				nKitID = vecKitIDs[ k ];
				break;
			}
		}
		if ( nKitID <= 0 )
			continue;

		const CEconItemDefinition *pDef = pSchema->GetItemDefinitionByName( szWeaponName );
		if ( !pDef || pDef->GetDefinitionIndex() == 0 )
			continue;

		const CEconItemView *pItemView = InventoryManager()->GetReferenceEconItem( pDef->GetDefinitionIndex(), nKitID );
		if ( !pItemView )
			continue;

		KeyValues *pDefKV = pDef->GetRawDefinition();
		// [CSGO2019] Same slot fallback as the stock items above: knives and gloves only carry
		// "item_sub_position" (which is the loadout slot too), so without this their skins never
		// reach the weapon's tier (the melee tab showed just the three plain knives).
		const char *szSlot = Helper_GetItemSlotName( pDefKV );
		if ( szSlot )
		{
			Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", szSlot, pItemView );
			Helper_AttachInventoryItemToTier( pRoot, "inv_group_equipment", "any", pItemView );
		}

		Helper_AttachInventoryItemToTier( pRoot, "any", "any", pItemView );
		++nAttached;
	}

	// Knife finishes (and anything else the crate keys do not mention) come from the CDN icon table.
	Helper_AttachIconTableItemsToInventoryView( pRoot, pKV, pSchema, vecKitNames, vecKitIDs, nAttached );

	pKV->deleteThis();

	if ( nAttached > 0 )
	{
		s_bPaintItemsAttached = true;
		Msg( "[CSGO2019] local inventory: attached %d painted items (skins / knives / music kits)\n", nAttached );
	}
}

void CPlayerInventory::CClientInventoryViewTier::InitClientInventoryView( void )
{
	if ( !m_pClientInventoryView )
	{
		m_pClientInventoryView = new CClientInventoryViewTier();
	}
	else
	{
		// [CSGO2019] Rebuild path: drop the tiers from the previous build. The item views are
		// owned by the inventory manager's reference item cache, not by the tree, so only the
		// nodes are freed here.
		CUtlVector< CPlayerInventory::CClientInventoryViewTier * > stack;
		stack.AddToTail( m_pClientInventoryView );
		while ( stack.Count() )
		{
			CPlayerInventory::CClientInventoryViewTier *pTier = stack[ stack.Count() - 1 ];
			stack.Remove( stack.Count() - 1 );

			FOR_EACH_VEC( pTier->m_vecChildren, i )
				stack.AddToTail( pTier->m_vecChildren[ i ] );

			pTier->m_vecChildren.RemoveAll();
			pTier->m_Items.RemoveAll();

			if ( pTier != m_pClientInventoryView )
				delete pTier;
		}
	}

	// The attach helpers latch these flags once they succeed; a rebuild must re-attach.
	s_bLocalItemsAttached = false;
	s_bPaintItemsAttached = false;

	m_pClientInventoryView->m_strName = "inventory_structure";
	m_pClientInventoryView->m_strLocalizationToken = "inventory_structure";

	KeyValues *pKV = new KeyValues( "inventory_structure" );
	if ( pKV->LoadFromFile( g_pFullFileSystem, "scripts/inventory_structure.txt", "GAME" ) )
	{
		// The shipped file's root is "inventory" and it marks the nested "inventory_structure"
		// key as the "required root name" (see the file itself). Tolerate a file that starts at
		// the structure directly as well.
		KeyValues *pStructureKV = pKV->FindKey( "inventory_structure" );
		if ( !pStructureKV )
			pStructureKV = pKV;

		Helper_BuildInventoryTierFromKV( pStructureKV, m_pClientInventoryView, k_nCategory );
		Helper_ExpandGroupEquipmentSlotTiers( m_pClientInventoryView );
	}
	else
	{
		Warning( "Could not load scripts/inventory_structure.txt\n" );
	}
	pKV->deleteThis();

	Helper_AttachLocalItemsToInventoryView( m_pClientInventoryView );
	Helper_AttachPaintKitItemsToInventoryView( m_pClientInventoryView );
}

//-----------------------------------------------------------------------------
// [CSGO2019] Public rebuild entry point - the UI calls this whenever the inventory / loadout
// page opens so the lists always reflect the current state (see header).
//-----------------------------------------------------------------------------
void CPlayerInventory::CClientInventoryViewTier::ReloadClientInventoryView( void )
{
	const double flStart = Plat_FloatTime();
	InitClientInventoryView();
	Msg( "[CSGO2019] inventory view reloaded (%.1f ms)\n", ( Plat_FloatTime() - flStart ) * 1000.0 );
}

CPlayerInventory::CClientInventoryViewTier * CPlayerInventory::CClientInventoryViewTier::GetClientInventoryView( void )
{
	if ( !m_pClientInventoryView )
		InitClientInventoryView();

	// The local player inventory object is constructed before CEconItemSystem::Init() finishes
	// parsing the schema, so the first attach pass may run against an empty schema. Retry once
	// the schema is available.
	if ( ( !s_bLocalItemsAttached || !s_bPaintItemsAttached ) && GetItemSchema() && GetItemSchema()->GetItemDefinitionCount() > 0 )
	{
		// The "<GroupEquipmentSlot>" expansion also needs the schema (it creates one tier per
		// item slot), so retry it here as well.
		Helper_ExpandGroupEquipmentSlotTiers( m_pClientInventoryView );
		Helper_AttachLocalItemsToInventoryView( m_pClientInventoryView );
		Helper_AttachPaintKitItemsToInventoryView( m_pClientInventoryView );
	}

	return m_pClientInventoryView;
}
#endif // CLIENT_DLL

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CPlayerInventory::~CPlayerInventory()
{
}

void CPlayerInventory::Shutdown()
{
	SOClear();

	InventoryManager()->DeregisterInventory( this );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerInventory::SOClear()
{
	// Somebody registered as a listener through us, but now our Steam ID
	// is changing?  This is bad news.
	Assert( m_vecListeners.Count() == 0 );
	while ( m_vecListeners.Count() > 0 )
	{
		RemoveListener( m_vecListeners[0] );
	}

	// If we were subscribed, we should have gotten our unsubscribe message,
	// and that should have cleared the pointer
	// [ when we unsubscribe we no longer remove all references, so the assert is no longer valid ]
	// Assert( m_pSOCache == NULL);
	m_pSOCache = NULL;
	m_Items.Purge();
	m_aDefaultEquippedDefinitionItems.PurgeAndDeleteElements();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerInventory::RequestInventory( SOID_t ID )
{
	// Make sure we don't already have somebody else's stuff
	// on hand
	if ( m_OwnerID != ID )
		SOClear();

	// Remember whose inventory we're looking at
	m_OwnerID = ID; 
}

void CPlayerInventory::AddListener( GCSDK::ISharedObjectListener *pListener )
{
	Assert( m_OwnerID.IsValid() );
	if ( m_vecListeners.Find( pListener ) >= 0 )
	{
		Assert( !"CPlayerInventory::AddListener - added multiple times" );
	}
	else
	{
		m_vecListeners.AddToTail( pListener );
	}
}


void CPlayerInventory::RemoveListener( GCSDK::ISharedObjectListener *pListener )
{
	if ( m_OwnerID.IsValid() )
	{
		m_vecListeners.FindAndFastRemove( pListener );
	}
	else
	{
		Assert( m_vecListeners.Count() == 0 );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Helper function to add a new item for a econ item
//-----------------------------------------------------------------------------
bool CPlayerInventory::AddEconItem( CEconItem * pItem, bool bUpdateAckFile, bool bWriteAckFile, bool bCheckForNewItems )
{
	CEconItemView *pNewItem = new CEconItemView;
	if( !FilloutItemFromEconItem( pNewItem, pItem ) )
	{
		return false;
	}

#ifndef CLIENT_DLL
	CEconItemView::s_mapLookupByID.InsertOrReplace( pItem->GetItemID(),
			CombinedItemIdMakeFromDefIndexAndPaint(
				pItem->GetDefinitionIndex(), pItem->GetCustomPaintKitIndex() )
		);
	// Also insert the fact that this account owns an item of this defindex
	CEconItemView::s_mapLookupByID.InsertOrReplace(
			(1ull << 63)
			| ( uint64( GetSteamIDFromSOID( GetOwner() ).GetAccountID() & 0x7FFFFFFF ) << 32 )
			| pItem->GetDefinitionIndex(),
			0ull
		);
#endif

	m_Items.Add( pNewItem );
	ItemHasBeenUpdated( pNewItem, bUpdateAckFile, bWriteAckFile, k_EInventoryItemCreated );

	int nItemSet = pItem->GetItemSetIndex();
	if ( nItemSet )
	{
		const CEconItemSetDefinition *pItemSetDef = GetItemSchema()->GetItemSetByIndex( nItemSet );
		if ( pItemSetDef && pItemSetDef->m_bIsCollection )
		{
			MarkSetItemDescriptionsDirty( nItemSet );
		}
	}

#ifdef CLIENT_DLL
	if ( bCheckForNewItems && InventoryManager()->GetLocalInventory() == this )
	{
		bool bNotify = IsUnacknowledged( pItem->GetInventoryToken() );
		// ignore Halloween drops
		bNotify &= pItem->GetOrigin() != kEconItemOrigin_HalloweenDrop;
		// only notify for specific reasons
		unacknowledged_item_inventory_positions_t reason = GetUnacknowledgedReason( pItem->GetInventoryToken() );
		bNotify &= 
			reason == UNACK_ITEM_DROPPED || reason == UNACK_ITEM_SUPPORT || 
			reason == UNACK_ITEM_EARNED || reason == UNACK_ITEM_REFUNDED || 
			reason == UNACK_ITEM_COLLECTION_REWARD || reason == UNACK_ITEM_TRADED ||
			reason == UNACK_ITEM_RECYCLING || reason == UNACK_ITEM_PURCHASED;
		if ( bNotify )
		{
			OnHasNewItems();
		}		
	}
#endif
	return true;
}

bool CPlayerInventory::AddEconDefaultEquippedDefinition( CEconDefaultEquippedDefinitionInstanceClient *pDefaultEquippedDefinition )
{
	int nItemDef = pDefaultEquippedDefinition->Obj().item_definition();
	int nClassID = pDefaultEquippedDefinition->Obj().class_id();
	int nSlotID = pDefaultEquippedDefinition->Obj().slot_id();

	SetDefaultEquippedDefinitionItemBySlot( nClassID, nSlotID, nItemDef );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Creates a script item and associates it with this econ item
//-----------------------------------------------------------------------------
void CPlayerInventory::SOCreated( SOID_t owner, const GCSDK::CSharedObject *pObject, GCSDK::ESOCacheEvent eEvent )
{
#ifdef _DEBUG
	DevMsg( 2, "CPlayerInventory::SOCreated %s [event = %u]\n", CSteamID( owner.ID() ).Render(), eEvent );
#endif

	if ( owner != m_OwnerID )
		return;

	// We shouldn't get these notifications unless we're subscribed, right?
	if ( m_pSOCache == NULL)
	{
		Assert( m_pSOCache );
		return;
	}

	// Don't bother unless it's an incremental notification.
	// For mass updates, we'll do everything more efficiently in one place
	if ( eEvent != GCSDK::eSOCacheEvent_Incremental )
	{
		Assert( eEvent == GCSDK::eSOCacheEvent_Subscribed || eEvent == GCSDK::eSOCacheEvent_Resubscribed || eEvent == GCSDK::eSOCacheEvent_ListenerAdded );
		return;
	}

	if ( pObject->GetTypeID() == CEconItem::k_nTypeID )
	{
		CEconItem *pItem = (CEconItem *)pObject;
		AddEconItem( pItem, true, true, true );
		
	}
	else if ( pObject->GetTypeID() == CEconDefaultEquippedDefinitionInstanceClient::k_nTypeID )
	{
		CEconDefaultEquippedDefinitionInstanceClient *pDefaultEquippedDefinitionInstance = (CEconDefaultEquippedDefinitionInstanceClient *)pObject;
		AddEconDefaultEquippedDefinition( pDefaultEquippedDefinitionInstance );
	}
	else
	{
		return;
	}

	SendInventoryUpdateEvent();
}


//-----------------------------------------------------------------------------
// Purpose: Updates the script item associated with this econ item
//-----------------------------------------------------------------------------
void CPlayerInventory::SOUpdated( SOID_t owner, const GCSDK::CSharedObject *pObject, GCSDK::ESOCacheEvent eEvent )
{
#ifdef _DEBUG
	{
		CSteamID steamIDOwner( owner.ID() );

		static CSteamID spewSteamID;
		static GCSDK::ESOCacheEvent spewEvent;
		static double spewTime = 0;
		if ( spewSteamID.IsValid() && spewSteamID == steamIDOwner && spewEvent == eEvent && Plat_FloatTime() - spewTime < 3.0f )
		{
			; // same event
		}
		else
		{
			spewSteamID = steamIDOwner;
			spewEvent = eEvent;
			spewTime = Plat_FloatTime();
			Msg("CPlayerInventory::SOUpdated %s [event = %u]\n", steamIDOwner.Render(), eEvent );
		}
	}
#endif

	if ( owner != m_OwnerID )
		return;

	// We shouldn't get these notifications unless we're subscribed, right?
	if ( m_pSOCache == NULL)
	{
		Assert( m_pSOCache );
		return;
	}

	// Don't bother unless it's an incremental notification.
	// For mass updates, we'll do everything more efficiently in one place
	if ( eEvent != GCSDK::eSOCacheEvent_Incremental )
	{
		Assert( eEvent == GCSDK::eSOCacheEvent_Subscribed || eEvent == GCSDK::eSOCacheEvent_Resubscribed );
		return;
	}


	bool bChanged = false;

	switch ( pObject->GetTypeID() )
	{
	case CEconItem::k_nTypeID:
	{
		CEconItem *pEconItem = (CEconItem *)pObject;

		CEconItemView *pScriptItem = GetInventoryItemByItemID( pEconItem->GetItemID() );
		if ( pScriptItem )
		{
			if ( FilloutItemFromEconItem( pScriptItem, pEconItem ) )
			{
				ItemHasBeenUpdated( pScriptItem, false, false, k_EInventoryItemUpdated );
			}

			bChanged = true;
		}
		else
		{
			// The item isn't in this inventory right now. But it may need to be 
			// after the update, so try adding it and see if the inventory wants it.
			bChanged = AddEconItem( pEconItem, false, false, false );
		}
	}
	break;
	case CEconDefaultEquippedDefinitionInstanceClient::k_nTypeID:
	{
		CEconDefaultEquippedDefinitionInstanceClient *pDefaultEquippedDefinitionInstance = (CEconDefaultEquippedDefinitionInstanceClient *)pObject;
		SetDefaultEquippedDefinitionItemBySlot( pDefaultEquippedDefinitionInstance->Obj().class_id(), 
												pDefaultEquippedDefinitionInstance->Obj().slot_id(), 
												pDefaultEquippedDefinitionInstance->Obj().item_definition() );

		DefaultEquippedDefinitionHasBeenUpdated( pDefaultEquippedDefinitionInstance );

#ifdef CLIENT_DLL
		if ( econ_debug_loadout_ui.GetBool() )
		{
			const CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinition( pDefaultEquippedDefinitionInstance->Obj().item_definition() );
			if ( pDef )
			{
				ConColorMsg( Color( 205, 0, 205, 255 ), "LOADOUT GC UPDATE BaseItem \"%s\" to slot: %i\n", pDef->GetDefinitionName(), pDefaultEquippedDefinitionInstance->Obj().slot_id() );
			}
		}
#endif
#ifdef GAME_DLL
		bChanged = true;
#endif
	}
	break;
	case CEconPersonaDataPublic::k_nTypeID:
	{
#ifdef GAME_DLL
		bChanged = true;
#endif
	}
	break;
	}

	if ( bChanged )
	{
#ifdef CLIENT_DLL
		// Client doesn't update inventory while items are moving in a backpack sort. Does it once at the sort end instead.
		if ( !InventoryManager()->IsInBackpackSort() )
#endif
		{
			SendInventoryUpdateEvent();
		}
#ifdef _DEBUG
		if ( item_inventory_debug.GetBool() )
		{
			DumpInventoryToConsole( true );
		}
#endif
	}
}


//-----------------------------------------------------------------------------
// Purpose: Removes the script item associated with this econ item
//-----------------------------------------------------------------------------
void CPlayerInventory::SODestroyed( SOID_t owner, const GCSDK::CSharedObject *pObject, GCSDK::ESOCacheEvent eEvent )
{
#ifdef _DEBUG
	Msg("CPlayerInventory::SODestroyed %s [event = %u]\n", CSteamID( owner.ID() ).Render(), eEvent );
#endif

	if( pObject->GetTypeID() != CEconItem::k_nTypeID )
		return;
	if ( owner != m_OwnerID )
		return;

	// We shouldn't get these notifications unless we're subscribed, right?
	if ( m_pSOCache == NULL)
	{
		Assert( m_pSOCache );
		return;
	}

	// Don't bother unless it's an incremental notification.
	// For mass updates, we'll do everything more efficiently in one place
	if ( eEvent != GCSDK::eSOCacheEvent_Incremental )
	{
		Assert( eEvent == GCSDK::eSOCacheEvent_Subscribed || eEvent == GCSDK::eSOCacheEvent_Resubscribed );
		return;
	}

	CEconItem *pEconItem = (CEconItem *)pObject;
	RemoveItem( pEconItem->GetItemID() );

#ifdef CLIENT_DLL
	InventoryManager()->OnItemDeleted( this );
#endif

	SendInventoryUpdateEvent();
}


//-----------------------------------------------------------------------------
// Purpose: This is our initial notification that this cache has been received
//			from the server.
//-----------------------------------------------------------------------------
void CPlayerInventory::SOCacheSubscribed( SOID_t owner, GCSDK::ESOCacheEvent eEvent )
{
	/** Removed for partner depot **/
	return;
}

bool CInventoryManager::IsValidPlayerClass( equipped_class_t unClass )
{
	const bool bResult = ItemSystem()->GetItemSchema()->IsValidClass( unClass );
	AssertMsg( bResult, "Invalid player class!" );
	return bResult;
}

bool CInventoryManager::IsValidSlot( equipped_slot_t unSlot )
{
	const bool bResult = ItemSystem()->GetItemSchema()->IsValidItemSlot( unSlot );
	AssertMsg( bResult, "Invalid item slot!" );
	return bResult;
}

//-----------------------------------------------------------------------------
// Purpose: Removes the script item associated with this econ item
//-----------------------------------------------------------------------------
void CPlayerInventory::ValidateInventoryPositions( void )
{
#ifdef TF2
	if ( engine->GetAppID() == 520 )
	{
		TFInventoryManager()->DeleteUnknowns( this );
	}
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerInventory::ItemHasBeenUpdated( CEconItemView *pItem, bool bUpdateAckFile, bool bWriteAckFile, EInventoryItemEvent eEventType )
{
#ifdef CLIENT_DLL
	// Handle the clientside ack file
	if ( bUpdateAckFile && !IsUnacknowledged(pItem->GetInventoryPosition()) )
	{
		if ( InventoryManager()->GetLocalInventory() == this )
		{
			InventoryManager()->SetAckedByGC( pItem, bWriteAckFile );
		}
	}
#endif
}

void CPlayerInventory::DefaultEquippedDefinitionHasBeenUpdated( CEconDefaultEquippedDefinitionInstanceClient *pDefaultEquippedDefinition )
{
}

void CPlayerInventory::MarkSetItemDescriptionsDirty( int nItemSetIndex )
{
	int nInventoryCount = GetItemCount();
	for ( int i = 0; i < nInventoryCount; i++ )
	{
		CEconItemView *pPotentialSetItem = GetItem( i );
		if ( !pPotentialSetItem )
			continue;

		if ( pPotentialSetItem->GetItemSetIndex() == nItemSetIndex )
		{
			pPotentialSetItem->MarkDescriptionDirty();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CPlayerInventory::SOCacheUnsubscribed( GCSDK::SOID_t ID, GCSDK::ESOCacheEvent eEvent )
{
#ifdef _DEBUG
	Msg("CPlayerInventory::SOCacheUnsubscribed %s [event = %u]\n", CSteamID( ID.ID() ).Render(), eEvent );
#endif

	if ( ID != m_OwnerID )
		return;

	m_bCurrentlySubscribedToSteam = false;

	/*
	[ Vitaliy / Oct-2015 ] --- no longer dropping all references to everything just because we got unsubscribed of our
	user's Steam SO cache. All the items are still valid to be used even though we might not be getting updates of new items.
	This can happen if user's GC session drops for some reason, but GS session is still active.
	m_pSOCache = NULL;
	m_pRecipeCache = NULL;
	m_Items.Purge();
	m_aDefaultEquippedDefinitionItems.PurgeAndDeleteElements();
	*/
}


//-----------------------------------------------------------------------------
// Purpose: On the client this sends the "inventory_updated" event. On the server
//			it does nothing.
//-----------------------------------------------------------------------------
void CPlayerInventory::SendInventoryUpdateEvent()
{
#ifdef CLIENT_DLL
	IGameEvent *event = gameeventmanager->CreateEvent( "inventory_updated" );
	if ( event )
	{
		gameeventmanager->FireEventClientSide( event );
	}
#endif
#if defined( GAME_DLL ) && !defined( NO_STEAM_GAMECOORDINATOR )
	extern void OnInventoryUpdatedForSteamID( CSteamID steamID );
	OnInventoryUpdatedForSteamID( GetSteamIDFromSOID( m_OwnerID ) );
#endif
}


//-----------------------------------------------------------------------------
// Purpose: Fills out all the fields in the script item based on what's in the
//			econ item
//-----------------------------------------------------------------------------
bool CPlayerInventory::FilloutItemFromEconItem( CEconItemView *pScriptItem, CEconItem *pEconItem )
{
	// We need to detect the case where items have been updated & moved bags / positions.
	uint32 iOldPos = pScriptItem->GetInventoryPosition();
	bool bWasInThisBag = ItemShouldBeIncluded( iOldPos );

	// Ignore items that this inventory doesn't care about
	if ( !ItemShouldBeIncluded( pEconItem->GetInventoryToken() ) )
	{
		// The item has been moved out of this bag. Ensure our derived inventory classes know.
		if ( bWasInThisBag )
		{
			// We need to update it before it's removed.
			ItemHasBeenUpdated( pScriptItem, false, false, k_EInventoryItemDestroyed );

			RemoveItem( pEconItem->GetItemID() );
		}

		return false;
	}

	pScriptItem->Init( pEconItem->GetDefinitionIndex(), pEconItem->GetQuality(), pEconItem->GetItemLevel(), pEconItem->GetAccountID() );
	if ( !pScriptItem->IsValid() )
		return false;

	pScriptItem->SetItemID( pEconItem->GetItemID() );

	pScriptItem->SetInventoryPosition( pEconItem->GetInventoryToken() );
	OnItemChangedPosition( pScriptItem, iOldPos );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerInventory::DumpInventoryToConsole( bool bRoot )
{
	if ( bRoot )
	{
#ifdef CLIENT_DLL
		Msg("(CLIENT) Inventory:\n");
#else
		Msg("(SERVER) Inventory for account (%d):\n", GetSteamIDFromSOID( m_OwnerID ).GetAccountID() );
#endif
		Msg("  Version: %llu:\n", m_pSOCache ? m_pSOCache->GetVersion() : -1 );
	}

	int iCount = m_Items.GetItemVector().Count();
	Msg("   Num items: %d\n", iCount );
	for ( int i = 0; i < iCount; i++ )
	{
		Msg( "      %s (ID %llu)\n", m_Items.GetItemVector()[ i ]->GetStaticData()->GetDefinitionName(), m_Items.GetItemVector()[ i ]->GetItemID() );
	}

	iCount = m_aDefaultEquippedDefinitionItems.Count();
	Msg("   Default equipped definitions: %d\n", iCount );
	for ( int i = 0; i < iCount; i++ )
	{
		Msg( "      %s (ID %llu)\n", m_aDefaultEquippedDefinitionItems[ i ]->GetStaticData()->GetDefinitionName(), m_Items.GetItemVector()[ i ]->GetItemID() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerInventory::RemoveItem( itemid_t iItemID )
{
	CEconItemView *pItem = GetInventoryItemByItemID( iItemID );
	if ( pItem )
	{
		int nItemSet = pItem->GetItemSetIndex();
		if ( nItemSet )
		{
			const CEconItemSetDefinition *pItemSetDef = GetItemSchema()->GetItemSetByIndex( nItemSet );
			if ( pItemSetDef && pItemSetDef->m_bIsCollection )
			{
				MarkSetItemDescriptionsDirty( nItemSet );
			}
		}

		m_Items.Remove( iItemID );

#ifdef _DEBUG
		if ( item_inventory_debug.GetBool() )
		{
			DumpInventoryToConsole( true );
		}
#endif
	}

	// Don't need to resort because items will still be in order
}

//-----------------------------------------------------------------------------
// Purpose: Finds the item in our inventory that matches the specified global index
//-----------------------------------------------------------------------------
CEconItemView *CPlayerInventory::GetInventoryItemByItemID( itemid_t iIndex ) const
{
	// Early out for weapon ID 0
	if ( iIndex == 0 )
		return NULL;

	ItemIdToItemMap_t::IndexType_t idx  = m_Items.GetItemMap().Find( iIndex );
	return m_Items.GetItemMap().IsValidIndex( idx ) ? m_Items.GetItemMap()[ idx ] : NULL;
	/*
	int iCount = m_aInventoryItems.Count();
	for ( int i = 0; i < iCount; i++ )
	{
		if ( m_aInventoryItems[i]->GetItemID() == iIndex )
		{
			if ( pIndex )
			{
				*pIndex = i;
			}

			return m_aInventoryItems[i];
		}
	}

	return NULL;
	*/
}

void CPlayerInventory::FindItemsByType( EItemType eType, CUtlVector< CEconItemView* >& outVec )
{
	for ( int i = 0; i < m_Items.GetItemVector().Count(); ++i )
	{
		if ( m_Items.GetItemVector()[ i ]->GetItemDefinition()->GetItemType() == eType )
		{
			outVec.AddToTail( m_Items.GetItemVector()[ i ] );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Finds the item in our inventory in the specified position
//-----------------------------------------------------------------------------
CEconItemView *CPlayerInventory::GetItemByPosition( int iPosition, int *pIndex )
{
	int iCount = m_Items.GetItemVector().Count();
	for ( int i = 0; i < iCount; i++ )
	{
		if ( m_Items.GetItemVector()[ i ]->GetInventoryPosition() == ( unsigned int ) iPosition )
		{
			if ( pIndex )
			{
				*pIndex = i;
			}

			return m_Items.GetItemVector()[ i ];
		}
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Get the index for the item in our inventory utlvector
//-----------------------------------------------------------------------------
int	CPlayerInventory::GetIndexForItem( CEconItemView *pItem )
{
	int iCount = m_Items.GetItemVector().Count();
	for ( int i = 0; i < iCount; i++ )
	{
		if ( m_Items.GetItemVector()[ i ]->GetItemID() == pItem->GetItemID() )
			return i;
	}

	return -1;
}

//-----------------------------------------------------------------------------
// Purpose: Get the item object cache data for the specified item
//-----------------------------------------------------------------------------
CEconItem *CPlayerInventory::GetSOCDataForItem( itemid_t iItemID ) 
{
	if ( iItemID == 0 )
		return NULL;

	CEconItem* pData = NULL;
	if ( !m_pSOCache )
	{
		pData = GetEconItemFromStringTable( iItemID );
	}

#ifdef CLIENT_DLL
	if ( pData )
	{
		// Don't access the live inventory data when playing a demo
		bool bIsLiveBroadcast = engine->GetDemoPlaybackParameters() && engine->GetDemoPlaybackParameters()->m_bPlayingLiveRemoteBroadcast;
		if ( ( engine->IsPlayingDemo() && !bIsLiveBroadcast ) || ( engine->IsHLTV() && this != InventoryManager()->GetLocalInventory() ) )
			return pData;
	}
#endif

	if ( m_pSOCache && !pData )
	{
		CEconItem soIndex;
		soIndex.SetItemID( iItemID );
		pData = (CEconItem*) m_pSOCache->FindSharedObject( soIndex );
	}

	return pData;
}

const CEconItem *CPlayerInventory::GetSOCDataForItem( itemid_t iItemID ) const
{ 
	if ( iItemID == 0 )
		return NULL;

	CEconItem* pData = NULL;
	if ( !m_pSOCache )
	{
		pData = GetEconItemFromStringTable( iItemID );
	}

	if ( m_pSOCache && !pData )
	{
		CEconItem soIndex;
		soIndex.SetItemID( iItemID );
		pData = (CEconItem*) m_pSOCache->FindSharedObject( soIndex );
	}

	return pData;
}

#if defined (_DEBUG) && defined(CLIENT_DLL)
CON_COMMAND_F( item_deleteall, "WARNING: Removes all of the items in your inventory.", FCVAR_CHEAT )
{
	CPlayerInventory *pInventory = InventoryManager()->GetLocalInventory();
	if ( !pInventory )
		return;

	int iCount = pInventory->GetItemCount();
	for ( int i = 0; i < iCount; i++ )
	{
		CEconItemView *pItem = pInventory->GetItem(i);
		if ( pItem )
		{
			InventoryManager()->DeleteItem( pItem->GetItemID() );
		}
	}

	InventoryManager()->UpdateLocalInventory();
}
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CPlayerInventory::GetItemCount( uint32 unItemDef )
{
	int iOwnedCount = 0;

	int iCount = GetItemCount();
	for ( int i = 0; i < iCount; i++ )
	{
		CEconItemView *pTmp = GetItem( i );
		if ( !pTmp )
			continue;

		if ( pTmp->GetItemDefinition()->GetDefinitionIndex() == unItemDef )
			iOwnedCount++;
	}

	return iOwnedCount;
}

CEconItemView* CPlayerInventory::FindDefaultEquippedDefinitionItemBySlot( int iClass, int iSlot ) const
{
	uint32 nSlotValue = iClass * LOADOUT_POSITION_COUNT + iSlot;

	FOR_EACH_VEC( m_aDefaultEquippedDefinitionItems, i )
	{
		if ( m_aDefaultEquippedDefinitionItems[ i ]->GetInventoryPosition() == nSlotValue )
		{
			return m_aDefaultEquippedDefinitionItems[ i ];
		}
	}

	return NULL;
}

bool CPlayerInventory::GetDefaultEquippedDefinitionItemSlotByDefinitionIndex( item_definition_index_t nDefIndex, int nClass, int* /*out*/ pnSlot )
{
	FOR_EACH_VEC( m_aDefaultEquippedDefinitionItems, i )
	{
		if ( m_aDefaultEquippedDefinitionItems[ i ]->GetItemDefinition()->GetDefinitionIndex() == nDefIndex )
		{
			int nClassTemp = m_aDefaultEquippedDefinitionItems[ i ]->GetInventoryPosition() / LOADOUT_POSITION_COUNT;
			if ( nClassTemp == nClass )
			{
				*pnSlot = m_aDefaultEquippedDefinitionItems[ i ]->GetInventoryPosition() - nClass * LOADOUT_POSITION_COUNT;
				return true;
			}
		}
	}

	return false;
}

void CPlayerInventory::SetDefaultEquippedDefinitionItemBySlot( int iClass, int iSlot, item_definition_index_t iDefIndex )
{
	uint32 nInventoryPosition = iClass * LOADOUT_POSITION_COUNT + iSlot;

	FOR_EACH_VEC( m_aDefaultEquippedDefinitionItems, i )
	{
		CEconItemView *pItemView = m_aDefaultEquippedDefinitionItems[ i ];
		if ( pItemView->GetInventoryPosition() == nInventoryPosition )
		{
			if ( iDefIndex == 0 )
			{
				delete m_aDefaultEquippedDefinitionItems[ i ];
				m_aDefaultEquippedDefinitionItems.Remove( i );
				return;
			}
			else
			{
				pItemView->Init( iDefIndex, AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );
				return;
			}
		}
	}

	if ( iDefIndex == 0 || iSlot == INVALID_EQUIPPED_SLOT )
		return;

	CEconItemView *pNewItem = new CEconItemView;
	pNewItem->Init( iDefIndex, AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );

	if ( !pNewItem->IsValid() )
		return;

	int nIndex = m_aDefaultEquippedDefinitionItems.AddToTail( pNewItem );
	m_aDefaultEquippedDefinitionItems[ nIndex ]->SetInventoryPosition( nInventoryPosition );
}

//-----------------------------------------------------------------------------
// [CSGO2019] Route-A: the client keeps the equipped items itself (no GC/SOCache to read them
// from), so a chosen skin has to keep its paint kit here - GetItemInLoadout() returns this view
// and everything else (inventory UI, buy menu, in-game item generation) works off it.
//-----------------------------------------------------------------------------
void CPlayerInventory::SetDefaultEquippedItemBySlot( int iClass, int iSlot, item_definition_index_t iDefIndex, int iPaintKitIndex )
{
	if ( iDefIndex == 0 || iSlot == INVALID_EQUIPPED_SLOT )
	{
		SetDefaultEquippedDefinitionItemBySlot( iClass, iSlot, 0 );
		return;
	}

	uint32 nInventoryPosition = iClass * LOADOUT_POSITION_COUNT + iSlot;

	FOR_EACH_VEC( m_aDefaultEquippedDefinitionItems, i )
	{
		CEconItemView *pItemView = m_aDefaultEquippedDefinitionItems[ i ];
		if ( pItemView->GetInventoryPosition() != nInventoryPosition )
			continue;

		pItemView->Init( iDefIndex, AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );
		// [CSGO2019] Carve a combined def+paint id into the view. Weapon code checks the item id
		// (e.g. CCSPlayer::Weapon_CanUse rejects knives without one), and an id of 0 also makes the
		// item look "not really owned" to several other systems.
		pItemView->SetItemID( CombinedItemIdMakeFromDefIndexAndPaint( ( uint16 )iDefIndex, ( uint16 )iPaintKitIndex ) );
		if ( iPaintKitIndex != 0 )
			pItemView->SetOrAddAttributeValueByName( "set item texture prefab", ( float )iPaintKitIndex );
		return;
	}

	CEconItemView *pNewItem = new CEconItemView;
	pNewItem->Init( iDefIndex, AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );
	pNewItem->SetItemID( CombinedItemIdMakeFromDefIndexAndPaint( ( uint16 )iDefIndex, ( uint16 )iPaintKitIndex ) );
	if ( iPaintKitIndex != 0 )
		pNewItem->SetOrAddAttributeValueByName( "set item texture prefab", ( float )iPaintKitIndex );

	if ( !pNewItem->IsValid() )
	{
		delete pNewItem;
		return;
	}

	int nIndex = m_aDefaultEquippedDefinitionItems.AddToTail( pNewItem );
	m_aDefaultEquippedDefinitionItems[ nIndex ]->SetInventoryPosition( nInventoryPosition );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CPlayerInventory::GetRecipeCount() const
{
	const CUtlMap<int, CEconCraftingRecipeDefinition *, int, CDefLess<int> >& mapRecipes = ItemSystem()->GetItemSchema()->GetRecipeDefinitionMap();

	return mapRecipes.Count();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const CEconCraftingRecipeDefinition *CPlayerInventory::GetRecipeDef( int iIndex ) const
{
	if ( !m_pSOCache )
		return NULL;

	if ( iIndex < 0 || iIndex >= GetRecipeCount() )
		return NULL;

	const CUtlMap<int, CEconCraftingRecipeDefinition *, int, CDefLess<int> >& mapRecipes = ItemSystem()->GetItemSchema()->GetRecipeDefinitionMap();

	// Store off separate index for "number of items iterated over" in case something
	// deletes from the recipes map out from under us.
	int j = 0;
	FOR_EACH_MAP_FAST( mapRecipes, i )
	{
		if ( j == iIndex )
			return mapRecipes[i];

		j++;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const CEconCraftingRecipeDefinition *CPlayerInventory::GetRecipeDefByDefIndex( uint16 iDefIndex ) const
{
	if ( !m_pSOCache )
		return NULL;

	// check always-known recipes
	const CUtlMap<int, CEconCraftingRecipeDefinition *, int, CDefLess<int> >& mapRecipes = ItemSystem()->GetItemSchema()->GetRecipeDefinitionMap();
	int i = mapRecipes.Find( iDefIndex );
	if ( i != mapRecipes.InvalidIndex() )
		return mapRecipes[i];

	return NULL;
}

int CPlayerInventory::GetMaxCraftIngredientsNeeded( const CUtlVector< itemid_t >& vecCraftItems ) const
{
	int nMax = 0;
	int nPossible = GetPossibleCraftResultsCount( vecCraftItems );

	for ( int i = 0; i < nPossible; ++i )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetPossibleCraftResult( vecCraftItems, i );
		if ( nMax < pRecipe->GetTotalInputItemsRequired() )
		{
			nMax = pRecipe->GetTotalInputItemsRequired();
		}
	}

	return nMax;
}

void CPlayerInventory::GetMarketCraftCompletionLink( const CUtlVector< itemid_t >& vecCraftItems, char *pchLink, int nNumChars ) const
{
	int nCollection = -2;

	bool bWeapons = false;
	bool bNonWeapons = false;
	bool bStatTrak = false;
	FOR_EACH_VEC( vecCraftItems, nCraftItem )
	{
		const CEconItem *pEconItem = GetSOCDataForItem( vecCraftItems[ nCraftItem ] );
		if ( !pEconItem )
			continue;

		if ( ( StringHasPrefix( pEconItem->GetItemDefinition()->GetDefinitionName(), "weapon_" ) ) )
		{
			bWeapons = true;
		}
		else
		{
			bNonWeapons = true;
		}

		if ( !bStatTrak )
		{
			static CSchemaAttributeDefHandle pAttr_KillEater( "kill eater" );
			if ( pEconItem->FindAttribute( pAttr_KillEater ) )
				bStatTrak = true;
		}

		if ( nCollection )
		{
			// Found the first collection type
			nCollection = pEconItem->GetItemSetIndex();
		}
		else if ( nCollection != pEconItem->GetItemSetIndex() )
		{
			// Found more than 1 collection type
			nCollection = -1;
		}
	}

	int nRarity = -2;
	int nPossibleCount = GetPossibleCraftResultsCount( vecCraftItems );

	// We can only match a collection if all the items have a matching collection and there's at leas 1 possible craft outcome
	bool bMatchCollection = nCollection > 0 && nPossibleCount > 0;

	for ( int i = 0; i < nPossibleCount; ++i )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetPossibleCraftResult( vecCraftItems, i );

		// Can only do a rarity if everything is all weapons or all non-weapons since they localize differently
		if ( ( bWeapons && !bNonWeapons ) || ( !bWeapons && bNonWeapons ) )
		{
			const CUtlVector< CItemSelectionCriteria > *pInputItems = pRecipe->GetInputItems();
			FOR_EACH_VEC( *pInputItems, nInput )
			{
				const CItemSelectionCriteria *pInput = &((*pInputItems)[ nInput ]);

				// RARITY

				int nTempRarity = -1;

				if ( pInput->BRaritySet() )
				{
					nTempRarity = pInput->GetRarity();
				}
				else
				{
					const char *pchRarity = pInput->GetValueForFirstConditionOfFieldName( "*rarity" );
					if ( pchRarity )
					{
						const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinitionByName( pchRarity );
						if ( pRarity )
						{
							nTempRarity = pRarity->GetDBValue();
						}
					}
				}

				if ( nRarity == -2 )
				{
					nRarity = nTempRarity;
				}
				else if ( nRarity != nTempRarity )
				{
					nRarity = -1;
				}
			}
		}

		if ( bMatchCollection )
		{
			const CUtlVector< CItemSelectionCriteria > *pOutputItems = &(pRecipe->GetOutputItems());
			FOR_EACH_VEC( *pOutputItems, nOutput )
			{
				const CItemSelectionCriteria *pOutput = &((*pOutputItems)[ nOutput ]);

				if ( pOutput->GetValueForFirstConditionOfFieldName( "*match_set_rarity" ) == NULL )
				{
					bMatchCollection = false;
				}
			}
		}
	}

	V_snprintf( pchLink, nNumChars, "http://%ssteamcommunity.com/market/search?appid=730&lock_appid=730&q=",
		( steamapicontext->SteamUtils()->GetConnectedUniverse() == k_EUniversePublic ) ? "" : "beta." );

	if ( nRarity >= 0 || bMatchCollection || bStatTrak )
	{
		// Special search tags
		// http://steamcommunity.com/market/search?appid=730&q=%22The+Arms+Deal+Collection%22+%22Mil-Spec+Grade%22
		const CEconItemRarityDefinition *pRarity = GetItemSchema()->GetRarityDefinition( nRarity );
		if ( pRarity )
		{	// see "econ_assetapi_context.cpp : Rarity Tag"
			// &category_730_Rarity%5B%5D=tag_Rarity_Ancient_Weapon
			V_strncat( pchLink, "&category_730_Rarity%5B%5D=tag_", nNumChars );
			const char *pchLocKey = pRarity->GetLocKey();
			if ( ( nRarity != 7 ) && bWeapons )
				pchLocKey = pRarity->GetWepLocKey();
			V_strncat( pchLink, pchLocKey, nNumChars );
		}

		if ( bMatchCollection )
		{
			// &category_730_ItemSet%5B%5D=tag_set_bravo_i
			const IEconItemSetDefinition *pCollection = GetItemSchema()->GetItemSet( nCollection );
			if ( pCollection )
			{	// see "econ_assetapi_context.cpp : ItemSet"
				char const *pchName = pCollection->GetName();
				V_strncat( pchLink, "&category_730_ItemSet%5B%5D=tag_", nNumChars );
				V_strncat( pchLink, pchName, nNumChars );
			}
		}

		if ( bStatTrak )
		{
			V_strncat( pchLink, "&category_730_Quality%5B%5D=tag_strange", nNumChars );
		}

		// Replace spaces with +
		char *pCurrentChar = pchLink;
		while ( *pCurrentChar != '\0' )
		{
			if ( *pCurrentChar == ' ' )
			{
				*pCurrentChar = '+';
			}

			pCurrentChar++;
		}
	}

	V_strncat( pchLink, "&", nNumChars ); // this allows us to defeat PHP redirects duplicating GETPARAMS!
}

int CPlayerInventory::GetPossibleCraftResultsCount( const CUtlVector< itemid_t >& vecCraftItems ) const
{
	if ( m_nTargetRecipe >= 0 )
		return 1;

	CUtlVector< CEconItem* > vecCraftEconItems;
	FOR_EACH_VEC( vecCraftItems, i )
	{
		const CEconItem *pEconItem = GetSOCDataForItem( vecCraftItems[ i ] );
		if ( !pEconItem )
			continue;

		vecCraftEconItems.AddToTail( const_cast< CEconItem* >( pEconItem ) );
	}

	return GetPossibleCraftResultsCount( vecCraftEconItems );
}

int CPlayerInventory::GetPossibleCraftResultsCount( const CUtlVector< CEconItem* >& vecCraftEconItems ) const
{
	if ( m_nTargetRecipe >= 0 )
		return 1;

	int nPossibleRecipes = 0;

	int nRecipeCount = GetRecipeCount();
	for ( int i = 0; i < nRecipeCount; ++i )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetRecipeDef( i );
		if ( !pRecipe || pRecipe->IsDisabled() )
			continue;

		if ( m_nTargetRecipe < -1 && m_nTargetRecipe != pRecipe->GetFilter() )
			continue;

		// Early out if it uses less items than we're crafting
		if ( pRecipe->GetTotalInputItemsRequired() < vecCraftEconItems.Count() )
			continue;

		// If it has any items do they conflict?
		if ( vecCraftEconItems.Count() > 0 && !pRecipe->ItemListMatchesInputs( vecCraftEconItems, true ) )
			continue;

		nPossibleRecipes++;
	}

	return nPossibleRecipes;
}

const CEconCraftingRecipeDefinition *CPlayerInventory::GetPossibleCraftResult( const CUtlVector< itemid_t >& vecCraftItems, int nIndex ) const
{
	if ( m_nTargetRecipe >= 0 )
	{
		if ( nIndex > 0 )
			return NULL;

		return GetRecipeDef( m_nTargetRecipe );
	}

	int nPossibleRecipes = 0;

	CUtlVector< CEconItem* > vecCraftEconItems;
	FOR_EACH_VEC( vecCraftItems, i )
	{
		const CEconItem *pEconItem = GetSOCDataForItem( vecCraftItems[ i ] );
		if ( !pEconItem )
			continue;

		vecCraftEconItems.AddToTail( const_cast< CEconItem* >( pEconItem ) );
	}

	int nRecipeCount = GetRecipeCount();
	for ( int i = 0; i < nRecipeCount; ++i )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetRecipeDef( i );
		if ( !pRecipe || pRecipe->IsDisabled() )
			continue;

		if ( m_nTargetRecipe < -1 && m_nTargetRecipe != pRecipe->GetFilter() )
			continue;

		// Early out if it uses less items than we're crafting
		if ( pRecipe->GetTotalInputItemsRequired() < vecCraftEconItems.Count() )
			continue;

		// If it has any items do they conflict?
		if ( vecCraftEconItems.Count() > 0 && !pRecipe->ItemListMatchesInputs( vecCraftEconItems, true ) )
			continue;

		if ( nPossibleRecipes == nIndex )
		{
			return pRecipe;
		}

		nPossibleRecipes++;
	}

	return NULL;
}

int CPlayerInventory::GetPossibleCraftResultID( const CUtlVector< itemid_t >& vecCraftItems, int nIndex ) const
{
	const CEconCraftingRecipeDefinition *pRecipe = GetPossibleCraftResult( vecCraftItems, nIndex );
	if ( !pRecipe )
		return -1;

	return pRecipe->GetDefinitionIndex();
}

const wchar_t* CPlayerInventory::GetPossibleCraftResultName( const CUtlVector< itemid_t >& vecCraftItems, int nIndex ) const
{
	const CEconCraftingRecipeDefinition *pRecipe = GetPossibleCraftResult( vecCraftItems, nIndex );
	if ( !pRecipe )
		return L"";

	return pRecipe->GetLocName();
}

const wchar_t* CPlayerInventory::GetPossibleCraftResultDescription( const CUtlVector< itemid_t >& vecCraftItems, int nIndex ) const
{
	const CEconCraftingRecipeDefinition *pRecipe = GetPossibleCraftResult( vecCraftItems, nIndex );
	if ( !pRecipe )
		return L"";

	return pRecipe->GetLocDescription();
}

bool CPlayerInventory::CanAddToCraftTarget( const CUtlVector< itemid_t >& vecCraftItems, itemid_t nNewItem ) const
{
	const CEconCraftingRecipeDefinition *pRecipe = NULL;

	if ( m_nTargetRecipe < 0 )
	{
		if ( m_nTargetRecipe != CRAFT_FILTER_COLLECT && m_nTargetRecipe != CRAFT_FILTER_TRADEUP )
		{
			return true;
		}
	}
	else
	{
		pRecipe = GetRecipeDef( m_nTargetRecipe );
		if ( !pRecipe || pRecipe->IsDisabled() )
			return false;
	}

	const CEconItem *pEconItem = GetSOCDataForItem( nNewItem );
	if ( !pEconItem )
		return false;

	int nSet = pEconItem->GetItemSetIndex();

	CUtlVector< CEconItem* > vecCraftEconItems;
	FOR_EACH_VEC( vecCraftItems, i )
	{
		const CEconItem *pTempEconItem = GetSOCDataForItem( vecCraftItems[ i ] );
		if ( !pTempEconItem )
			continue;

		// You can't put an item in twice!
		if ( vecCraftItems[ i ] == nNewItem )
			return false;

		if ( m_nTargetRecipe == CRAFT_FILTER_COLLECT )
		{
			// Collecting requires items from the same set!
			if ( nSet != pTempEconItem->GetItemSetIndex() )
			{
				return false;
			}
		}
		else if ( m_nTargetRecipe == CRAFT_FILTER_TRADEUP )
		{
			// Trading up requires items from the same rarity!
			if ( pEconItem->GetRarity() != pTempEconItem->GetRarity() )
			{
				return false;
			}
		}

		vecCraftEconItems.AddToTail( const_cast< CEconItem* >( pTempEconItem ) );
	}

	vecCraftEconItems.AddToTail( const_cast< CEconItem* >( pEconItem ) );

	if ( !pRecipe )
	{
		return GetPossibleCraftResultsCount( vecCraftEconItems ) > 0;
	}

	// Early out if we already have enough items in the recipe
	if ( pRecipe->GetTotalInputItemsRequired() < vecCraftEconItems.Count() )
		return false;
	
	// Does the items + the new one work for the target?
	return pRecipe->ItemListMatchesInputs( vecCraftEconItems, true );
}

bool CPlayerInventory::IsCraftReady( const CUtlVector< itemid_t >& vecCraftItems, int16 &nRecipe ) const
{
	CUtlVector< CEconItem* > vecCraftEconItems;
	FOR_EACH_VEC( vecCraftItems, i )
	{
		const CEconItem *pEconItem = GetSOCDataForItem( vecCraftItems[ i ] );
		if ( !pEconItem )
			continue;

		vecCraftEconItems.AddToTail( const_cast< CEconItem* >( pEconItem ) );
	}

	if ( m_nTargetRecipe >= 0 )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetRecipeDef( m_nTargetRecipe );
		if ( !pRecipe || pRecipe->IsDisabled() )
			return false;

		// Early out if it uses less items than we're crafting
		if ( pRecipe->GetTotalInputItemsRequired() < vecCraftEconItems.Count() )
			return false;

		// If it has any items do they conflict?
		if ( vecCraftEconItems.Count() > 0 && !pRecipe->ItemListMatchesInputs( vecCraftEconItems ) )
			return false;

		nRecipe = m_nTargetRecipe;
		return true;
	}

	bool bIsReady = false;

	int nRecipeCount = GetRecipeCount();
	for ( int i = 0; i < nRecipeCount; ++i )
	{
		const CEconCraftingRecipeDefinition *pRecipe = GetRecipeDef( i );
		if ( !pRecipe || pRecipe->IsDisabled() )
			continue;

		// Early out if it uses less items than we're crafting
		if ( pRecipe->GetTotalInputItemsRequired() < vecCraftEconItems.Count() )
			continue;

		// If it has any items do they conflict?
		if ( vecCraftEconItems.Count() > 0 && !pRecipe->ItemListMatchesInputs( vecCraftEconItems ) )
			continue;

		if ( !bIsReady )
		{
			bIsReady = true;
			nRecipe = pRecipe->GetDefinitionIndex();
		}
		else
		{
			// Found 2 valid recipes!
			return false;
		}
	}

	return bIsReady;
}

void CPlayerInventory::CraftIngredients( const CUtlVector< itemid_t >& vecCraftItems ) const
{
	/** Removed for partner depot **/
}

void CPlayerInventory::ClearItemCustomName( itemid_t iIndex )
{
	/** Removed for partner depot **/
}

void CPlayerInventory::WearItemSticker( itemid_t iIndex, int nSlot, float flStickerWearCurrent )
{
	/** Removed for partner depot **/
}


void CPlayerInventory::CItemContainers::Add( CEconItemView* pItem )
{
	Assert( DbgValidate() );
	m_vecInventoryItems.AddToTail( pItem );
	m_mapItemIDToItemView.Insert( pItem->GetItemID(), pItem );

	Assert( DbgValidate() );
}

void CPlayerInventory::CItemContainers::Remove( itemid_t ullItemID )
{
	Assert( DbgValidate() );
	CUtlVectorFixedGrowable< CEconItemView *, 2 > arrPurgeAndDeleteItems;
	for ( ItemIdToItemMap_t::IndexType_t uiMapIdx = m_mapItemIDToItemView.Find( ullItemID );
		( uiMapIdx != m_mapItemIDToItemView.InvalidIndex() ) &&
		( m_mapItemIDToItemView.Key( uiMapIdx ) == ullItemID );
	)
	{
		arrPurgeAndDeleteItems.AddToTail( m_mapItemIDToItemView.Element( uiMapIdx ) );
		ItemIdToItemMap_t::IndexType_t uiNextMapIdx = m_mapItemIDToItemView.NextInorder( uiMapIdx );
		m_vecInventoryItems.FindAndRemove( m_mapItemIDToItemView.Element( uiMapIdx ) );
		m_mapItemIDToItemView.RemoveAt( uiMapIdx );
		uiMapIdx = uiNextMapIdx;
	}

	arrPurgeAndDeleteItems.PurgeAndDeleteElements();
	Assert( DbgValidate() );
}

void CPlayerInventory::CItemContainers::Purge()
{
	m_mapItemIDToItemView.Purge();
	m_vecInventoryItems.PurgeAndDeleteElements();
}

// Make sure each element in vector can be found in map and the pointers match, vise versa
// If we add more containers this will need to be rewritten to require all are synced.
bool CPlayerInventory::CItemContainers::DbgValidate() const
{
	CUtlRBTree< CEconItemView *, int, CDefLess< CEconItemView * > > rbItems;
	FOR_EACH_VEC( m_vecInventoryItems, i )
	{
		int idx = rbItems.InsertIfNotFound( m_vecInventoryItems[ i ] );
		if ( idx == rbItems.InvalidIndex() )
		{
			DebuggerBreakIfDebugging();
			return false;
		}
	}
	FOR_EACH_MAP( m_mapItemIDToItemView, i )
	{
		CEconItemView *pElem = m_mapItemIDToItemView.Element( i );
		if ( pElem->GetItemID() != m_mapItemIDToItemView.Key( i ) )
		{
			DebuggerBreakIfDebugging();
			return false;
		}
		if ( !rbItems.Remove( pElem ) )
		{
			DebuggerBreakIfDebugging();
			return false;
		}
	}
	if ( rbItems.Count() )
	{
		DebuggerBreakIfDebugging();
		return false;
	}

	return true;
}
