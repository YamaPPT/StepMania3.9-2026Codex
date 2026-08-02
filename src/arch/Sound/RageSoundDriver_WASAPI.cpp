#include "global.h"
#include "RageSoundDriver_WASAPI.h"

#include "RageException.h"
#include "RageLog.h"
#include "RageUtil.h"
#include "PrefsManager.h"

#include <ksmedia.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>

static const int WASAPI_MIX_CHANNELS = 2;

static CString WideToUTF8( const WCHAR *wide )
{
	if( wide == NULL ) return "";
	int bytes = WideCharToMultiByte( CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL );
	if( bytes <= 1 ) return "";
	vector<char> result( bytes );
	WideCharToMultiByte( CP_UTF8, 0, wide, -1, &result[0], bytes, NULL, NULL );
	return CString( &result[0] );
}

static void CheckWASAPIResult( HRESULT hr, const char *operation )
{
	if( FAILED(hr) )
		RageException::ThrowNonfatal( hr_ssprintf(hr, "%s", operation) );
}

class WASAPINotificationClient: public IMMNotificationClient
{
	LONG m_iRefCount;
	RageSound_WASAPI *m_pOwner;
public:
	WASAPINotificationClient( RageSound_WASAPI *owner ): m_iRefCount(1), m_pOwner(owner) { }
	HRESULT STDMETHODCALLTYPE QueryInterface( REFIID iid, void **object )
	{
		if( iid == __uuidof(IUnknown) || iid == __uuidof(IMMNotificationClient) )
		{
			*object = static_cast<IMMNotificationClient *>(this);
			AddRef();
			return S_OK;
		}
		*object = NULL;
		return E_NOINTERFACE;
	}
	ULONG STDMETHODCALLTYPE AddRef() { return InterlockedIncrement(&m_iRefCount); }
	ULONG STDMETHODCALLTYPE Release()
	{
		ULONG count = InterlockedDecrement( &m_iRefCount );
		if( count == 0 ) delete this;
		return count;
	}
	HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged( EDataFlow flow, ERole role, LPCWSTR id )
	{
		/* This driver opens the eConsole endpoint, so ignore duplicate role notifications. */
		if( flow == eRender && role == eConsole && m_pOwner != NULL )
			m_pOwner->RequestDeviceRestart( RageSound_WASAPI::RESTART_DEFAULT_CHANGED );
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE OnDeviceStateChanged( LPCWSTR id, DWORD state ) { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnDeviceAdded( LPCWSTR id ) { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnDeviceRemoved( LPCWSTR id ) { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnPropertyValueChanged( LPCWSTR id, const PROPERTYKEY key ) { return S_OK; }
};

int64_t RageSound_WASAPI::ClockPositionUnlocked() const
{
	if( m_pAudioClock == NULL || m_iClockFrequency == 0 )
		return m_iPositionOffset;
	UINT64 position = 0, qpc = 0;
	if( FAILED(m_pAudioClock->GetPosition(&position, &qpc)) )
		return m_iPositionOffset;
	return m_iPositionOffset + (int64_t) ((position / m_iClockFrequency) * m_iSampleRate +
		(position % m_iClockFrequency) * m_iSampleRate / m_iClockFrequency);
}

int64_t RageSound_WASAPI::ClockPosition() const
{
	LockMutex lock( m_DeviceMutex );
	return ClockPositionUnlocked();
}

void RageSound_WASAPI::RequestDeviceRestart( RestartReason reason )
{
	InterlockedExchange( &m_iRestartReason, reason );
	InterlockedExchange( &m_iRestartRequested, 1 );
	if( m_hBufferEvent != NULL ) SetEvent( m_hBufferEvent );
}

void RageSound_WASAPI::CloseAudioStream()
{
	if( m_pAudioClient != NULL ) m_pAudioClient->Stop();
	if( m_pAudioClock != NULL ) { m_pAudioClock->Release(); m_pAudioClock = NULL; }
	if( m_pRenderClient != NULL ) { m_pRenderClient->Release(); m_pRenderClient = NULL; }
	if( m_pAudioClient != NULL ) { m_pAudioClient->Release(); m_pAudioClient = NULL; }
	if( m_pDevice != NULL ) { m_pDevice->Release(); m_pDevice = NULL; }
	m_iClockFrequency = 0;
}

void RageSound_WASAPI::OpenAudioStream( bool initial )
{
	const int64_t resumePosition = ClockPositionUnlocked();
	CloseAudioStream();

	WAVEFORMATEX *format = NULL;
	try
	{
		CheckWASAPIResult( m_pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &m_pDevice),
			"WASAPI default output device failed" );
		LPWSTR deviceID = NULL;
		CString id, name;
		if( SUCCEEDED(m_pDevice->GetId(&deviceID)) )
		{
			id = WideToUTF8( deviceID );
			CoTaskMemFree( deviceID );
		}
		IPropertyStore *properties = NULL;
		if( SUCCEEDED(m_pDevice->OpenPropertyStore(STGM_READ, &properties)) )
		{
			PROPVARIANT value;
			PropVariantInit( &value );
			if( SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &value)) && value.vt == VT_LPWSTR )
				name = WideToUTF8( value.pwszVal );
			PropVariantClear( &value );
			properties->Release();
		}
		if( name.empty() ) name = id;
		PREFSMAN->SetCurrentSoundDevice( id, name );
		CheckWASAPIResult( m_pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL,
			(void **) &m_pAudioClient), "WASAPI audio client activation failed" );
		CheckWASAPIResult( m_pAudioClient->GetMixFormat(&format), "WASAPI mix format query failed" );

		const int newSampleRate = format->nSamplesPerSec;
		const int newChannels = format->nChannels;
		bool newFloatOutput = false;
		if( newChannels < WASAPI_MIX_CHANNELS )
			RageException::ThrowNonfatal( "WASAPI output has fewer than two channels" );
		if( format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && format->wBitsPerSample == 32 )
			newFloatOutput = true;
		else if( format->wFormatTag == WAVE_FORMAT_PCM && format->wBitsPerSample == 16 )
			newFloatOutput = false;
		else if( format->wFormatTag == WAVE_FORMAT_EXTENSIBLE )
		{
			WAVEFORMATEXTENSIBLE *ext = (WAVEFORMATEXTENSIBLE *) format;
			if( IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) && format->wBitsPerSample == 32 )
				newFloatOutput = true;
			else if( !(IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_PCM) && format->wBitsPerSample == 16) )
				RageException::ThrowNonfatal( "WASAPI mix format is not float32 or PCM16" );
		}
		else
			RageException::ThrowNonfatal( "WASAPI mix format is unsupported" );

		if( !initial && m_iSampleRate != 0 && newSampleRate != m_iSampleRate )
			RageException::ThrowNonfatal( "WASAPI replacement device sample rate changed from %d to %d Hz",
				m_iSampleRate, newSampleRate );

		REFERENCE_TIME defaultPeriod = 0, minimumPeriod = 0;
		CheckWASAPIResult( m_pAudioClient->GetDevicePeriod(&defaultPeriod, &minimumPeriod),
			"WASAPI device period query failed" );
		CheckWASAPIResult( m_pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED,
			AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST,
			defaultPeriod * 2, 0, format, NULL), "WASAPI shared initialization failed" );
		CoTaskMemFree( format ); format = NULL;
		CheckWASAPIResult( m_pAudioClient->SetEventHandle(m_hBufferEvent), "WASAPI event registration failed" );
		CheckWASAPIResult( m_pAudioClient->GetBufferSize(&m_iBufferFrames), "WASAPI buffer size query failed" );
		CheckWASAPIResult( m_pAudioClient->GetService(__uuidof(IAudioRenderClient),
			(void **) &m_pRenderClient), "WASAPI render client failed" );
		CheckWASAPIResult( m_pAudioClient->GetService(__uuidof(IAudioClock),
			(void **) &m_pAudioClock), "WASAPI audio clock failed" );
		CheckWASAPIResult( m_pAudioClock->GetFrequency(&m_iClockFrequency), "WASAPI clock frequency failed" );

		m_iSampleRate = newSampleRate;
		m_iChannels = newChannels;
		m_bFloatOutput = newFloatOutput;
		m_iPositionOffset = resumePosition;
		m_MixBuffer.resize( m_iBufferFrames * WASAPI_MIX_CHANNELS );

		BYTE *data = NULL;
		CheckWASAPIResult( m_pRenderClient->GetBuffer(m_iBufferFrames, &data), "WASAPI initial buffer failed" );
		CheckWASAPIResult( m_pRenderClient->ReleaseBuffer(m_iBufferFrames, AUDCLNT_BUFFERFLAGS_SILENT),
			"WASAPI initial silence failed" );
		CheckWASAPIResult( m_pAudioClient->Start(), "WASAPI stream start failed" );
		LOG->Info( "WASAPI: %s, %d Hz, %s, %d channels, period=%.2f ms, buffer=%u frames (%.2f ms)",
			initial ? "opened" : "reconnected", m_iSampleRate,
			m_bFloatOutput ? "float32" : "PCM16", m_iChannels, defaultPeriod / 10000.0f,
			m_iBufferFrames, m_iBufferFrames * 1000.0f / m_iSampleRate );
	}
	catch(...)
	{
		if( format != NULL ) CoTaskMemFree( format );
		CloseAudioStream();
		m_iPositionOffset = resumePosition;
		throw;
	}
}

