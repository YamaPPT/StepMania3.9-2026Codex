#ifndef RAGE_SOUND_DRIVER_WASAPI_H
#define RAGE_SOUND_DRIVER_WASAPI_H

#include "RageSoundDriver_Generic_Software.h"
#include "RageThreads.h"

#include <mmdeviceapi.h>
#include <audioclient.h>
#include <vector>

class RageSound_WASAPI: public RageSound_Generic_Software
{
	IMMDeviceEnumerator *m_pEnumerator;
	IMMDevice *m_pDevice;
	IAudioClient *m_pAudioClient;
	IAudioRenderClient *m_pRenderClient;
	IAudioClock *m_pAudioClock;
	IMMNotificationClient *m_pNotificationClient;
	HANDLE m_hBufferEvent;
	RageThread m_MixingThread;
	mutable RageMutex m_DeviceMutex;
	bool m_bShutdown;
	bool m_bCOMInitialized;
	UINT32 m_iBufferFrames;
	UINT64 m_iClockFrequency;
	int m_iSampleRate;
	int m_iChannels;
	bool m_bFloatOutput;
	std::vector<int16_t> m_MixBuffer;
	int64_t m_iPositionOffset;
	volatile LONG m_iRestartRequested;
	volatile LONG m_iRestartReason;

	static int MixerThreadStart( void *p );
	void MixerThread();
	void OpenAudioStream( bool initial );
	void CloseAudioStream();
	void ReleaseResources();
	int64_t ClockPositionUnlocked() const;
	int64_t ClockPosition() const;

protected:
	void SetupDecodingThread();

public:
	enum RestartReason { RESTART_DEFAULT_CHANGED=1, RESTART_EVENT_TIMEOUT, RESTART_PADDING_ERROR, RESTART_BUFFER_ERROR, RESTART_RELEASE_ERROR };
	RageSound_WASAPI();
	virtual ~RageSound_WASAPI();

	int64_t GetPosition( const RageSoundBase *snd ) const;
	float GetPlayLatency() const;
	int GetSampleRate( int rate ) const;
	void RequestDeviceRestart( RestartReason reason );
};

#endif
