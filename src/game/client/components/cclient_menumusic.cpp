/* Cr1stal Client: the soundtrack of the main menu. Based on DDNet, see licence.txt. */
#include "cclient_menumusic.h"

#include "cclient_neon.h"
#include "sounds.h"

#include <base/log.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/shared/config.h>
#include <engine/sound.h>

#include <game/client/gameclient.h>

#include <algorithm>

bool CCMenuMusic::Replaces()
{
	return g_Config.m_CcMenuMusic != 0 && CCNeon::On();
}

// the channel of the map sounds is only used in a game, so the menu borrows it: it has no volume of its own
// to multiply with (the channels of the background music and of the game sounds are 30% loud by default)
void CCMenuMusic::RestoreChannel()
{
	if(!m_Boosted)
		return;
	m_Boosted = false;
	Sound()->SetChannel(CSounds::CHN_MAPSOUND, g_Config.m_SndMapVolume / 100.0f, 1.0f);
}

void CCMenuMusic::Stop()
{
	if(m_Sample >= 0)
		Sound()->Stop(m_Sample);
	m_Playing = false;
	m_Current = 0.0f;
	RestoreChannel();
}

void CCMenuMusic::OnShutdown()
{
	Stop();
	if(m_Sample >= 0)
	{
		Sound()->UnloadSample(m_Sample);
		m_Sample = -1;
	}
}

void CCMenuMusic::OnUpdate()
{
	const int64_t Now = time_get();
	const float Delta = m_LastTime ? std::clamp((float)(Now - m_LastTime) / (float)time_freq(), 0.0f, 0.1f) : 0.0f;
	m_LastTime = Now;

	// a game started: the map sounds have their channel back at once
	if(m_Boosted && Client()->State() != IClient::STATE_OFFLINE)
		RestoreChannel();

	const bool Want = Replaces() && g_Config.m_SndEnable && Sound()->IsSoundEnabled() && Client()->State() == IClient::STATE_OFFLINE;
	if(!Want && !m_Playing)
		return;

	// fade: a bit more than a second to come in, quicker to go out
	const float Target = Want ? std::clamp(g_Config.m_CcMenuMusicVolume / 100.0f, 0.0f, 1.0f) : 0.0f;
	const float Step = Delta * (Want ? 0.8f : 1.6f);
	if(m_Current < Target)
		m_Current = std::min(Target, m_Current + Step);
	else
		m_Current = std::max(Target, m_Current - Step);

	if(Want && !m_Playing)
	{
		if(m_Sample < 0 && !m_LoadTried)
		{
			m_LoadTried = true;
			m_Sample = Sound()->LoadOpus("audio/cclient_menu.opus");
			if(m_Sample < 0)
				log_error("cclient/menumusic", "Could not load audio/cclient_menu.opus, the main menu stays quiet");
		}
		if(m_Sample < 0)
			return;
		Sound()->SetChannel(CSounds::CHN_MAPSOUND, 1.0f, 0.0f);
		m_Boosted = true;
		m_Voice = Sound()->Play(CSounds::CHN_MAPSOUND, m_Sample, ISound::FLAG_LOOP, m_Current);
		m_Playing = true;
	}
	else if(m_Playing && !Sound()->IsPlaying(m_Sample))
	{
		// something stopped all sounds (a game started, the sound was restarted)
		m_Playing = false;
		if(!Want)
			m_Current = 0.0f;
		return;
	}

	if(m_Playing)
	{
		Sound()->SetVoiceVolume(m_Voice, m_Current);
		if(!Want && m_Current <= 0.001f)
			Stop();
	}
}
