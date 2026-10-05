//=================================================================================================
//
//  phonon.dll 占位实现（x64）
//
//  CS:GO 2019 的 engine.dll 直接在导入表里引用 Steam Audio 2.x 的 12 个 ipl* 函数。
//  真正的 x64 phonon.dll（steamaudio_api_2.0-beta.17）在构建/下载完成前，先用这个
//  让引擎过加载关：所有创建类函数返回失败，销毁/应用类空实现。
//
//  参数一律忽略（x64 只有一种调用约定，符号也是未修饰名），所以不需要完整的头文件。
//
//=================================================================================================

#if defined(_MSC_VER)
#define STUB_EXPORT extern "C" __declspec(dllexport)
#else
#define STUB_EXPORT extern "C"
#endif

// 返回值：Steam Audio 的 IPLerror，IPL_STATUS_SUCCESS=0，失败用 1。
enum { IPL_STUB_FAILURE = 1 };

STUB_EXPORT int  iplCreateScene( void *, void *, int, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT void iplFinalizeScene( void *, void * ) {}
STUB_EXPORT int  iplCreateEnvironment( void *, void *, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT int  iplCreateEnvironmentalRenderer( void *, void *, void *, void *, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT int  iplCreateBinauralRenderer( void *, void *, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT int  iplCreateBinauralEffect( void *, void *, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT void iplDestroyBinauralEffect( void * ) {}
STUB_EXPORT void iplApplyBinauralEffectWithParameters( void *, void *, void *, void * ) {}
STUB_EXPORT int  iplCreateDirectSoundEffect( void *, void *, void *, void * ) { return IPL_STUB_FAILURE; }
STUB_EXPORT void iplDestroyDirectSoundEffect( void * ) {}
STUB_EXPORT void iplApplyDirectSoundEffect( void *, void *, void *, void * ) {}
STUB_EXPORT void iplSetSceneMaterial( void *, int, void * ) {}
