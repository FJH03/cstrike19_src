// Account-local counters. The runtime's inventory file is only read; all earned
// values and in-flight swap recovery data live in this independently locked file.
struct OfflineStatTrakEarning
{
	uint64 session, item;
	uint32 sequence, definition, scoreType, amount;
};

struct OfflineStatTrakSaveRequest
{
	OfflineStatTrakEarning earned;
	OfflineStatTrakCount identity, raw;
};

class COfflineInventoryCounts
{
	class Lock
	{
		HANDLE file;
		OVERLAPPED overlap;
		bool locked;
	public:
		Lock( const char *path, bool wait=true ) : file(INVALID_HANDLE_VALUE),locked(false)
		{
			V_memset(&overlap,0,sizeof(overlap));
			file=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
			if ( file!=INVALID_HANDLE_VALUE ) locked=LockFileEx(file,LOCKFILE_EXCLUSIVE_LOCK | (wait ? 0 : LOCKFILE_FAIL_IMMEDIATELY),0,MAXDWORD,MAXDWORD,&overlap)!=0;
		}
		~Lock()
		{
			if ( locked ) UnlockFileEx(file,0,MAXDWORD,MAXDWORD,&overlap);
			if ( file!=INVALID_HANDLE_VALUE ) CloseHandle(file);
		}
		bool Good() const { return locked; }
	};
	uint32 m_Account;
	char m_Path[MAX_PATH],m_LockPath[MAX_PATH],m_BackendPath[MAX_PATH];
	OfflineStatTrakCountsState m_State;
	std::vector<OfflineStatTrakCount> m_Raw;
	static void Put32( std::vector<unsigned char> &bytes, uint32 value )
	{
		for ( int i=0; i<4; ++i ) bytes.push_back(static_cast<unsigned char>(value>>(8*i)));
	}
	static void Put64( std::vector<unsigned char> &bytes, uint64 value )
	{
		Put32(bytes,uint32(value)); Put32(bytes,uint32(value>>32));
	}
	static bool Get32( const std::vector<unsigned char> &bytes, size_t &at, uint32 &value )
	{
		if ( at>bytes.size() || bytes.size()-at<4 ) return false;
		value=0; for ( int i=0; i<4; ++i ) value|=uint32(bytes[at++])<<(8*i);
		return true;
	}
	static bool Get64( const std::vector<unsigned char> &bytes, size_t &at, uint64 &value )
	{
		uint32 low=0,high=0;
		if ( !Get32(bytes,at,low) || !Get32(bytes,at,high) ) return false;
		value=uint64(low)|(uint64(high)<<32); return true;
	}
	static uint32 Checksum( const std::vector<unsigned char> &bytes, size_t length )
	{
		uint32 crc=0xffffffffu;
		for ( size_t i=0; i<length; ++i )
		{
			crc^=bytes[i];
			for ( int bit=0; bit<8; ++bit ) crc=(crc>>1)^(0xedb88320u&uint32(0-int(crc&1)));
		}
		return ~crc;
	}
	bool Initialize()
	{
		if ( m_Account ) return m_Path[0] && m_LockPath[0] && m_BackendPath[0];
		if ( !steamapicontext || !steamapicontext->SteamUser() ) return false;
		const uint32 account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
		char root[MAX_PATH];
		if ( !account || !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		if ( V_strlen(root)+100>=MAX_PATH ) return false;
		V_snprintf(m_Path,sizeof(m_Path),"%s/userdata/%u/730/local/csgo2019_stattrak_counts.dat",root,account);
		V_snprintf(m_LockPath,sizeof(m_LockPath),"%s.lock",m_Path);
		V_snprintf(m_BackendPath,sizeof(m_BackendPath),"%s/userdata/%u/730/local/stub_items.txt",root,account);
		m_Account=account; return true;
	}
	static bool ReadBytes( const char *path, unsigned int maximum, std::vector<unsigned char> &bytes, bool &missing )
	{
		missing=false; bytes.clear();
		HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
		if ( file==INVALID_HANDLE_VALUE ) { missing=GetLastError()==ERROR_FILE_NOT_FOUND; return missing; }
		BY_HANDLE_FILE_INFORMATION before={},after={};
		bool ok=GetFileInformationByHandle(file,&before)!=0 && !before.nFileSizeHigh && before.nFileSizeLow<=maximum;
		DWORD read=0;
		if ( ok )
		{
			bytes.resize(before.nFileSizeLow);
			ok=bytes.empty() || (ReadFile(file,bytes.data(),DWORD(bytes.size()),&read,NULL) && read==bytes.size());
			ok=ok && GetFileInformationByHandle(file,&after)
				&& before.nFileSizeHigh==after.nFileSizeHigh && before.nFileSizeLow==after.nFileSizeLow
				&& before.ftLastWriteTime.dwLowDateTime==after.ftLastWriteTime.dwLowDateTime
				&& before.ftLastWriteTime.dwHighDateTime==after.ftLastWriteTime.dwHighDateTime;
		}
		ok=CloseHandle(file)!=0 && ok;
		return ok;
	}
	bool ReadState( OfflineStatTrakCountsState &state )
	{
		std::vector<unsigned char> bytes; bool missing=false;
		if ( !ReadBytes(m_Path,2*1024*1024,bytes,missing) ) return false;
		state=OfflineStatTrakCountsState(); state.account=m_Account;
		if ( missing ) { m_State=state; return true; }
		if ( bytes.size()<72 || V_memcmp(bytes.data(),"CSSTCNT1",8) ) return false;
		size_t checksumAt=bytes.size()-4; uint32 expected=0;
		if ( !Get32(bytes,checksumAt,expected) || expected!=Checksum(bytes,bytes.size()-4) ) return false;
		size_t at=8; uint32 version=0,count=0,sessions=0;
		if ( !Get32(bytes,at,version) || version!=1 || !Get32(bytes,at,state.account) || state.account!=m_Account
			|| !Get64(bytes,at,state.revision) || !Get32(bytes,at,count) || count>4096
			|| !Get32(bytes,at,sessions) || sessions>8192 || !Get64(bytes,at,state.swap.tool)
			|| !Get64(bytes,at,state.swap.first) || !Get64(bytes,at,state.swap.second)
			|| !Get32(bytes,at,state.swap.type) || !Get32(bytes,at,state.swap.beforeFirst) || !Get32(bytes,at,state.swap.beforeSecond) ) return false;
		for ( uint32 i=0; i<count; ++i )
		{
			OfflineStatTrakCount item;
			if ( !Get64(bytes,at,item.id) || !Get64(bytes,at,item.generation) || !Get32(bytes,at,item.definition)
				|| !Get32(bytes,at,item.extra) || !Get32(bytes,at,item.type) || !Get32(bytes,at,item.base) || !Get32(bytes,at,item.value) ) return false;
			state.items.push_back(item);
		}
		for ( uint32 i=0; i<sessions; ++i )
		{
			OfflineStatTrakCountSession session;
			if ( !Get64(bytes,at,session.id) || !Get32(bytes,at,session.sequence) ) return false;
			state.sessions.push_back(session);
		}
		if ( at!=bytes.size()-4 || !state.Valid() ) return false;
		m_State=state; return true;
	}
	bool SaveState( const OfflineStatTrakCountsState &state )
	{
		if ( !state.Valid() ) return false;
		std::vector<unsigned char> bytes;
		const char magic[]="CSSTCNT1"; bytes.insert(bytes.end(),magic,magic+8);
		Put32(bytes,1); Put32(bytes,state.account); Put64(bytes,state.revision);
		Put32(bytes,uint32(state.items.size())); Put32(bytes,uint32(state.sessions.size()));
		Put64(bytes,state.swap.tool); Put64(bytes,state.swap.first); Put64(bytes,state.swap.second);
		Put32(bytes,state.swap.type); Put32(bytes,state.swap.beforeFirst); Put32(bytes,state.swap.beforeSecond);
		for ( size_t i=0; i<state.items.size(); ++i )
		{
			const OfflineStatTrakCount &item=state.items[i];
			Put64(bytes,item.id); Put64(bytes,item.generation); Put32(bytes,item.definition); Put32(bytes,item.extra);
			Put32(bytes,item.type); Put32(bytes,item.base); Put32(bytes,item.value);
		}
		for ( size_t i=0; i<state.sessions.size(); ++i ) { Put64(bytes,state.sessions[i].id); Put32(bytes,state.sessions[i].sequence); }
		Put32(bytes,Checksum(bytes,bytes.size()));
		char temporary[MAX_PATH]; V_snprintf(temporary,sizeof(temporary),"%s.%lu.new",m_Path,GetCurrentProcessId());
		HANDLE file=CreateFileA(temporary,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
		if ( file==INVALID_HANDLE_VALUE ) return false;
		DWORD written=0;
		const bool saved=WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,NULL) && written==bytes.size() && FlushFileBuffers(file);
		const bool closed=CloseHandle(file)!=0;
		if ( !saved || !closed || !MoveFileExA(temporary,m_Path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH) ) return false;
		m_State=state; return true;
	}
	bool Identity( const CSOEconItem &item, OfflineStatTrakCount &out ) const
	{
		if ( item.account_id()!=m_Account || !OfflineStatTrakCountsState::RealID(item.id()) || item.quality()!=9
			|| !item.def_index() || item.def_index()>65535 || item.quantity()!=1 ) return false;
		OfflineStatTrakCount parsed; parsed.id=item.id(); parsed.definition=item.def_index();
		bool count=false,type=false,extra=false;
		const uint32 extraIndex=parsed.definition==1314 ? 166 : 6;
		for ( int i=0; i<item.attribute_size(); ++i )
		{
			const CSOEconItemAttribute &attribute=item.attribute(i); const uint32 index=attribute.def_index();
			if ( index!=80 && index!=81 && index!=extraIndex ) continue;
			if ( attribute.has_value() || attribute.value_bytes().size()!=4 ) return false;
			uint32 value=0; V_memcpy(&value,attribute.value_bytes().data(),4);
			if ( index==80 ) { if ( count ) return false; count=true; parsed.base=parsed.value=value; }
			else if ( index==81 ) { if ( type || value>1 ) return false; type=true; parsed.type=value; }
			else
			{
				if ( extra ) return false; extra=true;
				if ( extraIndex==166 ) parsed.extra=value;
				else { float paint=0; V_memcpy(&paint,&value,4); if ( !std::isfinite(paint) || paint<0 || paint>65535 || paint!=float(uint32(paint)) ) return false; parsed.extra=uint32(paint); }
			}
		}
		if ( !count || !type || (parsed.type==1)!=(parsed.definition==1314) || parsed.extra>65535
			|| (parsed.definition==1314 && (!extra || !parsed.extra)) ) return false;
		out=parsed; return true;
	}
	const OfflineStatTrakCount *Raw( uint64 id ) const
	{
		for ( size_t i=0; i<m_Raw.size(); ++i ) if ( m_Raw[i].id==id ) return &m_Raw[i];
		return NULL;
	}
	static bool SetProtoCount( CSOEconItem &item, uint32 count )
	{
		for ( int i=0; i<item.attribute_size(); ++i ) if ( item.attribute(i).def_index()==80 )
		{
			CSOEconItemAttribute *attribute=item.mutable_attribute(i);
			if ( !attribute->has_value() && attribute->value_bytes().size()==4 && !V_memcmp(attribute->value_bytes().data(),&count,4) ) return false;
			attribute->clear_value(); attribute->set_value_bytes(&count,4); return true;
		}
		return false;
	}
	bool Publish( CPlayerInventory *inventory, const OfflineStatTrakCount &record ) const
	{
		CEconItem *data=inventory ? inventory->GetSOCDataForItem(record.id) : NULL;
		if ( !data ) return false;
		CSOEconItem item; data->SerializeToProtoBufItem(item); OfflineStatTrakCount identity;
		if ( !Identity(item,identity) || !record.SameItem(identity) || identity.value==record.value ) return false;
		static CSchemaAttributeDefHandle eater("kill eater");
		if ( !eater || eater->IsStoredAsFloat() ) return false;
		data->SetDynamicAttributeValue(eater,record.value); data->SetSOUpdateFrame(gpGlobals->framecount);
		CEconItemView *view=inventory->GetInventoryItemByItemID(record.id);
		if ( view ) { view->m_bKillEaterTypesCached=false; view->m_nKillEaterValuesCacheFrame=-2; view->MarkDescriptionDirty(); }
		return true;
	}
	struct BackendRow
	{
		uint64 id;
		size_t offset, length;
	};
	static bool BackendRowLess( const BackendRow &left, const BackendRow &right )
	{
		return left.id < right.id;
	}
	bool ReadBackend( std::vector<unsigned char> &bytes, std::vector<BackendRow> &rows ) const
	{
		bool missing = false;
		if ( !ReadBytes(m_BackendPath,8*1024*1024,bytes,missing) || missing ) return false;
		for ( size_t at=0; at<bytes.size(); )
		{
			const size_t firstByte=at; while ( at<bytes.size() && bytes[at]!='\n' ) ++at;
			if ( at==bytes.size() ) return false;
			++at; const std::string row(reinterpret_cast<const char *>(bytes.data()+firstByte),at-firstByte);
			if ( row.size()>255 || row.find('\0')!=std::string::npos ) return false;
			const size_t begin=row.find_first_not_of(" \t\r");
			if ( begin==std::string::npos || row[begin]=='\n' || row[begin]=='#' ) continue;
			const size_t end=row.find_first_of(" \t",begin); uint64 id=0;
			if ( end==std::string::npos || !OfflineNameUnsigned(row.substr(begin,end-begin),~uint64(0),id) || !id ) return false;
			std::string name; size_t bare=0;
			if ( !OfflineInventoryNameRow(row.data(),row.size(),id,name,bare) ) return false;
			const BackendRow entry = { id, firstByte, row.size() };
			rows.push_back( entry );
		}
		std::sort( rows.begin(), rows.end(), BackendRowLess );
		for ( size_t i=1; i<rows.size(); ++i ) if ( rows[i].id == rows[i-1].id ) return false;
		return true;
	}
	static const BackendRow *FindBackendRow( const std::vector<BackendRow> &rows, uint64 id )
	{
		const BackendRow key = { id, 0, 0 };
		const auto it = std::lower_bound( rows.begin(), rows.end(), key, BackendRowLess );
		return it != rows.end() && it->id == id ? &*it : NULL;
	}
	static bool ReadBackendCount( const std::vector<unsigned char> &bytes, const std::vector<BackendRow> &rows, uint64 id, OfflineStatTrakReceipt &receipt )
	{
		const BackendRow *row = FindBackendRow( rows, id );
		return row && OfflineReadStatTrakRow( reinterpret_cast<const char *>( bytes.data() + row->offset ), row->length, id, receipt );
	}
	bool Backend( uint64 first, uint64 second, uint64 tool, OfflineStatTrakReceipt &a, OfflineStatTrakReceipt &b, bool &toolPresent ) const
	{
		std::vector<unsigned char> bytes;
		std::vector<BackendRow> rows;
		if ( !ReadBackend( bytes, rows ) ) return false;
		toolPresent = tool && FindBackendRow( rows, tool );
		return ReadBackendCount( bytes, rows, first, a ) && (!second || ReadBackendCount( bytes, rows, second, b ));
	}
	static bool ReceiptMatches( const OfflineStatTrakCount &record, const OfflineStatTrakReceipt &receipt )
	{
		return record.definition==receipt.definition && record.extra==receipt.extra;
	}
	bool AnchorMatches( const OfflineStatTrakCountsState &state, const OfflineStatTrakCount &record, uint32 raw ) const
	{
		if ( raw==record.base ) return true;
		return state.swap.Active() && ((record.id==state.swap.first && raw==state.swap.beforeSecond)
			|| (record.id==state.swap.second && raw==state.swap.beforeFirst));
	}
public:
	COfflineInventoryCounts() : m_Account(0) { m_Path[0]=m_LockPath[0]=m_BackendPath[0]=0; }
	// Explicit paths are useful for isolated regression tests and local profiles.
	COfflineInventoryCounts( uint32 account, const char *path, const char *backend ) : m_Account(account)
	{
		V_strncpy(m_Path,path,sizeof(m_Path)); V_strncpy(m_BackendPath,backend,sizeof(m_BackendPath));
		V_snprintf(m_LockPath,sizeof(m_LockPath),"%s.lock",path);
	}
	bool Load( bool wait = true )
	{
		if ( !Initialize() ) return false;
		Lock lock(m_LockPath,wait); OfflineStatTrakCountsState state;
		return lock.Good() && ReadState(state);
	}
	bool HasPendingSwap() const { return m_State.swap.Active(); }
	bool Apply( CSOEconItem &item )
	{
		if ( !Initialize() ) return false;
		OfflineStatTrakCount raw; if ( !Identity(item,raw) ) return false;
		bool observed=false;
		for ( size_t i=0; i<m_Raw.size(); ++i ) if ( m_Raw[i].id==raw.id ) { m_Raw[i]=raw; observed=true; break; }
		if ( !observed && m_Raw.size()<4096 ) m_Raw.push_back(raw);
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) ) return false;
		const OfflineStatTrakCount *record=state.Find(raw.id);
		if ( !record || !record->SameItem(raw) ) return false;
		if ( !AnchorMatches(state,*record,raw.base) )
		{
			// An old SO may arrive after a committed swap. Only treat it as stale
			// when the durable runtime row still agrees with the committed anchor.
			OfflineStatTrakReceipt current,unused; bool tool=false;
			if ( !Backend(raw.id,0,0,current,unused,tool) || !ReceiptMatches(*record,current) || !AnchorMatches(state,*record,current.count) )
			{
				Warning("[offline inventory] StatTrak raw count conflicts with saved anchor item=%llu; counter not overlaid\n",raw.id);
				return false;
			}
		}
		return SetProtoCount(item,record->value);
	}
	bool Refresh( CPlayerInventory *inventory, bool &changed )
	{
		changed = false;
		if ( !Initialize() || !inventory ) return false;
		Lock lock(m_LockPath,false); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) ) return false;
		if ( state.items.empty() ) return true;
		std::vector<unsigned char> bytes;
		std::vector<BackendRow> rows;
		if ( !ReadBackend( bytes, rows ) ) return false;
		for ( size_t i=0; i<state.items.size(); ++i )
		{
			OfflineStatTrakReceipt current;
			if ( ReadBackendCount(bytes,rows,state.items[i].id,current) && ReceiptMatches(state.items[i],current)
				&& AnchorMatches(state,state.items[i],current.count) ) changed=Publish(inventory,state.items[i]) || changed;
		}
		return true;
	}
	bool PrepareIncrement( const OfflineStatTrakEarning &earned, CPlayerInventory *inventory, OfflineStatTrakSaveRequest &request )
	{
		if ( !Initialize() || !inventory || !earned.session || !earned.sequence || !earned.amount ) return false;
		CEconItem *data=inventory->GetSOCDataForItem(earned.item); if ( !data ) return false;
		CSOEconItem item; data->SerializeToProtoBufItem(item);
		if ( !Identity(item,request.identity) || request.identity.id!=earned.item
			|| request.identity.definition!=earned.definition || request.identity.type!=earned.scoreType ) return false;
		request.earned=earned;
		const OfflineStatTrakCount *raw=Raw(earned.item);
		request.raw=raw ? *raw : OfflineStatTrakCount();
		return true;
	}
	COfflineInventoryCounts SaveStore() const { return COfflineInventoryCounts(m_Account,m_Path,m_BackendPath); }
	bool SaveIncrement( const OfflineStatTrakSaveRequest &request, OfflineStatTrakCount &committed )
	{
		const OfflineStatTrakEarning &earned=request.earned;
		const uint64 id=earned.item;
		OfflineStatTrakCount identity=request.identity;
		Lock lock(m_LockPath,false); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) ) return false;
		if ( const OfflineStatTrakCount *record=state.Find(id) ) { if ( !record->SameItem(identity) ) return false; identity=*record; }
		else if ( request.raw.id ) { if ( !request.raw.SameItem(identity) ) return false; identity=request.raw; }
		OfflineStatTrakReceipt saved,unused; bool tool=false;
		if ( !Backend(id,0,0,saved,unused,tool) || !ReceiptMatches(identity,saved) ) return false;
		const bool inSwap=state.swap.Active() && (id==state.swap.first || id==state.swap.second);
		const uint32 swappedBase=id==state.swap.first ? state.swap.beforeSecond : state.swap.beforeFirst;
		if ( saved.count!=identity.base && (!inSwap || saved.count!=swappedBase) ) return false;
		uint32 count=0;
		const int result=state.Increment(identity,earned.session,earned.sequence,earned.amount,count);
		if ( !result || (result==1 && !SaveState(state)) ) return false;
		const OfflineStatTrakCount *record=state.Find(id);
		if ( !record ) return false;
		committed=*record;
		return true;
	}
	void PublishIncrement( CPlayerInventory *inventory, const OfflineStatTrakCount &committed ) const { Publish(inventory,committed); }
	bool RemoveDeleted( uint64 id )
	{
		if ( !OfflineStatTrakCountsState::RealID(id) || !Initialize() ) return false;
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) || state.swap.Active() ) return false;
		for ( size_t i=0; i<state.items.size(); ++i ) if ( state.items[i].id==id )
		{
			if ( state.revision==~uint64(0) ) return false;
			state.items.erase(state.items.begin()+i); ++state.revision;
			if ( !SaveState(state) ) return false;
			break;
		}
		for ( size_t i=m_Raw.size(); i>0; --i ) if ( m_Raw[i-1].id==id ) m_Raw.erase(m_Raw.begin()+i-1);
		return true; // Keep session receipts so delayed increments cannot earn twice.
	}
	bool PrepareSwap( uint64 tool, uint64 first, uint64 second, uint32 type, const OfflineStatTrakReceipt &rawA,
		const OfflineStatTrakReceipt &rawB, uint32 valueA, uint32 valueB )
	{
		if ( !Initialize() ) return false;
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) ) return false;
		if ( (!state.Find(first) && valueA!=rawA.count) || (!state.Find(second) && valueB!=rawB.count) ) return false;
		OfflineStatTrakCount a,b; a.id=first; a.definition=rawA.definition; a.extra=rawA.extra; a.type=type; a.base=rawA.count; a.value=valueA;
		b.id=second; b.definition=rawB.definition; b.extra=rawB.extra; b.type=type; b.base=rawB.count; b.value=valueB;
		return state.Prepare(tool,a,b) && SaveState(state);
	}
	bool ValidateSwap( uint64 tool, uint64 first, uint64 second, uint32 type,
		const OfflineStatTrakReceipt &rawA, const OfflineStatTrakReceipt &rawB,
		const uint32 *valueA=NULL, const uint32 *valueB=NULL )
	{
		if ( !Initialize() ) return false;
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) || !state.swap.Matches(tool,first,second,type) ) return false;
		const OfflineStatTrakCount *a=state.Find(first), *b=state.Find(second);
		return a && b && ReceiptMatches(*a,rawA) && ReceiptMatches(*b,rawB)
			&& rawA.count==state.swap.beforeFirst && rawB.count==state.swap.beforeSecond
			&& (!valueA || *valueA==a->value) && (!valueB || *valueB==b->value);
	}
	bool CancelSwap( uint64 tool, uint64 first, uint64 second )
	{
		if ( !Initialize() ) return false;
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) ) return false;
		if ( !state.swap.Active() ) return true;
		if ( state.swap.tool!=tool || state.swap.first!=first || state.swap.second!=second || state.revision==~uint64(0) ) return false;
		state.swap.Clear(); ++state.revision; return SaveState(state);
	}
	bool CommitSwap( uint64 tool, uint64 first, uint64 second, uint32 type, const OfflineStatTrakReceipt &rawA,
		const OfflineStatTrakReceipt &rawB, bool toolPresent, CPlayerInventory *inventory )
	{
		if ( !Initialize() || !inventory || toolPresent || inventory->GetInventoryItemByItemID(tool) ) return false;
		Lock lock(m_LockPath); OfflineStatTrakCountsState state;
		if ( !lock.Good() || !ReadState(state) || !state.swap.Matches(tool,first,second,type) ) return false;
		const OfflineStatTrakCount *a=state.Find(first), *b=state.Find(second), *seenA=Raw(first), *seenB=Raw(second);
		if ( !a || !b || !seenA || !seenB || !a->SameItem(*seenA) || !b->SameItem(*seenB)
			|| seenA->base!=rawA.count || seenB->base!=rawB.count || !ReceiptMatches(*a,rawA) || !ReceiptMatches(*b,rawB)
			|| !state.Commit(rawA.count,rawB.count) || !SaveState(state) ) return false;
		Publish(inventory,*state.Find(first)); Publish(inventory,*state.Find(second)); return true;
	}
	bool Recover( CPlayerInventory *inventory )
	{
		if ( !Initialize() || !inventory ) return false;
		if ( !Load(false) ) return false;
		const OfflineStatTrakCountSwap pending=m_State.swap;
		if ( !pending.Active() ) return true;
		OfflineStatTrakReceipt a,b; bool tool=false;
		if ( !Backend(pending.first,pending.second,pending.tool,a,b,tool) ) return false;
		if ( !tool ) return CommitSwap(pending.tool,pending.first,pending.second,pending.type,a,b,false,inventory);
		if ( !inventory->GetInventoryItemByItemID(pending.tool) || !ValidateSwap(pending.tool,pending.first,pending.second,pending.type,a,b) ) return false;
		// The caller has drained the bridge and GC before recovery. A surviving
		// tool with both original raw counters proves the prepared swap did not run.
		return CancelSwap(pending.tool,pending.first,pending.second);
	}
};

