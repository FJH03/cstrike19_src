// Read-only Legacy DeepStats cache access. No GC or HTTP requests.
#pragma once
#include "uicomponent_common.h"
#include "tier1/utlstring.h"

class CUiComponent_DeepStats : public CUiComponentGlobalInstanceHelper<CUiComponent_DeepStats>
{
	UI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY(CUiComponent_DeepStats);
public:
	void Tick() OVERRIDE;
	void GetLastCachedMatchJS( const v8::FunctionCallbackInfo<v8::Value> &args );
private:
	void ReadLocalCache();
	uint32 m_AccountID;
	double m_NextCacheRead;
	bool m_bCacheChanged;
	CUtlString m_LastMatchJSON;
};