int RageSound_WASAPI::MixerThreadStart( void *p )
{
	((RageSound_WASAPI *) p)->MixerThread();
	return 0;
}

void RageSound_WASAPI::MixerThread()
{
	HRESULT comResult = CoInitializeEx( NULL, COINIT_MULTITHREADED );
	if( !SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL) )
		SetThreadPriority( GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL );

	while( !m_bShutdown )
	{
		if( InterlockedExchange(&m_iRestartRequested, 0) )
		{
			const LONG reason = InterlockedExchange( &m_iRestartReason, 0 );
			const char *reasonText = reason == RESTART_DEFAULT_CHANGED ? "default device changed" :
				reason == RESTART_EVENT_TIMEOUT ? "render event timeout" :
				reason == RESTART_PADDING_ERROR ? "padding query failed" :
				reason == RESTART_BUFFER_ERROR ? "render buffer failed" :
				reason == RESTART_RELEASE_ERROR ? "render buffer release failed" : "unknown";
			LOG->Info( "WASAPI: restart requested (%s)", reasonText );
			LockMutex lock( m_DeviceMutex );
			try { OpenAudioStream(false); }
			catch( const RageException &e )
			{
				LOG->Warn( "WASAPI: reconnect failed: %s; retrying", e.what() );
				InterlockedExchange( &m_iRestartRequested, 1 );
			}
			if( m_iRestartRequested ) Sleep(1000);
			continue;
		}

		DWORD waitResult = WaitForSingleObject( m_hBufferEvent, 1000 );
		if( m_bShutdown ) break;
		if( waitResult != WAIT_OBJECT_0 ) { RequestDeviceRestart(RESTART_EVENT_TIMEOUT); continue; }

		LockMutex lock( m_DeviceMutex );
		if( m_pAudioClient == NULL || m_pRenderClient == NULL ) { RequestDeviceRestart(RESTART_BUFFER_ERROR); continue; }
		UINT32 padding = 0;
		if( FAILED(m_pAudioClient->GetCurrentPadding(&padding)) || padding > m_iBufferFrames )
			{ RequestDeviceRestart(RESTART_PADDING_ERROR); continue; }
		/* A newly primed stream can legitimately report a completely full buffer. */
		if( padding == m_iBufferFrames ) continue;
		UINT32 available = m_iBufferFrames - padding;
		BYTE *data = NULL;
		if( FAILED(m_pRenderClient->GetBuffer(available, &data)) ) { RequestDeviceRestart(RESTART_BUFFER_ERROR); continue; }

		const int64_t currentFrame = ClockPositionUnlocked();
		Mix( &m_MixBuffer[0], available, currentFrame + padding, currentFrame );
		if( m_bFloatOutput )
		{
			float *output = (float *) data;
			for( UINT32 frame = 0; frame < available; ++frame )
			{
				output[frame*m_iChannels] = m_MixBuffer[frame*2] / 32768.0f;
				output[frame*m_iChannels+1] = m_MixBuffer[frame*2+1] / 32768.0f;
				for( int channel = 2; channel < m_iChannels; ++channel ) output[frame*m_iChannels+channel] = 0.0f;
			}
		}
		else
		{
			int16_t *output = (int16_t *) data;
			for( UINT32 frame = 0; frame < available; ++frame )
			{
				output[frame*m_iChannels] = m_MixBuffer[frame*2];
				output[frame*m_iChannels+1] = m_MixBuffer[frame*2+1];
				for( int channel = 2; channel < m_iChannels; ++channel ) output[frame*m_iChannels+channel] = 0;
			}
		}
		if( FAILED(m_pRenderClient->ReleaseBuffer(available, 0)) ) RequestDeviceRestart(RESTART_RELEASE_ERROR);
	}
	if( SUCCEEDED(comResult) ) CoUninitialize();
}

