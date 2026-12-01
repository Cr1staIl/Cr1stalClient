/* Cr1stal Client: tools for the binds (hold or toggle, conflicts) and the sensitivity converter. Based on DDNet, see licence.txt. */
#include "cclient_bindtools.h"

#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/keys.h>
#include <engine/shared/config.h>

#include <game/client/components/controls.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

namespace
{
	constexpr double PI = 3.14159265358979323846;
	constexpr double CM_PER_INCH = 2.54;

	// the keys that make a modifier, per modifier bit (the bits are the values of KeyModifier, 0 is no modifier)
	const int s_aaModifierKeys[KeyModifier::COUNT][2] = {
		{KEY_UNKNOWN, KEY_UNKNOWN}, // NONE
		{KEY_LCTRL, KEY_RCTRL}, // CTRL
		{KEY_LALT, KEY_RALT}, // ALT
		{KEY_LSHIFT, KEY_RSHIFT}, // SHIFT
		{KEY_LGUI, KEY_RGUI}, // GUI
	};
} // namespace

void CCBindTools::OnConsoleInit()
{
	Console()->Register("cc_toggle", "r[action]", CFGFLAG_CLIENT, ConToggle, this, "Cr1stal Client: the first press holds the action (like +hook), the next press lets it go");
}

void CCBindTools::OnReset()
{
	ReleaseToggles();
}

void CCBindTools::OnStateChange(int NewState, int OldState)
{
	if(NewState != OldState)
		ReleaseToggles();
}

// ----- hold or toggle -----

const char *CCBindTools::ToggleInner(const char *pBind)
{
	if(!pBind)
		return nullptr;
	const char *pInner = str_startswith(pBind, TOGGLE_PREFIX);
	if(!pInner || !CanToggle(pInner))
		return nullptr;
	return pInner;
}

bool CCBindTools::CanToggle(const char *pCommand)
{
	if(!pCommand || pCommand[0] != '+' || pCommand[1] == '\0')
		return false;
	return !str_find(pCommand, ";") && !str_find(pCommand, " ");
}

void CCBindTools::ConToggle(IConsole::IResult *pResult, void *pUserData)
{
	CCBindTools *pSelf = static_cast<CCBindTools *>(pUserData);
	const char *pAction = pResult->GetString(0);
	if(!CanToggle(pAction))
	{
		pSelf->GameClient()->Echo(Localize("cc_toggle only works with actions that are held, like +hook or +fire"));
		return;
	}
	auto It = std::find(pSelf->m_vHeld.begin(), pSelf->m_vHeld.end(), std::string(pAction));
	if(It != pSelf->m_vHeld.end())
	{
		pSelf->m_vHeld.erase(It);
		pSelf->Console()->ExecuteLineStroked(0, pAction, IConsole::CLIENT_ID_UNSPECIFIED);
	}
	else
	{
		pSelf->m_vHeld.emplace_back(pAction);
		pSelf->Console()->ExecuteLineStroked(1, pAction, IConsole::CLIENT_ID_UNSPECIFIED);
	}
}

void CCBindTools::ReleaseToggles()
{
	std::vector<std::string> vHeld;
	vHeld.swap(m_vHeld);
	for(const std::string &Action : vHeld)
		Console()->ExecuteLineStroked(0, Action.c_str(), IConsole::CLIENT_ID_UNSPECIFIED);
}

// ----- conflicts -----

void CCBindTools::FindIssues(std::vector<SIssue> &vOut, const std::vector<std::pair<std::string, std::string>> &vEssential)
{
	vOut.clear();
	CBinds &Binds = GameClient()->m_Binds;
	char aKeyName[64], aModName[64], aBuf[256];

	// a key with a modifier also runs the bind of the modifier key itself (Shift is +emote by default)
	for(int Mask = 1; Mask < KeyModifier::COMBINATION_COUNT; Mask++)
	{
		for(int Key = KEY_FIRST; Key < KEY_LAST; Key++)
		{
			const char *pBind = Binds.Get(Key, Mask);
			if(!pBind || !pBind[0])
				continue;
			for(int Bit = 0; Bit < KeyModifier::COUNT; Bit++)
			{
				if(!(Mask & (1 << Bit)))
					continue;
				for(int ModKey : s_aaModifierKeys[Bit])
				{
					if(ModKey == KEY_UNKNOWN)
						continue;
					const char *pModBind = Binds.Get(ModKey, KeyModifier::NONE);
					if(!pModBind || !pModBind[0])
						continue;
					Binds.GetKeyBindName(Key, Mask, aKeyName, sizeof(aKeyName));
					Binds.GetKeyBindName(ModKey, KeyModifier::NONE, aModName, sizeof(aModName));
					str_format(aBuf, sizeof(aBuf), Localize("%s: holding %s also runs \"%s\""), aKeyName, aModName, pModBind);
					vOut.push_back({true, aBuf});
					break; // one warning per modifier is enough (left and right key)
				}
			}
		}
	}

	// the main actions without a key
	for(const auto &[Label, Command] : vEssential)
	{
		bool Found = false;
		for(int Mask = 0; Mask < KeyModifier::COMBINATION_COUNT && !Found; Mask++)
		{
			for(int Key = KEY_FIRST; Key < KEY_LAST && !Found; Key++)
			{
				const char *pBind = Binds.Get(Key, Mask);
				if(!pBind || !pBind[0])
					continue;
				const char *pInner = ToggleInner(pBind);
				Found = str_comp(pBind, Command.c_str()) == 0 || (pInner && str_comp(pInner, Command.c_str()) == 0);
			}
		}
		if(!Found)
		{
			str_format(aBuf, sizeof(aBuf), Localize("\"%s\" has no key"), Label.c_str());
			vOut.push_back({true, aBuf});
		}
	}

	// binds to commands the client does not know (an old config or a typo)
	for(int Mask = 0; Mask < KeyModifier::COMBINATION_COUNT; Mask++)
	{
		for(int Key = KEY_FIRST; Key < KEY_LAST; Key++)
		{
			const char *pBind = Binds.Get(Key, Mask);
			if(!pBind || !pBind[0])
				continue;
			// the first word of every part ("+jump; +left" has two)
			const char *p = pBind;
			while(*p)
			{
				p = str_utf8_skip_whitespaces(p);
				char aWord[64];
				int Len = 0;
				while(p[Len] && p[Len] != ' ' && p[Len] != ';' && Len < (int)sizeof(aWord) - 1)
					Len++;
				str_truncate(aWord, sizeof(aWord), p, Len);
				if(aWord[0] && aWord[0] != '"' && !Console()->GetCommandInfo(aWord, CFGFLAG_CLIENT, false) && !Console()->GetCommandInfo(aWord, CFGFLAG_CLIENT, true))
				{
					Binds.GetKeyBindName(Key, Mask, aKeyName, sizeof(aKeyName));
					str_format(aBuf, sizeof(aBuf), Localize("%s: unknown command \"%s\""), aKeyName, aWord);
					vOut.push_back({false, aBuf});
					break;
				}
				// the next part after a ; that is not inside quotes
				bool Quoted = false;
				while(*p && (Quoted || *p != ';'))
				{
					if(*p == '"')
						Quoted = !Quoted;
					p++;
				}
				if(*p == ';')
					p++;
			}
		}
	}
}

