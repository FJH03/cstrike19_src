//=============================================================================
// [CSGO2019] x64 vaudio_miles.dll - FFmpeg-backed IVAudio (VAudio002).
//
// engine/audio/private/snd_dma.cpp does VAudioInit() -> FileSystem_LoadModule(
// "vaudio_miles") and pulls IVAudio from that module.  Everything that decodes
// an .mp3 (music kits, main menu music, ...) goes through
// CAudioMixerWaveMP3 -> IVAudio::CreateMP3StreamDecoder().  The original
// module is Miles (mss32.dll), which is 32-bit only, so the x64 port ships
// this replacement: the same interface implemented on top of FFmpeg's MP3
// decoder.  Without it every mp3 fails with SE_CANT_CREATE_MIXER ("File is
// missing from disk or is invalid.") while wav sound effects keep working.
//
// Engine-side contract (engine/audio/private/snd_wave_mixer_mp3.cpp):
//   CreateMP3StreamDecoder(event) -> IAudioStream
//   Decode(pBuffer, size)         16-bit PCM, interleaved, returns bytes
//   GetOutputRate/Channels/Bits   describe that PCM
//   GetPosition/SetPosition       byte positions in the decoded PCM stream
// File data is pulled through IAudioStreamEvent::StreamRequestData(offset -1
// means "continue"), exactly like the Miles implementation does.
//
// Build: tools\build_vaudio_miles_x64.cmd  (FFmpeg 8.1 x64 headers + import
// libraries from tools\video_player\ffmpeg; the runtime DLLs ship in
// extra-pak\CSGO-2019-Libs-x64-add.zip together with video.dll).
//=============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

// ---- engine interface (no other game headers needed) ----------------------
typedef unsigned char byte;
typedef unsigned int uint;
typedef unsigned int uint32;
#include "../../src/public/vaudio/ivaudio.h"

// ---- FFmpeg (C API) -------------------------------------------------------
extern "C" {
#include "libavcodec/avcodec.h"
#include "libavutil/channel_layout.h"
#include "libswresample/swresample.h"
}

namespace
{

const int kFeedBufferBytes = 64 * 1024;
const int kSeekScratchBytes = 16 * 1024;

//=============================================================================
// MP3 -> PCM(16-bit interleaved) stream decoder.
//=============================================================================
class CFFmpegMP3 : public IAudioStream
{
public:
	CFFmpegMP3( IAudioStreamEvent *pEvent )
		: m_pEvent( pEvent )
	{
	}

	~CFFmpegMP3()
	{
		swr_free( &m_pSwr );
		if ( m_pParser ) { av_parser_close( m_pParser ); }
		if ( m_pFrame ) { av_frame_free( &m_pFrame ); }
		if ( m_pPacket ) { av_packet_free( &m_pPacket ); }
		if ( m_pCtx ) { avcodec_free_context( &m_pCtx ); }
	}

	// Prime the decoder with the first frame so the mixer can query the
	// output format right after creation.
	bool Init()
	{
		const AVCodec *pCodec = avcodec_find_decoder( AV_CODEC_ID_MP3 );
		if ( !pCodec )
			return false;

		// the .mp3 files in the game carry ID3v2 tags - the raw decoder needs
		// the parser to split frames and skip the tag
		m_pParser = av_parser_init( AV_CODEC_ID_MP3 );
		if ( !m_pParser )
			return false;

		m_pCtx = avcodec_alloc_context3( pCodec );
		if ( !m_pCtx || avcodec_open2( m_pCtx, pCodec, NULL ) < 0 )
			return false;

		m_pFrame = av_frame_alloc();
		m_pPacket = av_packet_alloc();
		if ( !m_pFrame || !m_pPacket )
			return false;

		if ( !ProducePcm() || m_Out.empty() )
			return false;
		return true;
	}

	// ---- IAudioStream ----
	int Decode( void *pBuffer, unsigned int unBufferSize )
	{
		if ( !pBuffer || unBufferSize == 0 )
			return 0;

		size_t unCopied = 0;
		byte *pDst = (byte *)pBuffer;
		while ( unCopied < unBufferSize )
		{
			if ( m_unOutPos >= m_Out.size() )
			{
				m_Out.clear();
				m_unOutPos = 0;
				if ( m_bEof || !ProducePcm() || m_Out.empty() )
					break;
			}

			size_t unAvail = m_Out.size() - m_unOutPos;
			size_t unWant = (size_t)unBufferSize - unCopied;
			size_t unCopy = unAvail < unWant ? unAvail : unWant;
			memcpy( pDst + unCopied, m_Out.data() + m_unOutPos, unCopy );
			m_unOutPos += unCopy;
			unCopied += unCopy;
		}

		m_unPositionBytes += unCopied;
		return (int)unCopied;
	}

