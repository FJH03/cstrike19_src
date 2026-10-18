// Pure offline sticker state tests. No game, runtime DLL, or inventory files.
#include <stdio.h>
#include <limits>
#include "../src/game/shared/cstrike15/offline_inventory_sticker_state.h"

static int checks=0, failures=0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static float persisted(float wear)
{
    char text[32]; float result=0;
    sprintf_s(text,sizeof(text),"%.4f",wear);
    CHECK(sscanf_s(text,"%f",&result)==1);
    return result;
}

static void wearProgression()
{
    CHECK(OfflineStickerWearLimit(1)==0.9899f);
    CHECK(OfflineStickerWearLimit(0.5f)==0.5f);
    CHECK(OfflineStickerWearLimit(0)==0);
    float current=0;
    // Each completed scrape survives the backend's four-decimal save/reload.
    for (int scrape=1; scrape<=9; ++scrape) {
        const float next=OfflineStickerNextWear(current,0,1);
        CHECK(next>current);
        CHECK(next<0.99f);
        current=persisted(next);
        CHECK(current<0.99f);
        if (scrape<9) CHECK(std::fabs(current-float(scrape)*0.1111f)<0.00006f);
    }
    CHECK(current==OfflineStickerWearLimit(1));
    CHECK(OfflineStickerNextWear(current,0,1)==1); // Next confirmed action removes.
    CHECK(OfflineStickerNextWear(0,0.4f,0.6f)>0.4f);
    CHECK(OfflineStickerNextWear(0.5f,0,0.6f)==0.6f);
    CHECK(OfflineStickerNextWear(0.6f,0,0.6f)==1);
    CHECK(OfflineStickerNextWear(0,0,0)==1);
    CHECK(OfflineStickerNextWear(0.95f,0,1)==0.9899f);
    CHECK(OfflineStickerNextWear(1,0,1)==1);
    CHECK(OfflineStickerWearValid(0)); CHECK(OfflineStickerWearValid(1));
    CHECK(!OfflineStickerWearValid(-0.0001f)); CHECK(!OfflineStickerWearValid(1.0001f));
    CHECK(!OfflineStickerWearValid(std::numeric_limits<float>::infinity()));
    CHECK(!OfflineStickerWearValid(-std::numeric_limits<float>::infinity()));
    CHECK(!OfflineStickerWearValid(std::numeric_limits<float>::quiet_NaN()));
}

static void confirmation()
{
    typedef OfflineStickerTransaction T;
    T t;
    CHECK(!t.Active()); CHECK(!t.Expired(1e6)); CHECK(!t.Matches(100,0,false));
    t.stage=T::Apply; t.tool=10; t.target=20; t.kit=100; t.slot=2;
    CHECK(!t.Matches(100,0,false)); // A queued command has not executed.
    t.sent=true;
    CHECK(!t.Matches(100,0,true));  // Target SO alone does not prove consumption.
    CHECK(!t.Matches(0,0,false));   // Source deletion alone is insufficient.
    CHECK(!t.Matches(101,0,false));
    CHECK(!t.Matches(100,0.1f,false));
    CHECK(!t.Matches(100,std::numeric_limits<float>::quiet_NaN(),false));
    CHECK(t.Matches(100,0,false));
    t.stage=T::Scrape; t.before=0; t.after=1.0f/9.0f;
    CHECK(!t.Matches(100,0,false));
    CHECK(!t.Matches(101,t.after,false));
    CHECK(!t.Matches(0,0,false));
    CHECK(!t.Matches(100,t.after+0.001f,false));
    CHECK(!t.Matches(100,std::numeric_limits<float>::quiet_NaN(),false));
    CHECK(t.Matches(100,persisted(t.after),false));
    CHECK(t.Matches(100,t.after,true)); // Scraping consumes no separate tool.
    t.after=0.9899f;
    CHECK(t.Matches(100,persisted(t.after),false));
    CHECK(!t.Matches(0,0,false)); // Full scrape is distinct from removal.
    t.after=1;
    CHECK(!t.Matches(100,0.9899f,false));
    CHECK(t.Matches(0,0,false));
    t.stage=T::Clone;
    CHECK(!t.Matches(100,0,false)); // Grant cannot count as applying a sticker.
}

static void timeout()
{
    typedef OfflineStickerTransaction T;
    T t;
    t.stage=T::Clone; t.started=10;
    CHECK(!t.Expired(19.999)); CHECK(t.Expired(20));
    t.sent=true; t.uncertain=true;
    CHECK(t.Active()); CHECK(!t.Expired(1e6));
    CHECK(!t.Matches(100,0,false));
    t.existing.push_back(100); t.tool=10; t.target=20; t.base=30;
    t.kit=40; t.slot=3; t.before=0.1f; t.after=0.2f;
    t.Clear();
    CHECK(!t.Active()); CHECK(!t.sent); CHECK(!t.uncertain);
    CHECK(!t.tool && !t.target && !t.base && !t.kit);
    CHECK(t.slot==-1 && !t.before && !t.after && !t.started);
    CHECK(t.existing.empty());
    // A delayed response may confirm an already sent apply after a timeout.
    t.stage=T::Apply; t.sent=true; t.uncertain=true; t.kit=100;
    CHECK(t.Matches(100,0,false));
    t.stage=T::Scrape; t.after=1;
    CHECK(t.Matches(0,0,false));
}

int main()
{
    wearProgression(); confirmation(); timeout();
    printf("Offline sticker checks: %d, failures: %d\n",checks,failures);
    return failures ? 1 : 0;
}
