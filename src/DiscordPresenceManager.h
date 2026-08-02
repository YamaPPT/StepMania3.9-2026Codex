#ifndef DISCORD_PRESENCE_MANAGER_H
#define DISCORD_PRESENCE_MANAGER_H

#include "RageUtil.h"

namespace DiscordPresenceManager
{
	void Initialize();
	void Shutdown();
	void SetScreen( const CString& sScreenName );
	void Update( float fDeltaTime );
}

#endif
