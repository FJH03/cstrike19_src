#ifndef CSGO2019_OFFLINE_STICKER_STATE_H
#define CSGO2019_OFFLINE_STICKER_STATE_H
#include <stdint.h>
#include <cmath>
#include <algorithm>
#include <vector>

// The external backend persists four decimal places and removes at >= .99.
// Keep a visible final scrape state, so the original UI asks before removal.
inline float OfflineStickerWearLimit( float authored )
{
	return authored < 0.9899f ? authored : 0.9899f;
}
inline bool OfflineStickerWearValid( float wear )
{
	return std::isfinite(wear) && wear >= 0 && wear <= 1;
}
inline float OfflineStickerNextWear( float current, float minimum, float maximum )
{
	const float limit=OfflineStickerWearLimit(maximum);
	const float effective=current > minimum ? current : minimum;
	if ( effective >= limit ) return 1.0f;
	// Local GC reference uses 1/9. The official client sends current wear;
	// it does not contain the official GC's increment/random distribution.
	const float next=effective + 1.0f/9.0f;
	return next < limit ? next : limit;
}

struct OfflineStickerTransaction
{

	enum Stage { Idle, Clone, Apply, Scrape };
	Stage stage;
	uint64_t tool, target, base;
	uint32_t kit;
	int slot;
	float before, after;
	double started;
	bool sent, uncertain;
	std::vector<uint64_t> existing;
	OfflineStickerTransaction() { Clear(); }
	void Clear()
	{
		stage=Idle; tool=target=base=0; kit=0; slot=-1;
		before=after=0; started=0; sent=uncertain=false; existing.clear();
	}
	bool Active() const { return stage!=Idle; }
	bool Expired( double now ) const { return Active() && !uncertain && now-started>=10; }
	bool Matches( uint32_t actualKit, float actualWear, bool toolExists ) const
	{
		if ( !sent || !Active() || stage==Clone ) return false;
		if ( stage==Apply ) return !toolExists && actualKit==kit && actualWear==0;
		return after>=0.99f ? actualKit==0 : actualKit==kit
			&& OfflineStickerWearValid(actualWear) && std::fabs(actualWear-after)<=0.00006f;
	}
};
#endif