	int GetOutputBits() { return 16; }
	int GetOutputRate() { return m_nRate; }
	int GetOutputChannels() { return m_nChannels; }
	unsigned int GetPosition() { return (unsigned int)m_unPositionBytes; }

	// NOTE: the mixer only seeks for save-game restores; seeking forward is
	// implemented by decoding and throwing the PCM away, seeking backward
	// restarts the stream.
	void SetPosition( unsigned int unPosition )
	{
		if ( unPosition < m_unPositionBytes )
		{
			ResetDecoder();
			// tell the source to start over (offset 0, no bytes requested)
			m_pEvent->StreamRequestData( m_rgFeed, 0, 0 );
		}

		byte rgScratch[kSeekScratchBytes];
		while ( m_unPositionBytes < unPosition )
		{
			unsigned int unWant = unPosition - (unsigned int)m_unPositionBytes;
			if ( unWant > (unsigned int)sizeof( rgScratch ) )
				unWant = (unsigned int)sizeof( rgScratch );
			if ( Decode( rgScratch, unWant ) <= 0 )
				break;
		}
	}

private:
	void ResetDecoder()
	{
		swr_free( &m_pSwr );
		if ( m_pParser ) { av_parser_close( m_pParser ); }
		m_pParser = av_parser_init( AV_CODEC_ID_MP3 );
		if ( m_pCtx )
			avcodec_flush_buffers( m_pCtx );
		m_unFeedPos = m_unFeedLen = 0;
		m_bInputEof = false;
		m_bFlushedDecoder = false;
		m_bEof = false;
		m_Out.clear();
		m_unOutPos = 0;
	}

	// Make sure m_pSwr converts the current frame's format to S16 at the
	// frame's native rate/channels.
	bool EnsureResampler()
	{
		const int nChannels = m_pFrame->ch_layout.nb_channels;
		if ( m_pSwr && nChannels == m_nChannels )
			return true;

		swr_free( &m_pSwr );
		m_nRate = m_pFrame->sample_rate;
		m_nChannels = nChannels;

		AVChannelLayout outLayout;
		av_channel_layout_copy( &outLayout, &m_pFrame->ch_layout );
		int nRet = swr_alloc_set_opts2( &m_pSwr,
										&outLayout, AV_SAMPLE_FMT_S16, m_nRate,
										&m_pFrame->ch_layout, (AVSampleFormat)m_pFrame->format, m_nRate,
										0, NULL );
		av_channel_layout_uninit( &outLayout );
		if ( nRet < 0 )
			return false;
		return swr_init( m_pSwr ) >= 0;
	}

