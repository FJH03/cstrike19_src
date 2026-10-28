#ifndef CSGO2019_OFFLINE_STATTRAK_COUNTS_H
#define CSGO2019_OFFLINE_STATTRAK_COUNTS_H

#include <stdint.h>
#include <vector>
#include <algorithm>

struct OfflineStatTrakCount
{
	uint64_t id, generation;
	uint32_t definition, extra, type, base, value;
	OfflineStatTrakCount() : id(0),generation(0),definition(0),extra(0),type(0),base(0),value(0) {}
	bool SameItem( const OfflineStatTrakCount &other ) const
	{
		return id==other.id && definition==other.definition && extra==other.extra && type==other.type;
	}
};

struct OfflineStatTrakCountSession
{
	uint64_t id;
	uint32_t sequence;
};

struct OfflineStatTrakCountSwap
{
	uint64_t tool, first, second;
	uint32_t type, beforeFirst, beforeSecond;
	OfflineStatTrakCountSwap() { Clear(); }
	void Clear() { tool=first=second=0; type=beforeFirst=beforeSecond=0; }
	bool Active() const { return tool!=0; }
	bool Matches( uint64_t t, uint64_t a, uint64_t b, uint32_t kind ) const
	{
		return Active() && tool==t && first==a && second==b && type==kind;
	}
};

// All mutations are made on a fresh state under the account file lock. A state
// is published to the live SO only after the atomic durable save succeeds.
struct OfflineStatTrakCountsState
{
	uint32_t account;
	uint64_t revision;
	std::vector<OfflineStatTrakCount> items;
	std::vector<OfflineStatTrakCountSession> sessions;
	OfflineStatTrakCountSwap swap;
	OfflineStatTrakCountsState() : account(0),revision(0) {}
	static bool RealID( uint64_t id ) { return id && id<0xf000000000000000ull; }
	static uint32_t Add( uint32_t value, uint32_t amount )
	{
		return amount>0xffffffffu-value ? 0xffffffffu : value+amount;
	}
	OfflineStatTrakCount *Find( uint64_t id )
	{
		for ( size_t i=0; i<items.size(); ++i ) if ( items[i].id==id ) return &items[i];
		return NULL;
	}
	const OfflineStatTrakCount *Find( uint64_t id ) const
	{
		for ( size_t i=0; i<items.size(); ++i ) if ( items[i].id==id ) return &items[i];
		return NULL;
	}
	bool Valid() const
	{
		if ( !account || items.size()>4096 || sessions.size()>8192 ) return false;
		std::vector<uint64_t> ids;
		for ( size_t i=0; i<items.size(); ++i )
		{
			const OfflineStatTrakCount &item=items[i];
			if ( !RealID(item.id) || !item.definition || item.definition>65535 || item.extra>65535
				|| item.type>1 || (item.type==1)!=(item.definition==1314) || item.value<item.base
				|| item.generation>revision ) return false;
			ids.push_back(item.id);
		}
		std::sort(ids.begin(),ids.end());
		for ( size_t i=1; i<ids.size(); ++i ) if ( ids[i]==ids[i-1] ) return false;
		ids.clear();
		for ( size_t i=0; i<sessions.size(); ++i )
		{
			if ( !sessions[i].id || !sessions[i].sequence ) return false;
			ids.push_back(sessions[i].id);
		}
		std::sort(ids.begin(),ids.end());
		for ( size_t i=1; i<ids.size(); ++i ) if ( ids[i]==ids[i-1] ) return false;
		if ( swap.Active() )
		{
			const OfflineStatTrakCount *a=Find(swap.first), *b=Find(swap.second);
			if ( !RealID(swap.tool) || swap.tool==swap.first || swap.tool==swap.second || swap.first==swap.second
				|| !a || !b || a->type!=swap.type || b->type!=swap.type
				|| a->base!=swap.beforeFirst || b->base!=swap.beforeSecond ) return false;
		}
		else if ( swap.first || swap.second || swap.type || swap.beforeFirst || swap.beforeSecond ) return false;
		return true;
	}
	bool Ensure( const OfflineStatTrakCount &identity )
	{
		if ( OfflineStatTrakCount *item=Find(identity.id) ) return item->SameItem(identity);
		if ( items.size()>=4096 ) return false;
		items.push_back(identity); return true;
	}
	// 0 = invalid; 1 = newly committed earning; 2 = already committed sequence.
	int Increment( const OfflineStatTrakCount &identity, uint64_t session, uint32_t sequence,
		uint32_t amount, uint32_t &value )
	{
		if ( !session || !sequence || !amount || !Valid() || revision==~uint64_t(0) ) return 0;
		if ( !Ensure(identity) ) return 0;
		OfflineStatTrakCount *item=Find(identity.id);
		if ( !item ) return 0;
		for ( size_t i=0; i<sessions.size(); ++i ) if ( sessions[i].id==session )
		{
			if ( sequence<=sessions[i].sequence ) { value=item->value; return 2; }
			sessions[i].sequence=sequence;
			item->value=Add(item->value,amount); item->generation=++revision; value=item->value;
			return Valid() ? 1 : 0;
		}
		if ( sessions.size()>=8192 ) return 0;
		OfflineStatTrakCountSession seen={session,sequence}; sessions.push_back(seen);
		item->value=Add(item->value,amount); item->generation=++revision; value=item->value;
		return Valid() ? 1 : 0;
	}
	bool Prepare( uint64_t tool, const OfflineStatTrakCount &first, const OfflineStatTrakCount &second )
	{
		if ( !Valid() || swap.Active() || !RealID(tool) || tool==first.id || tool==second.id || first.id==second.id
			|| first.type!=second.type || first.value==second.value || revision==~uint64_t(0)
			|| !Ensure(first) || !Ensure(second) ) return false;
		const OfflineStatTrakCount *a=Find(first.id), *b=Find(second.id);
		if ( !a || !b || a->base!=first.base || b->base!=second.base || a->value!=first.value || b->value!=second.value ) return false;
		swap.tool=tool; swap.first=first.id; swap.second=second.id; swap.type=first.type;
		swap.beforeFirst=a->base; swap.beforeSecond=b->base; ++revision;
		return Valid();
	}
	bool Commit( uint32_t firstRaw, uint32_t secondRaw )
	{
		if ( !Valid() || !swap.Active() || firstRaw!=swap.beforeSecond || secondRaw!=swap.beforeFirst
			|| revision==~uint64_t(0) ) return false;
		OfflineStatTrakCount *a=Find(swap.first), *b=Find(swap.second);
		std::swap(a->value,b->value); a->base=firstRaw; b->base=secondRaw;
		a->generation=b->generation=++revision; swap.Clear();
		return Valid();
	}
};

#endif
