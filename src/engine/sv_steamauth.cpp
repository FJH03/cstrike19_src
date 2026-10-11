//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: steam state machine that handles authenticating steam users
//
//===========================================================================//

#ifdef _WIN32
#if !defined( _X360 )
#include "winlite.h"
#include <winsock2.h> // INADDR_ANY defn
#endif
#elif POSIX
#include <netinet/in.h>
#endif

#include "sv_steamauth.h"
#include "sv_filter.h"
#include "inetchannel.h"
#include "netadr.h"
#include "server.h"
#include "proto_oob.h"
#ifndef DEDICATED
#include "Steam.h"
#include "client.h"
#include "cl_steamauth.h"
#endif
#include "host.h"
#include "sv_plugin.h"
#include "sv_log.h"
#include "filesystem_engine.h"
#include "filesystem_init.h"
#include "tier0/icommandline.h"
#include "steam/steam_gameserver.h"
#include "hltvserver.h"
#include "pr_edict.h"
#include "steam/steamclientpublic.h"
#include "mathlib/expressioncalculator.h"
#include "sys_dll.h"
#include "host_cmd.h"
#include "tier1/fmtstr.h"

extern EUniverse GetSteamUniverse( void );

extern ConVar sv_lan;
extern ConVar sv_region;
extern ConVar cl_hideserverip;

#if defined( _X360 )
#include "xbox/xbox_win32stubs.h"
#endif

#if defined( _PS3 )
#include "ps3/ps3_win32stubs.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma warning( disable: 4355 ) // disables ' 'this' : used in base member initializer list'

ConVar sv_master_share_game_socket( "sv_master_share_game_socket", "1", 0, 
	"Use the game's socket to communicate to the master server. "
	"If this is 0, then it will create a socket on -steamport + 1 "
	"to communicate to the master server on." );

ConVar sv_steamauth_enforce( "sv_steamauth_enforce", "2", FCVAR_RELEASE,
	"By default, player must maintain a reliable connection to Steam servers. When player Steam session drops, enforce it: "
	"2 = instantly kick, 1 = kick at next spawn, 0 = do not kick." );


