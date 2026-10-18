#ifndef CSGO2019_OFFLINE_INVENTORY_H
#define CSGO2019_OFFLINE_INVENTORY_H
#ifdef CLIENT_DLL
bool OfflineInventoryReadyForLoadout();
bool OfflineInventoryEquip( uint64 itemID, int team, int slot );
bool OfflineInventoryOpenCrate( uint64 toolID, uint64 crateID );
bool OfflineInventoryCraft( const uint64 *itemIDs, int count, int16 recipe );
bool OfflineInventoryApplySticker( uint64 toolID, uint64 itemID, int slot );
bool OfflineInventoryWearSticker( uint64 itemID, int slot );
float OfflineInventoryStickerWearLimit( float authoredLimit );
#ifdef _WIN64
class CMsgSetItemPositions;
bool OfflineInventorySetItemPosition( uint64 itemID, uint32 position );
bool OfflineInventorySetItemPositions( const CMsgSetItemPositions &positions );
bool OfflineInventoryIsUnclaimedCrateReward( uint64 itemID );
#endif
#endif
#endif
