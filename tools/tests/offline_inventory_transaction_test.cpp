// Offline protocol/state regression tests; no game, GC, or inventory files required.
#include <stdio.h>
#include <vector>
#include "../../src/game/shared/cstrike15/offline_inventory_transaction.h"

static int checks=0, failures=0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static std::vector<uint64_t> ids(uint64_t a, uint64_t b=0, uint64_t c=0) {
    std::vector<uint64_t> result; result.push_back(a); if(b) result.push_back(b); if(c) result.push_back(c); return result;
}
static const unsigned char craft600[] = {
    0xA5,0x5A,0xEF,0xBE,0xAD,0xDE, 1,0,
    0x58,0x02,0,0,0,0,0,0
};
static const unsigned char craftNewest800[] = {
    0x11,0x22,0x33,0x44,0x55,0x66, 3,0,
    0x58,0x02,0,0,0,0,0,0,
    0x84,0x03,0,0,0,0,0,0,
    0x20,0x03,0,0,0,0,0,0
};
static const unsigned char craftInvalidIDs[] = {
    0,0,0,0,0,0, 3,0,
    0,0,0,0,0,0,0,0,
    10,0,0,0,0,0,0,0,
    0x84,0x03,0,0,0,0,0,0
};
static const unsigned char craftZero[] = {0,0,0,0,0,0,0,0};
static const unsigned char craftTooMany[] = {0,0,0,0,0,0,129,0};
static const unsigned char craftShort[] = {0,0,0,0,0,0,2,0,0x58,0x02,0,0,0,0,0,0};
static const unsigned char unlockOK[] = {0xAA,0xBB,0,0,0,0};
static const unsigned char unlockNoMatch[] = {0xAA,0xBB,5,0,0,0};
static const unsigned char unlockLimit[] = {0xAA,0xBB,9,0,0,0};
static const unsigned char unlockPending[] = {0xAA,0xBB,10,0,0,0};
static const unsigned char unlockOther[] = {0xAA,0xBB,0xFF,0x01,0,0};

