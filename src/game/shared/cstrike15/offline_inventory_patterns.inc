// The external offline backend does not persist paint seeds. Apply explicit
// per-item seeds to every incoming SO, including later equip/position updates.
struct OfflineInventoryPattern
{
	uint64 itemID;
	uint32 account;
	int definition, paint, seed;
};

static bool s_bOfflineInventoryPatternsLoaded=false;
static CUtlVector<OfflineInventoryPattern> s_OfflineInventoryPatterns;

static bool OfflineInventoryPatternNumber( const char *text, uint64 maximum, uint64 &value )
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

static bool OfflineInventoryPatternValue( KeyValues *key, uint64 maximum, uint64 &value )
{
	if ( key->GetFirstSubKey() ) return false;
	if ( key->GetDataType()==KeyValues::TYPE_UINT64 ) value=key->GetUint64();
	else if ( key->GetDataType()==KeyValues::TYPE_INT )
	{
		const int number=key->GetInt();
		if ( number<0 ) return false;
		value=uint64(number);
	}
	else if ( key->GetDataType()==KeyValues::TYPE_STRING ) return OfflineInventoryPatternNumber(key->GetString(NULL),maximum,value);
	else return false;
	return value<=maximum;
}

// KeyValues can report success after a truncated section. Check the envelope
// before parsing so deletion never rewrites a partially loaded configuration.
static bool OfflineInventoryPatternTextValid( const char *text, int size )
{
	int depth=0; bool quoted=false, opened=false, closed=false;
	for ( int i=0; i<size; ++i )
	{
		const char c=text[i];
		if ( !c ) return false;
		if ( c=='"' ) { if ( closed ) return false; quoted=!quoted; continue; }
		if ( quoted ) continue;
		if ( c=='/' && i+1<size && text[i+1]=='/' )
		{
			while ( i+1<size && text[i+1]!='\n' ) ++i;
			continue;
		}
		if ( c==' ' || c=='\t' || c=='\r' || c=='\n' ) continue;
		if ( closed || c=='#' || c=='[' || c==']' ) return false;
		if ( c=='{' ) { ++depth; opened=true; }
		else if ( c=='}' ) { if ( !depth ) return false; closed=!--depth; }
	}
	return opened && closed && !depth && !quoted;
}

