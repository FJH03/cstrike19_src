#ifndef CSGO2019_OFFLINE_INVENTORY_NAME_STATE_H
#define CSGO2019_OFFLINE_INVENTORY_NAME_STATE_H

#include "inventory_name_codec.h"
#include <stdint.h>
#include <stdlib.h>
#include <cmath>
#include <string>
#include <vector>

inline bool OfflineInventoryNameValid( const char *name, size_t length )
{
	// Official build 730 uses 1..20 UTF-16 units, keeps interior spaces,
	// and rejects leading/trailing ASCII spaces. No trimming or truncation.
	if ( !length || !InventoryNameValidUTF8(name,length,63,20) || name[0]==' ' || name[length-1]==' ' ) return false;
	size_t units=0;
	for ( size_t i=0; i<length; ++i )
	{
		const unsigned char byte=static_cast<unsigned char>(name[i]);
		if ( (byte&0xc0)!=0x80 ) units+=byte>=0xf0 ? 2 : 1;
	}
	return units<=20;
}

inline bool OfflineNameUnsigned( const std::string &text, uint64_t maximum, uint64_t &value )
{
	value=0;
	if ( text.empty() ) return false;
	for ( size_t i=0; i<text.size(); ++i )
	{
		if ( text[i]<'0' || text[i]>'9' ) return false;
		const uint64_t digit=uint64_t(text[i]-'0');
		if ( digit>maximum || value>(maximum-digit)/10 ) return false;
		value=value*10+digit;
	}
	return true;
}

// Read the durable backend receipt without changing its file. Its loader reads
// at most 255 bytes per line; a longer line is never proof of a saved rename.
inline bool OfflineInventoryNameRow( const char *row, size_t length, uint64_t itemID,
	std::string &name, size_t &unnamedLength )
{
	name.clear(); unnamedLength=0;
	if ( !row || !length || length>255 || row[length-1]!='\n' ) return false;
	while ( length && (row[length-1]=='\n' || row[length-1]=='\r') ) --length;
	unnamedLength=length;
	std::vector<std::string> tokens;
	size_t at=0;
	while ( at<length )
	{
		while ( at<length && (row[at]==' ' || row[at]=='\t') ) ++at;
		const size_t first=at;
		while ( at<length && row[at]!=' ' && row[at]!='\t' ) ++at;
		if ( at>first ) tokens.push_back(std::string(row+first,at-first));
	}
	if ( tokens.size()<7 ) return false;
	uint64_t value=0;
	for ( size_t i=0; i<6; ++i )
	{
		if ( !OfflineNameUnsigned(tokens[i],i ? 0xffffffffull : ~uint64_t(0),value) ) return false;
		if ( !i && (!value || value!=itemID) ) return false;
		if ( (i==1 && (!value || value>65535)) || (i==3 && value>65535) ) return false;
	}
	char *end=NULL; const double wear=strtod(tokens[6].c_str(),&end);
	if ( end==tokens[6].c_str() || *end || !std::isfinite(wear) || wear<0 || wear>1 ) return false;
	bool foundName=false, foundStickers=false; unsigned int numericFields=0;
	for ( size_t i=7; i<tokens.size(); ++i )
	{
		const std::string &token=tokens[i];
		if ( token.compare(0,6,"nameh:")==0 )
		{
			if ( foundName ) return false;
			foundName=true; const std::string hex=token.substr(6); char decoded[161];
			if ( hex.empty() || hex=="-" || !InventoryNameDecodeHex(hex.c_str(),decoded,sizeof(decoded)) ) return false;
			name=decoded; unnamedLength-=token.size()+1;
		}
		else if ( token.compare(0,4,"stk:")==0 )
		{
			if ( foundStickers || token.size()==4 ) return false;
			foundStickers=true; unsigned int seen=0; size_t first=4;
			while ( first<token.size() )
			{
				const size_t comma=token.find(',',first), last=comma==std::string::npos ? token.size() : comma;
				const size_t equal=token.find('=',first), abrasion=token.find('@',first);
				uint64_t slot=0,kit=0;
				if ( equal==std::string::npos || equal>=last || !OfflineNameUnsigned(token.substr(first,equal-first),4,slot)
					|| (seen&(1u<<slot)) ) return false;
				seen|=1u<<slot;
				const size_t kitEnd=abrasion!=std::string::npos && abrasion<last ? abrasion : last;
				if ( !OfflineNameUnsigned(token.substr(equal+1,kitEnd-equal-1),65535,kit) || !kit ) return false;
				if ( kitEnd<last )
				{
					const std::string text=token.substr(kitEnd+1,last-kitEnd-1);
					const double amount=strtod(text.c_str(),&end);
					if ( end==text.c_str() || *end || !std::isfinite(amount) || amount<0 || amount>=1 ) return false;
				}
				if ( comma==std::string::npos ) break;
				first=comma+1; if ( first==token.size() ) return false;
			}
		}
		else
		{
			const size_t prefix=token.compare(0,4,"pos:")==0 ? 4 : token.compare(0,3,"ke:")==0 ? 3
				: token.compare(0,7,"sprays:")==0 ? 7 : 0;
			if ( prefix )
			{
				const unsigned int bit=prefix==4 ? 1 : prefix==3 ? 2 : 4;
				if ( (numericFields&bit) || !OfflineNameUnsigned(token.substr(prefix),0xffffffffull,value) ) return false;
				numericFields|=bit;
			}
			else if ( !OfflineNameUnsigned(token,0xffffffffull,value) || ++i==tokens.size()
				|| !OfflineNameUnsigned(tokens[i],0xffffffffull,value) ) return false;
		}
	}
	return true;
}

// A submitted rename is never retried: its tag may already be consumed even
// when the SO or durable-save receipt is late.
struct OfflineNameTransaction
{
	enum Stage { Idle, Clone, Apply, ClearName, RemoveBase };
	Stage stage;
	uint64_t tool, target, base;
	std::string before, after;
	std::vector<uint64_t> existing;
	double started;
	bool sent, uncertain;
	OfflineNameTransaction() { Clear(); }
	void Clear()
	{
		stage=Idle; tool=target=base=0; before.clear(); after.clear();
		existing.clear(); started=0; sent=uncertain=false;
	}
	bool Active() const { return stage!=Idle; }
	bool Expired( double now ) const { return Active() && !uncertain && now-started>=10; }
	bool Matches( const char *actualName, bool toolExists ) const
	{
		if ( !Active() || !sent || stage==Clone || stage==RemoveBase ) return false;
		return after==(actualName ? actualName : "") && (stage==ClearName || !toolExists);
	}
};

#endif
