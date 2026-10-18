//=============================================================================
// [CSGO2019] x64 video.dll - FFmpeg-backed IVideoPlayer implementation.
//
// The official bin\video.dll is a closed 32-bit binary and its source is not
// in the tree, so the x64 port needs its own implementation of the same
// exports.  It decodes the game's .webm files (VP8/VP9, usually video-only)
// with FFmpeg and drives panorama's IVideoPlayer callbacks
// (src/common/video/ivideoplayer.h).
//
// Threading: panorama calls everything (CreateVideoPlayer / BLoad / Play /
// VideoPlaybackRunFrame ...) on the main thread, and BPresentYUV420Texture
// must run there, so the decode loop is pumped from VideoPlaybackRunFrame().
//
// Build: tools\build_video_player_x64.cmd
//=============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

// ---- panorama interface (game header, needs only the basic typedefs) -----
#define LIBVIDEO_DLL_EXPORT
#define DLL_EXPORT extern "C" __declspec(dllexport)
typedef unsigned char byte;
typedef unsigned int uint;
typedef unsigned int uint32;
#include "../../src/common/video/ivideoplayer.h"

// ---- FFmpeg (C API) ------------------------------------------------------
extern "C" {
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libavutil/imgutils.h"
#include "libswscale/swscale.h"
}

//=============================================================================
namespace
{

double NowSeconds()
{
	LARGE_INTEGER freq, counter;
	QueryPerformanceFrequency( &freq );
	QueryPerformanceCounter( &counter );
	return (double)counter.QuadPart / (double)freq.QuadPart;
}

inline int AlignUp( int nValue, int nAlign ) { return ( nValue + nAlign - 1 ) & ~( nAlign - 1 ); }

//=============================================================================
// One playing (or loadable) video.
//=============================================================================
class CVideoPlayer : public IVideoPlayer
{
public:
	CVideoPlayer( IVideoPlayerEventCallback *pEvent, IVideoPlayerVideoCallback *pVideo, IVideoPlayerAudioCallback *pAudio )
		: m_pEventCallback( pEvent ), m_pVideoCallback( pVideo ), m_pAudioCallback( pAudio )
	{
	}

	~CVideoPlayer() { Close(); }

	// ---- IVideoPlayer ----
	bool BLoad( const char *pchURL )
	{
		Close();
		if ( !pchURL || !pchURL[0] )
			return false;

		if ( avformat_open_input( &m_pFmtCtx, pchURL, NULL, NULL ) < 0 )
		{
			Close();
			return false;
		}

		if ( avformat_find_stream_info( m_pFmtCtx, NULL ) < 0 )
		{
			Close();
			return false;
		}

		const AVCodec *pCodec = NULL;
		int nStream = av_find_best_stream( m_pFmtCtx, AVMEDIA_TYPE_VIDEO, -1, -1, &pCodec, 0 );
		if ( nStream < 0 || !pCodec )
		{
			Close();
			return false;
		}
		m_nVideoStream = nStream;

		m_pCodecCtx = avcodec_alloc_context3( pCodec );
		if ( !m_pCodecCtx || avcodec_parameters_to_context( m_pCodecCtx, m_pFmtCtx->streams[nStream]->codecpar ) < 0 )
		{
			Close();
			return false;
		}

		if ( avcodec_open2( m_pCodecCtx, pCodec, NULL ) < 0 )
		{
			Close();
			return false;
		}

		m_pFrame = av_frame_alloc();
		m_pPacket = av_packet_alloc();
		if ( !m_pFrame || !m_pPacket )
		{
			Close();
			return false;
		}

		m_flDurationSec = m_pFmtCtx->duration > 0 ? (double)m_pFmtCtx->duration / AV_TIME_BASE : 0.0;
		// Official video.dll reports Stop after loading, until Play is called.
		// CSS backgrounds only start stopped players when they become visible.
		m_eState = k_EVideoPlayerPlaybackStateStop;
		m_bEOF = false;

		// decode the first frame so GetVideoResolution()/texture size work
		if ( !DecodeNextFrame( false ) )
		{
			Close();
			return false;
		}
		PresentPendingFrame();
		m_bHasPendingFrame = false;

		if ( m_pEventCallback )
			m_pEventCallback->VideoPlayerEvent( k_EVideoPlayerEventInit );
		return true;
	}