void CCBindTools::NoteOverride(const CBindSlot &Slot, const char *pOldCommand, const char *pNewLabel)
{
	if(!g_Config.m_CcBindConflicts || !pOldCommand || !pOldCommand[0])
		return;
	m_HasOverride = true;
	m_OverrideSlot = Slot;
	m_OverrideOld = pOldCommand;
	m_OverrideNew = pNewLabel ? pNewLabel : "";
	char aKeyName[64];
	GameClient()->m_Binds.GetKeyBindName(Slot.m_Key, Slot.m_ModifierMask, aKeyName, sizeof(aKeyName));
	str_format(m_aOverrideText, sizeof(m_aOverrideText), Localize("%s was on \"%s\", now it is on \"%s\""), aKeyName, pOldCommand, m_OverrideNew.c_str());
}

void CCBindTools::UndoOverride()
{
	if(!m_HasOverride)
		return;
	GameClient()->m_Binds.Bind(m_OverrideSlot.m_Key, m_OverrideOld.c_str(), false, m_OverrideSlot.m_ModifierMask);
	m_HasOverride = false;
}

// ----- sensitivity -----

double CCBindTools::OtherGameCm(int Game, double Sens, int Dpi, double ScreenWidthPx)
{
	if(Sens <= 0.0 || Dpi <= 0)
		return 0.0;
	switch(Game)
	{
	case 0: // CS2, 0.022 degrees per count
		return 360.0 / (0.022 * Sens * Dpi) * CM_PER_INCH;
	case 1: // Valorant, 0.07 degrees per count
		return 360.0 / (0.07 * Sens * Dpi) * CM_PER_INCH;
	case 2: // osu! (raw input): the way across the screen
		return ScreenWidthPx / (Sens * Dpi) * CM_PER_INCH;
	default: // the value already is cm/360
		return Sens;
	}
}

float CCBindTools::AimRadius() const
{
	return std::max(1.0f, GameClient()->m_Controls.GetMaxMouseDistance());
}

double CCBindTools::DDNetCm360(double Sens, int Dpi) const
{
	if(Sens <= 0.0 || Dpi <= 0)
		return 0.0;
	// one count of the mouse moves the cursor sens/100 units
	const double UnitsPerCm = Dpi / CM_PER_INCH * Sens / 100.0;
	return 2.0 * PI * AimRadius() / UnitsPerCm;
}

double CCBindTools::DDNetSensFor(int Game, double Sens, int Dpi, double ScreenWidthPx) const
{
	const double Cm = OtherGameCm(Game, Sens, Dpi, ScreenWidthPx);
	if(Cm <= 0.0 || Dpi <= 0)
		return 0.0;
	// osu! compares the way across the screen with the way across the circle of the cursor,
	// the other games compare one full turn with one full circle
	const double Way = Game == 2 ? 2.0 * AimRadius() : 2.0 * PI * AimRadius();
	const double UnitsPerCm = Way / Cm;
	return UnitsPerCm * CM_PER_INCH * 100.0 / Dpi;
}

int CCBindTools::CurrentSens() const
{
	if(g_Config.m_ClDyncam && g_Config.m_ClDyncamMousesens)
		return g_Config.m_ClDyncamMousesens;
	return g_Config.m_InpMousesens;
}

void CCBindTools::ApplySens(int Sens)
{
	Sens = std::clamp(Sens, 1, 100000);
	if(g_Config.m_ClDyncam && g_Config.m_ClDyncamMousesens)
		g_Config.m_ClDyncamMousesens = Sens;
	else
		g_Config.m_InpMousesens = Sens;
}
