/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include "cclient_neon.h"
#include "cclient_sounds.h"

#include <engine/font_icons.h>
#include <engine/shared/config.h>
#include <engine/sound.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <string>
#include <vector>

void CMenus::RenderSettingsSound(CUIRect MainView)
{
	CUIRect Button;
	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndEnable, Localize("Use sounds"), g_Config.m_SndEnable, &Button))
	{
		g_Config.m_SndEnable ^= 1;
		UpdateMusicState();
	}

	m_NeedRestartSound = g_Config.m_SndEnable && !Sound()->IsSoundEnabled();

	if(!g_Config.m_SndEnable)
		return;

	// Cr1stal Client: the devices and the volume of every kind of sound on the right
	CUIRect CrystalColumn;
	MainView.VSplitMid(&MainView, &CrystalColumn, 20.0f);
	RenderSettingsSoundCrystal(CrystalColumn);

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndMusic, Localize("Play background music"), g_Config.m_SndMusic, &Button))
	{
		g_Config.m_SndMusic ^= 1;
		UpdateMusicState();
	}

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndNonactiveMute, Localize("Mute when not active"), g_Config.m_SndNonactiveMute, &Button))
		g_Config.m_SndNonactiveMute ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndGame, Localize("Enable game sounds"), g_Config.m_SndGame, &Button))
		g_Config.m_SndGame ^= 1;

	// bestclient
	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_BcMuteOthersHook, Localize("Mute hook sounds of other players"), g_Config.m_BcMuteOthersHook, &Button))
		g_Config.m_BcMuteOthersHook ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_BcMuteOthersHammer, Localize("Mute hammer sounds of other players"), g_Config.m_BcMuteOthersHammer, &Button))
		g_Config.m_BcMuteOthersHammer ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_BcMuteOthersAirJump, Localize("Mute double jump sounds of other players"), g_Config.m_BcMuteOthersAirJump, &Button))
		g_Config.m_BcMuteOthersAirJump ^= 1;
	// bestclient

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndGun, Localize("Enable gun sound"), g_Config.m_SndGun, &Button))
		g_Config.m_SndGun ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndLongPain, Localize("Enable long pain sound (used when shooting in freeze)"), g_Config.m_SndLongPain, &Button))
		g_Config.m_SndLongPain ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndServerMessage, Localize("Enable server message sound"), g_Config.m_SndServerMessage, &Button))
		g_Config.m_SndServerMessage ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndChat, Localize("Enable regular chat sound"), g_Config.m_SndChat, &Button))
		g_Config.m_SndChat ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndTeamChat, Localize("Enable team chat sound"), g_Config.m_SndTeamChat, &Button))
		g_Config.m_SndTeamChat ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndHighlight, Localize("Enable highlighted chat sound"), g_Config.m_SndHighlight, &Button))
		g_Config.m_SndHighlight ^= 1;

	// volume slider
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndVolume, &g_Config.m_SndVolume, &Button, Localize("Sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider game sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndGameVolume, &g_Config.m_SndGameVolume, &Button, Localize("Game sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider gui sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndChatVolume, &g_Config.m_SndChatVolume, &Button, Localize("Chat sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider map sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndMapVolume, &g_Config.m_SndMapVolume, &Button, Localize("Map sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider background music
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndBackgroundMusicVolume, &g_Config.m_SndBackgroundMusicVolume, &Button, Localize("Background music volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// Cr1stal Client: the soundtrack of the main menu
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		if(DoButton_CheckBox(&g_Config.m_CcMenuMusic, Localize("Music in the main menu"), g_Config.m_CcMenuMusic, &Button))
			g_Config.m_CcMenuMusic ^= 1;
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_CcMenuMusicVolume, &g_Config.m_CcMenuMusicVolume, &Button, Localize("Menu music volume"), 0, 100, &CUi::ms_LinearScrollbarScale, 0u, "%");
	}
}

