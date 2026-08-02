#include "global.h"

#ifdef HAVE_FFMPEG_MODERN

#include "MovieTexture_FFMpegModern.h"
#include "RageDisplay.h"
#include "RageException.h"
#include "RageFile.h"
#include "RageLog.h"
#include "RageSurface.h"
#include "RageTextureManager.h"
#include "RageUtil.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

#if defined(_WIN32)
#include <windows.h>

/* StepMania also links FFmpeg 0.4.9 for legacy AVI files.  Many old and new
 * FFmpeg exports have identical names but incompatible ABIs, so linking both
 * import libraries into one executable is unsafe.  Resolve every modern entry
 * point from its versioned DLL explicitly instead. */
struct ModernFFmpegAPI
{
	HMODULE codec, format, util, scale;
	bool loaded;

#define DECLARE_API(name) decltype(&name) p_##name
	DECLARE_API(av_strerror); DECLARE_API(av_frame_alloc); DECLARE_API(av_frame_free);
	DECLARE_API(av_free); DECLARE_API(av_freep); DECLARE_API(av_malloc); DECLARE_API(av_rescale_q);
	DECLARE_API(av_packet_alloc); DECLARE_API(av_packet_free); DECLARE_API(av_packet_unref);
	DECLARE_API(avcodec_alloc_context3); DECLARE_API(avcodec_flush_buffers); DECLARE_API(avcodec_free_context);
	DECLARE_API(avcodec_open2); DECLARE_API(avcodec_parameters_to_context);
	DECLARE_API(avcodec_receive_frame); DECLARE_API(avcodec_send_packet);
	DECLARE_API(av_find_best_stream); DECLARE_API(av_read_frame); DECLARE_API(av_seek_frame);
	DECLARE_API(avformat_alloc_context); DECLARE_API(avformat_close_input);
	DECLARE_API(avformat_find_stream_info); DECLARE_API(avformat_open_input);
	DECLARE_API(avio_alloc_context); DECLARE_API(avio_context_free);
	DECLARE_API(sws_freeContext); DECLARE_API(sws_getCachedContext); DECLARE_API(sws_scale);
#undef DECLARE_API

	ModernFFmpegAPI(): codec(NULL), format(NULL), util(NULL), scale(NULL), loaded(false) { }