RageSound_WASAPI::RageSound_WASAPI(): m_DeviceMutex("WASAPI device")
{
	m_pEnumerator = NULL; m_pDevice = NULL; m_pAudioClient = NULL;
	m_pRenderClient = NULL; m_pAudioClock = NULL; m_pNotificationClient = NULL;
	m_hBufferEvent = NULL; m_bShutdown = false; m_bCOMInitialized = false;
	m_iBufferFrames = 0; m_iClockFrequency = 0; m_iSampleRate = 0;
	m_iChannels = 0; m_bFloatOutput = false; m_iPositionOffset = 0; m_iRestartRequested = 0; m_iRestartReason = 0;
	try
	{
		HRESULT hr = CoInitializeEx( NULL, COINIT_MULTITHREADED );
		if( SUCCEEDED(hr) ) m_bCOMInitialized = true;
		else if( hr != RPC_E_CHANGED_MODE ) CheckWASAPIResult( hr, "WASAPI CoInitializeEx failed" );
		CheckWASAPIResult( CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL,
			__uuidof(IMMDeviceEnumerator), (void **) &m_pEnumerator), "WASAPI device enumerator failed" );
		m_hBufferEvent = CreateEvent( NULL, FALSE, FALSE, NULL );
		if( m_hBufferEvent == NULL ) RageException::ThrowNonfatal( werr_ssprintf(GetLastError(), "WASAPI CreateEvent failed") );
		OpenAudioStream( true );
		SetDecodeBufferSize( 16384 );
		StartDecodeThread();
		m_pNotificationClient = new WASAPINotificationClient( this );
		CheckWASAPIResult( m_pEnumerator->RegisterEndpointNotificationCallback(m_pNotificationClient),
			"WASAPI notification registration failed" );
		m_MixingThread.SetName( "WASAPI mixer" );
		m_MixingThread.Create( MixerThreadStart, this );
	}
	catch(...) { ReleaseResources(); throw; }
}