static bool OfflineRemoveInventoryPattern( uint64 id, uint32 account )
{
	if ( !g_pFullFileSystem || !id || id==~uint64(0) || CombinedItemIdIsDefIndexAndPaint(id) || !account ) return false;
	const char *path="cfg/offline_inventory_patterns.txt";
	if ( g_pFullFileSystem->FileExists(path,"MOD") )
	{
		char fullPath[MAX_PATH]={};
		if ( !g_pFullFileSystem->RelativePathToFullPath(path,"MOD",fullPath,sizeof(fullPath))
			|| !fullPath[0] || V_strlen(fullPath)+5>=sizeof(fullPath) ) return false;
		const unsigned int size=g_pFullFileSystem->Size(fullPath);
		CUtlBuffer source(0,0,CUtlBuffer::TEXT_BUFFER);
		if ( size>128*1024 || !g_pFullFileSystem->ReadFile(fullPath,NULL,source)
			|| source.TellPut()!=int(size) || !OfflineInventoryPatternTextValid((const char *)source.Base(),source.TellPut()) ) return false;
		KeyValues config("offline_inventory_patterns");
		if ( !config.LoadFromBuffer(fullPath,(const char *)source.Base())
			|| V_strcmp(config.GetName(),"offline_inventory_patterns") || config.GetNextKey() ) return false;
		CUtlVector<KeyValues *> remove;
		int count=0;
		FOR_EACH_SUBKEY((&config),key)
		{
			uint64 itemID=0,values[4]={}; uint32 fields=0;
			if ( ++count>4096 || key->GetDataType()!=KeyValues::TYPE_NONE
				|| !OfflineInventoryPatternNumber(key->GetName(),~uint64(0),itemID)
				|| !itemID || itemID==~uint64(0) || CombinedItemIdIsDefIndexAndPaint(itemID) ) return false;
			FOR_EACH_SUBKEY(key,field)
			{
				const char *name=field->GetName();
				const int index=!V_strcmp(name,"account") ? 0 : !V_strcmp(name,"definition") ? 1
					: !V_strcmp(name,"paint") ? 2 : !V_strcmp(name,"seed") ? 3 : -1;
				if ( index<0 || (fields&(1u<<index)) || !OfflineInventoryPatternValue(field,
					index==0 ? 0xffffffffull : index==3 ? 1000 : 65535,values[index]) ) return false;
				fields|=1u<<index;
			}
			if ( fields!=15 || !values[0] || !values[1] || !values[2] ) return false;
			if ( itemID==id && values[0]==account ) remove.AddToTail(key);
		}
		if ( remove.Count() )
		{
			FOR_EACH_VEC(remove,i) { config.RemoveSubKey(remove[i]); remove[i]->deleteThis(); }
			CUtlBuffer output(0,0,CUtlBuffer::TEXT_BUFFER); config.RecursiveSaveToFile(output,0);
			char temporary[MAX_PATH]; V_snprintf(temporary,sizeof(temporary),"%s.new",fullPath);
			HANDLE file=CreateFileA(temporary,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
			if ( file==INVALID_HANDLE_VALUE ) return false;
			DWORD written=0;
			const bool saved=WriteFile(file,output.Base(),output.TellPut(),&written,NULL)
				&& written==DWORD(output.TellPut()) && FlushFileBuffers(file);
			const bool closed=CloseHandle(file)!=0;
			if ( !saved || !closed || !MoveFileExA(temporary,fullPath,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH) ) return false;
		}
	}
	s_OfflineInventoryPatterns.RemoveAll();
	s_bOfflineInventoryPatternsLoaded=false;
	return true;
}

static void OfflineApplyInventoryPattern( CSOEconItem &item )
{
	if ( !g_pFullFileSystem ) return;
	if ( !s_bOfflineInventoryPatternsLoaded )
	{
		s_bOfflineInventoryPatternsLoaded=true;
		const char *path="cfg/offline_inventory_patterns.txt";
		KeyValues *config=new KeyValues("offline_inventory_patterns");
		if ( g_pFullFileSystem->FileExists(path,"MOD")
			&& g_pFullFileSystem->Size(path,"MOD")<=128*1024
			&& config->LoadFromFile(g_pFullFileSystem,path,"MOD") )
		{
			FOR_EACH_TRUE_SUBKEY(config,key)
			{
				const uint64 account=key->GetUint64("account");
				OfflineInventoryPattern pattern={Q_atoui64(key->GetName()),uint32(account),
					key->GetInt("definition",-1),key->GetInt("paint",-1),key->GetInt("seed",-1)};
				if ( !pattern.itemID || CombinedItemIdIsDefIndexAndPaint(pattern.itemID)
					|| !account || account>0xffffffffull || pattern.definition<=0 || pattern.definition>65535
					|| pattern.paint<=0 || pattern.paint>65535 || pattern.seed<0 || pattern.seed>1000 ) continue;
				s_OfflineInventoryPatterns.AddToTail(pattern);
				if ( s_OfflineInventoryPatterns.Count()>=4096 ) break;
			}
		}
		config->deleteThis();
	}
	FOR_EACH_VEC(s_OfflineInventoryPatterns,i)
	{
		const OfflineInventoryPattern &pattern=s_OfflineInventoryPatterns[i];
		if ( item.id()!=pattern.itemID || item.account_id()!=pattern.account
			|| item.def_index()!=pattern.definition ) continue;
		bool matchingPaint=false;
		for ( int j=0; j<item.attribute_size(); ++j )
		{
			const CSOEconItemAttribute &attribute=item.attribute(j);
			if ( attribute.def_index()!=6 || attribute.has_value() || attribute.value_bytes().size()!=sizeof(float) ) continue;
			float paint;
			V_memcpy(&paint,attribute.value_bytes().data(),sizeof(paint));
			matchingPaint=paint==float(pattern.paint);
			break;
		}
		if ( !matchingPaint ) continue;
		// Legacy attributes 6/7 store float bits in their four-byte payloads.
		const float seed=float(pattern.seed);
		bool found=false;
		for ( int j=0; j<item.attribute_size(); ++j )
		{
			if ( item.attribute(j).def_index()!=7 ) continue;
			CSOEconItemAttribute *attribute=item.mutable_attribute(j);
			attribute->clear_value();
			attribute->set_value_bytes(&seed,sizeof(seed));
			found=true;
		}
		if ( !found )
		{
			CSOEconItemAttribute *attribute=item.add_attribute();
			attribute->set_def_index(7);
			attribute->set_value_bytes(&seed,sizeof(seed));
		}
		return;
	}
}