	bool BLoad( const byte *pubData, uint cubData ) { (void)pubData; (void)cubData; return false; }

	void Play()
	{
		if ( !m_pFmtCtx )
			return;
		if ( m_eState == k_EVideoPlayerPlaybackStatePlay )
			return;

		m_eState = k_EVideoPlayerPlaybackStatePlay;
		m_flPlayStartTime = NowSeconds() - m_flPausedAtSec;
		FireEvent( k_EVideoPlayerEventPlaybackStateChange );
	}

	void Stop()
	{
		if ( !m_pFmtCtx )
			return;
		m_eState = k_EVideoPlayerPlaybackStateStop;
		SeekInternal( 0.0 );
		FireEvent( k_EVideoPlayerEventPlaybackStateChange );
	}

	void Pause()
	{
		if ( m_eState != k_EVideoPlayerPlaybackStatePlay )
			return;
		m_flPausedAtSec = NowSeconds() - m_flPlayStartTime;
		m_eState = k_EVideoPlayerPlaybackStatePause;
		FireEvent( k_EVideoPlayerEventPlaybackStateChange );
	}

	void SetPlaybackSpeed( float flPlaybackSpeed ) { m_flPlaybackSpeed = flPlaybackSpeed > 0.0f ? flPlaybackSpeed : 1.0f; }
	void Seek( uint unSeekMS ) { SeekInternal( (double)unSeekMS / 1000.0 ); }
	void SetRepeat( bool bRepeat ) { m_bRepeat = bRepeat; }
	void SuggestMaxVeritcalResolution( int nHeight ) { (void)nHeight; }

	EVideoPlayerPlaybackState GetPlaybackState() { return m_eState; }
	bool IsLoading() { return false; }
	bool IsStoppedForBuffering() { return false; }
	float GetPlaybackSpeed() { return m_flPlaybackSpeed; }
	uint32 GetDuration() { return (uint32)( m_flDurationSec * 1000.0 ); }
	uint32 GetCurrentPlaybackTime()
	{
		double flNow = m_eState == k_EVideoPlayerPlaybackStatePlay ? NowSeconds() - m_flPlayStartTime : m_flPausedAtSec;
		if ( flNow < 0.0 ) flNow = 0.0;
		return (uint32)( flNow * 1000.0 );
	}
	EVideoPlayerPlaybackError GetPlaybackError() { return m_bLoadFailed ? k_EVideoPlayerPlaybackErrorGeneric : k_EVideoPlayerPlaybackErrorNone; }

	void GetVideoResolution( int *pnWidth, int *pnHeight )
	{
		if ( pnWidth ) *pnWidth = m_nWidth;
		if ( pnHeight ) *pnHeight = m_nHeight;
	}
	int GetVideoDownloadRate() { return 0; }

	int GetVideoRepresentationCount() { return m_pFmtCtx ? 1 : 0; }
	bool BGetVideoRepresentationInfo( int iRep, int *pnWidth, int *pnHeight )
	{
		if ( iRep != 0 ) return false;
		GetVideoResolution( pnWidth, pnHeight );
		return true;
	}
	void ForceVideoRepresentation( int iRep ) { (void)iRep; }
	int GetCurrentVideoRepresentation() { return 0; }
	void GetVideoSegmentInfo( int *pnCurrent, int *pnTotal )
	{
		if ( pnCurrent ) *pnCurrent = 0;
		if ( pnTotal ) *pnTotal = 1;
	}
	bool BHasAudioTrack() { return false; }

