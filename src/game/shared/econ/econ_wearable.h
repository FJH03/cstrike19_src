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
	virtual void ClientThink() OVERRIDE;
	const CEconItemView *GetWorldItemView() const { return &m_WorldItem; }
#else
	virtual void Spawn() OVERRIDE;
	virtual void Precache() OVERRIDE;
	virtual void GiveTo( CBaseEntity *pOther ) OVERRIDE;
#endif
#ifdef CLIENT_DLL
private:
	CEconItemView m_WorldItem;
#endif
};

#ifdef CLIENT_DLL
// Independent item/material snapshot, bone-merged to the dead player.
class C_EconWearableGib : public CBaseAttributableItem
{
public:
	DECLARE_CLASS( C_EconWearableGib, CBaseAttributableItem );
	static C_EconWearableGib *Create( CEconWearable *pWearable, C_BaseAnimating *pRagdoll );
	virtual bool ShouldDraw() OVERRIDE;
	virtual void ClientThink() OVERRIDE;
};
#endif

#endif
