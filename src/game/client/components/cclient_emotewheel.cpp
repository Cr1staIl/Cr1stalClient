/* Cr1stal Client: the dance that plays on your own tee. Based on DDNet, see licence.txt. */
#include "cclient_emotewheel.h"

#include "binds.h"
#include "cclient_cosmetics.h"
#include "cclient_presence.h"
#include "cclient_season.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/shared/config.h>

#include <game/client/gameclient.h>

double CCEmoteWheel::Now()
{
	return (double)time_get() / (double)time_freq();
}

void CCEmoteWheel::OnConsoleInit()
{
	Console()->Register("cc_emote", "s[id]", CFGFLAG_CLIENT, ConPlay, this, "Play a dance of the season on your tee (for example cc_emote e_wave)");
}

void CCEmoteWheel::OnReset()
{
	m_aPlaying[0] = '\0';
}

void CCEmoteWheel::ConPlay(IConsole::IResult *pResult, void *pUserData)
{
	((CCEmoteWheel *)pUserData)->Play(pResult->GetString(0));
}

void CCEmoteWheel::Play(const char *pId)
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	const CCSeason &Season = GameClient()->m_CSeason;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat != CCSeason::CAT_EMOTE || str_comp(Item.m_pId, pId) != 0)
			continue;
		if(str_comp(pId, "e_none") == 0 || !Season.Owned(Item) || CCCosmetics::EmoteLength(pId) <= 0.0f)
			return;
		str_copy(m_aPlaying, Item.m_pId);
		m_PlayStart = Now();
		m_Sent = true;
		GameClient()->m_CPresence.SendEmote(Item.m_pId);
		return;
	}
}

void CCEmoteWheel::Stop()
{
	m_aPlaying[0] = '\0';
	if(m_Sent)
	{
		m_Sent = false;
		GameClient()->m_CPresence.SendEmote(nullptr);
	}
}

bool CCEmoteWheel::Playing(const char **ppId, float *pSeconds)
{
	if(m_aPlaying[0] == '\0')
		return false;
	const float T = (float)(Now() - m_PlayStart);
	if(T < 0.0f || T >= CCCosmetics::EmoteLength(m_aPlaying))
	{
		m_aPlaying[0] = '\0';
		return false;
	}
	*ppId = m_aPlaying;
	*pSeconds = T;
	return true;
}

void CCEmoteWheel::OnUpdate()
{
	// a dance that ran to its end takes its note away
	if(m_Sent)
	{
		const char *pId;
		float Seconds;
		if(!Playing(&pId, &Seconds))
			Stop();
	}
	// The key E switches the emote wheel to the dances. It is given once, and only when it is free (or when the
	// first version of the client gave it to the old dance wheel). Not before the first update: the config with
	// the binds of the player is read after the components start.
	if(!m_KeyChecked)
	{
		m_KeyChecked = true;
		if(!g_Config.m_CcDanceKeySet)
		{
			g_Config.m_CcDanceKeySet = 1;
			g_Config.m_CcEmoteKeySet = 0;
			const char *pBound = GameClient()->m_Binds.Get(KEY_E, 0);
			if(pBound[0] == '\0' || str_comp(pBound, "+ccemote") == 0)
				GameClient()->m_Binds.Bind(KEY_E, "cc_dancepage");
		}
	}
}