RageSound_WASAPI::~RageSound_WASAPI()
{
	m_bShutdown = true;
	if( m_pEnumerator != NULL && m_pNotificationClient != NULL )
		m_pEnumerator->UnregisterEndpointNotificationCallback( m_pNotificationClient );
	if( m_hBufferEvent != NULL ) SetEvent( m_hBufferEvent );
	if( m_MixingThread.IsCreated() ) m_MixingThread.Wait();
	ReleaseResources();
}

void RageSound_WASAPI::ReleaseResources()
{
	{ LockMutex lock(m_DeviceMutex); CloseAudioStream(); }
	if( m_pNotificationClient != NULL ) { m_pNotificationClient->Release(); m_pNotificationClient = NULL; }
	if( m_pEnumerator != NULL ) { m_pEnumerator->Release(); m_pEnumerator = NULL; }
	if( m_hBufferEvent != NULL ) { CloseHandle(m_hBufferEvent); m_hBufferEvent = NULL; }
	if( m_bCOMInitialized ) { CoUninitialize(); m_bCOMInitialized = false; }
}

void RageSound_WASAPI::SetupDecodingThread() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); }
int64_t RageSound_WASAPI::GetPosition( const RageSoundBase *snd ) const { return ClockPosition(); }
float RageSound_WASAPI::GetPlayLatency() const { return m_iSampleRate ? m_iBufferFrames / (float)m_iSampleRate : 0; }
int RageSound_WASAPI::GetSampleRate( int rate ) const { return m_iSampleRate; }