//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
static CSteam3Server s_Steam3Server;
CSteam3Server  &Steam3Server()
{
	return s_Steam3Server;
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CSteam3Server::CSteam3Server() 
#if !defined(NO_STEAM)
:
	m_CallbackLogonSuccess( this, &CSteam3Server::OnLogonSuccess ),
	m_CallbackLogonFailure( this, &CSteam3Server::OnLogonFailure ),
	m_CallbackLoggedOff( this, &CSteam3Server::OnLoggedOff ),
	m_CallbackValidateAuthTicketResponse( this, &CSteam3Server::OnValidateAuthTicketResponse ),
	m_CallbackGSPolicyResponse( this, &CSteam3Server::OnGSPolicyResponse )
#endif
{
	m_bHasActivePlayers = false;
	m_bLogOnResult = false;
	m_eServerMode = eServerModeInvalid;
    m_bWantsSecure = false;		// default to insecure currently, this may change
    m_bInitialized = false;
	m_bLogOnFinished = false;
	m_bMasterServerUpdaterSharingGameSocket = false;
	m_steamIDLanOnly.InstancedSet( 0,0, k_EUniversePublic, k_EAccountTypeInvalid );
	m_SteamIDGS.InstancedSet( 1, 0, k_EUniverseInvalid, k_EAccountTypeInvalid );
	m_QueryPort = 0;
}


//-----------------------------------------------------------------------------
// Purpose: detect current server mode based on cvars & settings
//-----------------------------------------------------------------------------
EServerMode CSteam3Server::GetCurrentServerMode()
{
	// Steam interfaces remain available, but multiplayer does not use backend authentication.
	return eServerModeNoAuthentication;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CSteam3Server::~CSteam3Server()
{
	Shutdown();
}


void CSteam3Server::DeactivateAndLogoff()
{
	if ( serverGameDLL )
		serverGameDLL->GameServerSteamAPIActivated( false );

	if ( SteamGameServer() )
		SteamGameServer()->LogOff();

	Shutdown();
}


void CSteam3Server::Activate()
{
	// we are active, check if sv_lan changed
	if ( GetCurrentServerMode() == m_eServerMode )
	{
		// we are active and LANmode didnt change. done.
		return;
	}

	if ( BIsActive() )
	{
		// shut down before we change server mode
		Shutdown();
	}

	m_unIP = INADDR_ANY;
	m_usPort = 26900;

	int nPort = CommandLine()->FindParm( "-steamport" );
	if ( nPort )
	{
		char const *pPortNum = CommandLine()->GetParm( nPort + 1 );
		m_usPort = EvaluateExpression( pPortNum, 26900 );
	}

	static ConVarRef ipname( "ip" );
	if ( ipname.IsValid() && ipname.GetString()[0] )
	{
		netadr_t ipaddr;
		NET_StringToAdr( ipname.GetString(), &ipaddr );
		if ( !ipaddr.IsLoopback() && !ipaddr.IsLocalhost() )
		{
			m_unIP = ipaddr.GetIPHostByteOrder();
		}
	}
	static ConVarRef ipname_steam( "ip_steam" );	// Override Steam network interface if needed
	if ( ipname_steam.IsValid() && ipname_steam.GetString()[0] )
	{
		netadr_t ipaddr;
		NET_StringToAdr( ipname_steam.GetString(), &ipaddr );
		if ( !ipaddr.IsLoopback() && !ipaddr.IsLocalhost() )
		{
			m_unIP = ipaddr.GetIPHostByteOrder();
		}
	}

	m_eServerMode = GetCurrentServerMode();

	char gamedir[MAX_OSPATH];
	Q_FileBase( com_gamedir, gamedir, sizeof( gamedir ) );

	// Figure out the game port. If we're doing a SrcTV relay, then ignore the NS_SERVER port and don't tell Steam that we have a game server.
	uint16 usGamePort = NET_GetUDPPort( NS_SERVER );
	uint16 usSpectatorPort = NET_GetUDPPort( NS_HLTV );	// ???TODO: what about GOTV[1]?

	uint16 usMasterServerUpdaterPort;
	if ( sv_master_share_game_socket.GetBool() )
	{
		m_bMasterServerUpdaterSharingGameSocket = true;
		usMasterServerUpdaterPort = MASTERSERVERUPDATERPORT_USEGAMESOCKETSHARE;
		if ( sv.IsActive() )
			m_QueryPort = usGamePort;
		else
			m_QueryPort = usSpectatorPort;
	}
	else
	{
		m_bMasterServerUpdaterSharingGameSocket = false;
		usMasterServerUpdaterPort = m_usPort;
		m_QueryPort = m_usPort;
	}
	
	if ( NET_IsDedicatedForXbox() )
	{
		Warning( "************************************************\n" );
		Warning( "*  Dedicated Server for Xbox. Not using STEAM. *\n" );
		Warning( "*  This server will operate in LAN mode only.  *\n" );
		Warning( "************************************************\n" );
		m_eServerMode = eServerModeNoAuthentication;
		sv_lan.SetValue( true );
		return;
	}
	
#ifndef _X360
	#if defined( NO_STEAM )
	m_eServerMode = eServerModeNoAuthentication;
	sv_lan.SetValue( true );
	return;
	#else

	switch ( m_eServerMode )
	{
		case eServerModeNoAuthentication:
			Msg( "Initializing Steam interfaces for offline server\n" );
			break;
		case eServerModeAuthentication:
			Msg( "Initializing Steam libraries for INSECURE Internet server.  Authentication and VAC not requested.\n" );
			break;
		case eServerModeAuthenticationAndSecure:
			Msg( "Initializing Steam libraries for secure Internet server\n" );
			break;
		default:
			Warning( "Bogus eServermode %d!\n", m_eServerMode );
			Assert( !"Bogus server mode?!" );
			break;
	}

	#ifdef _PS3
	extern SteamPS3Params_t g_EngineSteamPS3Params;
	if ( !SteamGameServer_Init( &g_EngineSteamPS3Params,
	#else
	SteamAPI_SetTryCatchCallbacks( false ); // We don't use exceptions, so tell steam not to use try/catch in callback handlers
	if ( !SteamGameServer_InitSafe( 
	#endif
				m_unIP, 
				m_usPort+1,	// Steam lives on -steamport + 1, master server updater lives on -steamport.
				usGamePort, 
				usMasterServerUpdaterPort,
				m_eServerMode, 
				GetHostVersionString() ) )
	{
steam_no_good:
#if !defined( NO_STEAM )
		Warning( "************************************************\n" );
		Warning( "*  Unable to load Steam support library.       *\n" );
		Warning( "*  Direct IP connections remain enabled.      *\n" );
		Warning( "************************************************\n" );
#endif
		m_eServerMode = eServerModeNoAuthentication;
		return;
	}

	// note that SteamGameServer_InitSafe() calls SteamAPI_SetBreakpadAppID() for you, which is what we don't want if we wish
	// to report crashes under a different AppId.  Reset it back to our crashing one now.
	extern AppId_t g_nDedicatedServerAppIdBreakpad;
	if ( g_nDedicatedServerAppIdBreakpad )	// Actually force breakpad interfaces to use an override AppID
		SteamAPI_SetBreakpadAppID( g_nDedicatedServerAppIdBreakpad );

	// Steam API context init
	Init();
	if ( SteamGameServer() == NULL )
	{
		Assert( false );
		goto steam_no_good;
	}
	#endif // NO_STEAM
	
	// Set some stuff that should NOT change while the server is
	// running
	SteamGameServer()->SetProduct( GetHostProductString() );
	SteamGameServer()->SetGameDescription( serverGameDLL->GetGameDescription() );
	SteamGameServer()->SetDedicatedServer( sv.IsDedicated() );
	SteamGameServer()->SetModDir( gamedir );

	// Interface initialization is local; no anonymous login or GSLT is needed.
	m_bLogOnResult = true;

#endif

	extern ConVar tv_enable;
	extern ConVar tv_enable1;
	NET_SteamDatagramServerListen( NS_SERVER, STEAM_P2P_CHANNEL_DEFAULT );
	if ( tv_enable.GetBool() )
		NET_SteamDatagramServerListen( NS_HLTV, STEAM_P2P_CHANNEL_HLTV );
	//if ( tv_enable1.GetBool() )
	//	NET_SteamDatagramServerListen( NS_HLTV1, STEAM_P2P_CHANNEL_HLTV1 );

	SendUpdatedServerDetails();
}


//-----------------------------------------------------------------------------
// Purpose: game server stopped, shutdown Steam game server session
//-----------------------------------------------------------------------------
void CSteam3Server::Shutdown()
{
	if ( !BIsActive() )
		return;
	Msg( "CSteam3Server::Shutdown" );

	// Let network system know we are nuking these interfaces,
	// so it can go ahead and shutdown the appropriate Steam
	// networking sockets interfaces
	extern void NET_SteamGameServer_Shutdown();
	NET_SteamGameServer_Shutdown();

#if !defined( NO_STEAM )
	Msg( "SteamGameServer_Shutdown" );
	SteamGameServer_Shutdown();
#endif
	m_bHasActivePlayers = false;
	m_bLogOnResult = false;
	m_SteamIDGS = k_steamIDNotInitYetGS;
	m_eServerMode = eServerModeInvalid;

#if !defined( NO_STEAM )
	Clear(); // Steam API context shutdown
#endif
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the userid's are the same
//-----------------------------------------------------------------------------
bool CSteam3Server::CompareUserID( const USERID_t & id1, const USERID_t & id2 )
{
	if ( id1.idtype != id2.idtype )
		return false;

	switch ( id1.idtype )
	{
	case IDTYPE_STEAM:
	case IDTYPE_VALVE:
		{
			return ( id1.uid.steamid.m_SteamInstanceID==id2.uid.steamid.m_SteamInstanceID && 
					 id1.uid.steamid.m_SteamLocalUserID.As64bits == id2.uid.steamid.m_SteamLocalUserID.As64bits);
		}
	default:
		break;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: returns true if this userid is already on this server
//-----------------------------------------------------------------------------
bool CSteam3Server::CheckForDuplicateSteamID( const CBaseClient *client )
{
	// Offline clients can share the local Steam identity.
	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Called when secure policy is set
//-----------------------------------------------------------------------------
const CSteamID &CSteam3Server::GetGSSteamID() const
{
	if ( BLanOnly() )
	{
		// return special LAN mode SteamID
		static CSteamID s_LAN = k_steamIDLanModeGS;
		return s_LAN; 
	}
	else
	{
		return m_SteamIDGS;
	}
}


#if !defined(NO_STEAM)
//-----------------------------------------------------------------------------
// Purpose: Called when secure policy is set
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSPolicyResponse( GSPolicyResponse_t *pPolicyResponse )
{
	if ( !BIsActive() )
		return;

	// We need to make sure we include our "secure" tag in the server data
	sv.UpdateGameType();

	if ( SteamGameServer() && SteamGameServer()->BSecure() )
	{
		Msg( "VAC secure mode is activated.\n" );
	}
	else
	{
		Msg( "VAC secure mode disabled.\n" );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLogonSuccess( SteamServersConnected_t *pLogonSuccess )
{
	// Backend login cannot change offline connection admission or terminate the server.
	m_bLogOnResult = true;
}


//-----------------------------------------------------------------------------
// Purpose: callback on unable to connect to the steam3 backend
// Input  : eResult - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLogonFailure( SteamServerConnectFailure_t *pLogonFailure )
{
	m_bLogOnResult = true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : eResult - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLoggedOff( SteamServersDisconnected_t *pLoggedOff )
{
	// Steam disconnects and GSLT reuse do not control this offline server.
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::OnValidateAuthTicketResponse( ValidateAuthTicketResponse_t *pValidateAuthTicketResponse )
{
	// Identities are accepted locally; late Steam ticket callbacks must not kick players.
}


//-----------------------------------------------------------------------------
// Purpose: invalid steam logon errors can be enforced differently, this function takes care of all the rules
//-----------------------------------------------------------------------------
void CSteam3Server::OnInvalidSteamLogonErrorForClient( CBaseClient *cl )
{
	// Offline players do not maintain a Steam authentication session.
}

//-----------------------------------------------------------------------------
// Purpose: helper for receiving a response to authenticating a user
// Input  : steamID
//			eAuthSessionResponse - reason
//-----------------------------------------------------------------------------
void CSteam3Server::OnValidateAuthTicketResponseHelper( CBaseClient *cl, EAuthSessionResponse eAuthSessionResponse )
{
	// Backend authentication failures have no authority over offline connections.
}
#endif

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : steamIDFind - 
// Output : IClient
//-----------------------------------------------------------------------------
CBaseClient *CSteam3Server::ClientFindFromSteamID( CSteamID & steamIDFind )
{
	for ( int i=0 ; i< sv.GetClientCount() ; i++ )
	{
		CBaseClient *cl = (CBaseClient *)sv.GetClient( i );

		// Not connected, no SteamID yet
		if ( !cl->IsConnected() || cl->IsFakeClient() )
			continue;

		if ( cl->GetNetworkID().idtype != IDTYPE_STEAM )
			continue;

		USERID_t id = cl->GetNetworkID();
		CSteamID steamIDClient;
		steamIDClient.SetFromSteam2( &id.uid.steamid, steamIDFind.GetEUniverse() );
		if (steamIDClient == steamIDFind )
		{
			return cl;
		}
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: tell Steam that a new user connected
//-----------------------------------------------------------------------------
bool CSteam3Server::NotifyClientConnect( CBaseClient *client, uint32 unUserID, const ns_address &adr, const void *pvCookie, uint32 ucbCookie )
{
	if ( !client || client->IsFakeClient() || !pvCookie || ucbCookie < sizeof( uint64 ) )
		return false;

	// Preserve the protocol-3 SteamID prefix, without requiring an auth ticket.
	uint64 ulSteamID;
	Q_memcpy( &ulSteamID, pvCookie, sizeof( ulSteamID ) );
	client->SetSteamID( CSteamID( LittleQWord( ulSteamID ) ) );
	return true;
}

bool CSteam3Server::NotifyLocalClientConnect( CBaseClient *client )
{
	CSteamID steamID;

	extern bool CanShowHostTvStatus();
	bool bClientIsTV = client->IsHLTV() || ( client->IsFakeClient() && !Q_strcmp( client->GetClientName(), "GOTV" ) );
	if ( SteamGameServer() && ( CanShowHostTvStatus() || !bClientIsTV ) )
	{
		steamID = SteamGameServer()->CreateUnauthenticatedUserConnection();
	}
	
	client->SetSteamID( steamID );

	SendUpdatedServerDetails();

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *client - 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyClientDisconnect( CBaseClient *client )
{
	if ( !client || !BIsActive() || !client->IsConnected() || !client->m_SteamID.IsValid() )
		return;

	// Check if the client has a local (anonymous) steam account.  This is the
	// case for bots.  Currently it's also the case for people who connect
	// directly to the SourceTV port.
	if ( client->m_SteamID.GetEAccountType() == k_EAccountTypeAnonGameServer )
	{
		extern bool CanShowHostTvStatus();
		if ( !client->IsHLTV() || CanShowHostTvStatus() )
		{
			SteamGameServer()->SendUserDisconnect( client->m_SteamID );
		}

		// Clear the steam ID, as it was a dummy one that should not be used again
		client->m_SteamID = CSteamID();
	}
	else
	{

		// All bots should have an anonymous account ID
		Assert( !client->IsFakeClient() );

		USERID_t id = client->GetNetworkID();
		if ( id.idtype != IDTYPE_STEAM )
			return;

		// Offline players never start a Steam auth session, so there is nothing to cancel.
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyOfLevelChange()
{
	// we're changing levels, so we may not respond for a while
	if ( m_bHasActivePlayers )
	{
		m_bHasActivePlayers = false;
		SendUpdatedServerDetails();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyOfServerNameChange()
{
	SendUpdatedServerDetails();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::RunFrame()
{
	bool bHasPlayers = ( sv.GetNumClients() > 0 );

	if ( m_bHasActivePlayers != bHasPlayers )
	{
		m_bHasActivePlayers = bHasPlayers;
		SendUpdatedServerDetails();
	}

	static double s_fLastRunCallback = 0.0f;
	double fCurtime = Plat_FloatTime();
	if ( fCurtime - s_fLastRunCallback > 0.1f )
	{
		s_fLastRunCallback = fCurtime;
#ifndef NO_STEAM
		SteamGameServer_RunCallbacks();
#endif
		extern void NET_RunSteamNetworkingCallbacksGameServer();
		NET_RunSteamNetworkingCallbacksGameServer();
	}
}


//-----------------------------------------------------------------------------
// Purpose: lets the steam3 servers know our full details
// Input  : bChangingLevels - true if we're going to heartbeat slowly for a while
//-----------------------------------------------------------------------------
void CSteam3Server::SendUpdatedServerDetails()
{
	if ( !BIsActive() || SteamGameServer() == NULL )
		return;

	// Check if we are running with a special flag and not advertise to Steam
	KeyValues *nextNextSubkey = g_pLaunchOptions ? g_pLaunchOptions->GetFirstSubKey() : NULL;
	if ( nextNextSubkey ) nextNextSubkey = nextNextSubkey->GetNextKey();
	if ( nextNextSubkey ) nextNextSubkey = nextNextSubkey->GetNextKey();
	if ( nextNextSubkey && !V_strcmp( nextNextSubkey->GetString(), "server_is_unavailable" ) )
		return;

	int nHumans;
	int nMaxHumans;
	int nBots;

	sv.GetMasterServerPlayerCounts( nHumans, nMaxHumans, nBots );

	SteamGameServer()->SetBotPlayerCount( nBots );
	SteamGameServer()->SetMaxPlayerCount( nMaxHumans );
	SteamGameServer()->SetPasswordProtected( sv.GetPassword() != NULL );
	SteamGameServer()->SetRegion( sv_region.GetString() );
	SteamGameServer()->SetServerName( sv.GetName() );

	char const *pszMapName = NULL;
	CHltvServerIterator hltv;
	if ( hltv && hltv->IsTVRelay() )
	{
		pszMapName = hltv->GetMapName();
	}
	else
	{
		pszMapName = sv.GetMapName();
	}

	// Drop the workshop prefix and fixup our official maps for server browser
	if ( char const *szStringAfterPrefix = StringAfterPrefix( pszMapName, "workshop" ) )
	{
		if ( ( szStringAfterPrefix[0] == '/' ) || ( szStringAfterPrefix[0] == '\\' ) )
		{
			pszMapName = szStringAfterPrefix;

			if ( ( Q_strlen( szStringAfterPrefix ) > 11 ) &&
				( ( szStringAfterPrefix[10] == '/' ) || ( szStringAfterPrefix[10] == '\\' ) ) )
			{
				bool bOfficialMap = false;
				/** Removed for partner depot **/
				if ( bOfficialMap )
				{
					size_t nOfficalLen = Q_strlen( pszMapName ) + 1;
					char *pchOfficialName = ( char * ) stackalloc( nOfficalLen );
					Q_snprintf( pchOfficialName, nOfficalLen, "//official/%s", szStringAfterPrefix + 11 );
					pszMapName = pchOfficialName;
				}
			}
		}
	}
	SteamGameServer()->SetMapName( pszMapName );

	if ( hltv != NULL )
	{
		SteamGameServer()->SetSpectatorPort( NET_GetUDPPort( NS_HLTV + hltv->GetInstanceIndex() ) );
		SteamGameServer()->SetSpectatorServerName( hltv->GetName() );
	}
	else
	{
		SteamGameServer()->SetSpectatorPort( 0 );
	}


//	Msg( "CSteam3Server::SendUpdatedServerDetails: nNumClients=%d, nMaxClients=%d, nFakeClients=%d:\n", nNumClients, nMaxClients, nFakeClients );
//	for ( int i = 0 ; i < sv.GetClientCount() ; ++i )
//	{
//		IClient	*c = sv.GetClient( i );
//		Msg("  %d: %s, connected=%d, replay=%d, fake=%d\n", i, c->GetClientName(), c->IsConnected() ? 1 : 0, c->IsReplay() ? 1 : 0, c->IsFakeClient() ? 1 : 0 );
//	}

	if ( serverGameDLL && GetGSSteamID().IsValid() )
		serverGameDLL->UpdateGCInformation();
}

bool CSteam3Server::IsMasterServerUpdaterSharingGameSocket()
{
	return m_bMasterServerUpdaterSharingGameSocket;
}

//-----------------------------------------------------------------------------
// Purpose: Select Steam gameserver account to login to
//-----------------------------------------------------------------------------
void sv_setsteamaccount_f( const CCommand &args )
{
	if ( Steam3Server( ).SteamGameServer( ) && Steam3Server( ).SteamGameServer( )->BLoggedOn( ) )
	{
		Warning( "Warning: Game server already logged into steam.  You need to use the sv_setsteamaccount command earlier.\n" );
		return;
	}

	if ( args.ArgC( ) != 2 )
	{
		Warning( "Usage: sv_setsteamaccount <login_token>\n" );
		return;
	}

	Steam3Server( ).SetAccount( args[ 1 ] );
}

static ConCommand sv_setsteamaccount( "sv_setsteamaccount", sv_setsteamaccount_f, "token\nSet game server account token to use for logging in to a persistent game server account", 0 );
