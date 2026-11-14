//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Inventory -- generated from _official_api_730/api_spec.json.
// JS global object: InventoryAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Inventory.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_INVENTORY_H
#define UICOMPONENT_INVENTORY_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUI_ItemPreviewPanel;

// Official build 730: registration 0x10534CC0, parser 0x10537070.
DECLARE_PANORAMA_EVENT3( PanoramaComponent_Inventory_ItemCustomizationNotification, int, const char *, const char * );
DECLARE_PANORAMA_EVENT1( PanoramaComponent_Inventory_CrateOpened, const char * );
DECLARE_PANORAMA_EVENT1( PanoramaComponent_Inventory_CrateOpenError, const char * );

// [CSGO2019] Sorting / filtering helpers used by the inventory item list panel
// (csgo_inventory_item_list.cpp). The official definitions lived in the code the partner
// depot removed; the sort tokens match the official table (see InventoryViewAPI_730.c).
enum InventorySort
{
	k_InventorySort_Age = 0,
	k_InventorySort_Rarity = 2,
	k_InventorySort_Alpha = 1,
	k_InventorySort_Slot = 3,
	k_InventorySort_Collection,
	k_InventorySort_Equipped,
};

InventorySort InventorySortFromName( const char *szName );

// [CSGO2019] Event used by the inventory item list panel (csgo_inventory_item_list.cpp); its
// handler takes (int, const char *, itemid_t, itemid_t), so the official declaration used the
// four-parameter form of the macro.
PANORAMA_COMPONENT_DECLARE_EVENT4( Inventory, PlayerEquipSlotChanged, int, const char *, itemid_t, itemid_t )

// [CSGO2019] Inventory item list filter (see csgo_inventory_item_list.cpp).
//
// Official build 730: parser 0x10527160, predicate 0x105274D0.
// Flags accumulate; category, definition, feature and capability each keep their last value.
class CInventoryFilters
{
public:
	explicit CInventoryFilters( const char *szFilterString );

	// true => the item does not match the filter and should be hidden
	bool BShouldFilterItem( const CEconItemView *pItem ) const;

private:
	uint32 m_unFlags;
	int m_nTeamFilter;
	uint32 m_unCapability;
	itemid_t m_unCapabilityItem;
	const CEconItemAttributeDefinition *m_pAttribute;
	CUtlString m_strCategory;
	CUtlString m_strDefinition;
	CUtlString m_strFeature;
};

class CUiComponent_Inventory : public CUiComponentGlobalInstanceHelper< CUiComponent_Inventory >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Inventory );

