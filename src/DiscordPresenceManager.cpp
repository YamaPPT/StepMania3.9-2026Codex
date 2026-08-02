#include "global.h"
#include "DiscordPresenceManager.h"

#include "Difficulty.h"
#include "GameState.h"
#include "RageLog.h"
#include "Song.h"
#include "Steps.h"
#include "discord_rpc.h"

#include <ctime>

namespace
{
const char* DISCORD_APPLICATION_ID = "815865125927256074";

bool g_bInitialized = false;
CString g_sScreenName;
CString g_sLastDetails;
CString g_sLastState;
float g_fUpdateTimer = 0;
int64_t g_iSessionStart = 0;

void DiscordReady( const DiscordUser* pUser )
{
	if( LOG && pUser )
		LOG->Info( "Discord Rich Presence connected as %s", pUser->username );
}

void DiscordDisconnected( int iErrorCode, const char* sMessage )
{
	if( LOG )
		LOG->Warn( "Discord Rich Presence disconnected (%d): %s", iErrorCode, sMessage ? sMessage : "" );
}

void DiscordError( int iErrorCode, const char* sMessage )
{
	if( LOG )
		LOG->Warn( "Discord Rich Presence error (%d): %s", iErrorCode, sMessage ? sMessage : "" );
}

bool ScreenContains( const char* sText )
{
	return g_sScreenName.find( sText ) != CString::npos;
}

void BuildPresence( CString& sDetails, CString& sState )
{
	Song* pSong = GAMESTATE ? GAMESTATE->m_pCurSong : NULL;

	if( ScreenContains("ScreenGameplay") )
	{
		sDetails = pSong ? "Playing: " + pSong->GetFullDisplayTitle() : "Playing";
		sState = pSong ? pSong->GetTranslitArtist() : "In gameplay";

		if( GAMESTATE )
		{
			PlayerNumber pn = GAMESTATE->GetFirstHumanPlayer();
			if( pn != PLAYER_INVALID && GAMESTATE->m_pCurSteps[pn] )
				sState += " | " + DifficultyToString( GAMESTATE->m_pCurSteps[pn]->GetDifficulty() );
		}
	}
	else if( ScreenContains("SelectMusic") )
	{
		sDetails = "Choosing a song";
		sState = pSong ? pSong->GetFullDisplayTitle() : "Browsing the music wheel";
	}
	else if( ScreenContains("Evaluation") )
	{
		sDetails = "Viewing results";
		sState = pSong ? pSong->GetFullDisplayTitle() : "Stage complete";
	}
	else if( ScreenContains("ScreenEdit") )
	{
		sDetails = "Editing a chart";
		sState = pSong ? pSong->GetFullDisplayTitle() : "In the editor";
	}
	else if( ScreenContains("Options") || ScreenContains("MapControllers") )
	{
		sDetails = "Changing settings";
		sState = "StepMania3.9(2026Codex\xE7\x89\x88) v0.1";
	}
	else
	{
		sDetails = "In the menus";
		sState = "StepMania3.9(2026Codex\xE7\x89\x88) v0.1";
	}
}

void RefreshPresence( bool bForce )
{
	if( !g_bInitialized )
		return;

	CString sDetails, sState;
	BuildPresence( sDetails, sState );
	if( !bForce && sDetails == g_sLastDetails && sState == g_sLastState )
		return;

	g_sLastDetails = sDetails;
	g_sLastState = sState;

	DiscordRichPresence Presence;
	memset( &Presence, 0, sizeof(Presence) );
	Presence.details = g_sLastDetails.c_str();
	Presence.state = g_sLastState.c_str();
	Presence.startTimestamp = g_iSessionStart;
	Discord_UpdatePresence( &Presence );
}
}

namespace DiscordPresenceManager
{
void Initialize()
{
	if( g_bInitialized )
		return;

	DiscordEventHandlers Handlers;
	memset( &Handlers, 0, sizeof(Handlers) );
	Handlers.ready = DiscordReady;
	Handlers.disconnected = DiscordDisconnected;
	Handlers.errored = DiscordError;
	Discord_Initialize( DISCORD_APPLICATION_ID, &Handlers, 0, NULL );
	g_iSessionStart = (int64_t)time(NULL);
	g_bInitialized = true;
	RefreshPresence( true );
}

void Shutdown()
{
	if( !g_bInitialized )
		return;
	Discord_ClearPresence();
	Discord_Shutdown();
	g_bInitialized = false;
}

void SetScreen( const CString& sScreenName )
{
	g_sScreenName = sScreenName;
	RefreshPresence( true );
}

void Update( float fDeltaTime )
{
	if( !g_bInitialized )
		return;
	Discord_RunCallbacks();
	g_fUpdateTimer += fDeltaTime;
	if( g_fUpdateTimer >= 2.0f )
	{
		g_fUpdateTimer = 0;
		RefreshPresence( false );
	}
}
}
