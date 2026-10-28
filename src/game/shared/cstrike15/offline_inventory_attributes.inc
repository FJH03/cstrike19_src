// Durable metadata for items created by the adapter. The external save remains
// untouched. Initial souvenir stickers are installed by real backend commands;
// after initialization their slots are never overlaid or restored.
class COfflineInventoryAttributes
{
	enum { MaxInputs=10 };
	struct Sticker
	{
		uint32 slot,kit;
		uint64 tool;
	};
	struct Record
	{
		uint64 id;
		uint32 def,extra;
		int quality;
		std::vector<OfflineRewardAttribute> attributes;
		std::vector<uint64> inputs;
		std::vector<Sticker> stickers;
		bool verified,initialized;
	};
	struct BackendRow
	{
		uint64 id;
		uint32 def,extra,kits[5];
	};
	std::vector<Record> m_Records;
	bool m_Loaded,m_Healthy;
	uint32 m_Account;
	uint64 m_PendingDelete;
	uint32 m_PendingDeleteDefinition;
	char m_Path[MAX_PATH],m_BackendPath[MAX_PATH];
	static bool Decimal( const char *text, uint64 maximum, uint64 &value )
	{
		value=0;
		if ( !text || !*text ) return false;
		for ( const char *p=text; *p; ++p )
		{
			if ( *p<'0' || *p>'9' ) return false;
			const uint64 digit=uint64(*p-'0');
			if ( digit>maximum || value>(maximum-digit)/10 ) return false;
			value=value*10+digit;
		}
		return true;
	}
	static bool Number( const char *&p, uint64 maximum, uint64 &value )
	{
		char text[32]; size_t n=0;
		while ( *p>='0' && *p<='9' && n<sizeof(text)-1 ) text[n++]=*p++;
		text[n]=0;
		return Decimal(text,maximum,value);
	}
	static bool Field( KeyValues *parent, const char *name, KeyValues *&value, bool required=true )
	{
		value=NULL;
		FOR_EACH_SUBKEY(parent,entry) if ( !V_strcmp(entry->GetName(),name) )
		{
			if ( value ) return false;
			value=entry;
		}
		return value || !required;
	}
	static bool Integer( KeyValues *parent, const char *name, int &value )
	{
		KeyValues *entry=NULL;
		if ( !Field(parent,name,entry) || entry->GetDataType()!=KeyValues::TYPE_INT ) return false;
		value=entry->GetInt();
		return true;
	}
	static bool Wide( KeyValues *parent, const char *name, uint64 &value )
	{
		KeyValues *entry=NULL;
		if ( !Field(parent,name,entry) || entry->GetDataType()!=KeyValues::TYPE_UINT64 ) return false;
		value=entry->GetUint64(); return true;
	}
	static bool Allowed( uint32 def, uint32 extra, const OfflineRewardAttribute &value )
	{
		const uint32 id=value.index;
		if ( id==7 )
		{
			if ( !extra || extra>65535 || !OfflineRewardPaintSeedValid(value) ) return false;
			const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(def);
			const char *itemClass=definition ? definition->GetItemClass() : NULL;
			if ( !itemClass || (V_strncmp(itemClass,"weapon_",7) && V_strcmp(itemClass,"wearable_item")) ) return false;
			item_list_entry_t item; item.m_nItemDef=def; item.m_nPaintKit=extra;
			OfflineRewardEntry paint;
			if ( !OfflineRewardPaintEntry(item,def>=500,paint) ) return false;
		}
		else if ( id==113 )
		{
			if ( (def!=1209 && def!=1348 && def!=1349) || !extra || value.bits!=extra ) return false;
		}
		else if ( id==166 || id==80 || id==81 )
		{
			if ( def!=1314 || (id==166 && (!extra || value.bits!=extra)) || (id==81 && value.bits!=1) ) return false;
		}
		else if ( id==233 )
		{
			if ( def!=1348 && def!=1349 ) return false;
		}
		else if ( id==137 || id==138 || id==139 || id==140 || id==223 )
		{
			const CEconItemDefinition *item=GetItemSchema()->GetItemDefinition(def);
			if ( !item || def>=500 || !item->GetItemClass() || V_strncmp(item->GetItemClass(),"weapon_",7) ) return false;
		}
		else return false;
		const CEconItemAttributeDefinition *definition=GetItemSchema()->GetAttributeDefinition(id);
		return definition && definition->GetAttributeType() && definition->IsStoredAsFloat()==value.floating;
	}
	static uint32 Extra( const CSOEconItem &item )
	{
		const uint32 index=item.def_index()==1314 ? 166
			: (item.def_index()==1209 || item.def_index()==1348 || item.def_index()==1349) ? 113 : 6;
		for ( int i=0; i<item.attribute_size(); ++i )
		{
			const CSOEconItemAttribute &a=item.attribute(i);
			if ( a.def_index()!=index || a.has_value() || a.value_bytes().size()!=4 ) continue;
			uint32 bits=0; V_memcpy(&bits,a.value_bytes().data(),4);
			if ( index!=6 ) return bits;
			float paint; V_memcpy(&paint,&bits,4);
			return std::isfinite(paint) && paint>=0 && paint<=65535 && paint==float(uint32(paint)) ? uint32(paint) : 0xffffffffu;
		}
		return 0;
	}
	static bool DefinitionMatches( uint32 a, uint32 b )
	{
		return a==b || ((a==1348 || a==1349) && (b==1348 || b==1349));
	}
	static bool Matches( const Record &record, const CSOEconItem &item )
	{
		return record.id==item.id() && DefinitionMatches(record.def,item.def_index()) && record.extra==Extra(item);
	}
	static bool BackendLess( const BackendRow &a, const BackendRow &b ) { return a.id<b.id; }
	static const BackendRow *FindRow( const std::vector<BackendRow> &rows, uint64 id )
	{
		BackendRow key={}; key.id=id;
		std::vector<BackendRow>::const_iterator found=std::lower_bound(rows.begin(),rows.end(),key,BackendLess);
		return found!=rows.end() && found->id==id ? &*found : NULL;
	}
	bool ReadBackend( std::vector<BackendRow> &rows ) const
	{
		FileHandle_t file=g_pFullFileSystem->Open(m_BackendPath,"rb");
		if ( file==FILESYSTEM_INVALID_HANDLE ) return false;
		const unsigned int size=g_pFullFileSystem->Size(file);
		bool valid=size<=8*1024*1024;
		// VFS ReadLine reads one byte at a time. Read each receipt snapshot in
		// one call, then parse its lines without changing verification lifetime.
		std::vector<char> contents;
		if ( valid )
		{
			contents.resize(size);
			if ( size ) valid=g_pFullFileSystem->Read(&contents[0],size,file)==int(size);
		}
		size_t offset=0;
		char line[256];
		while ( valid && offset<contents.size() )
		{
			const char *lineStart=&contents[offset];
			const char *lineEnd=static_cast<const char *>(memchr(lineStart,'\n',contents.size()-offset));
			const size_t length=lineEnd ? size_t(lineEnd-lineStart)+1 : 0;
			// The shipped backend reloads with fgets(...,256). A longer row is
			// not a durable receipt, even if this reader could read it whole.
			if ( !length || length>sizeof(line)-1 || memchr(lineStart,0,length) ) { valid=false; break; }
			V_memcpy(line,lineStart,length); line[length]=0;
			offset+=length;
			const char *p=line;
			while ( *p==' ' || *p=='\t' || *p=='\r' ) ++p;
			if ( *p=='\n' ) continue;
			uint64 fields[6]={};
			for ( int n=0; n<6; ++n )
			{
				while ( *p==' ' || *p=='\t' ) ++p;
				if ( !Number(p,n ? 0xffffffffull : ~uint64(0),fields[n]) || (*p!=' ' && *p!='\t') ) { valid=false; break; }
			}
			if ( !valid || !fields[0] || fields[1]<1 || fields[1]>65535 || fields[3]>65535 ) { valid=false; break; }
			while ( *p==' ' || *p=='\t' ) ++p;
			char *end=NULL; const double wear=strtod(p,&end);
			if ( end==p || !std::isfinite(wear) || wear<0 || wear>1 || (*end!=' ' && *end!='\t' && *end!='\r' && *end!='\n') ) { valid=false; break; }
			BackendRow row={}; row.id=fields[0]; row.def=uint32(fields[1]); row.extra=uint32(fields[3]);
			p=end; bool seenStickers=false;
			while ( valid )
			{
				while ( *p==' ' || *p=='\t' || *p=='\r' ) ++p;
				if ( !*p || *p=='\n' ) break;
				const char *token=p; while ( *p && *p!=' ' && *p!='\t' && *p!='\r' && *p!='\n' ) ++p;
				if ( V_strncmp(token,"stk:",4) )
				{
					// Its loader stops at an unknown token. Never accept a later
					// apparent sticker field that it would not actually reload.
					const char *value=NULL;
					if ( !V_strncmp(token,"nameh:",6) )
					{
						value=token+6;
						if ( value==p || (p-value)%2 ) { valid=false; break; }
						for ( ; value<p; ++value ) if ( !((*value>='0' && *value<='9') || (*value>='a' && *value<='f') || (*value>='A' && *value<='F')) ) { valid=false; break; }
					}
					else
					{
						if ( !V_strncmp(token,"pos:",4) ) value=token+4;
						else if ( !V_strncmp(token,"ke:",3) ) value=token+3;
						else if ( !V_strncmp(token,"sprays:",7) ) value=token+7;
						uint64 number=0;
						if ( value ) valid=Number(value,0xffffffffull,number) && value==p;
						else
						{
							value=token;
							valid=Number(value,0xffffffffull,number) && value==p;
							if ( valid )
							{
								while ( *p==' ' || *p=='\t' ) ++p;
								valid=Number(p,0xffffffffull,number) && (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n');
							}
						}
					}
					continue;
				}
				if ( seenStickers ) { valid=false; break; }
				seenStickers=true; const char *sticker=token+4;
				while ( valid && sticker<p )
				{
					uint64 slot=0,kit=0;
					if ( !Number(sticker,4,slot) || *sticker++!='=' || !Number(sticker,65535,kit) || !kit || row.kits[slot] ) { valid=false; break; }
					row.kits[slot]=uint32(kit);
					if ( *sticker=='@' )
					{
						const char *start=++sticker; char *last=NULL; const double abrasion=strtod(start,&last);
						if ( last==start || !std::isfinite(abrasion) || abrasion<0 || abrasion>=1 || last>p ) { valid=false; break; }
						sticker=last;
					}
					if ( sticker==p ) break;
					if ( *sticker++!=',' || sticker==p ) { valid=false; break; }
				}
				if ( sticker!=p || sticker==token+4 ) valid=false;
			}
			if ( valid ) rows.push_back(row);
		}
		valid=valid && g_pFullFileSystem->IsOk(file) && g_pFullFileSystem->EndOfFile(file)
			&& g_pFullFileSystem->Tell(file)==size && g_pFullFileSystem->Size(m_BackendPath)==size;
		g_pFullFileSystem->Close(file);
		if ( !valid ) return false;
		std::sort(rows.begin(),rows.end(),BackendLess);
		for ( size_t n=1; n<rows.size(); ++n ) if ( rows[n-1].id==rows[n].id ) return false;
		return true;
	}
	static bool Receipt( const Record &record, const std::vector<BackendRow> &rows )
	{
		const BackendRow *row=FindRow(rows,record.id);
		if ( !row || !DefinitionMatches(record.def,row->def) || record.extra!=row->extra ) return false;
		for ( size_t i=0; i<record.inputs.size(); ++i ) if ( FindRow(rows,record.inputs[i]) ) return false;
		return true;
	}
	bool Save()
	{
		if ( !m_Healthy ) return false;
		KeyValues root("offline_inventory_attributes");
		root.SetInt("version",2); root.SetInt("account",m_Account); root.SetInt("count",int(m_Records.size()));
		if ( m_PendingDelete )
		{
			root.SetUint64("delete_item",m_PendingDelete);
			root.SetInt("delete_definition",m_PendingDeleteDefinition);
		}
		KeyValues *rows=root.FindKey("items",true);
		for ( size_t i=0; i<m_Records.size(); ++i )
		{
			const Record &record=m_Records[i];
			KeyValues *row=rows->FindKey(CFmtStr("%llu",record.id),true);
			row->SetInt("definition",record.def); row->SetInt("extra",record.extra); row->SetInt("quality",record.quality);
			row->SetInt("initialized",int(record.initialized));
			KeyValues *attributes=row->FindKey("attributes",true);
			for ( size_t a=0; a<record.attributes.size(); ++a )
			{
				const OfflineRewardAttribute &value=record.attributes[a];
				KeyValues *entry=attributes->FindKey(CFmtStr("%u",value.index),true);
				entry->SetUint64("bits",value.bits); entry->SetInt("float",int(value.floating));
			}
			KeyValues *inputs=row->FindKey("inputs",true);
			for ( size_t n=0; n<record.inputs.size(); ++n ) inputs->SetUint64(CFmtStr("%u",uint32(n)),record.inputs[n]);
			KeyValues *stickers=row->FindKey("stickers",true);
			for ( size_t n=0; n<record.stickers.size(); ++n )
			{
				const Sticker &value=record.stickers[n];
				KeyValues *entry=stickers->FindKey(CFmtStr("%u",value.slot),true);
				entry->SetInt("kit",value.kit); entry->SetUint64("tool",value.tool);
			}
		}
		CUtlBuffer buffer(0,0,CUtlBuffer::TEXT_BUFFER); root.RecursiveSaveToFile(buffer,0);
		char temporary[MAX_PATH]; V_snprintf(temporary,sizeof(temporary),"%s.new",m_Path);
		HANDLE file=CreateFileA(temporary,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
		if ( file==INVALID_HANDLE_VALUE ) return false;
		DWORD written=0;
		const bool saved=WriteFile(file,buffer.Base(),buffer.TellPut(),&written,NULL)
			&& written==DWORD(buffer.TellPut()) && FlushFileBuffers(file);
		const bool closed=CloseHandle(file)!=0;
		return saved && closed && MoveFileExA(temporary,m_Path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
	}
	bool Reserved( uint64 id ) const
	{
		for ( size_t n=0; n<m_Records.size(); ++n )
		{
			const Record &record=m_Records[n];
			if ( record.id==id ) return true;
			for ( size_t s=0; s<record.stickers.size(); ++s ) if ( record.stickers[s].tool==id ) return true;
		}
		return false;
	}
	bool ToolReserved( uint64 id ) const
	{
		for ( size_t n=0; n<m_Records.size(); ++n ) for ( size_t s=0; s<m_Records[n].stickers.size(); ++s )
			if ( m_Records[n].stickers[s].tool==id ) return true;
		return false;
	}
public:
	// One SO snapshot uses one fresh receipt file. Keep this on the message's
	// stack, never across updates or consuming transactions.
	class ReceiptSnapshot
	{
		friend class COfflineInventoryAttributes;
		bool loaded,valid;
		std::vector<BackendRow> rows;
	public:
		ReceiptSnapshot() : loaded(false),valid(false) {}
	};
	COfflineInventoryAttributes() : m_Loaded(false),m_Healthy(true),m_Account(0),m_PendingDelete(0),m_PendingDeleteDefinition(0) { m_Path[0]=m_BackendPath[0]=0; }
	static bool ItemMatchesReward( const CSOEconItem &item, const OfflineInventoryReward &reward )
	{
		return item.def_index()==CombinedItemIdGetDefIndex(reward.faux) && Extra(item)==CombinedItemIdGetPaint(reward.faux);
	}
	bool Load()
	{
		if ( m_Loaded ) return m_Healthy;
		if ( !steamapicontext || !steamapicontext->SteamUser() ) return false;
		m_Account=steamapicontext->SteamUser()->GetSteamID().GetAccountID();
		char root[MAX_PATH]; if ( !m_Account || !GetModuleFileNameA(NULL,root,sizeof(root)) ) return false;
		V_StripFilename(root);
		V_snprintf(m_Path,sizeof(m_Path),"%s/userdata/%u/730/local/csgo2019_inventory_attributes.vdf",root,m_Account);
		V_snprintf(m_BackendPath,sizeof(m_BackendPath),"%s/userdata/%u/730/local/stub_items.txt",root,m_Account);
		m_Loaded=true;
		if ( !g_pFullFileSystem->FileExists(m_Path) ) return true;
		KeyValues data("offline_inventory_attributes"); int version=0,account=0,count=0;
		if ( g_pFullFileSystem->Size(m_Path)>8*1024*1024 || !data.LoadFromFile(g_pFullFileSystem,m_Path)
			|| V_strcmp(data.GetName(),"offline_inventory_attributes") || data.GetNextKey()
			|| !Integer(&data,"version",version) || (version!=1 && version!=2) || !Integer(&data,"account",account)
			|| uint32(account)!=m_Account || !Integer(&data,"count",count) || count<0 || count>4096 ) return m_Healthy=false;
		KeyValues *deletion=NULL,*deletionDefinition=NULL;
		if ( !Field(&data,"delete_item",deletion,false) || !Field(&data,"delete_definition",deletionDefinition,false)
			|| (deletion==NULL)!=(deletionDefinition==NULL) ) return m_Healthy=false;
		if ( deletion )
		{
			if ( deletion->GetDataType()!=KeyValues::TYPE_UINT64 || deletion->GetFirstSubKey()
				|| deletionDefinition->GetDataType()!=KeyValues::TYPE_INT || deletionDefinition->GetFirstSubKey() ) return m_Healthy=false;
			const uint64 id=deletion->GetUint64();
			const int definition=deletionDefinition->GetInt();
			if ( !id || id>=0xf000000000000000ull || definition<1 || definition>65535 ) return m_Healthy=false;
			m_PendingDelete=id; m_PendingDeleteDefinition=uint32(definition);
		}
		KeyValues *rows=NULL;
		if ( !Field(&data,"items",rows,false) || (rows && rows->GetDataType()!=KeyValues::TYPE_NONE) ) return m_Healthy=false;
		if ( !rows ) return m_Healthy=(count==0);
		FOR_EACH_SUBKEY(rows,row)
		{
			Record record; int def=0,extra=0,initialized=1; record.verified=false;
			if ( row->GetDataType()!=KeyValues::TYPE_NONE || !Decimal(row->GetName(),0xefffffffffffffffull,record.id) || !record.id
				|| !Integer(row,"definition",def) || !Integer(row,"extra",extra) || !Integer(row,"quality",record.quality)
				|| def<1 || def>65535 || extra<0 || extra>65535 || !GetItemSchema()->GetItemDefinition(def) || m_Records.size()>=4096
				|| (version==2 && (!Integer(row,"initialized",initialized) || (initialized!=0 && initialized!=1))) ) return m_Healthy=false;
			record.def=uint32(def); record.extra=uint32(extra); record.initialized=initialized!=0;
			OfflineInventoryReward reward; reward.faux=CombinedItemIdMakeFromDefIndexAndPaint(uint16(def),uint16(extra)); reward.quality=record.quality;
			KeyValues *attributes=NULL;
			if ( !Field(row,"attributes",attributes,false) || (attributes && attributes->GetDataType()!=KeyValues::TYPE_NONE) ) return m_Healthy=false;
			if ( attributes ) FOR_EACH_SUBKEY(attributes,entry)
			{
				uint64 index=0,bits=0; int floating=0;
				if ( entry->GetDataType()!=KeyValues::TYPE_NONE || !Decimal(entry->GetName(),65535,index) || !index || !Wide(entry,"bits",bits)
					|| bits>0xffffffffull || !Integer(entry,"float",floating) || (floating!=0 && floating!=1) || reward.attributes.size()>=64 ) return m_Healthy=false;
				OfflineRewardAttribute value(uint32(index),uint32(bits),floating!=0);
				if ( !Allowed(record.def,record.extra,value) ) return m_Healthy=false;
				reward.attributes.push_back(value);
			}
			record.attributes=reward.attributes;
			KeyValues *inputs=NULL;
			if ( !Field(row,"inputs",inputs,false) || (inputs && inputs->GetDataType()!=KeyValues::TYPE_NONE) ) return m_Healthy=false;
			if ( inputs ) FOR_EACH_SUBKEY(inputs,input)
			{
				uint64 index=0;
				if ( !Decimal(input->GetName(),MaxInputs-1,index) || index!=record.inputs.size() || input->GetDataType()!=KeyValues::TYPE_UINT64 ) return m_Healthy=false;
				const uint64 id=input->GetUint64();
				if ( !id || CombinedItemIdIsDefIndexAndPaint(id) || id==record.id || record.inputs.size()>=MaxInputs
					|| std::find(record.inputs.begin(),record.inputs.end(),id)!=record.inputs.end() ) return m_Healthy=false;
				record.inputs.push_back(id);
			}
			KeyValues *stickers=NULL;
			if ( !Field(row,"stickers",stickers,false) || (stickers && (version!=2 || stickers->GetDataType()!=KeyValues::TYPE_NONE)) ) return m_Healthy=false;
			if ( stickers ) FOR_EACH_SUBKEY(stickers,entry)
			{
				uint64 slot=0,tool=0; int kit=0;
				if ( entry->GetDataType()!=KeyValues::TYPE_NONE || !Decimal(entry->GetName(),4,slot) || !Integer(entry,"kit",kit)
					|| kit<1 || kit>65535 || !OfflineValidStickerKit(uint32(kit)) || !Wide(entry,"tool",tool) || !tool
					|| record.stickers.size()>=5 || record.id>0xefffffffffffffffull-(record.stickers.size()+1)
					|| tool!=record.id+record.stickers.size()+1 ) return m_Healthy=false;
				Sticker value={uint32(slot),uint32(kit),tool}; record.stickers.push_back(value);
				reward.stickers.push_back(OfflineRewardSticker(value.slot,value.kit));
			}
			const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(record.def);
			if ( !OfflineRewardMetadataValid(reward) || (reward.attributes.empty() && reward.quality<0 && reward.stickers.empty())
				|| (!record.initialized && record.stickers.empty())
				|| (!record.stickers.empty() && (record.quality!=12 || record.def>=500 || !definition->GetItemClass()
					|| V_strncmp(definition->GetItemClass(),"weapon_",7))) ) return m_Healthy=false;
			for ( size_t n=0; n<record.stickers.size(); ++n ) if ( record.stickers[n].slot>=uint32(definition->GetNumSupportedStickerSlots()) ) return m_Healthy=false;
			if ( Reserved(record.id) ) return m_Healthy=false;
			m_Records.push_back(record);
		}
		if ( m_Records.size()!=size_t(count) ) return m_Healthy=false;
		// Tool ownership is exclusive, including already completed plans. Keeping
		// these IDs reserved prevents reusing an old receipt after restart.
		std::vector<uint64> ids;
		for ( size_t i=0; i<m_Records.size(); ++i ) ids.push_back(m_Records[i].id);
		for ( size_t i=0; i<m_Records.size(); ++i ) for ( size_t s=0; s<m_Records[i].stickers.size(); ++s )
		{
			const uint64 tool=m_Records[i].stickers[s].tool;
			if ( std::find(ids.begin(),ids.end(),tool)!=ids.end() ) return m_Healthy=false;
			for ( size_t n=0; n<m_Records.size(); ++n ) if ( std::find(m_Records[n].inputs.begin(),m_Records[n].inputs.end(),tool)!=m_Records[n].inputs.end() ) return m_Healthy=false;
			ids.push_back(tool);
		}
		return true;
	}
	bool BeginDeletion( uint64 id, uint32 definition )
	{
		if ( !Load() || !id || id>=0xf000000000000000ull || !definition || definition>65535 ) return false;
		if ( m_PendingDelete ) return m_PendingDelete==id && m_PendingDeleteDefinition==definition;
		m_PendingDelete=id; m_PendingDeleteDefinition=definition;
		if ( Save() ) return true;
		m_PendingDelete=0; m_PendingDeleteDefinition=0;
		return false;
	}
	bool ClearDeletion()
	{
		if ( !Load() ) return false;
		if ( !m_PendingDelete ) return true;
		const uint64 id=m_PendingDelete;
		const uint32 definition=m_PendingDeleteDefinition;
		m_PendingDelete=0; m_PendingDeleteDefinition=0;
		if ( Save() ) return true;
		m_PendingDelete=id; m_PendingDeleteDefinition=definition;
		return false;
	}
	uint64 PendingDeletion() const { return m_PendingDelete; }
	uint32 PendingDeletionDefinition() const { return m_PendingDeleteDefinition; }
	uint32 Account() const { return m_Account; }
	bool DeletionSaved( CPlayerInventory *inventory, uint64 id, bool removed ) const
	{
		if ( !inventory || !id ) return false;
		std::vector<BackendRow> rows;
		if ( !ReadBackend(rows) ) return false;
		const BackendRow *saved=FindRow(rows,id);
		const bool retained=inventory->GetInventoryItemByItemID(id)!=NULL;
		if ( removed )
		{
			if ( saved || rows.size()!=size_t(inventory->GetItemCount())-size_t(retained) ) return false;
		}
		else
		{
			CEconItem *data=inventory->GetSOCDataForItem(id);
			if ( !retained || !data || !saved || rows.size()!=size_t(inventory->GetItemCount()) ) return false;
			CSOEconItem item; data->SerializeToProtoBufItem(item);
			if ( !DefinitionMatches(saved->def,item.def_index()) || saved->extra!=Extra(item) ) return false;
		}
		for ( size_t n=0; n<rows.size(); ++n ) if ( !inventory->GetInventoryItemByItemID(rows[n].id) ) return false;
		return true;
	}
	bool Reserve( uint64 id, const OfflineInventoryReward &reward, const uint64 *inputs=NULL, int count=0 )
	{
		if ( !Load() || !id || CombinedItemIdIsDefIndexAndPaint(id) || !OfflineRewardMetadataValid(reward)
			|| !CombinedItemIdIsDefIndexAndPaint(reward.faux) || count<0 || count>MaxInputs || (count && !inputs) ) return false;
		const uint32 def=CombinedItemIdGetDefIndex(reward.faux),extra=CombinedItemIdGetPaint(reward.faux);
		const CEconItemDefinition *definition=GetItemSchema()->GetItemDefinition(def);
		CPlayerInventory *inventory=CSInventoryManager()->GetLocalCSInventory();
		if ( !definition || !inventory || m_Records.size()>=4096 || Reserved(id)
			|| (count && inventory->GetInventoryItemByItemID(id)) ) return false;
		for ( int n=0; n<count; ++n ) if ( !inputs[n] || inputs[n]==id || CombinedItemIdIsDefIndexAndPaint(inputs[n])
			|| std::find(inputs,inputs+n,inputs[n])!=inputs+n || ToolReserved(inputs[n]) || !inventory->GetInventoryItemByItemID(inputs[n]) ) return false;
		for ( size_t n=0; n<reward.attributes.size(); ++n ) if ( !Allowed(def,extra,reward.attributes[n]) ) return false;
		if ( reward.attributes.empty() && reward.quality<0 && reward.stickers.empty() ) return true;
		Record record; record.id=id; record.def=def; record.extra=extra; record.quality=reward.quality;
		record.attributes=reward.attributes; record.verified=false; record.initialized=reward.stickers.empty();
		for ( int n=0; n<count; ++n ) record.inputs.push_back(inputs[n]);
		if ( !reward.stickers.empty() && (reward.quality!=12 || def>=500 || !definition->GetItemClass()
			|| V_strncmp(definition->GetItemClass(),"weapon_",7) || inventory->GetInventoryItemByItemID(id)) ) return false;
		for ( size_t n=0; n<reward.stickers.size(); ++n )
		{
			const OfflineRewardSticker &initial=reward.stickers[n];
			if ( id>0xefffffffffffffffull-(n+1) || initial.slot>=uint32(definition->GetNumSupportedStickerSlots()) || !OfflineValidStickerKit(initial.kit) ) return false;
			Sticker sticker={initial.slot,initial.kit,id+n+1};
			if ( Reserved(sticker.tool) || inventory->GetInventoryItemByItemID(sticker.tool)
				|| std::find(record.inputs.begin(),record.inputs.end(),sticker.tool)!=record.inputs.end() ) return false;
			for ( size_t r=0; r<m_Records.size(); ++r ) if ( std::find(m_Records[r].inputs.begin(),m_Records[r].inputs.end(),sticker.tool)!=m_Records[r].inputs.end() ) return false;
			record.stickers.push_back(sticker);
		}
		m_Records.push_back(record);
		if ( Save() ) return true;
		m_Records.pop_back();
		Warning("[offline inventory] cannot reserve durable item attributes; request not consumed\n");
		return false;
	}
	bool Ready( uint64 id ) const
	{
		if ( !m_Healthy ) return false;
		for ( size_t n=0; n<m_Records.size(); ++n ) if ( m_Records[n].id==id ) return m_Records[n].verified && m_Records[n].initialized;
		return true;
	}
	bool PurchaseSaved( CPlayerInventory *inventory, uint64 id, const OfflineInventoryReward &reward )
	{
		if ( !Load() || !inventory || !Ready(id) ) return false;
		std::vector<BackendRow> rows;
		if ( !ReadBackend(rows) || rows.size()!=size_t(inventory->GetItemCount()) ) return false;
		for ( size_t n=0; n<rows.size(); ++n ) if ( !inventory->GetInventoryItemByItemID(rows[n].id) ) return false;
		const BackendRow *saved=FindRow(rows,id);
		return saved && saved->def==CombinedItemIdGetDefIndex(reward.faux) && saved->extra==CombinedItemIdGetPaint(reward.faux);
	}
	bool HasPendingStickerInitialization() const
	{
		for ( size_t n=0; n<m_Records.size(); ++n ) if ( m_Records[n].verified && !m_Records[n].initialized ) return true;
		return false;
	}
	bool NextStickerInitialization( CPlayerInventory *inventory, uint64 &rewardID, CUtlString &command )
	{
		rewardID=0; command="";
		if ( !Load() || !inventory ) return false;
		bool pending=false;
		for ( size_t n=0; n<m_Records.size(); ++n ) if ( !m_Records[n].initialized ) { pending=true; break; }
		if ( !pending ) return false;
		std::vector<BackendRow> rows;
		if ( !ReadBackend(rows) || rows.size()!=size_t(inventory->GetItemCount()) ) return false;
		for ( size_t n=0; n<rows.size(); ++n ) if ( !inventory->GetInventoryItemByItemID(rows[n].id) ) return false;
		for ( size_t n=0; n<m_Records.size(); ++n )
		{
			Record &record=m_Records[n];
			if ( record.initialized || !Receipt(record,rows) ) continue;
			CEconItem *target=inventory->GetSOCDataForItem(record.id);
			if ( !target ) continue;
			CSOEconItem item; target->SerializeToProtoBufItem(item);
			if ( item.account_id()!=m_Account || !Matches(record,item) ) continue;
			record.verified=true;
			const BackendRow *saved=FindRow(rows,record.id);
			for ( size_t s=0; s<record.stickers.size(); ++s )
			{
				const Sticker &sticker=record.stickers[s];
				const CEconItemView *view=inventory->GetInventoryItemByItemID(record.id);
				const uint32 kit=view->GetStickerAttributeBySlotIndexInt(sticker.slot,k_EStickerAttribute_ID,0);
				const BackendRow *tool=FindRow(rows,sticker.tool);
				if ( kit!=saved->kits[sticker.slot] || (kit && kit!=sticker.kit) ) return false;
				if ( tool )
				{
					CEconItem *source=inventory->GetSOCDataForItem(sticker.tool);
					CSOEconItem sourceItem; if ( source ) source->SerializeToProtoBufItem(sourceItem);
					if ( tool->def!=1209 || tool->extra!=sticker.kit || !source || sourceItem.account_id()!=m_Account
						|| sourceItem.def_index()!=1209 || Extra(sourceItem)!=sticker.kit ) return false;
				}
				if ( kit==sticker.kit && !tool ) continue;
				rewardID=record.id;
				if ( kit==sticker.kit ) command=CFmtStr("SG|del|%llu",sticker.tool);
				else if ( tool ) command=CFmtStr("SG|ut|sticker|%llu|%llu|%u",sticker.tool,record.id,sticker.slot);
				else command=CFmtStr("SG|ut|decode|0|%llu|%llu|%llu",sticker.tool,sticker.tool,
					CombinedItemIdMakeFromDefIndexAndPaint(1209,uint16(sticker.kit)));
				return true;
			}
			record.initialized=true;
			if ( !Save() )
			{
				record.initialized=false; m_Healthy=false;
				Warning("[offline inventory] sticker initialization completion save failed; reward withheld\n");
				return false;
			}
		}
		return false;
	}
	uint64 MaxID()
	{
		if ( !Load() ) return 0;
		uint64 highest=0;
		for ( size_t n=0; n<m_Records.size(); ++n )
		{
			highest=MAX(highest,m_Records[n].id);
			for ( size_t s=0; s<m_Records[n].stickers.size(); ++s ) highest=MAX(highest,m_Records[n].stickers[s].tool);
		}
		return highest;
	}
	void Reconcile( CPlayerInventory *inventory )
	{
		// Caller waits for the backend boot guard and an empty mailbox/SO queue.
		if ( !Load() || !inventory ) return;
		bool changed=false;
		for ( size_t n=m_Records.size(); n>0; --n ) if ( !inventory->GetInventoryItemByItemID(m_Records[n-1].id) )
		{
			m_Records.erase(m_Records.begin()+n-1); changed=true;
		}
		if ( changed && !Save() ) { m_Healthy=false; Warning("[offline inventory] attribute reconciliation save failed\n"); }
	}
	bool RemoveDeleted( uint64 id )
	{
		if ( !Load() ) return false;
		for ( size_t n=0; n<m_Records.size(); ++n ) if ( m_Records[n].id==id )
		{
			const Record before=m_Records[n];
			m_Records.erase(m_Records.begin()+n);
			if ( Save() ) return true;
			m_Records.insert(m_Records.begin()+n,before);
			Warning("[offline inventory] attribute removal save failed\n");
			return false;
		}
		return true;
	}
	void Remove( uint64 id )
	{
		if ( !RemoveDeleted(id) ) m_Healthy=false;
	}
	bool Apply( CSOEconItem &item, ReceiptSnapshot *snapshot=NULL )
	{
		if ( !Load() || item.account_id()!=m_Account ) return false;
		for ( size_t n=0; n<m_Records.size(); ++n )
		{
			Record &record=m_Records[n];
			if ( !Matches(record,item) ) continue;
			if ( !record.verified )
			{
				ReceiptSnapshot single;
				ReceiptSnapshot &receipt=snapshot ? *snapshot : single;
				if ( !receipt.loaded )
				{
					receipt.loaded=true;
					receipt.valid=ReadBackend(receipt.rows);
				}
				record.verified=receipt.valid && Receipt(record,receipt.rows);
			}
			if ( !record.verified ) return false;
			bool changed=false;
			if ( record.quality>=0 && item.quality()!=record.quality ) { item.set_quality(record.quality); changed=true; }
			for ( size_t a=0; a<record.attributes.size(); ++a )
			{
				const OfflineRewardAttribute &value=record.attributes[a]; CSOEconItemAttribute *target=NULL;
				for ( int i=0; i<item.attribute_size(); ++i ) if ( item.attribute(i).def_index()==value.index ) { target=item.mutable_attribute(i); break; }
				if ( value.index==80 && target ) continue;
				if ( target && !target->has_value() && target->value_bytes().size()==4 && !V_memcmp(target->value_bytes().data(),&value.bits,4) ) continue;
				if ( !target ) { target=item.add_attribute(); target->set_def_index(value.index); }
				target->clear_value(); target->set_value_bytes(&value.bits,4); changed=true;
			}
			return changed;
		}
		return false;
	}
};