	// Decode until one converted frame lands in m_Out (or EOF/error).
	bool ProducePcm()
	{
		int nStall = 0;
		for ( ;; )
		{
			int nRet = avcodec_receive_frame( m_pCtx, m_pFrame );
			if ( nRet == 0 )
			{
				if ( !EnsureResampler() )
				{
					m_bEof = true;
					return false;
				}

				int nOutMax = (int)av_rescale_rnd(
					swr_get_delay( m_pSwr, m_nRate ) + m_pFrame->nb_samples,
					m_nRate, m_nRate, AV_ROUND_UP );
				size_t unBase = m_Out.size();
				m_Out.resize( unBase + (size_t)nOutMax * m_nChannels * 2 );

				byte *rgDst[1] = { m_Out.data() + unBase };
				int nConverted = swr_convert( m_pSwr, rgDst, nOutMax,
											  (const uint8_t **)m_pFrame->extended_data,
											  m_pFrame->nb_samples );
				if ( nConverted <= 0 )
				{
					m_Out.resize( unBase );
					continue;
				}
				m_Out.resize( unBase + (size_t)nConverted * m_nChannels * 2 );
				return true;
			}

			if ( nRet != AVERROR( EAGAIN ) )
			{
				// AVERROR_EOF or a hard decode error
				m_bEof = true;
				return false;
			}

			if ( m_bFlushedDecoder )
			{
				m_bEof = true;
				return false;
			}

			if ( m_unFeedPos >= m_unFeedLen && !m_bInputEof )
			{
				int nRead = m_pEvent->StreamRequestData( m_rgFeed, kFeedBufferBytes, -1 );
				if ( nRead <= 0 )
					m_bInputEof = true;
				else
				{
					m_unFeedPos = 0;
					m_unFeedLen = (size_t)nRead;
					nStall = 0;
				}
			}

			// run the data through the MP3 parser so the decoder gets clean,
			// frame-aligned packets (ID3 tags and junk are skipped there)
			const uint8_t *pIn = m_bInputEof ? NULL : ( m_rgFeed + m_unFeedPos );
			int nIn = m_bInputEof ? 0 : (int)( m_unFeedLen - m_unFeedPos );
			uint8_t *pPktData = NULL;
			int nPktSize = 0;
			int nUsed = av_parser_parse2( m_pParser, m_pCtx, &pPktData, &nPktSize,
										  pIn, nIn, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0 );
			if ( nUsed > 0 )
				m_unFeedPos += (size_t)nUsed;

			if ( nPktSize > 0 )
			{
				nStall = 0;
				av_packet_unref( m_pPacket );
				if ( av_new_packet( m_pPacket, nPktSize ) >= 0 )
				{
					memcpy( m_pPacket->data, pPktData, nPktSize );
					avcodec_send_packet( m_pCtx, m_pPacket );
					av_packet_unref( m_pPacket );
				}
				continue;
			}

			if ( nUsed > 0 )
				nStall = 0;
			else if ( ++nStall > 8 )
			{
				// parser made no progress at all: treat as end of stream
				m_bEof = true;
				return false;
			}

			if ( m_bInputEof && nUsed == 0 && nIn == 0 )
			{
				// parser is drained - flush the decoder
				m_bFlushedDecoder = true;
				avcodec_send_packet( m_pCtx, NULL );
				continue;
			}
		}
	}

	IAudioStreamEvent *m_pEvent;
	AVCodecContext *m_pCtx = NULL;
	AVCodecParserContext *m_pParser = NULL;
	AVFrame *m_pFrame = NULL;
	AVPacket *m_pPacket = NULL;
	SwrContext *m_pSwr = NULL;
	int m_nRate = 0;
	int m_nChannels = 0;

	byte m_rgFeed[kFeedBufferBytes];
	size_t m_unFeedPos = 0;
	size_t m_unFeedLen = 0;
	bool m_bInputEof = false;
	bool m_bFlushedDecoder = false;
	bool m_bEof = false;

	std::vector<byte> m_Out;
	size_t m_unOutPos = 0;
	uint64_t m_unPositionBytes = 0;
};

//=============================================================================
class CVAudio : public IVAudio
{
public:
	IAudioStream *CreateMP3StreamDecoder( IAudioStreamEvent *pEventHandler )
	{
		CFFmpegMP3 *pStream = new CFFmpegMP3( pEventHandler );
		if ( !pStream->Init() )
		{
			delete pStream;
			return NULL;
		}
		return pStream;
	}

	void DestroyMP3StreamDecoder( IAudioStream *pDecoder )
	{
		delete pDecoder;
	}

	// No Miles on x64; every call site handles a NULL engine.
	void *CreateMilesAudioEngine() { return NULL; }
	void DestroyMilesAudioEngine( void *pEngine ) { (void)pEngine; }
};

} // namespace

//=============================================================================
// NOTE: snd_dma.cpp does "delete vaudio" in S_Shutdown, so the interface must
// be a heap object; a function-local/static instance would make the engine
// free a non-heap pointer (STATUS_HEAP_CORRUPTION on exit).
extern "C" __declspec(dllexport) void *CreateInterface( const char *pName, int *pReturnCode )
{
	if ( pName && !strcmp( pName, VAUDIO_INTERFACE_VERSION ) )
	{
		if ( pReturnCode )
			*pReturnCode = 0;
		return new CVAudio();
	}
	if ( pReturnCode )
		*pReturnCode = 1;
	return NULL;
}

BOOL WINAPI DllMain( HINSTANCE hInst, DWORD reason, LPVOID reserved )
{
	(void)hInst; (void)reason; (void)reserved;
	return TRUE;
}
