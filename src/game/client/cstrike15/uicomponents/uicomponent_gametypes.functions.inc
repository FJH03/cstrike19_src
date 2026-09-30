//
// UI component functions exposed to Panorama JS as GameTypesAPI
// (matches official build 730 client_panorama.dll; see _official_api_730/SPEC_GameTypes.md)
//
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetGameModeFromInts, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetGameTypeAttribute, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetGameModeType, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetGameModeAttribute, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapGroupsCountByGameTypeModePlay, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapGroupByGameTypeModePlayIndex, "" )
// NOTE: GetMapGroupAttribute is overloaded (C++ helper + v8 raw method), so it needs
// an explicit delegate to select the raw v8 overload.
panorama::RegisterJSMethodRaw( "GetMapGroupAttribute", PANORAMA_DELEGATE_EXPLICIT( &CUiComponent_GameTypes::GetMapGroupAttribute, void, CUiComponent_GameTypes, const v8::FunctionCallbackInfo< v8::Value > & ), "" );
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapGroupAttributeSubKeys, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapsCountByMapGroup, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapByMapGroupAndIndex, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetMapAttribute, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetFriendlyMapName, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetActiveSeasionIndexValue, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetActiveSeasionCodeName, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetRankTypeFromGameMode, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishIdFromInternalName, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetCurrentSkirmishId, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishInternalName, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishGameMode, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishName, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishRules, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishDesc, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkirmishDetails, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetSkrimishIcon, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetCustomBotDifficulty, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, SetCustomBotDifficulty, "" )
UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, GetConfig, "" )
