/* Cr1stal Client: the dance that plays on your own tee. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_EMOTEWHEEL_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_EMOTEWHEEL_H

#include <engine/console.h>

#include <game/client/component.h>

// Holds the dance of the season that plays on your own tee. The dances are chosen on the second page of the
// emote wheel (Shift opens the wheel, E switches the page), or with cc_emote <id>. The dance is a picture over
// your own tee, nothing is sent to the game server. Other Cr1stal Client players on the server see it too, it goes
// through the same database as the presence notes (see CCPresence::SendEmote).
class CCEmoteWheel : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnReset() override;
	void OnUpdate() override;

	// plays an emote of the season on your tee (the id of the item, "e_wave")
	void Play(const char *pId);
	void Stop();
	// the emote that plays now and how many seconds ago it began, false when nothing plays
	bool Playing(const char **ppId, float *pSeconds);

private:
	static void ConPlay(IConsole::IResult *pResult, void *pUserData);
	static double Now();

	bool m_KeyChecked = false;
	bool m_Sent = false; // the dance that plays was told to the other Cr1stal Client players
	char m_aPlaying[24] = "";
	double m_PlayStart = 0.0;
};

#endif
