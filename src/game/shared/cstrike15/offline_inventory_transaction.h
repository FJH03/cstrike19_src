#ifndef CSGO2019_OFFLINE_INVENTORY_TRANSACTION_H
#define CSGO2019_OFFLINE_INVENTORY_TRANSACTION_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <vector>

// The legacy GC replies have no usable transaction identity. Keep one inventory
// mutation in flight and bind its reward to the inventory captured at submission.
// This state also serves the offline protocol regression harness.
class COfflineInventoryTransaction
{
public:
	enum { Craft = 1002, Unlock = 1007 };
	enum CraftReply { CraftIgnored, CraftAccepted, CraftInvalid };
	enum UnlockReply { Ignored, Accepted, Pending, NoMatch, LimitExceeded, Failed, Malformed };

	COfflineInventoryTransaction() : m_unRequest(0), m_unReward(0), m_bSent(false),
		m_bUnlockAccepted(false), m_bUncertain(false), m_flDeadline(0) {}

	bool Begin( uint32_t request, const std::vector<uint64_t> &inputs,
		const std::vector<uint64_t> &existing, double now )
	{
		if ( Active() || (request != Craft && request != Unlock) || inputs.empty() ) return false;
		m_unRequest = request;
		m_unReward = 0;
		m_bSent = m_bUnlockAccepted = m_bUncertain = false;
		m_flDeadline = now + 30;
		m_Inputs = inputs;
		m_Existing = existing;
		return true;
	}
	bool Active() const { return m_unRequest != 0; }
	bool Sent() const { return m_bSent; }
	uint32_t Request() const { return m_unRequest; }
	uint64_t Reward() const { return m_unReward; }
	bool UnlockAccepted() const { return m_bUnlockAccepted; }
	bool Uncertain() const { return m_bUncertain; }
	const std::vector<uint64_t> &Inputs() const { return m_Inputs; }
	void Submitted( double now ) { if ( Active() ) { m_bSent = true; m_flDeadline = now + 30; } }
	bool Expired( double now ) const { return Active() && !m_bUncertain && now >= m_flDeadline; }
	bool MarkUncertain()
	{
		if ( !Active() || !m_bSent || m_bUncertain ) return false;
		m_bUncertain = true;
		return true;
	}

	bool CanAcceptReward( uint64_t id ) const
	{
		return Active() && m_bSent && id && !Contains(m_Existing,id)
			&& !Contains(m_Inputs,id) && !Contains(m_RetiredRewards,id);
	}
	bool SetReward( uint32_t request, uint64_t id )
	{
		if ( request != m_unRequest || !CanAcceptReward(id) || (m_unReward && m_unReward != id) ) return false;
		m_unReward = id;
		return true;
	}

	CraftReply CraftResponse( const void *data, size_t size )
	{
		if ( m_unRequest != Craft || !m_bSent ) return CraftIgnored;
		if ( !data || size < 8 ) return CraftInvalid;
		const unsigned char *body = static_cast<const unsigned char *>(data);
		// Official build-730 client_panorama.dll 0x1066BD70 ignores the first
		// six bytes. In particular, their uint32 is NOT a proven error code.
		uint16_t count = 0;
		memcpy(&count,body+6,sizeof(count));
		if ( !count || count > 128 || size_t(count) > (size-8)/sizeof(uint64_t) ) return CraftInvalid;
		uint64_t newest = 0;
		for ( uint16_t i=0; i<count; ++i )
		{
			uint64_t id = 0;
			memcpy(&id,body+8+size_t(i)*sizeof(id),sizeof(id));
			if ( CanAcceptReward(id) && id > newest ) newest = id;
		}
		// A delayed duplicate of the preceding operation must not fail the
		// current one merely because all its IDs are already known.
		return newest && SetReward(Craft,newest) ? CraftAccepted : CraftIgnored;
	}
	UnlockReply UnlockResponse( const void *data, size_t size )
	{
		if ( m_unRequest != Unlock || !m_bSent || m_unReward ) return Ignored;
		if ( !data || size < 6 ) return Malformed;
		uint32_t result = 0;
		memcpy(&result,static_cast<const unsigned char *>(data)+2,sizeof(result));
		switch ( result )
		{
		case 0: m_bUnlockAccepted = true; return Accepted;
		case 5: return NoMatch;
		case 9: return LimitExceeded;
		case 10: return Pending;
		default: return Failed;
		}
	}
	uint64_t FindUnlockFallback( const std::vector<uint64_t> &candidates ) const
	{
		if ( m_unRequest != Unlock || !m_bUnlockAccepted || m_unReward ) return 0;
		uint64_t found = 0;
		for ( size_t i=0; i<candidates.size(); ++i )
		{
			if ( !CanAcceptReward(candidates[i]) ) continue;
			// A legacy success contains no item ID. Ambiguous new items are not
			// evidence of which reward belongs to this request; wait for 1090.
			if ( found && found != candidates[i] ) return 0;
			found = candidates[i];
		}
		return found;
	}
	bool Ready( bool rewardPresent, bool inputsConsumed ) const
	{
		return m_bSent && m_unReward && rewardPresent && inputsConsumed;
	}
	void Finish()
	{
		if ( m_unReward )
		{
			if ( m_RetiredRewards.size() >= 128 ) m_RetiredRewards.erase(m_RetiredRewards.begin());
			m_RetiredRewards.push_back(m_unReward);
		}
		m_unRequest = 0;
		m_unReward = 0;
		m_bSent = m_bUnlockAccepted = m_bUncertain = false;
		m_Inputs.clear();
		m_Existing.clear();
	}

private:
	static bool Contains( const std::vector<uint64_t> &items, uint64_t id )
	{
		for ( size_t i=0; i<items.size(); ++i ) if ( items[i] == id ) return true;
		return false;
	}
	uint32_t m_unRequest;
	uint64_t m_unReward;
	bool m_bSent, m_bUnlockAccepted, m_bUncertain;
	double m_flDeadline;
	std::vector<uint64_t> m_Inputs, m_Existing, m_RetiredRewards;
};

#endif