public:
	static int SortFunc_Helper( const CEconItemView **ppLHS, const CEconItemView **ppRHS, InventorySort eSort );
	const CUtlVector< itemid_t > &GetCraftIngredients() const { return m_vecCraftIngredients; }
	void CopyInventoryQuerySettings( CUtlString &sort, CUtlString &filters, CUtlString &name ) const;
	void RestoreInventoryQuerySettings( const char *sort, const char *filters, const char *name );
	void InvalidateInventoryQuery() { m_bInventoryQueryInitialized = false; }
	void SetItemSessionProperty( itemid_t itemID, const char *name, const char *value );

	void GetInventoryCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetInventoryUsagePercentage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetInventoryItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetInventorySortAndFilters( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSavedSortMethod( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSavedFilterMethod( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSortMethodsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSortMethodByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void AcknowledgeNewItems( const v8::FunctionCallbackInfo< v8::Value > &args );
	void AcknowledgeNewItembyItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void AcknowledgeNewBaseItems( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetUnacknowledgeItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetUnacknowledgeItemByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsItemInfoValid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsItemNew( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemTeam( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemBaseName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemRarityColor( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemRarity( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemGifterXuid( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemPickupMethod( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemStickerSlotCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemStickerImageBySlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemStickerCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemStickerNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemStickerImageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PreviewStickerInModelPanel( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsItemStickerAtExtremeWear( const v8::FunctionCallbackInfo< v8::Value > &args );
	void WearItemSticker( const v8::FunctionCallbackInfo< v8::Value > &args );
	void HighlightStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PeelEffectStickerBySlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsItemUnusual( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsItemDefault( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemAttributeValue( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetItemAttributeValueAsync( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemSessionPropertyValue( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetItemSessionPropertyValue( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ItemHasScorecardValues( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetScorecardAttributes( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemInventoryImage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemDefinitionIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetWeaponTypeString( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsFauxItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DoesItemMatchDefinitionByName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFauxItemIDFromDefAndPaintIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSlotSubPosition( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSet( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSetCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSetItemCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSetItemNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSetNameByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetWear( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemCertificateInfo( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveTournamentCoinItemId( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveSeasonCoinItemId( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveSeasonPassItemId( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFlairItemId( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFlairItemImage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetFlairItemName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAssociatedItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAssociatedItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsMarketable( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsPotentiallyMarketable( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsDeletable( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetNumItemsNeededToTradeUp( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsTool( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetToolType( const v8::FunctionCallbackInfo< v8::Value > &args );
	void UseTool( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetStatTrakSwapToolItems( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetStickerToolSlot( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetNameToolString( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ClearCustomName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void HasCustomName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsEquipped( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemCapabilitiesCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemCapabilityByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemCapabilityDisabledMessageByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetChosenActionItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetChosenActionItemIDByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DeleteItem( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SellItem( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLootListItemsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLootListAllEntriesAreAdditionalDrops( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLootListItemIdByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLootListUnusualItemImage( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLootListUnusualItemName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsInventoryImageCachable( const v8::FunctionCallbackInfo< v8::Value > &args );
	void LaunchWeaponPreviewPanel( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemSelectSound( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemMoveSound( const v8::FunctionCallbackInfo< v8::Value > &args );
	void ClearCraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args );
	void AddCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args );
	void RemoveCraftIngredient( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCraftIngredientCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCraftIngredientByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMaxCraftIngredientsNeeded( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMarketCraftCompletionLink( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPossibleCraftResultsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPossibleCraftResultID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPossibleCraftResultName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetPossibleCraftResultDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetCraftTarget( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsCraftReady( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CraftIngredients( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PlayItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args );
	void StopItemPreviewMusic( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CancelQuestAudio( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsQuestAudioPlaying( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMusicIDForPlayer( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMusicNameFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemInventoryImageFromMusicID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMusicDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void TestMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args );
	void SetDefaultMusicVolume( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTradeUpContractItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestIDFromQuestItem( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestGameMode( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestMapGroup( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestMap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DoesQuestTeamMatchPlayer( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestIcon( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsMissionRefuseAllowed( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAnItemIDGivenACampaignID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsCouponCrate( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemSet( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CheckCampaignOwnership( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignDescription( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeIDbyIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeState( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeSuccessors( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeDifficulty( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeOperationalPoints( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PlayCampaignNodeAudio( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PlayAudioFile( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DoesCampaignNodeHaveAudio( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeContentFile( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeCharacterName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeSubtitles( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetAQuestItemIDGivenCampaignNodeID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestItemIDFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignNodeFromQuestID( const v8::FunctionCallbackInfo< v8::Value > &args );
	void RequestNewMission( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMissionBacklog( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSecondsUntilNextMission( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMyCoinTotalPoints( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRequiredPointsForUpgrade( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemTypeFromEnum( const v8::FunctionCallbackInfo< v8::Value > &args );
	void DoesUserOwnQuest( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveQuest( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetActiveQuestEvents( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetUpcomingQuestEvents( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetQuestEventsByDay( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetLastCompletedNodeIDForCampaign( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsInventoryFull( const v8::FunctionCallbackInfo< v8::Value > &args );
	void OnViewOffers( const v8::FunctionCallbackInfo< v8::Value > &args );
	void CanUseStattTrakSwap( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetDecodeableRestriction( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetItemDefinitionName( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSprayTintColorCode( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSprayChargesAsBaseline( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCacheTypeElementsCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCacheTypeElementFieldByIndex( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCampaignForSeason( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetMaxLevel( const v8::FunctionCallbackInfo< v8::Value > &args );
	void RequestPrestigeCoin( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetRawDefinitionKey( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetInventoryStructureJSON( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetCategories( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetSubCategories( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroups( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupItems( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetGroupItemCount( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void HasTag( const v8::FunctionCallbackInfo< v8::Value > &args );
	void GetTagString( const v8::FunctionCallbackInfo< v8::Value > &args );
	void BuildItemTagsObject( const v8::FunctionCallbackInfo< v8::Value > &args );
	void BuildItemSchemaDefJSON( const v8::FunctionCallbackInfo< v8::Value > &args );
	void PrecacheCustomMaterials( const v8::FunctionCallbackInfo< v8::Value > &args );
	void IsValidItemID( const v8::FunctionCallbackInfo< v8::Value > &args );
	const char * GetEconItemDefinition( uint32 arg0 );

private:
	struct SessionProperty
	{
		itemid_t itemID;
		CUtlString name;
		CUtlString value;
	};
	CUtlVector< SessionProperty > m_SessionProperties;
	void RebuildInventoryQuery();
	CUtlVector< itemid_t > m_vecInventoryQuery;
	char m_szInventorySort[ 64 ];
	char m_szInventoryFilters[ 256 ];
	char m_szInventoryNameFilter[ 255 ];
	bool m_bInventoryQueryInitialized;
	CUtlVector< itemid_t > m_vecCraftIngredients;
	itemid_t m_StatTrakSwapItems[ 2 ];
	bool m_bMusicPreviewActive;
	CUtlString m_NameToolString;
	void ResetStickerSelection();
	bool StickerSelectionMatches( itemid_t subject, int slot ) const;
	itemid_t m_StickerPreviewTool;
	itemid_t m_StickerPreviewSubject;
	int m_StickerPreviewSlot;
	CUI_ItemPreviewPanel *m_pStickerPreviewPanel;
	bool m_bStickerSlotConfirmed;
};

#endif // UICOMPONENT_INVENTORY_H