	void Load()
	{
		if( loaded ) return;
		codec = LoadLibraryA("avcodec-61.dll");
		format = LoadLibraryA("avformat-61.dll");
		util = LoadLibraryA("avutil-59.dll");
		scale = LoadLibraryA("swscale-8.dll");
		if( !codec || !format || !util || !scale )
			RageException::Throw( "Modern FFmpeg: couldn't load versioned DLLs" );

#define LOAD_API(module, name) \
		p_##name = reinterpret_cast<decltype(p_##name)>(GetProcAddress(module, #name)); \
		if( !p_##name ) RageException::Throw( "Modern FFmpeg: missing export %s", #name )
		LOAD_API(util, av_strerror); LOAD_API(util, av_frame_alloc); LOAD_API(util, av_frame_free);
		LOAD_API(util, av_free); LOAD_API(util, av_freep); LOAD_API(util, av_malloc); LOAD_API(util, av_rescale_q);
		LOAD_API(codec, av_packet_alloc); LOAD_API(codec, av_packet_free); LOAD_API(codec, av_packet_unref);
		LOAD_API(codec, avcodec_alloc_context3); LOAD_API(codec, avcodec_flush_buffers); LOAD_API(codec, avcodec_free_context);
		LOAD_API(codec, avcodec_open2); LOAD_API(codec, avcodec_parameters_to_context);
		LOAD_API(codec, avcodec_receive_frame); LOAD_API(codec, avcodec_send_packet);
		LOAD_API(format, av_find_best_stream); LOAD_API(format, av_read_frame); LOAD_API(format, av_seek_frame);
		LOAD_API(format, avformat_alloc_context); LOAD_API(format, avformat_close_input);
		LOAD_API(format, avformat_find_stream_info); LOAD_API(format, avformat_open_input);
		LOAD_API(format, avio_alloc_context); LOAD_API(format, avio_context_free);
		LOAD_API(scale, sws_freeContext); LOAD_API(scale, sws_getCachedContext); LOAD_API(scale, sws_scale);
#undef LOAD_API
		loaded = true;
	}
};

static ModernFFmpegAPI g_ModernFFmpeg;

#define av_strerror g_ModernFFmpeg.p_av_strerror
#define av_frame_alloc g_ModernFFmpeg.p_av_frame_alloc
#define av_frame_free g_ModernFFmpeg.p_av_frame_free
#define av_free g_ModernFFmpeg.p_av_free
#define av_freep g_ModernFFmpeg.p_av_freep
#define av_malloc g_ModernFFmpeg.p_av_malloc
#define av_rescale_q g_ModernFFmpeg.p_av_rescale_q
#define av_packet_alloc g_ModernFFmpeg.p_av_packet_alloc
#define av_packet_free g_ModernFFmpeg.p_av_packet_free
#define av_packet_unref g_ModernFFmpeg.p_av_packet_unref
#define avcodec_alloc_context3 g_ModernFFmpeg.p_avcodec_alloc_context3
#define avcodec_flush_buffers g_ModernFFmpeg.p_avcodec_flush_buffers
#define avcodec_free_context g_ModernFFmpeg.p_avcodec_free_context
#define avcodec_open2 g_ModernFFmpeg.p_avcodec_open2
#define avcodec_parameters_to_context g_ModernFFmpeg.p_avcodec_parameters_to_context
#define avcodec_receive_frame g_ModernFFmpeg.p_avcodec_receive_frame
#define avcodec_send_packet g_ModernFFmpeg.p_avcodec_send_packet
#define av_find_best_stream g_ModernFFmpeg.p_av_find_best_stream
#define av_read_frame g_ModernFFmpeg.p_av_read_frame
#define av_seek_frame g_ModernFFmpeg.p_av_seek_frame
#define avformat_alloc_context g_ModernFFmpeg.p_avformat_alloc_context
#define avformat_close_input g_ModernFFmpeg.p_avformat_close_input
#define avformat_find_stream_info g_ModernFFmpeg.p_avformat_find_stream_info
#define avformat_open_input g_ModernFFmpeg.p_avformat_open_input
#define avio_alloc_context g_ModernFFmpeg.p_avio_alloc_context
#define avio_context_free g_ModernFFmpeg.p_avio_context_free
#define sws_freeContext g_ModernFFmpeg.p_sws_freeContext
#define sws_getCachedContext g_ModernFFmpeg.p_sws_getCachedContext
#define sws_scale g_ModernFFmpeg.p_sws_scale
#endif

static CString ModernFFmpegError( int err, const char *context )
{
	char text[AV_ERROR_MAX_STRING_SIZE] = { 0 };
	av_strerror( err, text, sizeof(text) );
	return ssprintf( "%s: %s", context, text );
}

class FFMpegModernDecoder
{
public:
	FFMpegModernDecoder():
		format(NULL), codec(NULL), frame(NULL), packet(NULL), io(NULL),
		file(NULL), streamIndex(-1), draining(false), scaler(NULL) { }

	~FFMpegModernDecoder()
	{
		if( scaler ) sws_freeContext( scaler );
		if( packet ) av_packet_free( &packet );
		if( frame ) av_frame_free( &frame );
		if( codec ) avcodec_free_context( &codec );
		if( format ) avformat_close_input( &format );
		if( io )
		{
			av_freep( &io->buffer );
			avio_context_free( &io );
		}
		delete file;
	}

	AVFormatContext *format;
	AVCodecContext *codec;
	AVFrame *frame;
	AVPacket *packet;
	AVIOContext *io;
	RageFile *file;
	int streamIndex;
	bool draining;
	SwsContext *scaler;

	static int Read( void *opaque, uint8_t *buf, int size )
	{
		RageFile *f = static_cast<RageFile *>(opaque);
		int got = f->Read( buf, size );
		return got == 0 ? AVERROR_EOF : got;
	}

	static int64_t Seek( void *opaque, int64_t offset, int whence )
	{
		RageFile *f = static_cast<RageFile *>(opaque);
		if( whence == AVSEEK_SIZE ) return f->GetFileSize();
		whence &= ~AVSEEK_FORCE;
		if( offset > INT_MAX || offset < INT_MIN ) return AVERROR(EINVAL);
		int result = f->Seek( static_cast<int>(offset), whence );
		return result < 0 ? AVERROR(EIO) : result;
	}

