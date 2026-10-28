#ifndef CSGO2019_OFFLINE_REWARD_METADATA_H
#define CSGO2019_OFFLINE_REWARD_METADATA_H

// Included after the inventory translation unit's standard library headers.
// Integer IDs use raw uint32 payloads rather than numeric floating-point casts.
struct OfflineRewardAttribute
{
	uint32 index, bits;
	bool floating;
	OfflineRewardAttribute( uint32 i, uint32 b, bool f=false ) : index(i), bits(b), floating(f) {}
};

inline bool OfflineRewardPaintSeedValid( const OfflineRewardAttribute &attribute )
{
	if ( attribute.index!=7 || !attribute.floating ) return false;
	float seed;
	memcpy(&seed,&attribute.bits,sizeof(seed));
	return std::isfinite(seed) && seed>=0 && seed<=1000 && seed==float(uint32(seed));
}

// Initial stickers are real backend mutations, not immutable SO overlays.
// The initializer creates its own tools and confirms their saved consumption.
struct OfflineRewardSticker
{
	uint32 slot, kit;
	OfflineRewardSticker( uint32 s=0, uint32 k=0 ) : slot(s), kit(k) {}
};

struct OfflineInventoryReward
{
	uint64 faux;
	float wear;
	bool stattrak;
	int quality;
	std::vector<OfflineRewardAttribute> attributes;
	std::vector<OfflineRewardSticker> stickers;
	OfflineInventoryReward() : faux(0), wear(0), stattrak(false), quality(-1) {}
};

// Structural validation is shared with the durable metadata reader. The caller
// additionally validates every attribute and kit against the local schema.
inline bool OfflineRewardMetadataValid( const OfflineInventoryReward &reward )
{
	if ( !reward.faux || !std::isfinite(reward.wear) || reward.wear<0 || reward.wear>1
		|| reward.quality < -1 || reward.quality>13 || reward.attributes.size()>64 || reward.stickers.size()>5 ) return false;
	for ( size_t i=0; i<reward.attributes.size(); ++i )
	{
		const OfflineRewardAttribute &attribute=reward.attributes[i];
		if ( !attribute.index || attribute.index>65535 ) return false;
		if ( attribute.index==7 && !OfflineRewardPaintSeedValid(attribute) ) return false;
		for ( size_t j=0; j<i; ++j ) if ( reward.attributes[j].index==attribute.index ) return false;
		if ( attribute.floating )
		{
			float value;
			memcpy(&value,&attribute.bits,sizeof(value));
			if ( !std::isfinite(value) ) return false;
		}
	}
	for ( size_t i=0; i<reward.stickers.size(); ++i )
	{
		const OfflineRewardSticker &sticker=reward.stickers[i];
		if ( sticker.slot>=5 || !sticker.kit || sticker.kit>65535 ) return false;
		for ( size_t j=0; j<i; ++j ) if ( reward.stickers[j].slot==sticker.slot ) return false;
	}
	return true;
}

#endif
