//========= Copyright (C) Valve Corporation, All rights reserved. ============//
#ifndef UICOMPONENT_TOURNAMENTS_H
#define UICOMPONENT_TOURNAMENTS_H
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"
#include "tier1/utlstring.h"

class CUiComponent_Tournaments : public CUiComponentGlobalInstanceHelper< CUiComponent_Tournaments >
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( CUiComponent_Tournaments );

public:
	void Tick() OVERRIDE;
	void RequestTournaments();
	void RequestFavorites( const v8::FunctionCallbackInfo<v8::Value> &args );

private:
	enum RequestState_t
	{
		REQUEST_IDLE = 0,
		REQUEST_PENDING = 1,
		REQUEST_LOADING = 2,
		REQUEST_READY = 3,
		REQUEST_FAILED = 4
	};
	RequestState_t m_eRequestState;
	bool m_bEventsRequested;
	bool m_bFavoritesRequested;
	bool m_bAllFavoriteEvents;
	CUtlString m_strEvents;
};

#endif