// Cr1stal Client
void CMenus::RenderSettingsSoundCrystal(CUIRect View)
{
	const float LineSize = 20.0f;
	const float Gap = 5.0f;
	CUIRect Label, Row;

	// a list of the devices with "System default" first, Index -1 is the default
	auto DeviceDropDown = [&](const char *pTitle, bool Capture, int CurrentIndex, CUi::SDropDownState &State, CScrollRegion &ScrollRegion) -> int {
		View.HSplitTop(LineSize, &Label, &View);
		Ui()->DoLabel(&Label, pTitle, 13.0f, TEXTALIGN_ML);
		View.HSplitTop(2.0f, nullptr, &View);
		View.HSplitTop(LineSize + 2.0f, &Row, &View);
		View.HSplitTop(Gap, nullptr, &View);
		std::vector<std::string> vNames;
		vNames.emplace_back(Localize("System default"));
		const int Num = Sound()->NumDevices(Capture);
		for(int i = 0; i < Num; i++)
			vNames.emplace_back(Sound()->DeviceName(i, Capture));
		std::vector<const char *> vpNames;
		for(const std::string &Name : vNames)
			vpNames.push_back(Name.c_str());
		int Selection = CurrentIndex + 1;
		if(Selection < 0 || Selection >= (int)vpNames.size())
			Selection = 0;
		State.m_SelectionPopupContext.m_pScrollRegion = &ScrollRegion;
		const int NewSelection = Ui()->DoDropDown(&Row, Selection, vpNames.data(), (int)vpNames.size(), State);
		if(NewSelection >= 0 && NewSelection < (int)vpNames.size() && NewSelection != Selection)
			return NewSelection - 1;
		return CurrentIndex;
	};

	View.HSplitTop(LineSize, &Label, &View);
	Ui()->DoLabel(&Label, Localize("Devices"), 16.0f, TEXTALIGN_ML);
	View.HSplitTop(Gap, nullptr, &View);

	// the game sound: the device is kept by its name, it switches at once
	{
		static CUi::SDropDownState s_OutputState;
		static CScrollRegion s_OutputScroll;
		int Current = -1;
		const int Num = Sound()->NumDevices(false);
		for(int i = 0; i < Num; i++)
			if(g_Config.m_CcSndOutputDevice[0] && str_comp(Sound()->DeviceName(i, false), g_Config.m_CcSndOutputDevice) == 0)
				Current = i;
		const int New = DeviceDropDown(Localize("Game sound"), false, Current, s_OutputState, s_OutputScroll);
		if(New != Current)
			str_copy(g_Config.m_CcSndOutputDevice, New < 0 ? "" : Sound()->DeviceName(New, false));
	}
	// voice chat: microphone and headphones, the voice chat opens them again by itself
	{
		static CUi::SDropDownState s_MicState;
		static CScrollRegion s_MicScroll;
		g_Config.m_BcVoiceChatInputDevice = DeviceDropDown(Localize("Microphone (voice chat)"), true, g_Config.m_BcVoiceChatInputDevice, s_MicState, s_MicScroll);
		static CUi::SDropDownState s_HeadphonesState;
		static CScrollRegion s_HeadphonesScroll;
		g_Config.m_BcVoiceChatOutputDevice = DeviceDropDown(Localize("Headphones (voice chat)"), false, g_Config.m_BcVoiceChatOutputDevice, s_HeadphonesState, s_HeadphonesScroll);
	}
	View.HSplitTop(LineSize, &Label, &View);
	{
		SLabelProperties Props;
		Props.SetColor(CCNeon::TEXT_DIM);
		Props.m_MaxWidth = Label.w;
		Ui()->DoLabel(&Label, Localize("A new device works at once, no restart needed"), 11.0f, TEXTALIGN_ML, Props);
	}

	View.HSplitTop(Gap * 2.0f, nullptr, &View);
	View.HSplitTop(LineSize, &Label, &View);
	Ui()->DoLabel(&Label, Localize("Volume of every sound"), 16.0f, TEXTALIGN_ML);
	View.HSplitTop(Gap, nullptr, &View);

	static CButtonContainer s_aPreviewButtons[CCSounds::NUM_GROUPS];
	for(int Group = 0; Group < CCSounds::NUM_GROUPS; Group++)
	{
		if(Group == CCSounds::GROUP_FREEZE)
		{
			// the own sounds of the client get their own little title
			View.HSplitTop(Gap, nullptr, &View);
			View.HSplitTop(LineSize, &Label, &View);
			SLabelProperties Props;
			Props.SetColor(CCNeon::ACCENT_TEXT);
			Ui()->DoLabel(&Label, Localize("Own sounds of Cr1stal Client (0% = off)"), 12.0f, TEXTALIGN_ML, Props);
		}
		View.HSplitTop(LineSize, &Row, &View);
		View.HSplitTop(3.0f, nullptr, &View);
		CUIRect Preview;
		Row.VSplitRight(LineSize, &Row, &Preview);
		Row.VSplitRight(3.0f, &Row, nullptr);
		int *pValue = CCSounds::GroupVolume(Group);
		Ui()->DoScrollbarOption(pValue, pValue, &Row, CCSounds::GroupName(Group), 0, 150, &CUi::ms_LinearScrollbarScale, 0u, "%");
		if(Ui()->DoButton_FontIcon(&s_aPreviewButtons[Group], FontIcon::PLAY, 0, &Preview, BUTTONFLAG_LEFT))
			GameClient()->m_CSoundsCc.Preview(Group);
		GameClient()->m_Tooltips.DoToolTip(&s_aPreviewButtons[Group], &Preview, Localize("Listen"));
	}
}