static void lifecycle() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(!t.Active()); CHECK(!t.Sent()); CHECK(t.Request()==0); CHECK(t.Reward()==0);
    CHECK(!t.Expired(1e9)); CHECK(!t.Ready(true,true));
    CHECK(!t.Begin(0,ids(10),ids(900),10));
    CHECK(!t.Begin(T::Craft,std::vector<uint64_t>(),ids(900),10));
    CHECK(t.Begin(T::Craft,ids(10,11),ids(900),10));
    CHECK(t.Active()); CHECK(t.Request()==T::Craft); CHECK(t.Inputs().size()==2);
    CHECK(!t.Begin(T::Unlock,ids(20),ids(900),11));
    CHECK(t.Request()==T::Craft); CHECK(!t.SetReward(T::Craft,600));
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftIgnored);
    CHECK(!t.Expired(39.999)); CHECK(t.Expired(40));
    t.Submitted(20); CHECK(t.Sent()); CHECK(!t.Expired(49.999)); CHECK(t.Expired(50));
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted); CHECK(t.Reward()==600);
    CHECK(!t.Ready(false,false)); CHECK(!t.Ready(false,true)); CHECK(!t.Ready(true,false)); CHECK(t.Ready(true,true));
    t.Finish(); CHECK(!t.Active()); CHECK(!t.Sent()); CHECK(!t.UnlockAccepted());
    CHECK(t.Request()==0); CHECK(t.Reward()==0); CHECK(t.Inputs().empty()); CHECK(!t.Expired(1e9));
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftIgnored); CHECK(!t.SetReward(T::Craft,600));
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored);
    CHECK(t.Begin(T::Unlock,ids(20),ids(900),60)); t.Submitted(60);
    CHECK(!t.SetReward(T::Unlock,600)); // retired result from an earlier transaction
    CHECK(t.Reward()==0); CHECK(t.SetReward(T::Unlock,601)); CHECK(t.Ready(true,true)); t.Finish();
}
static void craftProtocol() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(t.Begin(T::Craft,ids(10,11),ids(900),0)); t.Submitted(0);
    CHECK(t.CraftResponse(NULL,16)==T::CraftInvalid);
    CHECK(t.CraftResponse(craft600,7)==T::CraftInvalid); CHECK(t.CraftResponse(craft600,15)==T::CraftInvalid);
    CHECK(t.CraftResponse(craftZero,sizeof craftZero)==T::CraftInvalid);
    CHECK(t.CraftResponse(craftTooMany,sizeof craftTooMany)==T::CraftInvalid);
    CHECK(t.CraftResponse(craftShort,sizeof craftShort)==T::CraftInvalid);
    CHECK(t.CraftResponse(craftInvalidIDs,sizeof craftInvalidIDs)==T::CraftIgnored); CHECK(t.Reward()==0);
    // Three fixed IDs: 600, old inventory ID 900, and 800; choose newest eligible 800.
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftAccepted); CHECK(t.Reward()==800);
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftAccepted); CHECK(t.Reward()==800);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftIgnored); CHECK(t.Reward()==800);
    CHECK(!t.SetReward(T::Unlock,800)); CHECK(!t.SetReward(T::Craft,0));
    CHECK(!t.SetReward(T::Craft,900)); CHECK(!t.SetReward(T::Craft,10)); t.Finish();
    CHECK(t.Begin(T::Craft,ids(10),ids(900),40)); t.Submitted(40);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted); CHECK(t.Reward()==600); // opaque nonzero prefix allowed
    t.Finish(); CHECK(t.Begin(T::Unlock,ids(20),ids(900),80)); t.Submitted(80);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftIgnored); CHECK(t.Reward()==0); t.Finish();
}
static void unlockProtocol() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored);
    CHECK(t.Begin(T::Unlock,ids(20,21),ids(900),0));
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored); t.Submitted(0);
    CHECK(t.UnlockResponse(NULL,0)==T::Malformed); CHECK(t.UnlockResponse(unlockOK,5)==T::Malformed);
    CHECK(t.UnlockResponse(unlockNoMatch,sizeof unlockNoMatch)==T::NoMatch); CHECK(!t.UnlockAccepted());
    CHECK(t.UnlockResponse(unlockLimit,sizeof unlockLimit)==T::LimitExceeded); CHECK(!t.UnlockAccepted());
    CHECK(t.UnlockResponse(unlockOther,sizeof unlockOther)==T::Failed); CHECK(!t.UnlockAccepted());
    CHECK(t.UnlockResponse(unlockPending,sizeof unlockPending)==T::Pending); CHECK(!t.UnlockAccepted());
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted); CHECK(t.UnlockAccepted());
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted); CHECK(t.Reward()==0);
    CHECK(!t.SetReward(T::Craft,600)); CHECK(!t.SetReward(T::Unlock,900)); CHECK(!t.SetReward(T::Unlock,20));
    CHECK(t.SetReward(T::Unlock,600)); CHECK(t.SetReward(T::Unlock,600)); CHECK(!t.SetReward(T::Unlock,601));
    CHECK(t.UnlockResponse(unlockNoMatch,sizeof unlockNoMatch)==T::Ignored);
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored); CHECK(t.Reward()==600);
    t.Finish(); CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored);
    CHECK(!t.SetReward(T::Unlock,600));
    CHECK(t.Begin(T::Craft,ids(10),ids(900),40)); t.Submitted(40);
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored); t.Finish();
}
static void fallback() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(t.FindUnlockFallback(ids(600))==0);
    CHECK(t.Begin(T::Unlock,ids(20,21),ids(900,901),0));
    CHECK(t.FindUnlockFallback(ids(600))==0); t.Submitted(0);
    CHECK(t.FindUnlockFallback(ids(600))==0); // no legacy success yet
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted);
    CHECK(t.FindUnlockFallback(std::vector<uint64_t>())==0);
    CHECK(t.FindUnlockFallback(ids(900,901,20))==0);
    CHECK(t.FindUnlockFallback(ids(900,600,20))==600);
    CHECK(t.FindUnlockFallback(ids(600,600))==600); // repeated listing is not ambiguity
    CHECK(t.FindUnlockFallback(ids(600,601))==0);
    CHECK(t.FindUnlockFallback(ids(900,600,601))==0);
    CHECK(t.Reward()==0); // lookup alone never completes a transaction
    CHECK(t.SetReward(T::Unlock,600)); CHECK(t.FindUnlockFallback(ids(601))==0);
    t.Finish(); CHECK(t.Begin(T::Unlock,ids(30),ids(900),40)); t.Submitted(40);
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted);
    CHECK(t.FindUnlockFallback(ids(600))==0); // finished reward cannot be recycled by late packet
    CHECK(t.FindUnlockFallback(ids(600,602))==602); t.Finish();
}
static void sequencing() {
    typedef COfflineInventoryTransaction T;
    // Inventory SO is already present when response arrives.
    T before; CHECK(before.Begin(T::Craft,ids(10),ids(900),0)); before.Submitted(0);
    CHECK(!before.Ready(true,true)); CHECK(before.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted); CHECK(before.Ready(true,true));
    before.Finish(); CHECK(!before.Ready(true,true));
    // Response precedes SO: reward ID alone is insufficient, as is reward without consumed inputs.
    T after; CHECK(after.Begin(T::Craft,ids(10),ids(900),0)); after.Submitted(0);
    CHECK(after.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted); CHECK(!after.Ready(false,false));
    CHECK(!after.Ready(true,false)); CHECK(!after.Ready(false,true)); CHECK(after.Ready(true,true));
    CHECK(!after.Expired(29.999)); CHECK(after.Expired(30)); after.Finish();
    // 1090 can precede or follow 1008. A repeated notification keeps the same binding.
    T notifyFirst; CHECK(notifyFirst.Begin(T::Unlock,ids(20),ids(900),0)); notifyFirst.Submitted(0);
    CHECK(notifyFirst.SetReward(T::Unlock,700)); CHECK(notifyFirst.UnlockResponse(unlockOK,sizeof unlockOK)==T::Ignored);
    CHECK(!notifyFirst.Ready(false,true)); CHECK(notifyFirst.SetReward(T::Unlock,700)); CHECK(notifyFirst.Ready(true,true));
    notifyFirst.Finish(); CHECK(!notifyFirst.SetReward(T::Unlock,700));
    T replyFirst; CHECK(replyFirst.Begin(T::Unlock,ids(20),ids(900),0)); replyFirst.Submitted(0);
    CHECK(replyFirst.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted); CHECK(!replyFirst.Ready(true,true));
    CHECK(replyFirst.SetReward(T::Unlock,700)); CHECK(replyFirst.Ready(true,true)); replyFirst.Finish();
    // Failed local submission is finished by the adapter without ever marking sent.
    T failedSend; CHECK(failedSend.Begin(T::Unlock,ids(20),ids(900),0));
    CHECK(!failedSend.Sent()); CHECK(!failedSend.SetReward(T::Unlock,700)); failedSend.Finish();
    CHECK(!failedSend.Active()); CHECK(failedSend.Begin(T::Unlock,ids(20),ids(900),1)); failedSend.Finish();
}
static void lateDuplicate() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(t.Begin(T::Craft,ids(10),ids(900),0)); t.Submitted(0);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted);
    CHECK(t.Ready(true,true)); t.Finish();
    // A is finished, B is active. A's delayed response has an already retired ID.
    CHECK(t.Begin(T::Craft,ids(11),ids(900),5)); t.Submitted(5);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftIgnored);
    CHECK(t.Active()); CHECK(t.Sent()); CHECK(t.Request()==T::Craft); CHECK(t.Reward()==0);
    CHECK(!t.Uncertain()); CHECK(!t.Ready(true,true));
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftAccepted);
    CHECK(t.Reward()==800); CHECK(t.Ready(true,true)); t.Finish();
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftIgnored);
    CHECK(!t.Active());
}
static void uncertainTimeout() {
    typedef COfflineInventoryTransaction T; T t;
    CHECK(!t.Uncertain()); CHECK(!t.MarkUncertain());
    CHECK(t.Begin(T::Craft,ids(10),ids(900),0)); CHECK(!t.MarkUncertain());
    CHECK(!t.Uncertain()); t.Submitted(5);
    CHECK(!t.Expired(34.999)); CHECK(t.Expired(35)); CHECK(t.MarkUncertain());
    CHECK(t.Uncertain()); CHECK(t.Active()); CHECK(t.Sent()); CHECK(t.Request()==T::Craft);
    CHECK(!t.MarkUncertain()); CHECK(!t.Expired(35)); CHECK(!t.Expired(1e9));
    CHECK(!t.Begin(T::Unlock,ids(20),ids(900),100)); CHECK(t.Inputs()[0]==10);
    CHECK(t.CraftResponse(craft600,sizeof craft600)==T::CraftAccepted);
    CHECK(t.Uncertain()); CHECK(t.Active()); CHECK(t.Reward()==600);
    CHECK(!t.Ready(false,true)); CHECK(!t.Ready(true,false)); CHECK(t.Ready(true,true));
    t.Finish(); CHECK(!t.Uncertain()); CHECK(!t.Active());
    CHECK(t.Begin(T::Unlock,ids(20),ids(900),100)); t.Submitted(100);
    CHECK(!t.Uncertain()); CHECK(t.Expired(130)); CHECK(t.MarkUncertain());
    CHECK(!t.Expired(1000)); CHECK(!t.Begin(T::Craft,ids(10),ids(900),1000));
    CHECK(t.UnlockResponse(unlockOK,sizeof unlockOK)==T::Accepted);
    CHECK(t.FindUnlockFallback(ids(900,700))==700); CHECK(t.SetReward(T::Unlock,700));
    CHECK(!t.Ready(true,false)); CHECK(t.Ready(true,true)); t.Finish();
    CHECK(!t.Uncertain()); CHECK(t.Begin(T::Craft,ids(11),ids(900),200)); t.Submitted(200);
    // Response arrived before deadline but reward SO is delayed beyond it.
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftAccepted);
    CHECK(t.Reward()==800); CHECK(!t.Ready(false,true));
    CHECK(t.Expired(230)); CHECK(t.MarkUncertain()); CHECK(!t.Expired(231));
    CHECK(!t.Begin(T::Craft,ids(12),ids(900),231));
    CHECK(t.Ready(true,true)); t.Finish(); CHECK(!t.Active()); CHECK(!t.Uncertain());
    CHECK(t.Begin(T::Craft,ids(12),ids(900),300));
    // Unsent expiry can be cleared safely; a submission was never acknowledged.
    CHECK(t.Expired(330)); CHECK(!t.MarkUncertain()); CHECK(!t.Sent());
    t.Finish(); CHECK(t.Begin(T::Unlock,ids(30),ids(900),331)); t.Finish();
}
static void bridgeRewardIdentity() {
    typedef COfflineInventoryTransaction T;
    const uint64_t unlockReward = (uint64_t(1) << 40) + 1;
    const uint64_t craftReward = unlockReward + 1;
    T t;
    CHECK(t.Begin(T::Unlock,ids(20,21),ids(900),0));
    CHECK(!t.SetReward(T::Unlock,unlockReward)); // Reservation alone cannot acknowledge publication.
    CHECK(!t.Ready(true,true));
    t.Submitted(2);
    CHECK(t.SetReward(T::Unlock,unlockReward));
    CHECK(t.Reward()==unlockReward); CHECK(!t.UnlockAccepted());
    // The command backend sends SOs without either legacy success or 1090.
    CHECK(!t.Ready(false,false)); CHECK(!t.Ready(true,false)); CHECK(!t.Ready(false,true));
    CHECK(t.Ready(true,true));
    CHECK(!t.SetReward(T::Unlock,700)); // An unrelated grant/notification cannot replace the reserved ID.
    CHECK(t.UnlockResponse(unlockNoMatch,sizeof unlockNoMatch)==T::Ignored);
    CHECK(t.FindUnlockFallback(ids(700))==0); CHECK(t.Reward()==unlockReward);
    t.Finish();
    CHECK(!t.Active()); CHECK(!t.Ready(true,true));
    CHECK(t.Begin(T::Craft,ids(10,11),ids(900,unlockReward),40));
    t.Submitted(42);
    CHECK(!t.SetReward(T::Craft,unlockReward)); // The previous result stays retired even if later removed.
    CHECK(t.SetReward(T::Craft,craftReward));
    CHECK(!t.SetReward(T::Unlock,craftReward)); CHECK(!t.SetReward(T::Craft,800));
    CHECK(t.CraftResponse(craftNewest800,sizeof craftNewest800)==T::CraftIgnored);
    CHECK(t.Reward()==craftReward); CHECK(!t.Ready(true,false));
    CHECK(t.Expired(72)); CHECK(t.MarkUncertain());
    CHECK(t.Reward()==craftReward); CHECK(t.Uncertain());
    CHECK(!t.Begin(T::Unlock,ids(30),ids(900),100));
    CHECK(!t.Ready(false,true)); CHECK(t.Ready(true,true)); // Late SO can finish the original ID.
    t.Finish(); CHECK(!t.Uncertain());
    CHECK(t.Begin(T::Unlock,ids(30),ids(900),101)); t.Submitted(101);
    CHECK(!t.SetReward(T::Unlock,craftReward)); CHECK(!t.SetReward(T::Unlock,unlockReward));
    CHECK(t.SetReward(T::Unlock,craftReward+1)); CHECK(t.Ready(true,true)); t.Finish();
    // A reservation whose publication failed did not consume or retire a reward.
    CHECK(t.Begin(T::Craft,ids(10),ids(900),150));
    CHECK(!t.SetReward(T::Craft,craftReward+2)); t.Finish();
    CHECK(t.Begin(T::Craft,ids(10),ids(900),151)); t.Submitted(151);
    CHECK(t.SetReward(T::Craft,craftReward+2)); CHECK(t.Ready(true,true)); t.Finish();
}
int main() {
    lifecycle(); craftProtocol(); unlockProtocol(); fallback(); sequencing(); lateDuplicate(); uncertainTimeout();
    bridgeRewardIdentity();
    printf("%d assertions, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
