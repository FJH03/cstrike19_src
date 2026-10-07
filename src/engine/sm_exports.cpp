//=============================================================================//
//
//  SourceMod gamedata symbol exports - self-built CS:GO x64 engine.dll
//
//  See src\game\server\sm_exports.cpp for the rationale.  SourceMod resolves
//  gamedata values starting with '@' via GetProcAddress on the module named by
//  "library"; these entries cover the ones that live in the engine.
//
//  The internal (decorated) names are the ones the current toolchain emits.
//  If a link fails here after a source change, refresh them with
//  dumpbin /symbols on the matching .obj, e.g.
//      dumpbin /symbols src\engine\Release\x64\net_ws.obj
//
//  Nothing in this file needs the precompiled header (VPC marks it
//  "Not Using Precompiled Headers").
//
//=============================================================================//

//--- sdktools.games ----------------------------------------------------------
// "NET_SendPacket" - NET_SendPacketToNsAddress(int, ns_address const&, void const*, int, unsigned int) (net_ws.cpp)
// Note: the "MaxMTU" address entry is an offset into this function and keeps working.
#pragma comment(linker, "/export:NET_SendPacket=?NET_SendPacketToNsAddress@@YAHHAEBUns_address@@PEBXHI@Z")
// "WriteBaselines" - CNetworkStringTableContainer::WriteBaselines(char const *, bf_write &, int) (networkstringtable.cpp)
#pragma comment(linker, "/export:WriteBaselines=?WriteBaselines@CNetworkStringTableContainer@@QEAAXPEBDAEAVbf_write@@H@Z")