	double Timestamp() const
	{
		int64_t pts = frame->best_effort_timestamp;
		if( pts == AV_NOPTS_VALUE ) return 0.0;
		const AVStream *stream = format->streams[streamIndex];
		if( stream->start_time != AV_NOPTS_VALUE ) pts -= stream->start_time;
		return pts * av_q2d( stream->time_base );
	}
};

MovieTexture_FFMpegModern::MovieTexture_FFMpegModern( RageTextureID ID ):
	RageMovieTexture( ID ), m_pDecoder(new FFMpegModernDecoder), m_pSurface(NULL),
	m_pDecodeSurface(NULL), m_uTexHandle(0), m_bPlaying(false), m_bLooping(true),
	m_bFramePending(false), m_bDecodedFrameReady(false), m_bQuitDecoder(false),
	m_bSeekRequested(false), m_fPlaybackRate(1.0f), m_fClock(0.0),
	m_fPendingTimestamp(0.0), m_fSeekTarget(0.0), m_DecoderMutex("FFMpegModern")
{
	try
	{
		g_ModernFFmpeg.Load();
		FFMpegModernDecoder &d = *m_pDecoder;
		d.file = new RageFile;
		if( !d.file->Open(ID.filename) )
			RageException::Throw( "Modern FFmpeg: couldn't open %s: %s", ID.filename.c_str(), d.file->GetError().c_str() );

		const int ioBufferSize = 32768;
		unsigned char *ioBuffer = static_cast<unsigned char *>(av_malloc(ioBufferSize));
		if( ioBuffer == NULL ) RageException::Throw( "Modern FFmpeg: out of memory" );
		d.io = avio_alloc_context( ioBuffer, ioBufferSize, 0, d.file, FFMpegModernDecoder::Read, NULL, FFMpegModernDecoder::Seek );
		if( d.io == NULL )
		{
			av_free( ioBuffer );
			RageException::Throw( "Modern FFmpeg: couldn't create I/O context" );
		}

		d.format = avformat_alloc_context();
		if( d.format == NULL ) RageException::Throw( "Modern FFmpeg: couldn't create format context" );
		d.format->pb = d.io;
		d.format->flags |= AVFMT_FLAG_CUSTOM_IO;
		int ret = avformat_open_input( &d.format, NULL, NULL, NULL );
		if( ret < 0 ) RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg couldn't open input") );
		ret = avformat_find_stream_info( d.format, NULL );
		if( ret < 0 ) RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg couldn't read stream information") );

		const AVCodec *decoder = NULL;
		d.streamIndex = av_find_best_stream( d.format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0 );
		if( d.streamIndex < 0 || decoder == NULL )
			RageException::Throw( "Modern FFmpeg: no supported video stream in %s", ID.filename.c_str() );

		d.codec = avcodec_alloc_context3( decoder );
		if( d.codec == NULL ) RageException::Throw( "Modern FFmpeg: couldn't create codec context" );
		ret = avcodec_parameters_to_context( d.codec, d.format->streams[d.streamIndex]->codecpar );
		if( ret < 0 ) RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg couldn't copy codec parameters") );
		ret = avcodec_open2( d.codec, decoder, NULL );
		if( ret < 0 ) RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg couldn't open video decoder") );

		d.frame = av_frame_alloc();
		d.packet = av_packet_alloc();
		if( d.frame == NULL || d.packet == NULL ) RageException::Throw( "Modern FFmpeg: couldn't allocate decode buffers" );

		m_iSourceWidth = d.codec->width;
		m_iSourceHeight = d.codec->height;
		RageTextureID actualID = GetID();
		actualID.iMaxSize = min( actualID.iMaxSize, DISPLAY->GetMaxTextureSize() );
		m_iImageWidth = min( m_iSourceWidth, actualID.iMaxSize );
		m_iImageHeight = min( m_iSourceHeight, actualID.iMaxSize );
		m_iTextureWidth = power_of_two( m_iImageWidth );
		m_iTextureHeight = power_of_two( m_iImageHeight );

		CreateTexture();
		CreateFrameRects();
		if( !DecodeNextFrame() ) RageException::Throw( "Modern FFmpeg: no decodable video frames in %s", ID.filename.c_str() );
		UploadFrame();
		Play();
		m_DecoderThread.SetName( ssprintf("FFMpegModern(%s)", Basename(ID.filename).c_str()) );
		m_DecoderThread.Create( DecoderThreadStart, this );
		LOG->Info( "Modern FFmpeg opened %s (%s, %ix%i)", ID.filename.c_str(), decoder->name, m_iSourceWidth, m_iSourceHeight );
	}
	catch(...)
	{
		DestroyTexture();
		delete m_pDecoder;
		m_pDecoder = NULL;
		throw;
	}
}

MovieTexture_FFMpegModern::~MovieTexture_FFMpegModern()
{
	{
		LockMutex lock( m_DecoderMutex );
		m_bQuitDecoder = true;
	}
	if( m_DecoderThread.IsCreated() ) m_DecoderThread.Wait();
	DestroyTexture();
	delete m_pDecoder;
}

void MovieTexture_FFMpegModern::CreateTexture()
{
	if( m_uTexHandle ) return;
	/* The current Windows renderer is OpenGL-only.  Its 32-bit realtime
	 * surface is byte-ordered RGBA on little-endian systems. */
	RageDisplay::PixelFormat format = DISPLAY->FindPixelFormat( 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000, true );
	if( format == RageDisplay::NUM_PIX_FORMATS ) RageException::Throw( "Modern FFmpeg: RGBA textures are unsupported" );
	if( m_pSurface == NULL )
		m_pSurface = CreateSurface( m_iTextureWidth, m_iTextureHeight, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000 );
	if( m_pDecodeSurface == NULL )
		m_pDecodeSurface = CreateSurface( m_iTextureWidth, m_iTextureHeight, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000 );
	memset( m_pSurface->pixels, 0, m_pSurface->pitch * m_pSurface->h );
	memset( m_pDecodeSurface->pixels, 0, m_pDecodeSurface->pitch * m_pDecodeSurface->h );
	m_uTexHandle = DISPLAY->CreateTexture( format, m_pSurface, false );
	if( !m_uTexHandle ) RageException::Throw( "Modern FFmpeg: couldn't create video texture" );
}

void MovieTexture_FFMpegModern::DestroyTexture()
{
	if( m_uTexHandle ) DISPLAY->DeleteTexture( m_uTexHandle );
	m_uTexHandle = 0;
	delete m_pSurface;
	m_pSurface = NULL;
	delete m_pDecodeSurface;
	m_pDecodeSurface = NULL;
}

void MovieTexture_FFMpegModern::Invalidate() { m_uTexHandle = 0; }

bool MovieTexture_FFMpegModern::DecodeNextFrame()
{
	FFMpegModernDecoder &d = *m_pDecoder;
	for( ;; )
	{
		int ret = avcodec_receive_frame( d.codec, d.frame );
		if( ret == 0 )
		{
			m_fPendingTimestamp = d.Timestamp();
			m_bFramePending = true;
			return true;
		}
		if( ret != AVERROR(EAGAIN) && ret != AVERROR_EOF )
			RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg decode failed") );

		av_packet_unref( d.packet );
		ret = av_read_frame( d.format, d.packet );
		if( ret < 0 )
		{
			if( !d.draining )
			{
				d.draining = true;
				avcodec_send_packet( d.codec, NULL );
				continue;
			}
			return false;
		}
		if( d.packet->stream_index != d.streamIndex ) continue;
		ret = avcodec_send_packet( d.codec, d.packet );
		if( ret < 0 && ret != AVERROR(EAGAIN) )
			RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg couldn't submit packet") );
	}
}

void MovieTexture_FFMpegModern::UploadFrame()
{
	CreateTexture();
	ConvertFrame( m_pSurface );
	DISPLAY->UpdateTexture( m_uTexHandle, m_pSurface, 0, 0, m_iImageWidth, m_iImageHeight );
	m_bFramePending = false;
}

void MovieTexture_FFMpegModern::ConvertFrame( RageSurface *surface )
{
	FFMpegModernDecoder &d = *m_pDecoder;
	/* codec->pix_fmt is only a hint until decoding has started.  In particular,
	 * H.264 streams may select their real software pixel format on the first
	 * frame.  Build the converter from the actual AVFrame to avoid swapped or
	 * missing chroma planes (the usual purple/green-video symptom). */
	d.scaler = sws_getCachedContext( d.scaler,
		d.frame->width, d.frame->height, static_cast<AVPixelFormat>(d.frame->format),
		m_iImageWidth, m_iImageHeight, AV_PIX_FMT_RGBA, SWS_BILINEAR,
		NULL, NULL, NULL );
	if( d.scaler == NULL ) RageException::Throw( "Modern FFmpeg: couldn't create pixel converter for decoded frame" );
	uint8_t *destination[4] = { surface->pixels, NULL, NULL, NULL };
	int pitches[4] = { surface->pitch, 0, 0, 0 };
	sws_scale( d.scaler, d.frame->data, d.frame->linesize, 0, d.frame->height, destination, pitches );
}

void MovieTexture_FFMpegModern::Update( float fDeltaTime )
{
	{
		LockMutex lock( m_DecoderMutex );
		if( m_bPlaying ) m_fClock += fDeltaTime * m_fPlaybackRate;
		if( !m_bDecodedFrameReady ) return;
		CreateTexture();
		/* OpenGL calls stay on the gameplay thread.  At most one already-converted
		 * frame is uploaded per update; decoding can never stall notes or input. */
		DISPLAY->UpdateTexture( m_uTexHandle, m_pDecodeSurface, 0, 0, m_iImageWidth, m_iImageHeight );
		m_bDecodedFrameReady = false;
	}
}

void MovieTexture_FFMpegModern::Reload() { SetPosition( static_cast<float>(m_fClock) ); }
void MovieTexture_FFMpegModern::Play() { LockMutex lock(m_DecoderMutex); m_bPlaying = true; }
void MovieTexture_FFMpegModern::Pause() { LockMutex lock(m_DecoderMutex); m_bPlaying = false; }
void MovieTexture_FFMpegModern::SetPlaybackRate( float fRate ) { LockMutex lock(m_DecoderMutex); m_fPlaybackRate = fRate; }

void MovieTexture_FFMpegModern::SetPosition( float fSeconds )
{
	LockMutex lock( m_DecoderMutex );
	if( fSeconds < 0 ) fSeconds = 0;
	m_fClock = fSeconds;
	m_fSeekTarget = fSeconds;
	m_bSeekRequested = true;
	m_bDecodedFrameReady = false;
}

void MovieTexture_FFMpegModern::SeekDecoder( double seconds )
{
	FFMpegModernDecoder &d = *m_pDecoder;
	AVStream *stream = d.format->streams[d.streamIndex];
	int64_t target = av_rescale_q( static_cast<int64_t>(seconds * AV_TIME_BASE), AV_TIME_BASE_Q, stream->time_base );
	if( stream->start_time != AV_NOPTS_VALUE ) target += stream->start_time;
	int ret = av_seek_frame( d.format, d.streamIndex, target, AVSEEK_FLAG_BACKWARD );
	if( ret < 0 ) RageException::Throw( ModernFFmpegError(ret, "Modern FFmpeg seek failed") );
	avcodec_flush_buffers( d.codec );
	d.draining = false;
	m_bFramePending = false;
}

int MovieTexture_FFMpegModern::DecoderThreadStart( void *data )
{
	static_cast<MovieTexture_FFMpegModern *>(data)->DecoderThread();
	return 0;
}

void MovieTexture_FFMpegModern::DecoderThread()
{
	try
	{
		for( ;; )
		{
			bool playing, looping, seek;
			double clock, seekTarget;
			{
				LockMutex lock( m_DecoderMutex );
				if( m_bQuitDecoder ) return;
				playing = m_bPlaying && m_fPlaybackRate != 0;
				looping = m_bLooping;
				clock = m_fClock;
				seek = m_bSeekRequested;
				seekTarget = m_fSeekTarget;
				m_bSeekRequested = false;
			}

			if( seek ) SeekDecoder( seekTarget );
			if( !playing ) { usleep(2000); continue; }

			if( !m_bFramePending && !DecodeNextFrame() )
			{
				if( looping ) { SeekDecoder(0); continue; }
				LockMutex lock( m_DecoderMutex );
				m_bPlaying = false;
				continue;
			}

			/* Video is expendable.  If decoding is late, discard old frames without
			 * converting or uploading them until the decoder catches up. */
			if( m_fPendingTimestamp < clock - 0.10 )
			{
				m_bFramePending = false;
				continue;
			}
			if( m_fPendingTimestamp > clock + 0.01 ) { usleep(2000); continue; }

			bool bufferBusy;
			{
				LockMutex lock( m_DecoderMutex );
				bufferBusy = m_bDecodedFrameReady;
			}
			if( bufferBusy ) { usleep(1000); continue; }

			/* Conversion is intentionally outside the mutex: the gameplay thread
			 * must never wait for a 1080p YUV conversion. */
			ConvertFrame( m_pDecodeSurface );
			m_bFramePending = false;
			{
				LockMutex lock( m_DecoderMutex );
				m_bDecodedFrameReady = true;
			}
		}
	}
	catch( const RageException &e )
	{
		LOG->Warn( "Modern FFmpeg decoder thread stopped: %s", e.what() );
		LockMutex lock( m_DecoderMutex );
		m_bPlaying = false;
	}
}

#endif
