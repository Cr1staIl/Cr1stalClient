/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_EMOTICON_H
#define GAME_CLIENT_COMPONENTS_EMOTICON_H
#include <base/vmath.h>

#include <array>

#include <engine/console.h>

#include <game/client/component.h>
#include <game/client/components/tclient/bindwheel.h>
#include <game/client/ui.h>

class CEmoticon : public CComponent
{
	float m_AnimationTime = 0.0f;
	float m_aAnimationTimeEmotes[NUM_EMOTICONS] = {0};
	float m_aAnimationTimeEyeEmotes[NUM_EMOTES] = {0};

	bool m_WasActive;
	bool m_Active;

	vec2 m_SelectorMouse;
	int m_SelectedEmote;
	int m_SelectedEyeEmote;

	CUi::CTouchState m_TouchState;
	bool m_TouchPressedOutside;

	// Cr1stal Client: the second page of the wheel shows the dances of the season (E while the wheel is open)
	bool m_DancePage = false;
	int m_SelectedDance = -1;
	float m_aAnimationTimeDances[32] = {0};
	static void ConDancePage(IConsole::IResult *pResult, void *pUserData);
	void RenderDancePage(vec2 ScreenCenter, const std::array<float, 5> &aAnimationPhase, float ItemAnimationTime, float OuterItemRadius);

	static void ConKeyEmoticon(IConsole::IResult *pResult, void *pUserData);
	static void ConEmote(IConsole::IResult *pResult, void *pUserData);

public:
	CEmoticon();
	int Sizeof() const override { return sizeof(*this); }

	void OnReset() override;
	void OnConsoleInit() override;
	void OnRender() override;
	void OnRelease() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;

	void Emote(int Emoticon);
	void EyeEmote(int EyeEmote);

	bool IsActive() const { return m_Active; }
	// Cr1stal Client: switches the open wheel between the emotes and the dances
	void ToggleDancePage();
	bool IsDancePage() const { return m_Active && m_DancePage; }

	friend class CBindWheel;
};

#endif