	// ---- pumped from VideoPlaybackRunFrame() (main thread) ----
	void RunFrame()
	{
		if ( m_eState != k_EVideoPlayerPlaybackStatePlay || !m_pFmtCtx )
			return;

		double flNow = ( NowSeconds() - m_flPlayStartTime ) * m_flPlaybackSpeed;
		for ( ;; )
		{
			if ( !m_bHasPendingFrame )
			{
				if ( !DecodeNextFrame( true ) )
					return;
			}

			if ( m_flPendingPtsSec <= flNow )
			{
				PresentPendingFrame();
				m_bHasPendingFrame = false;
			}
			else
			{
				return;		// next frame is still in the future
			}
		}
	}

private:
	void FireEvent( EVideoPlayerEvent eEvent )
	{
		if ( m_pEventCallback )
			m_pEventCallback->VideoPlayerEvent( eEvent );
	}

	void Close()
	{
		if ( m_pSwsCtx ) { sws_freeContext( m_pSwsCtx ); m_pSwsCtx = NULL; }
		if ( m_pFrame ) { av_frame_free( &m_pFrame ); }
		if ( m_pPacket ) { av_packet_free( &m_pPacket ); }
		if ( m_pCodecCtx ) { avcodec_free_context( &m_pCodecCtx ); }
		if ( m_pFmtCtx ) { avformat_close_input( &m_pFmtCtx ); }
		free( m_pPlaneY ); m_pPlaneY = NULL;
		free( m_pPlaneU ); m_pPlaneU = NULL;
		free( m_pPlaneV ); m_pPlaneV = NULL;
		m_nVideoStream = -1;
		m_nWidth = m_nHeight = 0;
		m_nStrideY = m_nStrideU = m_nStrideV = 0;
		m_eState = k_EVideoPlayerPlaybackStateStop;
		m_bHasPendingFrame = false;
		m_bPendingFrameDecoded = false;
		m_bEOF = false;
		m_flPausedAtSec = 0.0;
		m_flDurationSec = 0.0;
		m_flPendingPtsSec = 0.0;
	}

	void SeekInternal( double flSeconds )
	{
		if ( !m_pFmtCtx )
			return;

		int64_t nTarget = (int64_t)( flSeconds * AV_TIME_BASE );
		if ( av_seek_frame( m_pFmtCtx, -1, nTarget, AVSEEK_FLAG_BACKWARD ) >= 0 )
		{
			avcodec_flush_buffers( m_pCodecCtx );
			m_bEOF = false;
			m_bHasPendingFrame = false;
			m_bPendingFrameDecoded = false;
			m_flPendingPtsSec = 0.0;
		}
		m_flPausedAtSec = flSeconds;
		m_flPlayStartTime = NowSeconds() - flSeconds;
	}

	// Decodes until one frame is pending (m_bHasPendingFrame) or EOF/error.
	bool DecodeNextFrame( bool bPlaying )
	{
		for ( ;; )
		{
			if ( m_bPendingFrameDecoded )
			{
				m_flPendingPtsSec = FramePtsSeconds( m_pFrame );
				m_bHasPendingFrame = true;
				m_bPendingFrameDecoded = false;
				return true;
			}

			int nRet = avcodec_receive_frame( m_pCodecCtx, m_pFrame );
			if ( nRet == 0 )
			{
				m_bPendingFrameDecoded = true;
				continue;
			}
			if ( nRet != AVERROR( EAGAIN ) )
			{
				if ( bPlaying )
					HandleEndOfStream();
				return false;
			}

			// feed more input
			int nRead = av_read_frame( m_pFmtCtx, m_pPacket );
			if ( nRead < 0 )
			{
				avcodec_send_packet( m_pCodecCtx, NULL );	// flush
				nRet = avcodec_receive_frame( m_pCodecCtx, m_pFrame );
				if ( nRet == 0 )
				{
					m_bPendingFrameDecoded = true;
					continue;
				}
				if ( bPlaying )
					HandleEndOfStream();
				return false;
			}

			if ( m_pPacket->stream_index == m_nVideoStream )
				avcodec_send_packet( m_pCodecCtx, m_pPacket );
			av_packet_unref( m_pPacket );
		}
	}

	double FramePtsSeconds( const AVFrame *pFrame )
	{
		AVRational tb = m_pFmtCtx->streams[m_nVideoStream]->time_base;
		int64_t nPts = pFrame->best_effort_timestamp != AV_NOPTS_VALUE ? pFrame->best_effort_timestamp : pFrame->pts;
		if ( nPts == AV_NOPTS_VALUE || tb.den == 0 )
			return 0.0;
		return (double)nPts * (double)tb.num / (double)tb.den;
	}

