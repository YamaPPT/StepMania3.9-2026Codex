#ifndef RAGEMOVIETEXTURE_FFMPEG_MODERN_H
#define RAGEMOVIETEXTURE_FFMPEG_MODERN_H

#include "MovieTexture.h"
#include "RageThreads.h"

class FFMpegModernDecoder;
struct RageSurface;

/* Modern FFmpeg backend.  The legacy backend remains a separate driver. */
class MovieTexture_FFMpegModern: public RageMovieTexture
{
public:
	MovieTexture_FFMpegModern( RageTextureID ID );
	virtual ~MovieTexture_FFMpegModern();

	virtual void Update( float fDeltaTime );
	virtual void Reload();
	virtual void Invalidate();
	virtual unsigned GetTexHandle() const { return m_uTexHandle; }
	virtual void Play();
	virtual void Pause();
	virtual void SetPosition( float fSeconds );
	virtual void SetPlaybackRate( float fRate );
	virtual bool IsPlaying() const { return m_bPlaying; }
	virtual void SetLooping( bool looping=true ) { m_bLooping = looping; }

private:
	FFMpegModernDecoder *m_pDecoder;
	RageSurface *m_pSurface;
	RageSurface *m_pDecodeSurface;
	unsigned m_uTexHandle;
	bool m_bPlaying;
	bool m_bLooping;
	bool m_bFramePending;
	bool m_bDecodedFrameReady;
	bool m_bQuitDecoder;
	bool m_bSeekRequested;
	float m_fPlaybackRate;
	double m_fClock;
	double m_fPendingTimestamp;
	double m_fSeekTarget;
	RageMutex m_DecoderMutex;
	RageThread m_DecoderThread;

	void CreateTexture();
	void DestroyTexture();
	void UploadFrame();
	void ConvertFrame( RageSurface *surface );
	bool DecodeNextFrame();
	void DecoderThread();
	static int DecoderThreadStart( void *data );
	void SeekDecoder( double seconds );
};

#endif