// The job owns its store and immutable request. Only the main thread publishes
// the result, after joining the worker and confirming the atomic save.
class COfflineStatTrakSave
{
	struct Job
	{
		COfflineInventoryCounts store;
		const OfflineStatTrakSaveRequest request;
		OfflineStatTrakCount committed;
		bool saved;
		Job( const COfflineInventoryCounts &counts, const OfflineStatTrakSaveRequest &value )
			: store(counts.SaveStore()), request(value), saved(false) {}
	};
	Job *m_pJob;
	ThreadHandle_t m_hThread;
	COfflineStatTrakSave( const COfflineStatTrakSave & ) = delete;
	COfflineStatTrakSave &operator=( const COfflineStatTrakSave & ) = delete;
	static uintp Run( void *param )
	{
		Job *job=static_cast<Job *>(param);
		job->saved=job->store.SaveIncrement(job->request,job->committed);
		return 0;
	}
public:
	enum Result { Pending, Saved, Failed };
	COfflineStatTrakSave() : m_pJob(NULL), m_hThread(NULL) {}
	bool Active() const { return m_hThread!=NULL; }
	bool Start( COfflineInventoryCounts &counts, const OfflineStatTrakEarning &earned, CPlayerInventory *inventory )
	{
		OfflineStatTrakSaveRequest request;
		if ( Active() || !counts.PrepareIncrement(earned,inventory,request) ) return false;
		m_pJob=new Job(counts,request);
		m_hThread=CreateSimpleThread(Run,m_pJob,0u);
		if ( m_hThread ) return true;
		delete m_pJob;
		m_pJob=NULL;
		return false;
	}
	Result Finish( OfflineStatTrakCount &committed, bool wait=false )
	{
		if ( !Active() || !ThreadJoin(m_hThread,wait ? TT_INFINITE : 0) ) return Pending;
		const Result result=m_pJob->saved ? Saved : Failed;
		if ( result==Saved ) committed=m_pJob->committed;
		ReleaseThreadHandle(m_hThread);
		delete m_pJob;
		m_hThread=NULL;
		m_pJob=NULL;
		return result;
	}
};