	void HandleEndOfStream()
	{
		m_bEOF = true;
		m_bPendingFrameDecoded = false;
		if ( m_bRepeat )
		{
			SeekInternal( 0.0 );
			FireEvent( k_EVideoPlayerEventRepeat );
		}
		else
		{
			m_eState = k_EVideoPlayerPlaybackStateStop;
			m_flPausedAtSec = m_flDurationSec;
			FireEvent( k_EVideoPlayerEventEnd );
			FireEvent( k_EVideoPlayerEventPlaybackStateChange );
		}
	}

	void PresentPendingFrame()
	{
		if ( !m_pFrame || m_pFrame->width <= 0 || m_pFrame->height <= 0 )
			return;

		if ( !m_pSwsCtx || m_nWidth != m_pFrame->width || m_nHeight != m_pFrame->height )
			EnsureBuffers( m_pFrame->width, m_pFrame->height, (AVPixelFormat)m_pFrame->format );
		if ( !m_pSwsCtx || !m_pPlaneY )
			return;

		uint8_t *rgDst[4] = { m_pPlaneY, m_pPlaneU, m_pPlaneV, NULL };
		int rgDstStride[4] = { m_nStrideY, m_nStrideU, m_nStrideV, 0 };
		sws_scale( m_pSwsCtx, m_pFrame->data, m_pFrame->linesize, 0, m_pFrame->height, rgDst, rgDstStride );

		if ( m_pVideoCallback )
			m_pVideoCallback->BPresentYUV420Texture( m_nWidth, m_nHeight, m_pPlaneY, m_pPlaneU, m_pPlaneV,
													  m_nStrideY, m_nStrideU, m_nStrideV );
	}

	void EnsureBuffers( int nWidth, int nHeight, AVPixelFormat eFormat )
	{
		m_nWidth = nWidth;
		m_nHeight = nHeight;
		m_nStrideY = AlignUp( nWidth, 32 );
		m_nStrideU = AlignUp( ( nWidth + 1 ) / 2, 32 );
		m_nStrideV = m_nStrideU;

		free( m_pPlaneY ); free( m_pPlaneU ); free( m_pPlaneV );
		m_pPlaneY = (uint8_t *)malloc( (size_t)m_nStrideY * nHeight );
		m_pPlaneU = (uint8_t *)malloc( (size_t)m_nStrideU * ( ( nHeight + 1 ) / 2 ) );
		m_pPlaneV = (uint8_t *)malloc( (size_t)m_nStrideV * ( ( nHeight + 1 ) / 2 ) );

		if ( m_pSwsCtx )
			sws_freeContext( m_pSwsCtx );
		m_pSwsCtx = sws_getContext( nWidth, nHeight, eFormat, nWidth, nHeight, AV_PIX_FMT_YUV420P,
									SWS_BILINEAR, NULL, NULL, NULL );
	}

private:
	IVideoPlayerEventCallback *m_pEventCallback;
	IVideoPlayerVideoCallback *m_pVideoCallback;
	IVideoPlayerAudioCallback *m_pAudioCallback;

	AVFormatContext *m_pFmtCtx = NULL;
	AVCodecContext *m_pCodecCtx = NULL;
	AVFrame *m_pFrame = NULL;
	AVPacket *m_pPacket = NULL;
	SwsContext *m_pSwsCtx = NULL;
	int m_nVideoStream = -1;

	uint8_t *m_pPlaneY = NULL;
	uint8_t *m_pPlaneU = NULL;
	uint8_t *m_pPlaneV = NULL;
	int m_nWidth = 0;
	int m_nHeight = 0;
	int m_nStrideY = 0;
	int m_nStrideU = 0;
	int m_nStrideV = 0;

