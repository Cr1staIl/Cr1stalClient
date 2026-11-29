/* Cr1stal Client: statistics of your run on the HUD. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_RUNSTATS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_RUNSTATS_H

#include <base/vmath.h>

#include <engine/console.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <cstdint>

// Counts what happens on the way from the start to the finish: the time in freeze, the hooks and the jumps, the speed
// and the way you went. It shows them on the HUD (the place and the size are set in the HUD editor) and for a few
// seconds after the finish, and can write one line about the run in the chat. It only looks at what the server
// already sends about you, it does not change anything in the game.
class CCRunStats : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnReset() override;
	void OnMapLoad() override;
	void OnNewSnapshot() override;
	void OnRender() override;

	// the server said that you finished with this time (milliseconds)
	void OnFinish(int FinishTimeMs);

	// for the HUD editor
	CUIRect GetHudEditorRect() const { return GetRect(true); }
	void RenderPreview() { Render(true); }

private:
	struct SLine
	{
		const char *m_pLabel;
		char m_aValue[48];
		char m_aSample[48]; // the longest this value gets, so the box does not change its size all the time
	};

	static void ConHudEditor(IConsole::IResult *pResult, void *pUserData);

	void StartAttempt(int Tick);
	void Stop();
	int64_t TimeMs() const;
	int BuildLines(SLine *pLines, bool Preview) const;
	CUIRect GetRect(bool ForcePreview) const;
	void Render(bool ForcePreview);
	void WriteToChat() const;

	// what happened on this try
	bool m_Running = false;
	bool m_Finished = false;
	int m_RaceTick = -1; // the tick where the server started the time, -1 if it did not say
	int m_StartTick = 0;
	int m_LastTick = -1;
	int m_Ticks = 0;
	int m_FreezeTicks = 0;
	int m_Hooks = 0;
	int m_HooksCaught = 0;
	int m_Jumps = 0;
	float m_SpeedSum = 0.0f; // speed in tiles per second, summed over the ticks
	float m_MaxSpeed = 0.0f;
	float m_Way = 0.0f; // in tiles
	int m_LastHookState = 0;
	int m_LastJumped = 0;
	vec2 m_LastPos = vec2(0.0f, 0.0f);
	bool m_WasAlive = false;
	int m_FinalTimeMs = 0;
	int64_t m_FinishedAt = 0;
};

#endif
