/* Cr1stal Client: tools for the binds (hold or toggle, conflicts) and the sensitivity converter. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_BINDTOOLS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_BINDTOOLS_H

#include <engine/console.h>

#include <game/client/component.h>
#include <game/client/components/binds.h>

#include <string>
#include <vector>

class CCBindTools : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnReset() override;
	void OnStateChange(int NewState, int OldState) override;

	// ----- hold or toggle -----
	// A key in toggle mode is bound to "cc_toggle +hook": the first press holds the action, the next press lets it go.
	static constexpr const char *TOGGLE_PREFIX = "cc_toggle ";
	// the action of a toggle bind ("+hook" of "cc_toggle +hook"), nullptr when the bind is no toggle
	static const char *ToggleInner(const char *pBind);
	// only single actions that are held ("+hook", "+fire", "+left") can be toggled
	static bool CanToggle(const char *pCommand);
	// lets go of every action that a toggle holds now
	void ReleaseToggles();

	// ----- conflicts -----
	struct SIssue
	{
		bool m_Serious;
		std::string m_Text;
	};
	// looks through all binds: keys that also fire the bind of a modifier, actions without a key, unknown commands
	void FindIssues(std::vector<SIssue> &vOut, const std::vector<std::pair<std::string, std::string>> &vEssential);
	// remembers that a key that was in use got a new bind, for the warning with the undo button
	void NoteOverride(const CBindSlot &Slot, const char *pOldCommand, const char *pNewLabel);
	bool HasOverride() const { return m_HasOverride; }
	const char *OverrideText() const { return m_aOverrideText; }
	void UndoOverride();
	void ClearOverride() { m_HasOverride = false; }

	// ----- sensitivity -----
	// cm of mouse way for one turn (or across the screen for osu!) in the other game
	static double OtherGameCm(int Game, double Sens, int Dpi, double ScreenWidthPx);
	// the cm/360 of DDNet with the given sensitivity: a full circle of the cursor at its maximum distance
	double DDNetCm360(double Sens, int Dpi) const;
	// the DDNet sensitivity that gives the same feel as the other game
	double DDNetSensFor(int Game, double Sens, int Dpi, double ScreenWidthPx) const;
	// the sensitivity DDNet uses now (dyncam has its own when it is set)
	int CurrentSens() const;
	void ApplySens(int Sens);
	float AimRadius() const;

private:
	static void ConToggle(IConsole::IResult *pResult, void *pUserData);

	std::vector<std::string> m_vHeld;

	bool m_HasOverride = false;
	CBindSlot m_OverrideSlot = EMPTY_BIND_SLOT;
	std::string m_OverrideOld;
	std::string m_OverrideNew;
	char m_aOverrideText[256] = "";
};

#endif
