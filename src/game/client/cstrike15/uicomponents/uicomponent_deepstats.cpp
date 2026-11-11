#include "cbase.h"
#include "uicomponent_deepstats.h"
#include "panorama/csgo_panorama_script_bindings.h"
#include "panorama/uievent.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"
#include <tier0/memdbgon.h>

// Official Legacy client.dll RVA 0x591790: zero-argument notification.
DECLARE_PANORAMA_EVENT0( DeepStatsReceived );
DEFINE_PANORAMA_EVENT( DeepStatsReceived );

SF_COMPONENT_API_DEF_BEGIN( CUiComponent_DeepStats )
SF_COMPONENT_API_DEF_END( CUiComponent_DeepStats )
PANORAMA_COMPONENT_API_DEF_BEGIN( CUiComponent_DeepStats )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW(returntype,fnname,description) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC(returntype,fnname,CUiComponent_DeepStats,description)
#include "uicomponent_deepstats.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( CUiComponent_DeepStats )
UI_COMPONENT_API_DEF_COMMON_DOC( CUiComponent_DeepStats, DeepStats, "Read-only Legacy DeepStats cache." )

namespace
{
struct DeepField { const char *name; int number, type, child; bool repeated; };
struct DeepSchema { const DeepField *fields; int count; };

// Exact fields from the official Legacy client.dll embedded DescriptorProto.
static const DeepField s_Fields0[] = {
	{ "account_id", 1, 13, -1, false },
	{ "range", 2, 11, 1, false },
	{ "matches", 3, 11, 2, true },
};
static const DeepField s_Fields1[] = {
	{ "begin", 1, 13, -1, false },
	{ "end", 2, 13, -1, false },
	{ "frozen", 3, 8, -1, false },
};
static const DeepField s_Fields2[] = {
	{ "player", 1, 11, 3, false },
	{ "events", 2, 11, 4, true },
};
static const DeepField s_Fields3[] = {
	{ "accountid", 1, 13, -1, false },
	{ "match_id", 2, 4, -1, false },
	{ "mm_game_mode", 3, 13, -1, false },
	{ "mapid", 4, 13, -1, false },
	{ "b_starting_ct", 5, 8, -1, false },
	{ "match_outcome", 6, 13, -1, false },
	{ "rounds_won", 7, 13, -1, false },
	{ "rounds_lost", 8, 13, -1, false },
	{ "stat_score", 9, 13, -1, false },
	{ "stat_deaths", 12, 13, -1, false },
	{ "stat_mvps", 13, 13, -1, false },
	{ "enemy_kills", 14, 13, -1, false },
	{ "enemy_headshots", 15, 13, -1, false },
	{ "enemy_2ks", 16, 13, -1, false },
	{ "enemy_3ks", 17, 13, -1, false },
	{ "enemy_4ks", 18, 13, -1, false },
	{ "total_damage", 19, 13, -1, false },
	{ "engagements_entry_count", 23, 13, -1, false },
	{ "engagements_entry_wins", 24, 13, -1, false },
	{ "engagements_1v1_count", 25, 13, -1, false },
	{ "engagements_1v1_wins", 26, 13, -1, false },
	{ "engagements_1v2_count", 27, 13, -1, false },
	{ "engagements_1v2_wins", 28, 13, -1, false },
	{ "utility_count", 29, 13, -1, false },
	{ "utility_success", 30, 13, -1, false },
	{ "flash_count", 32, 13, -1, false },
	{ "flash_success", 33, 13, -1, false },
	{ "mates", 34, 13, -1, true },
};
static const DeepField s_Fields4[] = {
	{ "accountid", 1, 13, -1, false },
	{ "match_id", 2, 4, -1, false },
	{ "event_id", 3, 13, -1, false },
	{ "event_type", 4, 13, -1, false },
	{ "b_playing_ct", 5, 8, -1, false },
	{ "user_pos_x", 6, 5, -1, false },
	{ "user_pos_y", 7, 5, -1, false },
	{ "user_pos_z", 12, 5, -1, false },
	{ "user_defidx", 8, 13, -1, false },
	{ "other_pos_x", 9, 5, -1, false },
	{ "other_pos_y", 10, 5, -1, false },
	{ "other_pos_z", 13, 5, -1, false },
	{ "other_defidx", 11, 13, -1, false },
	{ "event_data", 14, 5, -1, false },
};
static const DeepSchema s_Schemas[] = {
	{ s_Fields0, ARRAYSIZE(s_Fields0) },
	{ s_Fields1, ARRAYSIZE(s_Fields1) },
	{ s_Fields2, ARRAYSIZE(s_Fields2) },
	{ s_Fields3, ARRAYSIZE(s_Fields3) },
	{ s_Fields4, ARRAYSIZE(s_Fields4) },
};


struct DeepNode;
struct DeepValue
{
	DeepValue() : number(0), child(NULL) {}
	uint64 number;
	DeepNode *child;
};
struct DeepNode
{
	explicit DeepNode( int id ) : schemaIndex(id), values(new CUtlVector<DeepValue>[s_Schemas[id].count]) {}
	~DeepNode()
	{
		for ( int f=0; f<s_Schemas[schemaIndex].count; ++f )
			FOR_EACH_VEC(values[f],i) delete values[f][i].child;
		delete[] values;
	}
	int schemaIndex;
	CUtlVector<DeepValue> *values;
};

// The cache reader at official RVA 0x58BC50 reads raw protobuf bytes from
// USRLOCAL. This descriptor-driven reader covers exactly the five message
// descriptors embedded in that official DLL; no modern protobuf ABI is needed.
bool ReadVarint( const unsigned char *&p, const unsigned char *end, uint64 &value )
{
	value=0;
	for ( int shift=0; shift<70 && p<end; shift+=7 )
	{
		unsigned char c=*p++;
		if ( shift==63 && (c&0xFE) ) return false;
		value|=uint64(c&127)<<shift;
		if ( !(c&128) ) return true;
	}
	return false;
}
bool ParseNode( DeepNode &node, const unsigned char *p, const unsigned char *end )
{
	while ( p<end )
	{
		uint64 tag=0, scalar=0, length=0;
		if ( !ReadVarint(p,end,tag) || !(tag>>3) ) return false;
		int number=int(tag>>3), wire=int(tag&7), field=-1;
		const DeepSchema &schemaIndex=s_Schemas[node.schemaIndex];
		for ( int i=0; i<schemaIndex.count; ++i ) if ( schemaIndex.fields[i].number==number ) { field=i; break; }
		const unsigned char *bytes=NULL, *bytesEnd=NULL;
		if ( wire==0 ) { if ( !ReadVarint(p,end,scalar) ) return false; }
		else if ( wire==2 )
		{
			if ( !ReadVarint(p,end,length) || length>uint64(end-p) ) return false;
			bytes=p; bytesEnd=p+size_t(length); p=bytesEnd;
		}
		else if ( wire==1 || wire==5 )
		{
			int size=wire==1 ? 8 : 4;
			if ( end-p<size ) return false;
			p+=size;
		}
		else return false;
		if ( field<0 ) continue;
		const DeepField &desc=schemaIndex.fields[field];
		CUtlVector<DeepValue> &values=node.values[field];
		if ( desc.type==11 )
		{
			if ( wire!=2 ) return false;
			if ( desc.repeated || !values.Count() )
			{
				DeepValue value; value.child=new DeepNode(desc.child); values.AddToTail(value);
			}
			if ( !ParseNode(*values[values.Count()-1].child,bytes,bytesEnd) ) return false;
		}
		else if ( wire==0 )
		{
			DeepValue value; value.number=scalar;
			if ( desc.repeated || !values.Count() ) values.AddToTail(value);
			else values[0].number=scalar;
		}
		else if ( wire==2 && desc.repeated )
		{
			// Repeated scalar fields may use packed protobuf encoding.
			while ( bytes<bytesEnd )
			{
				DeepValue value;
				if ( !ReadVarint(bytes,bytesEnd,value.number) ) return false;
				values.AddToTail(value);
			}
		}
		else return false;
	}
	return p==end;
}
int FieldIndex( int schemaIndex, int number )
{
	for ( int i=0; i<s_Schemas[schemaIndex].count; ++i ) if ( s_Schemas[schemaIndex].fields[i].number==number ) return i;
	return -1;
}
uint64 Scalar( const DeepNode &node, int number )
{
	int i=FieldIndex(node.schemaIndex,number);
	return i>=0 && node.values[i].Count() ? node.values[i][0].number : 0;
}
void WriteNode( CUtlBuffer &out, int schemaIndex, const DeepNode *node );
void WriteValue( CUtlBuffer &out, const DeepField &field, const DeepValue *value )
{
	if ( field.type==11 ) { WriteNode(out,field.child,value ? value->child : NULL); return; }
	uint64 n=value ? value->number : 0;
	if ( field.type==4 ) out.Printf("\"%llu\"",n); // Preserve full 64-bit match IDs as in the official JS converter.
	else if ( field.type==8 ) out.PutString(n ? "true" : "false");
	else if ( field.type==5 ) out.Printf("%d",int32(n));
	else out.Printf("%u",uint32(n));
}
void WriteNode( CUtlBuffer &out, int schemaIndex, const DeepNode *node )
{
	out.PutChar('{');
	for ( int f=0; f<s_Schemas[schemaIndex].count; ++f )
	{
		const DeepField &field=s_Schemas[schemaIndex].fields[f];
		if ( f ) out.PutChar(',');
		out.Printf("\"%s\":",field.name);
		const CUtlVector<DeepValue> *values=node ? &node->values[f] : NULL;
		if ( field.repeated )
		{
			out.PutChar('[');
			if ( values ) FOR_EACH_VEC(*values,i)
			{
				if ( i ) out.PutChar(',');
				WriteValue(out,field,&(*values)[i]);
			}
			out.PutChar(']');
		}
		else WriteValue(out,field,values && values->Count() ? &(*values)[0] : NULL);
	}
	out.PutChar('}');
}

struct CacheScan
{
	CacheScan( uint32 id ) : account(id), latestBegin(0) {}
	uint32 account;
	uint32 latestBegin;
	CUtlString json;
	void ReadFile( const char *path )
	{
		CUtlBuffer data;
		if ( !g_pFullFileSystem->ReadFile(path,"USRLOCAL",data) || data.TellPut()<=0 ) return;
		DeepNode root(0);
		const unsigned char *bytesBegin=static_cast<const unsigned char *>(data.Base());
		if ( !ParseNode(root,bytesBegin,bytesBegin+data.TellPut()) ) return;
		uint32 owner=uint32(Scalar(root,1));
		if ( owner && owner!=account ) return;
		// The official last-cache accessor returns an already split single-match
		// message. Only consume complete matches/ entries here; range chunks need
		// the separate official splitting/indexing pipeline (RVA 0x58E110).
		int matches=FieldIndex(0,3), range=FieldIndex(0,2);
		if ( root.values[matches].Count()!=1 || !root.values[range].Count() ) return;
		DeepNode *match=root.values[matches][0].child;
		int p=FieldIndex(match->schemaIndex,1);
		if ( !match->values[p].Count() ) return;
		DeepNode *player=match->values[p][0].child;
		if ( uint32(Scalar(*player,1))!=account || !Scalar(*player,2) ) return;
		uint32 begin=uint32(Scalar(*root.values[range][0].child,1));
		// Official cache-entry ordering compares range.begin (RVA 0x58E480).
		if ( !begin || begin<latestBegin ) return;
		CUtlBuffer output(0,0,CUtlBuffer::TEXT_BUFFER);
		WriteNode(output,0,&root);
		output.PutChar(0);
		json=static_cast<const char *>(output.Base());
		latestBegin=begin;
	}
	void Directory( const char *path, int depth=0 )
	{
		FileFindHandle_t handle=FILESYSTEM_INVALID_FIND_HANDLE;
		const char *name=g_pFullFileSystem->FindFirstEx(CFmtStr("%s*",path),"USRLOCAL",&handle);
		while ( name )
		{
			if ( name[0]!='.' )
			{
				CUtlString child(CFmtStr("%s%s",path,name));
				if ( g_pFullFileSystem->FindIsDirectory(handle) )
				{
					// Official cache naming helper RVA 0x58BBE0 uses four hash-byte directories.
					if ( depth<4 ) Directory(CFmtStr("%s/",child.Get()),depth+1);
				}
				else if ( !V_strnicmp(name,"cache_",6) && V_GetFileExtension(name) && !V_stricmp(V_GetFileExtension(name),"chunk") ) ReadFile(child.Get());
			}
			name=g_pFullFileSystem->FindNext(handle);
		}
		if ( handle!=FILESYSTEM_INVALID_FIND_HANDLE ) g_pFullFileSystem->FindClose(handle);
	}
};
}

