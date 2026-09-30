//
// UI component functions exposed to Panorama JS as LoadoutAPI
// Generated from _official_api_730/api_spec.json (10 functions).
//
UI_COMPONENT_FUNCTIONLIST_ELEMENT( conststring, GetItemID, "xuid, team, slot", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( bool, EquipItemInSlot, "team, itemID, slot", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( bool, CleanupDuplicateBaseItems, "team", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( conststring, GetDefaultItem, "team, slot", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( int32, GetItemGamePrice, "xuid, team, slot", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( bool, IsLoadoutAllowed, "", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( float, GetSprayCooldownSetting, "", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( float, GetSprayCooldownRemaining, "", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( conststring, GetSprayApplicationError, "", "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT( void, ActionSpray, "idxSlot", "" )
