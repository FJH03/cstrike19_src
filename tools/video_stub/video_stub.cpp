//=============================================================================
// [CSGO2019] Minimal x64 replacement for bin\video.dll.
//
// The official 32-bit video.dll is a closed binary and its source is not part
// of this tree.  For the x64 build we only need *a* module exporting the same
// entry points so that panorama / panoramauiclient / client_panorama load and
// link; video playback itself is not implemented here (every factory returns
// null, every helper returns 0/false).
//
// Export list mirrors the official 32-bit video.dll (dumpbin /exports).
//
// Build: tools\build_video_stub_x64.cmd
//=============================================================================
#include <windows.h>

#define VIDEO_STUB_API extern "C" __declspec(dllexport)

VIDEO_STUB_API void *AllocImageYUV( int w, int h ) { (void)w; (void)h; return NULL; }
VIDEO_STUB_API int   BConvertYUVtoRGB( void *src, void *dst ) { (void)src; (void)dst; return 0; }
VIDEO_STUB_API int   BScaleImageYUV( void *src, void *dst, int w, int h ) { (void)src; (void)dst; (void)w; (void)h; return 0; }
VIDEO_STUB_API void *CreateAudioFileDecoder( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void *CreateAudioResampler( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void *CreateInterface( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void *CreateVideoDecoder( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void *CreateVideoEncoderH264( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void *CreateVideoPlayer( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
VIDEO_STUB_API void  DeleteAudioFileDecoder( void *p ) { (void)p; }
VIDEO_STUB_API void  DeleteAudioResampler( void *p ) { (void)p; }
VIDEO_STUB_API void  DeleteVideoDecoder( void *p ) { (void)p; }
VIDEO_STUB_API void  DeleteVideoEncoderH264( void *p ) { (void)p; }
VIDEO_STUB_API void  DeleteVideoPlayer( void *p ) { (void)p; }
VIDEO_STUB_API void  FreeEncodedFrame( void *p ) { (void)p; }
VIDEO_STUB_API void  FreeImageYUV( void *p ) { (void)p; }
VIDEO_STUB_API int   RescaleBase( void *p ) { (void)p; return 0; }
VIDEO_STUB_API int   ValidateImageYUV( void *p ) { (void)p; return 0; }

// Playback/validation entry points used by panorama's uiengine
// (src/common/video/ivideoplayer.h).
VIDEO_STUB_API void  VideoPlaybackInitialize() {}
VIDEO_STUB_API void  VideoPlaybackShutdown() {}
VIDEO_STUB_API void  VideoPlaybackRunFrame() {}
VIDEO_STUB_API void  VideoPauseForValidation() {}
VIDEO_STUB_API void  VideoResumeFromValidation() {}
VIDEO_STUB_API void  VideoValidate( void *pValidator, const char *pName ) { (void)pValidator; (void)pName; }
VIDEO_STUB_API void  VideoValidateStatics( void *pValidator ) { (void)pValidator; }

VIDEO_STUB_API unsigned long g_dwDllEntryThreadId = 0;

BOOL WINAPI DllMain( HINSTANCE hInst, DWORD reason, LPVOID reserved )
{
	(void)hInst; (void)reason; (void)reserved;
	return TRUE;
}
