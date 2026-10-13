#ifndef CSGO2019_OFFLINE_INVENTORY_H
#define CSGO2019_OFFLINE_INVENTORY_H
#ifdef CLIENT_DLL
bool OfflineInventoryReadyForLoadout();
bool OfflineInventoryEquip( uint64 itemID, int team, int slot );
#endif
#endif
