#ifndef CSGO2019_OFFLINE_INVENTORY_KIT_TYPES_H
#define CSGO2019_OFFLINE_INVENTORY_KIT_TYPES_H

#include "econ_item_schema.h"
#include "tier1/strtools.h"

// Graffiti and stickers share CStickerKit. The 2019 tournament team sprays
// use event/team identities and *_graffiti names instead of the spray_ prefix.
inline bool OfflineInventoryIsGraffitiKit( const CStickerKit *kit )
{
	if ( !kit || !*kit->sMaterialPath.String() ) return false;
	const char *name=kit->sName.String(), *material=kit->sMaterialPath.String();
	if ( !V_strnicmp(name,"spray_",6) ) return true;
	const char *suffix="_graffiti";
	const int tail=V_strlen(suffix), length=V_strlen(name), materialLength=V_strlen(material);
	// Organizer logos have a real event identity and team ID zero.
	return kit->m_nEventID>0 && !kit->m_nPlayerID
		&& length>tail && materialLength>tail
		&& !V_stricmp(name+length-tail,suffix) && !V_stricmp(material+materialLength-tail,suffix);
}

#endif
