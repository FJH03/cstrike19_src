//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component CUiComponent_Loadout -- generated from _official_api_730/api_spec.json.
// JS global object: LoadoutAPI
//
// Remaining stubs are marked [TODO RE]; implement them against official build 730.
// and _official_api_730/SPEC_Loadout.md for the source data.
//
//=============================================================================//

#ifndef UICOMPONENT_LOADOUT_H
#define UICOMPONENT_LOADOUT_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class CUiComponent_Loadout : public CUiComponentGlobalInstanceHelper< CUiComponent_Loadout >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Loadout );

public:
	const char * GetItemID( const char * arg0, const char * arg1 );
	const char * GetLoadoutSlotNames( bool bIncludeAllSlots );
	bool EquipItemInSlot( const char * arg0, const char * arg1, const char * arg2 );
	bool CleanupDuplicateBaseItems( const char * arg0 );
	const char * GetDefaultItem( const char * arg0, const char * arg1 );
	int GetItemGamePrice( const char * arg0, const char * arg1 );
	bool IsLoadoutAllowed(  );
	float GetSprayCooldownSetting(  );
	float GetSprayCooldownRemaining(  );
	const char * GetSprayApplicationError(  );
	void ActionSpray( int arg0 );
	bool IsShuffleAllowed( const char *szItemID );
	int CountItemsInInventoryForShuffleSlot( const char *szItemID, const char *szTeam );
	int GetItemCountInShuffle( const char *szItemID, const char *szTeam );
	bool IsShuffleEnabled( const char *szItemID, const char *szTeam );
	bool IsItemInShuffleForTeam( const char *szItemID, const char *szTeam );
	bool SetShuffleEnabled( const char *szItemID, const char *szTeam, bool bEnabled );
	bool AddItemToShuffle( const char *szItemID, const char *szTeam );
	bool RemoveItemFromShuffle( const char *szItemID, const char *szTeam );
	bool ClearShuffle( const char *szItemID, const char *szTeam );
	bool ShuffleAllForTeam( const char *szItemID, const char *szTeam );
	void ShuffleEquipmentInSlot( const char *szItemID, const char *szTeam );
};

#endif // UICOMPONENT_LOADOUT_H
