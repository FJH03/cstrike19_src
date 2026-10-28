#ifndef CSGO2019_OFFLINE_INVENTORY_H
#define CSGO2019_OFFLINE_INVENTORY_H
#ifdef CLIENT_DLL
bool OfflineInventoryReadyForLoadout();
bool OfflineInventoryEquip( uint64 itemID, int team, int slot );
bool OfflineInventoryOpenCrate( uint64 toolID, uint64 crateID );
bool OfflineInventoryCraft( const uint64 *itemIDs, int count, int16 recipe );
bool OfflineInventoryApplySticker( uint64 toolID, uint64 itemID, int slot );
bool OfflineInventoryWearSticker( uint64 itemID, int slot );
class PlayerDecalDigitalSignature;
bool OfflineInventoryCanSpray();
bool OfflineInventoryUnsealSpray( uint64 itemID );
bool OfflineInventoryConsumeSpray( uint64 itemID, const PlayerDecalDigitalSignature &trace );
void OfflineInventorySprayCommitted( const PlayerDecalDigitalSignature &trace );
void OfflineInventorySprayFailed( uint32 traceID );
float OfflineInventoryStickerWearLimit( float authoredLimit );
bool OfflineInventoryCanDelete( uint64 itemID );
bool OfflineInventoryDelete( uint64 itemID );
bool OfflineInventoryNameItem( uint64 toolID, uint64 itemID, const char *name );
bool OfflineInventoryClearName( uint64 itemID );
bool OfflineInventorySwapStatTrak( uint64 toolID, uint64 firstID, uint64 secondID );
void NotifyOfflineInventoryStatTrakChanged( uint64 firstID, uint64 secondID );
class CMsgSetItemPositions;
bool OfflineInventorySetItemPosition( uint64 itemID, uint32 position );
bool OfflineInventorySetItemPositions( const CMsgSetItemPositions &positions );
bool OfflineInventoryIsUnclaimedCrateReward( uint64 itemID );
bool OfflineInventoryCanPurchaseStoreItem( uint64 referenceID );
bool OfflineInventoryStorePurchase( const char *referenceIDs );
void NotifyOfflineInventoryStoreItemGranted( uint64 itemID );
#endif
#if defined( GAME_DLL )
class CCSPlayer;
class CEconItemView;
bool IncrementOfflineStatTrak( CCSPlayer *owner, CEconItemView *item, uint32 scoreType, uint32 amount, uint32 *newValue );
#endif
#endif
