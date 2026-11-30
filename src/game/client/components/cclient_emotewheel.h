/* Cr1stal Client: the second wheel of emotes (cosmetic emotes of the season). Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_EMOTEWHEEL_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_EMOTEWHEEL_H

#include <base/vmath.h>

#include <engine/console.h>
#include <engine/input.h>

#include <game/client/component.h>

// A wheel with the emotes of the season, the second page of emotes: hold the key (E when it is free), move the
// mouse to an emote, let go. The standard wheel stays on Shift. The emote plays on your own tee only, it is a
// picture, nothing is sent to the server.
class CCEmoteWheel : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnReset() override;
	void OnRelease() override;
	void OnUpdate() override;
	void OnRender() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;

	bool IsActive() const { return m_Active; }
	// plays an emote of the season on your tee (the id of the item, "e_wave")
	void Play(const char *pId);
	void Stop();
	// the emote that plays now and how many seconds ago it began, false when nothing plays
	bool Playing(const char **ppId, float *pSeconds);

private:
	static void ConKey(IConsole::IResult *pResult, void *pUserData);
	static void ConPlay(IConsole::IResult *pResult, void *pUserData);
	static double Now();

	bool m_Active = false;
	bool m_WasActive = false;
	bool m_KeyChecked = false;
	float m_Anim = 0.0f;
	vec2 m_SelectorMouse = vec2(0.0f, 0.0f);
	int m_Selected = -1; // index of the item in the catalog

	char m_aPlaying[24] = "";
	double m_PlayStart = 0.0;
};

#endif
