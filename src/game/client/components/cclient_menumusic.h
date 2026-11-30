/* Cr1stal Client: the soundtrack of the main menu. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_MENUMUSIC_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_MENUMUSIC_H

#include <engine/sound.h>

#include <game/client/component.h>

// A loop that plays while the menu is on screen: it fades in when the menu opens and out when a game starts.
class CCMenuMusic : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnUpdate() override;
	void OnShutdown() override;

	// the menu of the new design has its own music, so the one of DDNet stays quiet
	static bool Replaces();

private:
	int m_Sample = -1;
	bool m_LoadTried = false;
	bool m_Playing = false;
	bool m_Boosted = false; // the channel of the soundtrack was set to full volume
	float m_Current = 0.0f;
	ISound::CVoiceHandle m_Voice;
	int64_t m_LastTime = 0;

	void Stop();
	void RestoreChannel();
};

#endif
