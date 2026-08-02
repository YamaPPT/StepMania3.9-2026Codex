#include "global.h"
#include "ScreenAudioCalibration.h"

#include "ThemeManager.h"
#include "PrefsManager.h"
#include "GameSoundManager.h"
#include "ScreenManager.h"
#include "RageLog.h"
#include "RageDisplay.h"

static const int WARMUP_BEATS = 4;
static const int CALIBRATION_SAMPLES = 24;
static const float BEAT_SECONDS = 0.5f;

ScreenAudioCalibration::ScreenAudioCalibration( CString sName ): Screen(sName)
{
	m_Title.LoadFromFont( THEME->GetPathToF("Common title") );
	m_Title.SetXY( 320, 80 );
	m_Title.SetText( "AUDIO SYNC CALIBRATION" );
	AddChild( &m_Title );

	m_Instructions.LoadFromFont( THEME->GetPathToF("Common normal") );
	m_Instructions.SetXY( 320, 190 );
	m_Instructions.SetZoom( 0.55f );
	m_Instructions.SetText(
		"Listen to the steady beat. After four warm-up beats,\n"
		"press any gameplay button in rhythm with each beat.\n"
		"Do not react to the flash; follow the sound. ESC cancels." );
	AddChild( &m_Instructions );

	m_Status.LoadFromFont( THEME->GetPathToF("Common normal") );
	m_Status.SetXY( 320, 340 );
	m_Status.SetZoom( 0.65f );
	AddChild( &m_Status );

	m_Click.Load( THEME->GetPathToS("Common start") );
	m_fUntilNextBeat = 0.75f;
	m_iBeat = 0;
	m_iLastSampleBeat = -1;
	m_bComplete = false;
	m_fSuggestedOffset = PREFSMAN->m_fGlobalOffsetSeconds;
	m_fStdDev = 0;
	UpdateStatus();
}

void ScreenAudioCalibration::Update( float delta )
{
	Screen::Update( delta );
	if( m_bComplete ) return;
	m_fUntilNextBeat -= delta;
	if( m_fUntilNextBeat <= 0 )
	{
		m_fUntilNextBeat += BEAT_SECONDS;
		m_LastBeatTime.Touch();
		m_Click.Play();
		++m_iBeat;
		UpdateStatus();
	}
}

void ScreenAudioCalibration::Input( const DeviceInput& DeviceI, const InputEventType type,
	const GameInput &GameI, const MenuInput &MenuI, const StyleInput &StyleI )
{
	if( type != IET_FIRST_PRESS ) return;
	if( DeviceI.device == DEVICE_KEYBOARD && DeviceI.button == KEY_ESC )
	{
		SCREENMAN->SetNewScreen( THEME->GetMetric(m_sName,"PrevScreen") );
		return;
	}
	if( m_bComplete )
	{
		if( MenuI.button == MENU_BUTTON_START || DeviceI.button == KEY_ENTER )
		{
			PREFSMAN->SetCurrentSoundDeviceOffset( m_fSuggestedOffset );
			PREFSMAN->SaveGlobalPrefsToDisk();
			LOG->Info( "Audio calibration: saved %+.1f ms for '%s'",
				m_fSuggestedOffset*1000.0f, PREFSMAN->m_sCurrentSoundDeviceName.c_str() );
			SCREENMAN->SetNewScreen( THEME->GetMetric(m_sName,"NextScreen") );
		}
		return;
	}
	if( m_iBeat <= WARMUP_BEATS || m_iLastSampleBeat == m_iBeat ) return;

	RageTimer expected = m_LastBeatTime + SOUND->GetPlayLatency();
	float offset = DeviceI.ts - expected;
	const float nextOffset = offset - BEAT_SECONDS;
	if( fabsf(nextOffset) < fabsf(offset) ) offset = nextOffset;
	if( fabsf(offset) > 0.180f ) return;
	m_iLastSampleBeat = m_iBeat;
	m_Samples.push_back( offset );
	if( (int)m_Samples.size() >= CALIBRATION_SAMPLES ) FinishCalibration();
	else UpdateStatus();
}

void ScreenAudioCalibration::FinishCalibration()
{
	sort( m_Samples.begin(), m_Samples.end() );
	const int trim = 4;
	float mean = 0;
	for( int i=trim; i<(int)m_Samples.size()-trim; ++i ) mean += m_Samples[i];
	const int used = m_Samples.size() - trim*2;
	mean /= used;
	float variance = 0;
	for( int i=trim; i<(int)m_Samples.size()-trim; ++i )
		variance += (m_Samples[i]-mean)*(m_Samples[i]-mean);
	m_fStdDev = sqrtf( variance / used );
	m_fSuggestedOffset = clamp( -mean, -0.250f, 0.250f );
	m_bComplete = true;
	LOG->Info( "Audio calibration: mean=%+.1f ms, stddev=%.1f ms, suggested=%+.1f ms",
		mean*1000.0f, m_fStdDev*1000.0f, m_fSuggestedOffset*1000.0f );
	UpdateStatus();
}

void ScreenAudioCalibration::UpdateStatus()
{
	if( m_bComplete )
	{
		CString quality = m_fStdDev <= 0.035f ? "GOOD" : "UNSTABLE - repeat for better accuracy";
		m_Status.SetText( ssprintf(
			"Device: %s\nSuggested offset: %+.1f ms\nConsistency: %.1f ms (%s)\n\nPress ENTER to save, or ESC to cancel.",
			PREFSMAN->m_sCurrentSoundDeviceName.c_str(), m_fSuggestedOffset*1000.0f,
			m_fStdDev*1000.0f, quality.c_str()) );
	}
	else if( m_iBeat <= WARMUP_BEATS )
		m_Status.SetText( ssprintf("Warm-up beat %d / %d", m_iBeat, WARMUP_BEATS) );
	else
		m_Status.SetText( ssprintf("Samples: %d / %d\nCurrent device offset: %+.1f ms",
			m_Samples.size(), CALIBRATION_SAMPLES, PREFSMAN->m_fGlobalOffsetSeconds*1000.0f) );
}