	EVideoPlayerPlaybackState m_eState = k_EVideoPlayerPlaybackStateStop;
	bool m_bRepeat = false;
	bool m_bEOF = false;
	bool m_bLoadFailed = false;
	bool m_bPendingFrameDecoded = false;
	bool m_bHasPendingFrame = false;
	double m_flPendingPtsSec = 0.0;
	double m_flPlayStartTime = 0.0;
	double m_flPausedAtSec = 0.0;
	double m_flDurationSec = 0.0;
	float m_flPlaybackSpeed = 1.0f;
};

std::vector<CVideoPlayer *> g_vecPlayers;

} // namespace

//=============================================================================
// Exports (same names as the official 32-bit video.dll)
//=============================================================================
void VideoPlaybackInitialize()
{
	av_log_set_level( AV_LOG_ERROR );
}

void VideoPlaybackShutdown()
{
	for ( size_t i = 0; i < g_vecPlayers.size(); ++i )
		delete g_vecPlayers[i];
	g_vecPlayers.clear();
}

void VideoPlaybackRunFrame()
{
	for ( size_t i = 0; i < g_vecPlayers.size(); ++i )
		g_vecPlayers[i]->RunFrame();
}

IVideoPlayer *CreateVideoPlayer( IVideoPlayerEventCallback *pEventCallback, IVideoPlayerVideoCallback *pVideoCallback, IVideoPlayerAudioCallback *pAudioCallback )
{
	CVideoPlayer *pPlayer = new CVideoPlayer( pEventCallback, pVideoCallback, pAudioCallback );
	g_vecPlayers.push_back( pPlayer );
	return pPlayer;
}

void DeleteVideoPlayer( IVideoPlayer *pVideoPlayer )
{
	for ( size_t i = 0; i < g_vecPlayers.size(); ++i )
	{
		if ( g_vecPlayers[i] == pVideoPlayer )
		{
			g_vecPlayers.erase( g_vecPlayers.begin() + i );
			break;
		}
	}
	delete pVideoPlayer;
}

// Compatibility stubs for the remaining official exports (nothing in the
// x64 build imports them, they only keep the export table identical).
extern "C" __declspec(dllexport) void *AllocImageYUV( int w, int h ) { (void)w; (void)h; return NULL; }
extern "C" __declspec(dllexport) int BConvertYUVtoRGB( void *src, void *dst ) { (void)src; (void)dst; return 0; }
extern "C" __declspec(dllexport) int BScaleImageYUV( void *src, void *dst, int w, int h ) { (void)src; (void)dst; (void)w; (void)h; return 0; }
extern "C" __declspec(dllexport) void *CreateAudioFileDecoder( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
extern "C" __declspec(dllexport) void *CreateAudioResampler( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
extern "C" __declspec(dllexport) void *CreateInterface( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
extern "C" __declspec(dllexport) void *CreateVideoDecoder( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
extern "C" __declspec(dllexport) void *CreateVideoEncoderH264( const char *pName, int *pRet ) { (void)pName; if ( pRet ) *pRet = 1; return NULL; }
extern "C" __declspec(dllexport) void DeleteAudioFileDecoder( void *p ) { (void)p; }
extern "C" __declspec(dllexport) void DeleteAudioResampler( void *p ) { (void)p; }
extern "C" __declspec(dllexport) void DeleteVideoDecoder( void *p ) { (void)p; }
extern "C" __declspec(dllexport) void DeleteVideoEncoderH264( void *p ) { (void)p; }
extern "C" __declspec(dllexport) void FreeEncodedFrame( void *p ) { (void)p; }
extern "C" __declspec(dllexport) void FreeImageYUV( void *p ) { (void)p; }
extern "C" __declspec(dllexport) int RescaleBase( void *p ) { (void)p; return 0; }
extern "C" __declspec(dllexport) int ValidateImageYUV( void *p ) { (void)p; return 0; }

extern "C" __declspec(dllexport) unsigned long g_dwDllEntryThreadId = 0;

BOOL WINAPI DllMain( HINSTANCE hInst, DWORD reason, LPVOID reserved )
{
	(void)hInst; (void)reserved;
	if ( reason == DLL_PROCESS_DETACH )
		VideoPlaybackShutdown();
	return TRUE;
}
