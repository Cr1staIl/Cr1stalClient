/* Cr1stal Client version. Shown as MAJOR.MINOR.BUILD, for example 2.00.75.
   MAJOR grows with every global update (MINOR then starts again at 0), MINOR with every other update.
   BUILD is the number of the build, written by the GitHub build workflows (0 for local builds). */
#ifndef GAME_CLIENT_CCLIENT_VERSION_H
#define GAME_CLIENT_CCLIENT_VERSION_H

#define CCLIENT_VERSION_MAJOR 2
#define CCLIENT_VERSION_MINOR 1
#define CCLIENT_BUILD 0

#include <cstdio>

// the version as text, "2.00.75"
inline const char *CClientVersionString()
{
	static char s_aVersion[32] = "";
	if(!s_aVersion[0])
		std::snprintf(s_aVersion, sizeof(s_aVersion), "%d.%02d.%d", CCLIENT_VERSION_MAJOR, CCLIENT_VERSION_MINOR, (int)CCLIENT_BUILD);
	return s_aVersion;
}

#endif
