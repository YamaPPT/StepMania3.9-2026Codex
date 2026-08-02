#ifndef SCREEN_AUDIO_CALIBRATION_H
#define SCREEN_AUDIO_CALIBRATION_H

#include "Screen.h"
#include "BitmapText.h"
#include "RageSound.h"
#include "RageTimer.h"

class ScreenAudioCalibration: public Screen
{
	BitmapText m_Title;
	BitmapText m_Instructions;
	BitmapText m_Status;
	RageSound m_Click;
	RageTimer m_LastBeatTime;
	float m_fUntilNextBeat;
	int m_iBeat;
	int m_iLastSampleBeat;
	bool m_bComplete;
	float m_fSuggestedOffset;
	float m_fStdDev;
	vector<float> m_Samples;

	void FinishCalibration();
	void UpdateStatus();
public:
	ScreenAudioCalibration( CString sName );
	virtual void Update( float delta );
	virtual void Input( const DeviceInput& DeviceI, const InputEventType type,
		const GameInput &GameI, const MenuInput &MenuI, const StyleInput &StyleI );
};

#endif