CUiComponent_DeepStats::CUiComponent_DeepStats() : m_AccountID(0), m_NextCacheRead(0), m_bCacheChanged(false) {}
CUiComponent_DeepStats::~CUiComponent_DeepStats() {}
void CUiComponent_DeepStats::Tick()
{
	if ( !panorama::UIEngine() ) return;
	if ( Plat_FloatTime()>=m_NextCacheRead ) ReadLocalCache();
	if ( m_bCacheChanged )
	{
		m_bCacheChanged=false;
		panorama::DispatchEvent(DeepStatsReceived(),NULL);
	}
}
void CUiComponent_DeepStats::ReadLocalCache()
{
	m_NextCacheRead=Plat_FloatTime()+10.0;
	if ( !g_pFullFileSystem || !steamapicontext || !steamapicontext->SteamUser() ) return;
	uint32 account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
	if ( account!=m_AccountID ) { m_LastMatchJSON=""; m_AccountID=account; }
	CacheScan scan(account);
	scan.Directory(CFmtStr("deepstats/%u/matches/",account));
	// Range chunks are deliberately not returned as a fabricated single-match cache.
	if ( scan.json.Length() && V_strcmp(scan.json.Get(),m_LastMatchJSON.Get()) )
	{
		m_LastMatchJSON=scan.json;
		m_bCacheChanged=true;
	}
}
void CUiComponent_DeepStats::GetLastCachedMatchJS( const v8::FunctionCallbackInfo<v8::Value> &args )
{
	if ( Plat_FloatTime()>=m_NextCacheRead ) ReadLocalCache();
	// Official RVA 0x58CE70 returns the V8 null root when no match is cached.
	if ( !m_LastMatchJSON.Length() ) { args.GetReturnValue().Set(v8::Null(args.GetIsolate())); return; }
	v8::Local<v8::Value> report;
	if ( v8::JSON::Parse(args.GetIsolate()->GetCurrentContext(),v8::String::NewFromUtf8(args.GetIsolate(),m_LastMatchJSON.Get())).ToLocal(&report) )
		args.GetReturnValue().Set(report);
	else args.GetReturnValue().Set(v8::Null(args.GetIsolate()));
}
