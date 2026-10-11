#ifndef ECON_WEARABLE_H
#define ECON_WEARABLE_H
#ifdef _WIN32
#pragma once
#endif

#include "econ_entity.h"

#ifdef CLIENT_DLL
#define CEconWearable C_EconWearable
#endif

// Official build 730 uses wearable_item / DT_WearableItem, derived from
// BaseAttributableItem. Hands occupy the one networked wearable handle.
class CEconWearable : public CBaseAttributableItem
{
public:
	DECLARE_CLASS( CEconWearable, CBaseAttributableItem );
	DECLARE_NETWORKCLASS();
	DECLARE_DATADESC();
#ifdef CLIENT_DLL
	virtual void OnDataChanged( DataUpdateType_t updateType ) OVERRIDE;
	virtual bool ShouldDraw() OVERRIDE;
#else
	virtual void Spawn() OVERRIDE;
	virtual void Precache() OVERRIDE;
	virtual void GiveTo( CBaseEntity *pOther ) OVERRIDE;
#endif
};

#endif
