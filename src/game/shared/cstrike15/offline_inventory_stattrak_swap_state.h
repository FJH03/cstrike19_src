#ifndef CSGO2019_OFFLINE_STATTRAK_SWAP_STATE_H
#define CSGO2019_OFFLINE_STATTRAK_SWAP_STATE_H

#include "offline_inventory_name_state.h"

struct OfflineStatTrakReceipt
{
	uint32_t definition, extra, quality, count;
	size_t withoutCount;
	OfflineStatTrakReceipt() : definition(0), extra(0), quality(0), count(0), withoutCount(0) {}
	bool Fits( uint32_t next ) const
	{
		size_t digits=1;
		for ( uint32_t value=next; value>=10; value/=10 ) ++digits;
		return withoutCount+4+digits+2<=254; // " ke:N" and CRLF
	}
};

// Reuse the checked backend row grammar used by name-tag receipts. A counter
// may be absent for a zero value, but every accepted row must reload in full.
inline bool OfflineReadStatTrakRow( const char *row, size_t length, uint64_t id, OfflineStatTrakReceipt &out )
{
	std::string name; size_t unnamed=0;
	if ( !OfflineInventoryNameRow(row,length,id,name,unnamed) ) return false;
	while ( length && (row[length-1]=='\r' || row[length-1]=='\n') ) --length;
	OfflineStatTrakReceipt parsed; parsed.withoutCount=length;
	size_t at=0, field=0; bool positionPresent=false;
	while ( at<length )
	{
		while ( at<length && (row[at]==' ' || row[at]=='\t') ) ++at;
		const size_t first=at;
		while ( at<length && row[at]!=' ' && row[at]!='\t' ) ++at;
		if ( at==first ) break;
		const std::string token(row+first,at-first); uint64_t value=0;
		if ( field==1 || field==3 || field==4 )
		{
			if ( !OfflineNameUnsigned(token,0xffffffffull,value) ) return false;
			if ( field==1 ) parsed.definition=uint32_t(value);
			else if ( field==3 ) parsed.extra=uint32_t(value);
			else parsed.quality=uint32_t(value);
		}
		else if ( field>=7 && token.compare(0,3,"ke:")==0 )
		{
			if ( !OfflineNameUnsigned(token.substr(3),0xffffffffull,value) ) return false;
			parsed.count=uint32_t(value); parsed.withoutCount-=token.size()+1;
		}
		else if ( field==6 && token.size()<8 ) parsed.withoutCount+=8-token.size(); // saver uses %.6f
		else if ( field>=7 && token.compare(0,4,"pos:")==0 )
		{
			positionPresent=true;
			if ( !OfflineNameUnsigned(token.substr(4),0xffffffffull,value) ) return false;
			if ( !value && token.size()<14 ) parsed.withoutCount+=14-token.size();
		}
		else if ( field>=7 && token.compare(0,4,"stk:")==0 )
		{
			for ( size_t abrasion=token.find('@'); abrasion!=std::string::npos; abrasion=token.find('@',abrasion+1) )
			{
				const size_t comma=token.find(',',abrasion), end=comma==std::string::npos ? token.size() : comma;
				if ( end-abrasion-1<6 ) parsed.withoutCount+=6-(end-abrasion-1); // saver uses %.4f
			}
		}
		++field;
	}
	if ( !positionPresent ) parsed.withoutCount+=15; // the saver publishes a position even for a legacy row
	if ( parsed.quality!=9 ) return false;
	out=parsed; return true;
}

struct OfflineStatTrakSwap
{
	uint64_t tool, first, second;
	uint32_t beforeFirst, beforeSecond, scoreType;
	std::string firstFingerprint, secondFingerprint;
	double started;
	bool active, sent, uncertain;
	OfflineStatTrakSwap() { Clear(); }
	void Clear()
	{
		tool=first=second=0; beforeFirst=beforeSecond=scoreType=0;
		firstFingerprint.clear(); secondFingerprint.clear();
		started=0; active=sent=uncertain=false;
	}
	bool Active() const { return active; }
	bool Expired( double now ) const { return active && !uncertain && now-started>=10; }
	bool Matches( uint32_t firstCount, uint32_t secondCount, bool toolExists ) const
	{
		return active && sent && !toolExists && firstCount==beforeSecond && secondCount==beforeFirst;
	}
};

#endif
