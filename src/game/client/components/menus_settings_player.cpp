/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/animstate.h>
#include <game/client/components/cclient_cosmetics.h>
#include <game/client/components/cclient_clan.h>
#include <game/client/components/cclient_dailypick.h>
#include <game/client/components/cclient_kogstats.h>
#include <game/client/components/cclient_neon.h>
#include <game/client/components/cclient_playtime.h>
#include <game/client/components/cclient_profile_art.h>
#include <game/client/components/cclient_season.h>
#include <game/client/components/cclient_style.h>
#include <game/client/components/console.h>
#include <game/client/components/countryflags.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <vector>

// ---------------------------------------------------------------- C-Client profile

static ColorRGBA PlaytimeCategoryColor(int Category)
{
	static const ColorRGBA s_aColors[CCPlaytime::NUM_CATEGORIES] = {
		ColorRGBA(1.0f, 0.62f, 0.66f, 1.0f), // easy
		ColorRGBA(0.98f, 0.42f, 0.5f, 1.0f), // main
		ColorRGBA(0.95f, 0.24f, 0.37f, 1.0f), // hard
		ColorRGBA(0.86f, 0.07f, 0.23f, 1.0f), // insane
		ColorRGBA(0.64f, 0.03f, 0.16f, 1.0f), // extreme
		ColorRGBA(0.48f, 0.02f, 0.11f, 1.0f), // mods
		ColorRGBA(0.95f, 0.4f, 0.28f, 1.0f), // jet
		ColorRGBA(0.78f, 0.22f, 0.45f, 1.0f), // solo
		ColorRGBA(0.38f, 0.36f, 0.4f, 1.0f), // other
	};
	return s_aColors[std::clamp(Category, 0, CCPlaytime::NUM_CATEGORIES - 1)];
}

// part of a ring from angle A0 to A1 (radians, 0 = up, clockwise)
static void DrawRingPart(IGraphics *pGraphics, vec2 Center, float Inner, float Outer, float A0, float A1, ColorRGBA Color)
{
	if(A1 <= A0)
		return;
	pGraphics->SetColor(Color);
	const int Steps = std::max(1, (int)((A1 - A0) / 0.05f));
	IGraphics::CFreeformItem aItems[128];
	int NumItems = 0;
	for(int i = 0; i < Steps; i++)
	{
		const float B0 = A0 + (A1 - A0) * i / Steps;
		const float B1 = A0 + (A1 - A0) * (i + 1) / Steps;
		const vec2 D0(std::sin(B0), -std::cos(B0));
		const vec2 D1(std::sin(B1), -std::cos(B1));
		const vec2 I0 = Center + D0 * Inner, O0 = Center + D0 * Outer;
		const vec2 I1 = Center + D1 * Inner, O1 = Center + D1 * Outer;
		aItems[NumItems++] = IGraphics::CFreeformItem(I0.x, I0.y, O0.x, O0.y, I1.x, I1.y, O1.x, O1.y);
		if(NumItems == (int)std::size(aItems))
		{
			pGraphics->QuadsDrawFreeform(aItems, NumItems);
			NumItems = 0;
		}
	}
	if(NumItems > 0)
		pGraphics->QuadsDrawFreeform(aItems, NumItems);
}

static void DrawSmallTitle(CUi *pUi, CUIRect *pRect, const char *pText, float FontSize = 11.0f)
{
	SLabelProperties Props;
	Props.SetColor(CCStyle::ACCENT_TEXT);
	pUi->DoLabel(pRect, CCStyle::Upper(pText).c_str(), FontSize, TEXTALIGN_ML, Props);
}

void CMenus::RenderSettingsPlayer(CUIRect MainView)
{
	static CLineInput s_NameInput;
	static CLineInput s_ClanInput;

	int *pCountry;
	if(!m_Dummy)
	{
		pCountry = &g_Config.m_PlayerCountry;
		s_NameInput.SetBuffer(g_Config.m_PlayerName, sizeof(g_Config.m_PlayerName));
		s_NameInput.SetEmptyText(Client()->PlayerName());
		s_ClanInput.SetBuffer(g_Config.m_PlayerClan, sizeof(g_Config.m_PlayerClan));
	}
	else
	{
		pCountry = &g_Config.m_ClDummyCountry;
		s_NameInput.SetBuffer(g_Config.m_ClDummyName, sizeof(g_Config.m_ClDummyName));
		s_NameInput.SetEmptyText(Client()->DummyName());
		s_ClanInput.SetBuffer(g_Config.m_ClDummyClan, sizeof(g_Config.m_ClDummyClan));
	}

	const CCPlaytime &Playtime = GameClient()->m_CPlaytime;
	const int64_t Total = Playtime.Total();
	char aBuf[128];
	CUIRect Label;

	// the page grows in when it is opened
	static int64_t s_LastShown = 0;
	static float s_Intro = 0.0f;
	const int64_t Now = time_get();
	if(Now - s_LastShown > time_freq() / 2)
		s_Intro = 0.0f;
	s_LastShown = Now;
	s_Intro = std::min(1.0f, s_Intro + std::min(Client()->RenderFrameTime(), 0.05f) * 1.4f);
	const float Intro = 1.0f - (1.0f - s_Intro) * (1.0f - s_Intro) * (1.0f - s_Intro); // ease out

	// the page is taller than the window, so it scrolls
	constexpr float HeroHeight = 216.0f;
	constexpr float StatsRowHeight = 84.0f;
	constexpr float ShowcaseHeight = 236.0f;
	constexpr float PlaytimeHeight = 158.0f;
	constexpr float KogHeight = 150.0f;
	constexpr float LevelHeight = 92.0f;
	constexpr float MarkersHeight = 72.0f;
	constexpr float HudHeightCard = 170.0f;
	constexpr float CountryHeight = 190.0f;
	constexpr float PageGap = 10.0f;
	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = 40.0f;
	s_ScrollRegion.Begin(&MainView, &ScrollParams);

	// the cards of frames or banners that can be worn stand in rows, the height of the card follows from how many fit in a row
	constexpr float LookCellH = 78.0f;
	constexpr float LookGap = 6.0f;
	static int s_LookTab = 0; // 0 frames, 1 banners
	static char s_aLookHint[24] = ""; // the locked item that was clicked last
	const int LookCat = s_LookTab == 0 ? CCSeason::CAT_FRAME : CCSeason::CAT_BANNER;
	std::vector<int> vLookItems;
	for(int i = 0; i < CCSeason::NumItems(); i++)
		if(CCSeason::ItemAt(i).m_Cat == LookCat)
			vLookItems.push_back(i);
	const int LookCols = std::clamp((int)((MainView.w - 24.0f + LookGap) / (86.0f + LookGap)), 3, 8);
	const int LookRows = std::max(1, ((int)vLookItems.size() + LookCols - 1) / LookCols);
	const float LookHeight = 74.0f + LookRows * LookCellH + (LookRows - 1) * LookGap;

	{
		CUIRect ContentRect = MainView;
		ContentRect.h = HeroHeight + PageGap + StatsRowHeight + PageGap + ShowcaseHeight + PageGap + LookHeight + PageGap + LevelHeight + PageGap + PlaytimeHeight + PageGap + KogHeight + PageGap + MarkersHeight + PageGap + HudHeightCard + PageGap + CountryHeight;
		s_ScrollRegion.AddRect(ContentRect);
	}

	CUIRect HeroCard, StatsRow, ShowcaseCard, LookCard, LevelCard, PlaytimeCard, KogCard, MarkersCard, HudCard, CountryCard;
	MainView.HSplitTop(HeroHeight, &HeroCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(StatsRowHeight, &StatsRow, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(ShowcaseHeight, &ShowcaseCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(LookHeight, &LookCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(LevelHeight, &LevelCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(PlaytimeHeight, &PlaytimeCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(KogHeight, &KogCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(MarkersHeight, &MarkersCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(HudHeightCard, &HudCard, &MainView);
	MainView.HSplitTop(PageGap, nullptr, &MainView);
	MainView.HSplitTop(CountryHeight, &CountryCard, nullptr);

	// ---- the profile: banner, the picture in its frame, name, level and the fields ----
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float MenuTime = CcMenuTime();
	{
		const char *pBannerId = Season.Equipped(CCSeason::CAT_BANNER);
		const char *pFrameId = Season.Equipped(CCSeason::CAT_FRAME);
		const CCDaily &Daily = GameClient()->m_CDaily;
		const int Lv = CCDailyPick::LevelOfXp(Daily.Xp());
		const CCDailyPick::STier &LvTier = CCDailyPick::TierOf(Lv);
		const ColorRGBA LvColor = ColorRGBA(((LvTier.m_Color >> 16) & 0xFF) / 255.0f, ((LvTier.m_Color >> 8) & 0xFF) / 255.0f, (LvTier.m_Color & 0xFF) / 255.0f, 1.0f);

		static char s_ProfileGlowKey;
		CCStyle::DrawCard(HeroCard, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.35f * Ui()->StateAnim(&s_ProfileGlowKey, Ui()->MouseHovered(&HeroCard), 8.0f));

		// the banner, with a shade at its bottom edge
		CUIRect Banner = HeroCard;
		Banner.Margin(6.0f, &Banner);
		Banner.h = 96.0f;
		CCProfileArt::DrawBanner(Graphics(), Ui(), Banner, pBannerId, MenuTime, 8.0f, Intro);
		{
			CUIRect Shade = Banner;
			Shade.HSplitTop(Banner.h * 0.5f, nullptr, &Shade);
			const ColorRGBA Clear(0.0f, 0.0f, 0.0f, 0.0f), Dark(0.02f, 0.01f, 0.04f, 0.5f * Intro);
			Shade.Draw4(Clear, Clear, Dark, Dark, IGraphics::CORNER_B, 8.0f);
		}

		// player / dummy switch in the corner of the banner
		{
			CUIRect Switch = Banner, PlayerTab, DummyTab;
			Switch.Margin(8.0f, &Switch);
			Switch.VSplitRight(std::min(Switch.w, 150.0f), nullptr, &Switch);
			Switch.h = 18.0f;
			Switch.Draw(ColorRGBA(0.03f, 0.02f, 0.05f, 0.62f), IGraphics::CORNER_ALL, Switch.h / 2.0f);
			Switch.Margin(2.0f, &Switch);
			Switch.VSplitMid(&PlayerTab, &DummyTab);
			static CButtonContainer s_PlayerTabButton, s_DummyTabButton;
			for(int Tab = 0; Tab < 2; Tab++)
			{
				CButtonContainer *pButton = Tab == 0 ? &s_PlayerTabButton : &s_DummyTabButton;
				const CUIRect &Rect = Tab == 0 ? PlayerTab : DummyTab;
				const bool Selected = m_Dummy == (Tab == 1);
				static char s_aSelectKeys[2];
				const float SelectA = Ui()->StateAnim(&s_aSelectKeys[Tab], Selected);
				const float HoverA = Ui()->HoverAnim(pButton);
				if(HoverA > 0.01f)
					Rect.Draw(CCStyle::HOVER.WithMultipliedAlpha(HoverA), IGraphics::CORNER_ALL, Rect.h / 2.0f);
				if(SelectA > 0.01f)
					Rect.Draw(CCStyle::ACCENT.WithMultipliedAlpha(SelectA), IGraphics::CORNER_ALL, Rect.h / 2.0f);
				SLabelProperties Props;
				Props.SetColor(CCStyle::Mix(CCStyle::TEXT_DIM, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), SelectA));
				Ui()->DoLabel(&Rect, Tab == 0 ? Localize("Player") : Localize("Dummy"), 10.0f, TEXTALIGN_MC, Props);
				if(Ui()->DoButtonLogic(pButton, 0, &Rect, BUTTONFLAG_LEFT))
					m_Dummy = Tab == 1;
			}
		}

		// the picture: your tee in a round frame that overlaps the banner
		constexpr float R = 32.0f;
		const float Reach = CCProfileArt::FrameReach(pFrameId);
		const float Side = R * std::max(1.25f, Reach);
		const vec2 Mid(Banner.x + 12.0f + Side, Banner.y + Banner.h + 4.0f);
		CCCosmetics::DrawEllipse(Graphics(), Mid, vec2(R + 4.0f, R + 4.0f), 0.0f, ColorRGBA(0.075f, 0.05f, 0.1f, 1.0f));
		CCCosmetics::DrawEllipse(Graphics(), Mid, vec2(R, R), 0.0f, ColorRGBA(0.15f, 0.1f, 0.21f, 1.0f));
		{
			CTeeRenderInfo TeeInfo;
			if(!m_Dummy)
			{
				TeeInfo.Apply(GameClient()->m_Skins.Find(g_Config.m_ClPlayerSkin));
				TeeInfo.ApplyColors(g_Config.m_ClPlayerUseCustomColor, g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet);
			}
			else
			{
				TeeInfo.Apply(GameClient()->m_Skins.Find(g_Config.m_ClDummySkin));
				TeeInfo.ApplyColors(g_Config.m_ClDummyUseCustomColor, g_Config.m_ClDummyColorBody, g_Config.m_ClDummyColorFeet);
			}
			TeeInfo.m_Size = R * 1.7f * (0.85f + 0.15f * Intro);
			const vec2 TeePos(Mid.x, Mid.y + R * 0.06f);
			vec2 Look = Ui()->MousePos() - TeePos;
			Look = length(Look) > 0.001f ? normalize(Look) : vec2(1.0f, 0.0f);
			RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, EMOTE_NORMAL, Look, TeePos);
		}
		CCProfileArt::DrawFrame(Graphics(), Mid, R, pFrameId, MenuTime, Intro);

		// name, level and the bar to the next level, on the right of the picture
		{
			CUIRect Info;
			Info.x = Mid.x + Side + 12.0f;
			Info.y = Banner.y + Banner.h + 8.0f;
			Info.w = std::max(80.0f, HeroCard.x + HeroCard.w - 14.0f - Info.x);
			Info.h = 52.0f;
			const char *pName = m_Dummy ? g_Config.m_ClDummyName : g_Config.m_PlayerName;
			const char *pClan = m_Dummy ? g_Config.m_ClDummyClan : g_Config.m_PlayerClan;
			if(pName[0] == '\0')
				pName = m_Dummy ? Client()->DummyName() : Client()->PlayerName();

			CUIRect Line;
			Info.HSplitTop(23.0f, &Line, &Info);
			const float NameWidth = TextRender()->TextWidth(19.0f, pName);
			{
				SLabelProperties Props;
				Props.SetColor(CCStyle::TEXT);
				Props.m_MaxWidth = Line.w;
				Props.m_EllipsisAtEnd = true;
				Ui()->DoLabel(&Line, pName, 19.0f, TEXTALIGN_ML, Props);
			}
			if(pClan[0] != '\0' && NameWidth + 10.0f < Line.w)
			{
				CUIRect ClanRect = Line;
				ClanRect.x += NameWidth + 8.0f;
				ClanRect.w -= NameWidth + 8.0f;
				str_format(aBuf, sizeof(aBuf), "[%s]", pClan);
				SLabelProperties Props;
				Props.SetColor(CCStyle::TEXT_DIM);
				Props.m_MaxWidth = ClanRect.w;
				Props.m_EllipsisAtEnd = true;
				ClanRect.y += 4.0f;
				Ui()->DoLabel(&ClanRect, aBuf, 11.0f, TEXTALIGN_ML, Props);
			}
			Info.HSplitTop(14.0f, &Line, &Info);
			str_format(aBuf, sizeof(aBuf), "%s %d · %s", Localize("Level"), Lv, Localize(LvTier.m_pTitle, "Client level"));
			{
				SLabelProperties Props;
				Props.SetColor(LvColor);
				Props.m_MaxWidth = Line.w;
				Props.m_EllipsisAtEnd = true;
				Ui()->DoLabel(&Line, aBuf, 11.0f, TEXTALIGN_ML, Props);
			}
			Info.HSplitTop(5.0f, nullptr, &Info);
			CUIRect Bar;
			Info.HSplitTop(5.0f, &Bar, nullptr);
			Bar.w = std::min(Bar.w, 240.0f);
			Bar.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f), IGraphics::CORNER_ALL, 2.5f);
			CUIRect Fill = Bar;
			Fill.w = std::max(5.0f, Bar.w * Daily.LevelProgress() * Intro);
			Fill.Draw(LvColor, IGraphics::CORNER_ALL, 2.5f);
		}

		// the fields: name, clan, skin
		{
			CUIRect Fields = HeroCard;
			Fields.Margin(12.0f, &Fields);
			Fields.y = Banner.y + Banner.h + 70.0f;
			Fields.h = 34.0f;
			CUIRect NameCol, ClanCol, SkinCol;
			Fields.VSplitLeft(Fields.w * 0.36f, &NameCol, &Fields);
			Fields.VSplitLeft(10.0f, nullptr, &Fields);
			Fields.VSplitLeft(Fields.w * 0.38f, &ClanCol, &Fields);
			Fields.VSplitLeft(10.0f, nullptr, &Fields);
			SkinCol = Fields;

			const auto FieldLabel = [&](CUIRect *pCol, const char *pText) {
				CUIRect LabelRect;
				pCol->HSplitTop(11.0f, &LabelRect, pCol);
				SLabelProperties Props;
				Props.SetColor(CCStyle::TEXT_DIM);
				Ui()->DoLabel(&LabelRect, CCStyle::Upper(pText).c_str(), 8.5f, TEXTALIGN_ML, Props);
				return LabelRect;
			};
			CUIRect NameEdit = NameCol, ClanEdit = ClanCol, SkinRow = SkinCol;
			FieldLabel(&NameEdit, Localize("Name"));
			FieldLabel(&ClanEdit, Localize("Clan"));
			const CUIRect SkinLabel = FieldLabel(&SkinRow, Localize("Skin"));
			NameEdit.HSplitTop(22.0f, &NameEdit, nullptr);
			ClanEdit.HSplitTop(22.0f, &ClanEdit, nullptr);
			SkinRow.HSplitTop(22.0f, &SkinRow, nullptr);
			if(Ui()->DoEditBox(&s_NameInput, &NameEdit, 13.0f))
				SetNeedSendInfo();
			if(Ui()->DoEditBox(&s_ClanInput, &ClanEdit, 13.0f))
				SetNeedSendInfo();

			// skin: arrows go through the skins you have, the name opens the full list on the Tee page
			{
				char *pSkinName = m_Dummy ? g_Config.m_ClDummySkin : g_Config.m_ClPlayerSkin;
				const size_t SkinNameSize = sizeof(g_Config.m_ClPlayerSkin);
				CUIRect SkinPrev, SkinNext;
				SkinRow.VSplitLeft(22.0f, &SkinPrev, &SkinRow);
				SkinRow.VSplitRight(22.0f, &SkinRow, &SkinNext);
				SkinRow.VMargin(3.0f, &SkinRow);

				const auto CycleSkin = [&](int Step) {
					const std::vector<CSkins::CSkinContainer *> &vSkins = GameClient()->m_Skins.LocalSkinList();
					if(vSkins.empty())
						return;
					int Current = -1;
					for(size_t i = 0; i < vSkins.size(); ++i)
					{
						if(str_comp(vSkins[i]->Name(), pSkinName) == 0)
						{
							Current = (int)i;
							break;
						}
					}
					const int Count = (int)vSkins.size();
					const int Next = Current < 0 ? 0 : (Current + Step + Count) % Count;
					str_copy(pSkinName, vSkins[Next]->Name(), SkinNameSize);
					SetNeedSendInfo();
				};
				static CButtonContainer s_SkinPrevButton, s_SkinNextButton, s_SkinOpenButton;
				if(DoButton_Menu(&s_SkinPrevButton, "<", 0, &SkinPrev))
					CycleSkin(-1);
				if(DoButton_Menu(&s_SkinNextButton, ">", 0, &SkinNext))
					CycleSkin(1);
				if(DoButton_Menu(&s_SkinOpenButton, pSkinName, 0, &SkinRow))
					g_Config.m_UiSettingsPage = SETTINGS_TEE;
			}

			// the pause between two changes of the player info, at the right of the label of the skin
			if(Client()->State() == IClient::STATE_ONLINE &&
				GameClient()->m_aNextChangeInfo[m_Dummy] > Client()->GameTick(m_Dummy))
			{
				char aTimeLeft[32];
				str_format(aTimeLeft, sizeof(aTimeLeft), Localize("%ds left"), (GameClient()->m_aNextChangeInfo[m_Dummy] - Client()->GameTick(m_Dummy) + Client()->GameTickSpeed() - 1) / Client()->GameTickSpeed());
				CUIRect Cooldown = SkinLabel;
				Cooldown.VSplitLeft(34.0f, nullptr, &Cooldown);
				SLabelProperties Props;
				Props.SetColor(CCStyle::TEXT_DIM);
				Props.m_MaxWidth = Cooldown.w;
				Props.m_EllipsisAtEnd = true;
				Ui()->DoLabel(&Cooldown, aTimeLeft, 8.5f, TEXTALIGN_MR, Props);
			}
		}
	}

	// ---- quick stats ----
	{
		CUIRect StatsCard = StatsRow;
		CCKogStats &Kog = GameClient()->m_CKogStats;
		Kog.Request(false);
		const bool KogKnown = Kog.KnownForName(g_Config.m_PlayerName);
		const std::vector<const CCPlaytime::SMap *> vpTop = Playtime.TopMaps(5);
		char aTotal[32], aMaps[16], aPoints[16], aRank[16];
		CCPlaytime::FormatTime(Total, aTotal, sizeof(aTotal));
		str_format(aMaps, sizeof(aMaps), "%d", Playtime.NumFinished());
		// the points of the KoG site, or the ones counted from your finished maps while there is no answer
		if(KogKnown)
			str_format(aPoints, sizeof(aPoints), "%d", Kog.Points());
		else if(Playtime.Points() > 0)
			str_format(aPoints, sizeof(aPoints), "~%d", Playtime.Points());
		else
			str_copy(aPoints, "-");
		if(KogKnown && Kog.Rank() > 0)
			str_format(aRank, sizeof(aRank), "#%d", Kog.Rank());
		else
			str_copy(aRank, "-");
		const char *apValues[5] = {aTotal, aMaps, aPoints, aRank, vpTop.empty() ? "-" : vpTop[0]->m_Name.c_str()};
		const char *apNames[5] = {Localize("In game"), Localize("Maps finished"), Localize("KoG points"), Localize("KoG rank"), Localize("Favourite map")};
		static char s_aStatKeys[5];
		for(int i = 0; i < 5; i++)
		{
			CUIRect Tile;
			const float TileW = (StatsCard.w - 8.0f * (4 - i)) / (5 - i);
			StatsCard.VSplitLeft(TileW, &Tile, &StatsCard);
			if(i < 4)
				StatsCard.VSplitLeft(8.0f, nullptr, &StatsCard);
			const float HoverA = Ui()->StateAnim(&s_aStatKeys[i], Ui()->MouseHovered(&Tile), 10.0f);
			// a click on the KoG tiles asks the site (and the server, when you are on KoG) again
			if((i == 2 || i == 3) && Ui()->DoButtonLogic(&s_aStatKeys[i], 0, &Tile, BUTTONFLAG_LEFT))
			{
				Kog.Request(true);
				Kog.AskServer();
			}
			CCStyle::DrawCard(Tile, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.5f * HoverA);
			CUIRect Inner;
			Tile.Margin(12.0f, &Inner);
			Inner.HSplitTop(14.0f, &Label, &Inner);
			DrawSmallTitle(Ui(), &Label, apNames[i], 9.5f);
			SLabelProperties Props;
			Props.m_MaxWidth = Inner.w;
			Props.m_EllipsisAtEnd = true;
			Props.SetColor(CCStyle::TEXT);
			Inner.y -= 3.0f * HoverA; // lifts a little on hover
			Ui()->DoLabel(&Inner, apValues[i], i == 4 ? 15.0f : 22.0f, TEXTALIGN_ML, Props);

			// what the site said about the numbers
			if(i == 2 || i == 3)
			{
				CUIRect Hint = Tile;
				Hint.Margin(12.0f, &Hint);
				Hint.HSplitBottom(10.0f, nullptr, &Hint);
				const char *pHint = nullptr;
				if(Kog.Loading())
					pHint = Localize("Loading...");
				else if(Kog.NotFound() && !KogKnown)
					pHint = Localize("No such nickname on KoG");
				else if(Kog.Failed() && !KogKnown)
					pHint = Localize("No answer, click to try again");
				else if(i == 2 && !KogKnown && Playtime.Points() > 0)
					pHint = Localize("Counted from your finished maps");
				else if(i == 2 && Kog.LastReply()[0] != '\0')
					pHint = Kog.LastReply();
				if(pHint)
				{
					SLabelProperties HintProps;
					HintProps.m_MaxWidth = Hint.w;
					HintProps.m_EllipsisAtEnd = true;
					HintProps.SetColor(CCStyle::TEXT_DIM);
					Ui()->DoLabel(&Hint, pHint, 8.0f, TEXTALIGN_ML, HintProps);
				}
			}
		}
	}

	// ---- the showcase: the best things of your profile, pinned ----
	{
		CCNeon::DrawGlass(ShowcaseCard, CCNeon::Scaled(10.0f, ShowcaseCard), CCNeon::NEON, 0.55f + 0.08f * std::sin(MenuTime * 1.5f), 0.74f);
		CUIRect Content, Header, Title, Hint;
		ShowcaseCard.Margin(14.0f, &Content);
		Content.HSplitTop(20.0f, &Header, &Content);
		Content.HSplitTop(8.0f, nullptr, &Content);
		Header.VSplitRight(std::min(Header.w * 0.5f, 220.0f), &Title, &Hint);
		DrawSmallTitle(Ui(), &Title, Localize("Showcase"), 14.0f);
		H.Label(Hint, Localize("Pick up to four things to show"), 10.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);

		const CCKogStats &Kog = GameClient()->m_CKogStats;
		const bool KogKnown = Kog.KnownForName(g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName());
		const CCKogParse::SDetails &Details = Kog.Details();
		const CCDaily &Daily = GameClient()->m_CDaily;
		const int Level = CCDailyPick::LevelOfXp(Daily.Xp());
		const CCDailyPick::STier &LevelTier = CCDailyPick::TierOf(Level);
		const ColorRGBA LevelColor = CCNeon::Rgb(LevelTier.m_Color);

		struct SKind
		{
			const char *m_pId;
			const char *m_pName;
			ColorRGBA m_Color;
		};
		const SKind aKinds[] = {
			{"rank", Localize("KoG rank"), CCNeon::Rgb(0xFFD05A)},
			{"points", Localize("KoG points"), CCNeon::ACCENT_TEXT},
			{"maps", Localize("Maps finished"), CCNeon::Rgb(0x52EB73)},
			{"level", Localize("Client level"), LevelColor},
			{"hours", Localize("Time played"), CCNeon::Rgb(0x6EC6FF)},
			{"pass", Localize("Battle pass"), CCNeon::Rgb(0xB48CFF)},
			{"clan", Localize("Clan"), CCNeon::Rgb(0xFF8A5A)},
			{"fav", Localize("Favourite map"), CCNeon::Rgb(0x6EE7D8)},
			{"best0", Localize("Best record"), CCNeon::Rgb(0xFFD05A)},
			{"best1", Localize("Second record"), CCNeon::Rgb(0xC9CED8)},
			{"best2", Localize("Third record"), CCNeon::Rgb(0xD99A6C)},
			{"mate", Localize("Favourite teammate"), CCNeon::Rgb(0xFF7CC8)},
		};
		const int NumKinds = (int)(sizeof(aKinds) / sizeof(aKinds[0]));
		const auto IndexOf = [&](const char *pId) {
			for(int i = 0; i < NumKinds; i++)
				if(str_comp(aKinds[i].m_pId, pId) == 0)
					return i;
			return -1;
		};

		// what is pinned: ids in a config string
		std::vector<int> vPinned;
		{
			const char *pList = g_Config.m_CcShowcase;
			while(*pList && vPinned.size() < 4)
			{
				char aId[16];
				int Len = 0;
				while(*pList && *pList != ',' && Len < 15)
					aId[Len++] = *pList++;
				aId[Len] = '\0';
				while(*pList && *pList != ',')
					pList++;
				if(*pList == ',')
					pList++;
				const int Index = IndexOf(aId);
				if(Index >= 0 && std::find(vPinned.begin(), vPinned.end(), Index) == vPinned.end())
					vPinned.push_back(Index);
			}
		}

		// the value and the small line below it, for a kind
		const auto ValueOf = [&](int Index, char *pValue, int ValueSize, char *pSub, int SubSize) {
			pValue[0] = pSub[0] = '\0';
			const char *pId = aKinds[Index].m_pId;
			const char *pNone = "-";
			if(str_comp(pId, "rank") == 0)
			{
				if(KogKnown && Kog.Rank() > 0)
					str_format(pValue, ValueSize, "#%d", Kog.Rank());
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_comp(pId, "points") == 0)
			{
				if(KogKnown)
					str_format(pValue, ValueSize, "%d", Kog.Points());
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_comp(pId, "maps") == 0)
			{
				if(KogKnown && Details.m_MapsFinished >= 0)
				{
					str_format(pValue, ValueSize, "%d", Details.m_MapsFinished);
					if(Details.m_MapsTotal > 0)
						str_format(pSub, SubSize, "%s %d", Localize("of"), Details.m_MapsTotal);
				}
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_comp(pId, "level") == 0)
			{
				str_format(pValue, ValueSize, "%s %d", Localize("Lv"), Level);
				str_copy(pSub, LevelTier.m_pTitle, SubSize);
			}
			else if(str_comp(pId, "hours") == 0)
			{
				const int64_t Seconds = Playtime.Total();
				str_format(pValue, ValueSize, "%d %s", (int)(Seconds / 3600), Localize("h"));
			}
			else if(str_comp(pId, "pass") == 0)
			{
				str_format(pValue, ValueSize, "%d/%d", Season.Tier(), CCSeason::NUM_TIERS);
				str_copy(pSub, Localize("tiers"), SubSize);
			}
			else if(str_comp(pId, "clan") == 0)
			{
				const CCClan &Clan = GameClient()->m_CClan;
				if(Clan.HaveCard())
				{
					str_copy(pValue, Clan.Own().m_Name.c_str(), ValueSize);
					str_format(pSub, SubSize, "%s %d", Localize("Lv"), Clan.Level());
				}
				else if(g_Config.m_PlayerClan[0])
					str_copy(pValue, g_Config.m_PlayerClan, ValueSize);
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_comp(pId, "fav") == 0)
			{
				if(KogKnown && !Details.m_MostPlayed.empty())
				{
					str_copy(pValue, Details.m_MostPlayed.c_str(), ValueSize);
					str_format(pSub, SubSize, "%d\xC3\x97", Details.m_MostPlayedTimes);
				}
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_startswith(pId, "best"))
			{
				const int Which = pId[4] - '0';
				if(KogKnown && Which >= 0 && Which < (int)Details.m_vBestMaps.size())
				{
					const CCKogParse::SBestMap &Best = Details.m_vBestMaps[Which];
					str_copy(pValue, Best.m_Map.c_str(), ValueSize);
					if(Best.m_Of > 0)
						str_format(pSub, SubSize, "%s  #%d / %d", Best.m_Time.c_str(), Best.m_Place, Best.m_Of);
					else
						str_format(pSub, SubSize, "%s  #%d", Best.m_Time.c_str(), Best.m_Place);
				}
				else
					str_copy(pValue, pNone, ValueSize);
			}
			else if(str_comp(pId, "mate") == 0)
			{
				if(KogKnown && !Details.m_vTeammates.empty())
				{
					str_copy(pValue, Details.m_vTeammates[0].m_Name.c_str(), ValueSize);
					str_format(pSub, SubSize, "%d\xC3\x97", Details.m_vTeammates[0].m_Times);
				}
				else
					str_copy(pValue, pNone, ValueSize);
			}
		};

		// the four places
		CUIRect Slots;
		Content.HSplitTop(82.0f, &Slots, &Content);
		Content.HSplitTop(10.0f, nullptr, &Content);
		static CButtonContainer s_aSlot[4];
		int Unpin = -1;
		const float CellW = (Slots.w - 3 * 8.0f) / 4.0f;
		for(int Slot = 0; Slot < 4; Slot++)
		{
			CUIRect Cell;
			Slots.VSplitLeft(CellW, &Cell, &Slots);
			if(Slot < 3)
				Slots.VSplitLeft(8.0f, nullptr, &Slots);
			const float Appear = std::clamp(Intro * 1.5f - Slot * 0.1f, 0.0f, 1.0f);
			Cell.y += (1.0f - Appear) * 6.0f;
			if(Slot >= (int)vPinned.size())
			{
				// an empty place
				CCNeon::DrawFramed(Cell, ColorRGBA(1.0f, 1.0f, 1.0f, 0.02f * Appear), ColorRGBA(1.0f, 1.0f, 1.0f, 0.10f * Appear), 9.0f);
				H.Label(Cell, Localize("Pick below"), 10.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM.WithMultipliedAlpha(Appear));
				continue;
			}
			const SKind &Kind = aKinds[vPinned[Slot]];
			char aValue[96], aSub[96];
			ValueOf(vPinned[Slot], aValue, sizeof(aValue), aSub, sizeof(aSub));
			const float Hover = Ui()->HoverAnim(&s_aSlot[Slot]);
			CCNeon::SoftGlow(Cell, 6.0f, Kind.m_Color.WithAlpha((0.14f + 0.16f * Hover) * Appear));
			CCNeon::DrawFramed(Cell, CCNeon::Rgb(0x1D1826, 0.9f * Appear), Kind.m_Color.WithAlpha((0.35f + 0.3f * Hover) * Appear), 9.0f);
			// a stripe of the colour on top
			CUIRect Stripe = Cell;
			Stripe.h = 3.0f;
			Stripe.Draw(Kind.m_Color.WithAlpha(0.85f * Appear), IGraphics::CORNER_T, 9.0f);
			CUIRect Inner, Gem, Label;
			Cell.Margin(11.0f, &Inner);
			Inner.HSplitTop(13.0f, &Label, &Inner);
			Label.VSplitLeft(12.0f, &Gem, &Label);
			Label.VSplitLeft(4.0f, nullptr, &Label);
			CCCosmetics::DrawDiamond(Graphics(), vec2(Gem.x + 5.0f, Gem.y + Gem.h / 2.0f), 8.0f, 10.0f, 0.0f, Kind.m_Color.WithMultipliedAlpha(Appear));
			H.Label(Label, CCStyle::Upper(Kind.m_pName).c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB.WithMultipliedAlpha(Appear));
			CUIRect ValueRect, SubRect;
			Inner.HSplitTop(24.0f, &ValueRect, &Inner);
			H.Label(ValueRect, aValue, 20.0f, TEXTALIGN_ML, CCNeon::TEXT.WithMultipliedAlpha(Appear));
			Inner.HSplitTop(14.0f, &SubRect, &Inner);
			H.Label(SubRect, aSub, 9.6f, TEXTALIGN_ML, Kind.m_Color.WithMultipliedAlpha(Appear));
			// a click takes it away
			if(Ui()->DoButtonLogic(&s_aSlot[Slot], 0, &Cell, BUTTONFLAG_LEFT))
				Unpin = Slot;
			GameClient()->m_Tooltips.DoToolTip(&s_aSlot[Slot], &Cell, Localize("Click to unpin"));
		}

		// the things that can be pinned, as chips in rows
		{
			static CButtonContainer s_aChip[16];
			const float ChipH = 22.0f, Gap = 6.0f, FontSize = 10.0f;
			float X = Content.x, Y = Content.y;
			int Toggled = -1;
			for(int i = 0; i < NumKinds; i++)
			{
				const bool On = std::find(vPinned.begin(), vPinned.end(), i) != vPinned.end();
				const float W = TextRender()->TextWidth(FontSize, aKinds[i].m_pName) + 28.0f;
				if(X + W > Content.x + Content.w && X > Content.x)
				{
					X = Content.x;
					Y += ChipH + Gap;
				}
				const CUIRect Chip = {X, Y, W, ChipH};
				X += W + Gap;
				const float Hover = Ui()->HoverAnim(&s_aChip[i]);
				if(On)
					CCNeon::DrawFramed(Chip, aKinds[i].m_Color.WithAlpha(0.22f), aKinds[i].m_Color.WithAlpha(0.8f), ChipH / 2.0f);
				else
					CCNeon::DrawFramed(Chip, ColorRGBA(1.0f, 1.0f, 1.0f, 0.04f + 0.06f * Hover), CCNeon::LINE, ChipH / 2.0f);
				CCCosmetics::DrawDiamond(Graphics(), vec2(Chip.x + 11.0f, Chip.y + ChipH / 2.0f), 5.0f, 7.0f, 0.0f, aKinds[i].m_Color.WithAlpha(On ? 1.0f : 0.6f));
				CUIRect Text = Chip;
				Text.VSplitLeft(19.0f, nullptr, &Text);
				H.Label(Text, aKinds[i].m_pName, FontSize, TEXTALIGN_ML, On ? CCNeon::TEXT : CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, Hover));
				if(Ui()->DoButtonLogic(&s_aChip[i], 0, &Chip, BUTTONFLAG_LEFT))
					Toggled = i;
			}
			if(Toggled >= 0)
			{
				const auto It = std::find(vPinned.begin(), vPinned.end(), Toggled);
				if(It != vPinned.end())
					vPinned.erase(It);
				else
				{
					if(vPinned.size() >= 4)
						vPinned.erase(vPinned.begin());
					vPinned.push_back(Toggled);
				}
				Unpin = -2;
			}
		}
		if(Unpin >= 0 && Unpin < (int)vPinned.size())
		{
			vPinned.erase(vPinned.begin() + Unpin);
			Unpin = -2;
		}
		if(Unpin == -2)
		{
			char aList[64] = "";
			for(size_t i = 0; i < vPinned.size(); i++)
			{
				if(i > 0)
					str_append(aList, ",");
				str_append(aList, aKinds[vPinned[i]].m_pId);
			}
			str_copy(g_Config.m_CcShowcase, aList);
		}
	}

	// ---- the look of the profile: frames and banners to wear ----
	{
		static char s_LookGlowKey;
		CCStyle::DrawCard(LookCard, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.25f * Ui()->StateAnim(&s_LookGlowKey, Ui()->MouseHovered(&LookCard), 8.0f));
		CUIRect Content, Header, Title, Tabs;
		LookCard.Margin(12.0f, &Content);
		Content.HSplitTop(20.0f, &Header, &Content);
		Content.HSplitTop(8.0f, nullptr, &Content);
		Header.VSplitRight(std::min(Header.w * 0.5f, 170.0f), &Title, &Tabs);
		DrawSmallTitle(Ui(), &Title, Localize("Profile look"), 14.0f);

		// frames or banners
		{
			Tabs.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.05f), IGraphics::CORNER_ALL, Tabs.h / 2.0f);
			CUIRect Inner, aTab[2];
			Tabs.Margin(2.0f, &Inner);
			Inner.VSplitMid(&aTab[0], &aTab[1]);
			static CButtonContainer s_aLookTabs[2];
			static char s_aLookTabKeys[2];
			for(int Tab = 0; Tab < 2; Tab++)
			{
				const bool Selected = s_LookTab == Tab;
				const float SelectA = Ui()->StateAnim(&s_aLookTabKeys[Tab], Selected);
				const float HoverA = Ui()->HoverAnim(&s_aLookTabs[Tab]);
				if(HoverA > 0.01f)
					aTab[Tab].Draw(CCStyle::HOVER.WithMultipliedAlpha(HoverA), IGraphics::CORNER_ALL, aTab[Tab].h / 2.0f);
				if(SelectA > 0.01f)
					aTab[Tab].Draw(CCStyle::ACCENT.WithMultipliedAlpha(SelectA), IGraphics::CORNER_ALL, aTab[Tab].h / 2.0f);
				SLabelProperties Props;
				Props.SetColor(CCStyle::Mix(CCStyle::TEXT_DIM, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), SelectA));
				Ui()->DoLabel(&aTab[Tab], Localize(CCSeason::CategoryName(Tab == 0 ? CCSeason::CAT_FRAME : CCSeason::CAT_BANNER), "Locker"), 10.0f, TEXTALIGN_MC, Props);
				if(Ui()->DoButtonLogic(&s_aLookTabs[Tab], 0, &aTab[Tab], BUTTONFLAG_LEFT))
				{
					s_LookTab = Tab;
					s_aLookHint[0] = '\0';
				}
			}
		}

		// the cards
		static std::vector<CButtonContainer> s_vLookButtons;
		s_vLookButtons.resize(std::max<size_t>(s_vLookButtons.size(), CCSeason::NumItems()));
		const float CellW = (Content.w - LookGap * (LookCols - 1)) / LookCols;
		int Clicked = -1;
		for(size_t Index = 0; Index < vLookItems.size(); Index++)
		{
			const int ItemIndex = vLookItems[Index];
			const CCSeason::SItem &Item = CCSeason::ItemAt(ItemIndex);
			CUIRect Card;
			Card.x = Content.x + (Index % LookCols) * (CellW + LookGap);
			Card.y = Content.y + (Index / LookCols) * (LookCellH + LookGap);
			Card.w = CellW;
			Card.h = LookCellH;

			const bool Owned = Season.Owned(Item);
			const bool Worn = str_comp(Season.Equipped(Item.m_Cat), Item.m_pId) == 0;
			const bool Looked = str_comp(s_aLookHint, Item.m_pId) == 0;
			const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
			const float Hover = Ui()->HoverAnim(&s_vLookButtons[ItemIndex]);
			const float Rounding = CCNeon::Scaled(6.0f, Card);

			if(Worn)
				CCNeon::Glow(Card, Rounding, Rare, 0.8f, IGraphics::CORNER_ALL, 1.0f, 3);
			CCNeon::DrawFramed(Card, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::HOVER, Hover), Looked || Worn ? Rare.WithAlpha(0.9f) : Rare.WithAlpha(0.22f + 0.3f * Hover), Rounding);

			CUIRect IconArea, NameArea;
			Card.HSplitBottom(13.0f, &IconArea, &NameArea);
			IconArea.Margin(3.0f, &IconArea);
			Ui()->ClipEnable(&Card);
			CcDrawItemIcon(Graphics(), GameClient(), H, Item, IconArea, MenuTime, !Owned);
			Ui()->ClipDisable();
			NameArea.VMargin(3.0f, &NameArea);
			H.Label(NameArea, Localize(Item.m_pName), 8.0f, TEXTALIGN_MC, Owned ? CCNeon::TEXT : CCNeon::TEXT_DIM);

			if(!Owned)
			{
				Card.Draw(ColorRGBA(0.03f, 0.02f, 0.05f, 0.35f), IGraphics::CORNER_ALL, Rounding);
				CUIRect LockRect;
				LockRect.w = 10.0f;
				LockRect.h = 10.0f;
				LockRect.x = Card.x + Card.w - LockRect.w - 3.0f;
				LockRect.y = Card.y + 3.0f;
				H.Icon(LockRect, FontIcon::LOCK, 7.0f, CCNeon::TEXT_SUB);
			}
			else if(Worn)
			{
				const vec2 Dot(Card.x + Card.w - 8.0f, Card.y + 8.0f);
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(5.0f, 5.0f), 0.0f, Rare);
				CCCosmetics::DrawCheck(Graphics(), Dot, 6.0f, CCNeon::Rgb(0x0C0911));
			}

			if(Ui()->DoButtonLogic(&s_vLookButtons[ItemIndex], 0, &Card, BUTTONFLAG_LEFT))
				Clicked = ItemIndex;
		}
		if(Clicked >= 0)
		{
			const CCSeason::SItem &Item = CCSeason::ItemAt(Clicked);
			if(Season.Owned(Item))
			{
				Season.Equip(Item.m_Cat, Item.m_pId);
				s_aLookHint[0] = '\0';
			}
			else
				str_copy(s_aLookHint, Item.m_pId);
		}

		// under the cards: how a locked one opens, or a short help
		{
			CUIRect HintRect = Content;
			HintRect.y = Content.y + LookRows * LookCellH + (LookRows - 1) * LookGap + 8.0f;
			HintRect.h = 14.0f;
			const CCSeason::SItem *pLooked = s_aLookHint[0] ? CCSeason::Find(s_aLookHint) : nullptr;
			if(pLooked && !Season.Owned(*pLooked))
			{
				char aUnlock[96];
				Season.UnlockText(*pLooked, aUnlock, sizeof(aUnlock));
				str_format(aBuf, sizeof(aBuf), "%s · %s", Localize(pLooked->m_pName), aUnlock);
				CUIRect IconRect = HintRect;
				IconRect.w = 12.0f;
				HintRect.VSplitLeft(15.0f, nullptr, &HintRect);
				H.Icon(IconRect, FontIcon::LOCK, 8.5f, CCNeon::TEXT_SUB);
				H.Label(HintRect, aBuf, 10.0f, TEXTALIGN_ML, CCSeason::RarityColor(pLooked->m_Rarity));
			}
			else
				H.Label(HintRect, Localize("Click one to wear it. The locked ones open with your level and with the battle pass."), 9.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		}
	}

	// ---- client level: a ring that fills up to the next level, the title of your tier and where experience comes from ----
	{
		const CCDaily &Daily = GameClient()->m_CDaily;
		const int64_t Xp = Daily.Xp();
		const int Lv = CCDailyPick::LevelOfXp(Xp);
		const CCDailyPick::STier &Tier = CCDailyPick::TierOf(Lv);
		// the next title on the way up (the same one at the top)
		int NextFrom = Lv + 1;
		while(NextFrom < 999 && CCDailyPick::TierOf(NextFrom).m_pTitle == Tier.m_pTitle)
			NextFrom++;
		const CCDailyPick::STier &NextTier = CCDailyPick::TierOf(NextFrom);
		const ColorRGBA TierColor = ColorRGBA(((Tier.m_Color >> 16) & 0xFF) / 255.0f, ((Tier.m_Color >> 8) & 0xFF) / 255.0f, (Tier.m_Color & 0xFF) / 255.0f, 1.0f);
		const float Progress = Daily.LevelProgress() * Intro;

		static char s_LevelGlowKey;
		CCStyle::DrawCard(LevelCard, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.3f + 0.3f * Ui()->StateAnim(&s_LevelGlowKey, Ui()->MouseHovered(&LevelCard), 8.0f));
		CUIRect Content, Ring, Info, Sources;
		LevelCard.Margin(12.0f, &Content);
		Content.VSplitLeft(Content.h, &Ring, &Content);
		Content.VSplitLeft(14.0f, nullptr, &Content);
		Content.VSplitRight(std::min(250.0f, Content.w * 0.42f), &Info, &Sources);

		// the ring: grey track, the part you have in the colour of your tier, with a soft glow
		{
			const vec2 Center(Ring.x + Ring.w / 2.0f, Ring.y + Ring.h / 2.0f);
			const float Outer = std::min(Ring.w, Ring.h) / 2.0f;
			const float Inner = Outer * 0.8f;
			Graphics()->TextureClear();
			Graphics()->QuadsBegin();
			DrawRingPart(Graphics(), Center, Inner, Outer, 0.0f, 2.0f * pi, ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f));
			DrawRingPart(Graphics(), Center, Outer, Outer + 3.0f, 0.0f, 2.0f * pi * Progress, TierColor.WithAlpha(0.18f));
			DrawRingPart(Graphics(), Center, Inner, Outer, 0.0f, 2.0f * pi * Progress, TierColor);
			Graphics()->QuadsEnd();
			char aLv[16];
			str_format(aLv, sizeof(aLv), "%d", Lv);
			CUIRect Number, Caption;
			Number.x = Center.x - Inner;
			Number.w = Inner * 2.0f;
			Number.y = Center.y - 13.0f;
			Number.h = 20.0f;
			Caption = Number;
			Caption.y += 18.0f;
			Caption.h = 9.0f;
			Ui()->DoLabel(&Number, aLv, 20.0f, TEXTALIGN_MC);
			SLabelProperties Props;
			Props.SetColor(CCStyle::TEXT_DIM);
			Ui()->DoLabel(&Caption, CCStyle::Upper(Localize("Level")).c_str(), 7.5f, TEXTALIGN_MC, Props);
		}

		// title, experience and the bar to the next level
		{
			CUIRect Line;
			Info.HSplitTop(4.0f, nullptr, &Info);
			Info.HSplitTop(14.0f, &Line, &Info);
			DrawSmallTitle(Ui(), &Line, Localize("Client level"), 10.0f);
			Info.HSplitTop(22.0f, &Line, &Info);
			SLabelProperties TitleProps;
			TitleProps.SetColor(TierColor);
			TitleProps.m_MaxWidth = Line.w;
			TitleProps.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Line, Localize(Tier.m_pTitle, "Client level"), 18.0f, TEXTALIGN_ML, TitleProps);

			const int64_t From = CCDailyPick::XpOfLevel(Lv), To = CCDailyPick::XpOfLevel(Lv + 1);
			Info.HSplitTop(6.0f, nullptr, &Info);
			CUIRect Bar;
			Info.HSplitTop(6.0f, &Bar, &Info);
			Bar.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.07f), IGraphics::CORNER_ALL, 3.0f);
			CUIRect Fill = Bar;
			Fill.w = std::max(6.0f, Bar.w * Progress);
			Fill.Draw(TierColor.WithAlpha(0.25f), IGraphics::CORNER_ALL, 3.0f);
			Fill.HMargin(1.0f, &Fill);
			Fill.Draw(TierColor, IGraphics::CORNER_ALL, 2.0f);
			Info.HSplitTop(4.0f, nullptr, &Info);
			Info.HSplitTop(12.0f, &Line, &Info);
			char aXp[128];
			if(NextTier.m_From > Lv && NextTier.m_pTitle != Tier.m_pTitle)
				str_format(aXp, sizeof(aXp), Localize("%lld / %lld XP · %s at level %d"), (long long)(Xp - From), (long long)(To - From), Localize(NextTier.m_pTitle, "Client level"), NextTier.m_From);
			else
				str_format(aXp, sizeof(aXp), Localize("%lld / %lld XP to the next level"), (long long)(Xp - From), (long long)(To - From));
			SLabelProperties XpProps;
			XpProps.SetColor(CCStyle::TEXT_DIM);
			XpProps.m_MaxWidth = Line.w;
			XpProps.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Line, aXp, 9.0f, TEXTALIGN_ML, XpProps);
		}

		// where your experience comes from
		{
			CUIRect Divider = Sources;
			Divider.w = 0.6f;
			Divider.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.07f), IGraphics::CORNER_NONE, 0.0f);
			Sources.VSplitLeft(12.0f, nullptr, &Sources);
			const CCPlaytime &PT = GameClient()->m_CPlaytime;
			char aaLines[3][96];
			str_format(aaLines[0], sizeof(aaLines[0]), Localize("Minutes in game: +%lld"), (long long)(PT.Total() / 60));
			str_format(aaLines[1], sizeof(aaLines[1]), Localize("Finished maps: +%lld"), (long long)(PT.NumFinished() * 30LL + PT.Points() * 4LL));
			str_format(aaLines[2], sizeof(aaLines[2]), Localize("Maps of the day: +%lld"), (long long)Daily.DailyDays() * 150LL);
			for(int i = 0; i < 3; i++)
			{
				CUIRect Line;
				Sources.HSplitTop(17.0f, &Line, &Sources);
				SLabelProperties Props;
				Props.SetColor(i == 2 ? CCStyle::ACCENT_TEXT : CCStyle::TEXT);
				Props.m_MaxWidth = Line.w;
				Props.m_EllipsisAtEnd = true;
				Ui()->DoLabel(&Line, aaLines[i], 10.0f, TEXTALIGN_ML, Props);
			}
		}
	}

	// ---- playtime ----
	{
		static char s_PlaytimeGlowKey;
		CCStyle::DrawCard(PlaytimeCard, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.25f * Ui()->StateAnim(&s_PlaytimeGlowKey, Ui()->MouseHovered(&PlaytimeCard), 8.0f));
		CUIRect Content, Header;
		PlaytimeCard.Margin(12.0f, &Content);
		Content.HSplitTop(18.0f, &Header, &Content);
		Content.HSplitTop(6.0f, nullptr, &Content);
		{
			CUIRect Title;
			Header.VSplitLeft(220.0f, &Title, &Header);
			DrawSmallTitle(Ui(), &Title, Localize("KoG statistics"), 14.0f);
		}

		CUIRect Ring, Tiles, MapList;
		Content.VSplitLeft(Content.h + 4.0f, &Ring, &Content);
		Content.VSplitLeft(14.0f, nullptr, &Content);
		Content.VSplitRight(std::min(220.0f, Content.w * 0.38f), &Tiles, &MapList);
		Tiles.VSplitRight(14.0f, &Tiles, nullptr);

		// ring: every category its own piece, it sweeps around when the page opens
		{
			const vec2 Center(Ring.x + Ring.w / 2.0f, Ring.y + Ring.h / 2.0f);
			const float Outer = std::min(Ring.w, Ring.h) / 2.0f;
			const float Inner = Outer * 0.78f;
			Graphics()->TextureClear();
			Graphics()->QuadsBegin();
			DrawRingPart(Graphics(), Center, Inner, Outer, 0.0f, 2.0f * pi, ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f));
			float Angle = 0.0f;
			const float Sweep = 2.0f * pi * Intro;
			for(int Category = 0; Category < CCPlaytime::NUM_CATEGORIES && Total > 0; Category++)
			{
				const float Part = 2.0f * pi * (float)Playtime.CategorySeconds(Category) / (float)Total;
				const float A0 = Angle, A1 = std::min(Angle + Part, Sweep);
				DrawRingPart(Graphics(), Center, Inner, Outer, A0, A1, PlaytimeCategoryColor(Category));
				Angle += Part;
			}
			Graphics()->QuadsEnd();

			char aTotal[32];
			CCPlaytime::FormatTime((int64_t)(Total * Intro), aTotal, sizeof(aTotal));
			CUIRect TotalLabel, InGame;
			TotalLabel.x = Center.x - Inner;
			TotalLabel.w = Inner * 2.0f;
			TotalLabel.y = Center.y - 14.0f;
			TotalLabel.h = 18.0f;
			InGame = TotalLabel;
			InGame.y += 18.0f;
			InGame.h = 10.0f;
			Ui()->DoLabel(&TotalLabel, aTotal, 16.0f, TEXTALIGN_MC);
			SLabelProperties Props;
			Props.SetColor(CCStyle::ACCENT_TEXT);
			Ui()->DoLabel(&InGame, CCStyle::Upper(Localize("In game")).c_str(), 8.0f, TEXTALIGN_MC, Props);
		}

		// category tiles, 4 x 2
		{
			static char s_aTileKeys[8];
			CUIRect aRows[2];
			Tiles.HSplitMid(&aRows[0], &aRows[1], 8.0f);
			for(int Category = 0; Category < 8; Category++)
			{
				CUIRect &Row = aRows[Category / 4];
				CUIRect Tile;
				const int InRow = Category % 4;
				Row.VSplitLeft((Row.w - (3 - InRow) * 8.0f) / (4 - InRow), &Tile, &Row);
				if(InRow < 3)
					Row.VSplitLeft(8.0f, nullptr, &Row);
				const int64_t Seconds = Playtime.CategorySeconds(Category);
				const float Share = Total > 0 ? (float)Seconds / (float)Total : 0.0f;
				const float HoverA = Ui()->StateAnim(&s_aTileKeys[Category], Ui()->MouseHovered(&Tile), 12.0f);
				// tiles you played get a red tint, the stronger the more you played
				const ColorRGBA Base = Seconds > 0 ? CCStyle::Mix(ColorRGBA(0.12f, 0.06f, 0.08f, 1.0f), ColorRGBA(0.3f, 0.04f, 0.09f, 1.0f), std::min(1.0f, Share * 2.0f)) : ColorRGBA(0.1f, 0.095f, 0.105f, 1.0f);
				CCStyle::DrawCard(Tile, 7.0f, Base, Seconds > 0 ? 0.25f + 0.5f * HoverA : 0.4f * HoverA);
				CUIRect Inner, Name, Value;
				Tile.Margin(vec2(8.0f, 6.0f), &Inner);
				Inner.HSplitMid(&Name, &Value);
				str_format(aBuf, sizeof(aBuf), "%s", CCStyle::Upper(Localize(CCPlaytime::CategoryName(Category), "Playtime category")).c_str());
				SLabelProperties NameProps;
				NameProps.m_MaxWidth = Name.w;
				NameProps.m_EllipsisAtEnd = true;
				NameProps.SetColor(CCStyle::TEXT);
				Ui()->DoLabel(&Name, aBuf, 9.0f, TEXTALIGN_ML, NameProps);
				char aTime[32];
				CCPlaytime::FormatTime(Seconds, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "%s  %d%%", aTime, round_to_int(Share * 100.0f));
				SLabelProperties ValueProps;
				ValueProps.m_MaxWidth = Value.w;
				ValueProps.m_EllipsisAtEnd = true;
				ValueProps.SetColor(PlaytimeCategoryColor(Category));
				Ui()->DoLabel(&Value, aBuf, 9.0f, TEXTALIGN_ML, ValueProps);
			}
		}

		// maps you spent the most time on
		{
			CUIRect Divider = MapList;
			Divider.w = 0.6f;
			Divider.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.07f), IGraphics::CORNER_NONE, 0.0f);
			MapList.VSplitLeft(12.0f, nullptr, &MapList);
			MapList.HSplitTop(16.0f, &Label, &MapList);
			DrawSmallTitle(Ui(), &Label, Localize("Most time spent on maps"), 9.0f);
			const std::vector<const CCPlaytime::SMap *> vpTop = Playtime.TopMaps(5);
			if(vpTop.empty())
			{
				MapList.HSplitTop(18.0f, &Label, &MapList);
				SLabelProperties Props;
				Props.SetColor(CCStyle::TEXT_DIM);
				Ui()->DoLabel(&Label, Localize("Play a map and it shows up here"), 10.0f, TEXTALIGN_ML, Props);
			}
			static char s_aRowKeys[5];
			for(int i = 0; i < (int)vpTop.size(); i++)
			{
				CUIRect Row, Number, Time;
				MapList.HSplitTop(std::min(21.0f, MapList.h / (vpTop.size() - i)), &Row, &MapList);
				const float HoverA = Ui()->StateAnim(&s_aRowKeys[i], Ui()->MouseHovered(&Row), 12.0f);
				if(HoverA > 0.01f)
					Row.Draw(CCStyle::ACCENT.WithAlpha(0.12f * HoverA), IGraphics::CORNER_ALL, 5.0f);
				// rows slide in one after another
				const float RowIntro = std::clamp(Intro * 1.6f - i * 0.12f, 0.0f, 1.0f);
				Row.x += (1.0f - RowIntro) * 12.0f + 3.0f * HoverA;
				Row.VSplitLeft(18.0f, &Number, &Row);
				Row.VSplitRight(50.0f, &Row, &Time);
				str_format(aBuf, sizeof(aBuf), "%02d", i + 1);
				SLabelProperties NumberProps;
				NumberProps.SetColor(CCStyle::ACCENT_TEXT.WithAlpha(0.75f * RowIntro));
				Ui()->DoLabel(&Number, aBuf, 8.5f, TEXTALIGN_ML, NumberProps);
				SLabelProperties NameProps;
				NameProps.m_MaxWidth = Row.w;
				NameProps.m_EllipsisAtEnd = true;
				NameProps.SetColor(CCStyle::TEXT.WithAlpha(RowIntro));
				Ui()->DoLabel(&Row, vpTop[i]->m_Name.c_str(), 11.0f, TEXTALIGN_ML, NameProps);
				char aTime[32];
				CCPlaytime::FormatTime(vpTop[i]->m_Seconds, aTime, sizeof(aTime));
				SLabelProperties TimeProps;
				TimeProps.SetColor(CCStyle::ACCENT_TEXT.WithAlpha(RowIntro));
				Ui()->DoLabel(&Time, aTime, 9.5f, TEXTALIGN_MR, TimeProps);
			}
		}
	}

	// ---- KoG: who you play with and your maps ----
	{
		static char s_KogGlowKey;
		CCStyle::DrawCard(KogCard, CCStyle::CARD_ROUNDING, CCStyle::CARD, 0.25f * Ui()->StateAnim(&s_KogGlowKey, Ui()->MouseHovered(&KogCard), 8.0f));
		const CCKogStats &Kog = GameClient()->m_CKogStats;
		const bool Known = Kog.KnownForName(g_Config.m_PlayerName);
		const CCKogParse::SDetails &Details = Kog.Details();
		CUIRect Content, Mates, Maps;
		KogCard.Margin(12.0f, &Content);
		Content.VSplitMid(&Mates, &Maps, 24.0f);

		const auto Empty = [&](CUIRect Rect, const char *pText) {
			Rect.HSplitTop(18.0f, &Rect, nullptr);
			SLabelProperties Props;
			Props.SetColor(CCStyle::TEXT_DIM);
			Props.m_MaxWidth = Rect.w;
			Props.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Rect, pText, 10.0f, TEXTALIGN_ML, Props);
		};
		const char *pNoData = Kog.Loading() ? Localize("Loading...") : Kog.NotFound() ? Localize("No such nickname on KoG") : Localize("No answer from the KoG site yet");

		// teammates as chips that wrap into rows, they grow in one after another
		Mates.HSplitTop(16.0f, &Label, &Mates);
		DrawSmallTitle(Ui(), &Label, Localize("Favourite teammates"), 11.0f);
		Mates.HSplitTop(8.0f, nullptr, &Mates);
		if(!Known || Details.m_vTeammates.empty())
			Empty(Mates, Known ? Localize("No team finishes on KoG yet") : pNoData);
		else
		{
			static char s_aMateKeys[10];
			const float ChipH = 24.0f, Gap = 6.0f, FontSize = 11.0f;
			float X = Mates.x, Y = Mates.y;
			for(size_t i = 0; i < Details.m_vTeammates.size() && i < 10; i++)
			{
				const CCKogParse::STeammate &Mate = Details.m_vTeammates[i];
				char aTimes[16];
				str_format(aTimes, sizeof(aTimes), "×%d", Mate.m_Times);
				const float NameW = TextRender()->TextWidth(FontSize, Mate.m_Name.c_str());
				const float TimesW = TextRender()->TextWidth(FontSize - 1.5f, aTimes);
				const float W = std::min(Mates.w, NameW + TimesW + 26.0f);
				if(X + W > Mates.x + Mates.w && X > Mates.x)
				{
					X = Mates.x;
					Y += ChipH + Gap;
				}
				if(Y + ChipH > Mates.y + Mates.h)
					break;
				CUIRect Chip = {X, Y, W, ChipH};
				X += W + Gap;
				// each chip fades in a moment after the one before it
				const float Appear = std::clamp(Intro * 1.6f - i * 0.08f, 0.0f, 1.0f);
				const float HoverA = Ui()->StateAnim(&s_aMateKeys[i], Ui()->MouseHovered(&Chip), 12.0f);
				Chip.y += (1.0f - Appear) * 6.0f;
				// the one you play with most is lit in the client colour
				const ColorRGBA Base = i == 0 ? CCStyle::ACCENT_SOFT : CCStyle::BUTTON;
				Chip.Draw(CCStyle::Mix(Base, CCStyle::ACCENT, 0.35f * HoverA).WithMultipliedAlpha(Appear), IGraphics::CORNER_ALL, ChipH / 2.0f);
				CUIRect Name, Times;
				Chip.VMargin(10.0f, &Chip);
				Chip.VSplitRight(TimesW + 4.0f, &Name, &Times);
				SLabelProperties Props;
				Props.m_MaxWidth = Name.w;
				Props.m_EllipsisAtEnd = true;
				Props.SetColor(CCStyle::TEXT.WithMultipliedAlpha(Appear));
				Ui()->DoLabel(&Name, Mate.m_Name.c_str(), FontSize, TEXTALIGN_ML, Props);
				SLabelProperties TimesProps;
				TimesProps.SetColor((i == 0 ? CCStyle::ACCENT_TEXT : CCStyle::TEXT_DIM).WithMultipliedAlpha(Appear));
				Ui()->DoLabel(&Times, aTimes, FontSize - 1.5f, TEXTALIGN_MR, TimesProps);
			}
		}

		// maps: the one played most, then the best placements
		CUIRect Divider = Maps;
		Divider.x -= 12.0f;
		Divider.w = 0.6f;
		Divider.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.07f), IGraphics::CORNER_NONE, 0.0f);
		Maps.HSplitTop(16.0f, &Label, &Maps);
		DrawSmallTitle(Ui(), &Label, Localize("Favourite maps on KoG"), 11.0f);
		Maps.HSplitTop(6.0f, nullptr, &Maps);
		if(!Known || (Details.m_MostPlayed.empty() && Details.m_vBestMaps.empty()))
			Empty(Maps, Known ? Localize("Finish a map on KoG and it shows up here") : pNoData);
		else
		{
			static char s_aMapKeys[5];
			int Row = 0;
			const auto MapRow = [&](const char *pLeft, const char *pRight, bool Lit) {
				if(Maps.h < 18.0f || Row >= 5)
					return;
				CUIRect Line, Left, Right;
				Maps.HSplitTop(19.0f, &Line, &Maps);
				Maps.HSplitTop(3.0f, nullptr, &Maps);
				const float HoverA = Ui()->StateAnim(&s_aMapKeys[Row], Ui()->MouseHovered(&Line), 12.0f);
				const float Appear = std::clamp(Intro * 1.6f - Row * 0.1f, 0.0f, 1.0f);
				Line.Draw((Lit ? CCStyle::ACCENT_SOFT : CCStyle::HOVER).WithMultipliedAlpha(Appear * (0.6f + 0.4f * HoverA)), IGraphics::CORNER_ALL, 6.0f);
				Line.VMargin(8.0f, &Line);
				Line.VSplitRight(std::min(Line.w * 0.45f, TextRender()->TextWidth(10.0f, pRight) + 6.0f), &Left, &Right);
				SLabelProperties Props;
				Props.m_MaxWidth = Left.w;
				Props.m_EllipsisAtEnd = true;
				Props.SetColor(CCStyle::TEXT.WithMultipliedAlpha(Appear));
				Ui()->DoLabel(&Left, pLeft, 10.5f, TEXTALIGN_ML, Props);
				SLabelProperties RightProps;
				RightProps.SetColor((Lit ? CCStyle::ACCENT_TEXT : CCStyle::TEXT_DIM).WithMultipliedAlpha(Appear));
				Ui()->DoLabel(&Right, pRight, 10.0f, TEXTALIGN_MR, RightProps);
				Row++;
			};
			char aLeft[160], aRight[64];
			if(!Details.m_MostPlayed.empty())
			{
				str_format(aRight, sizeof(aRight), Localize("played %d times"), Details.m_MostPlayedTimes);
				MapRow(Details.m_MostPlayed.c_str(), aRight, true);
			}
			for(const CCKogParse::SBestMap &Map : Details.m_vBestMaps)
			{
				str_format(aLeft, sizeof(aLeft), "#%d  %s", Map.m_Place, Map.m_Map.c_str());
				str_format(aRight, sizeof(aRight), "%s / %d", Map.m_Time.c_str(), Map.m_Of);
				MapRow(aLeft, aRight, false);
			}
		}
	}

	// ---- team markers ----
	{
		CCStyle::DrawCard(MarkersCard);
		CUIRect Content, Line, Left;
		MarkersCard.Margin(12.0f, &Content);
		Content.HSplitTop(16.0f, &Label, &Content);
		DrawSmallTitle(Ui(), &Label, Localize("Team markers"), 11.0f);
		Content.HSplitTop(6.0f, nullptr, &Content);
		Content.HSplitTop(20.0f, &Line, &Content);
		Line.VSplitLeft(Line.w * 0.5f, &Left, &Line);
		if(DoButton_CheckBox(&g_Config.m_CcMarkers, Localize("Show and share markers"), g_Config.m_CcMarkers, &Left))
			g_Config.m_CcMarkers ^= 1;
		if(DoButton_CheckBox(&g_Config.m_CcMarkerSound, Localize("Sound of a marker"), g_Config.m_CcMarkerSound, &Line))
			g_Config.m_CcMarkerSound ^= 1;
		Content.HSplitTop(4.0f, nullptr, &Content);
		Content.HSplitTop(14.0f, &Line, &Content);
		SLabelProperties Props;
		Props.SetColor(CCStyle::TEXT_DIM);
		Props.m_MaxWidth = Line.w;
		Props.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Line, Localize("Set the keys in Controls. Your team sees a marker when someone there uses Cr1stal Client too."), 9.0f, TEXTALIGN_ML, Props);
	}

	// ---- HUD: the editor and the statistics of the run ----
	{
		CCStyle::DrawCard(HudCard);
		CUIRect Content, Line, Left, Right;
		HudCard.Margin(12.0f, &Content);
		Content.HSplitTop(16.0f, &Label, &Content);
		DrawSmallTitle(Ui(), &Label, Localize("HUD and run statistics"), 11.0f);
		Content.HSplitTop(6.0f, nullptr, &Content);

		// the editor moves and resizes the parts of the HUD, it opens on top of the game
		Content.HSplitTop(22.0f, &Line, &Content);
		Line.VSplitMid(&Left, &Right, 10.0f);
		static CButtonContainer s_HudEditorButton;
		const bool CanOpenHudEditor = Client()->State() == IClient::STATE_ONLINE || Client()->State() == IClient::STATE_DEMOPLAYBACK;
		if(DoButton_Menu(&s_HudEditorButton, Localize("HUD editor"), CanOpenHudEditor ? 0 : -1, &Left) && CanOpenHudEditor)
		{
			SetActive(false);
			GameClient()->m_HudEditor.Activate();
		}
		GameClient()->m_Tooltips.DoToolTip(&s_HudEditorButton, &Left, CanOpenHudEditor ? Localize("Move and resize the parts of the HUD, the run statistics too") : Localize("Join a game first"));
		if(DoButton_CheckBox(&g_Config.m_CcRunStats, Localize("Run statistics"), g_Config.m_CcRunStats, &Right))
			g_Config.m_CcRunStats ^= 1;

		// what the statistics show
		Content.HSplitTop(6.0f, nullptr, &Content);
		Content.HSplitTop(20.0f, &Line, &Content);
		CUIRect Third;
		Line.VSplitLeft(Line.w / 3.0f, &Third, &Line);
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsFreeze, Localize("Time in freeze"), g_Config.m_CcRunStatsFreeze, &Third))
			g_Config.m_CcRunStatsFreeze ^= 1;
		Line.VSplitLeft(Line.w / 2.0f, &Third, &Line);
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsHooks, Localize("Hooks"), g_Config.m_CcRunStatsHooks, &Third))
			g_Config.m_CcRunStatsHooks ^= 1;
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsJumps, Localize("Jumps"), g_Config.m_CcRunStatsJumps, &Line))
			g_Config.m_CcRunStatsJumps ^= 1;

		Content.HSplitTop(6.0f, nullptr, &Content);
		Content.HSplitTop(20.0f, &Line, &Content);
		Line.VSplitLeft(Line.w / 3.0f, &Third, &Line);
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsSpeed, Localize("Speed"), g_Config.m_CcRunStatsSpeed, &Third))
			g_Config.m_CcRunStatsSpeed ^= 1;
		Line.VSplitLeft(Line.w / 2.0f, &Third, &Line);
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsDistance, Localize("Way"), g_Config.m_CcRunStatsDistance, &Third))
			g_Config.m_CcRunStatsDistance ^= 1;
		if(DoButton_CheckBox(&g_Config.m_CcRunStatsChat, Localize("In chat"), g_Config.m_CcRunStatsChat, &Line))
			g_Config.m_CcRunStatsChat ^= 1;

		Content.HSplitTop(4.0f, nullptr, &Content);
		Content.HSplitTop(14.0f, &Line, &Content);
		SLabelProperties Props;
		Props.SetColor(CCStyle::TEXT_DIM);
		Props.m_MaxWidth = Line.w;
		Props.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Line, Localize("The numbers start when the time starts and stay for a few seconds after the finish. Console: cc_hud_editor."), 9.0f, TEXTALIGN_ML, Props);
	}

	// ---- country ----
	CCStyle::DrawCard(CountryCard);
	CountryCard.Margin(12.0f, &MainView);
	MainView.HSplitTop(16.0f, &Label, &MainView);
	DrawSmallTitle(Ui(), &Label, Localize("Country"), 11.0f);
	MainView.HSplitTop(6.0f, nullptr, &MainView);
	CUIRect QuickSearch;

	// country flag selector
	static CLineInputBuffered<25> s_FlagFilterInput;

	class CCountryFlagEntry
	{
	public:
		const CCountryFlags::CCountryFlag *m_pFlag;
		std::optional<std::pair<int, int>> m_NameMatch;
	};
	std::vector<CCountryFlagEntry> vFilteredFlags;
	for(size_t i = 0; i < GameClient()->m_CountryFlags.Num(); ++i)
	{
		const CCountryFlags::CCountryFlag &Entry = GameClient()->m_CountryFlags.GetByIndex(i);
		if(!s_FlagFilterInput.IsEmpty())
		{
			const char *pNameMatchEnd;
			const char *pNameMatchStart = str_utf8_find_nocase(Entry.m_aCountryCodeString, s_FlagFilterInput.GetString(), &pNameMatchEnd);
			if(pNameMatchStart != nullptr)
			{
				vFilteredFlags.emplace_back(&Entry, std::make_pair<int, int>(pNameMatchStart - Entry.m_aCountryCodeString, pNameMatchEnd - pNameMatchStart));
			}
		}
		else
		{
			vFilteredFlags.emplace_back(&Entry, std::nullopt);
		}
	}

	MainView.HSplitBottom(20.0f, &MainView, &QuickSearch);
	MainView.HSplitBottom(5.0f, &MainView, nullptr);
	QuickSearch.VSplitLeft(220.0f, &QuickSearch, nullptr);

	int OldSelected = -1;
	static CListBox s_ListBox;
	s_ListBox.DoStart(48.0f, vFilteredFlags.size(), 10, 3, OldSelected, &MainView);

	for(size_t i = 0; i < vFilteredFlags.size(); i++)
	{
		const CCountryFlagEntry &Entry = vFilteredFlags[i];

		if(Entry.m_pFlag->m_CountryCode == *pCountry)
			OldSelected = i;

		const CListboxItem Item = s_ListBox.DoNextItem(&Entry.m_pFlag->m_CountryCode, OldSelected >= 0 && (size_t)OldSelected == i);
		if(!Item.m_Visible)
			continue;

		CUIRect FlagRect;
		Item.m_Rect.Margin(5.0f, &FlagRect);
		FlagRect.HSplitBottom(12.0f, &FlagRect, &Label);
		Label.HSplitTop(2.0f, nullptr, &Label);
		const float OldWidth = FlagRect.w;
		FlagRect.w = FlagRect.h * 2;
		FlagRect.x += (OldWidth - FlagRect.w) / 2.0f;
		GameClient()->m_CountryFlags.Render(Entry.m_pFlag->m_CountryCode, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), FlagRect.x, FlagRect.y, FlagRect.w, FlagRect.h);

		if(Entry.m_pFlag->m_Texture.IsValid() || Entry.m_pFlag->m_CountryCode == CountryCode::DEFAULT)
		{
			SLabelProperties Props;
			Props.m_MaxWidth = Label.w - 5.0f;
			if(Entry.m_NameMatch.has_value())
			{
				const auto [MatchStart, MatchLength] = Entry.m_NameMatch.value();
				Props.m_vColorSplits.emplace_back(MatchStart, MatchLength, ColorRGBA(0.4f, 0.4f, 1.0f, 1.0f));
			}
			Ui()->DoLabel(&Label, Entry.m_pFlag->m_aCountryCodeString, 10.0f, TEXTALIGN_MC, Props);
		}
	}

	const int NewSelected = s_ListBox.DoEnd();
	if(OldSelected != NewSelected)
	{
		*pCountry = vFilteredFlags[NewSelected].m_pFlag->m_CountryCode;
		SetNeedSendInfo();
	}

	if(GameClient()->m_CountryFlags.Num() > 0 && vFilteredFlags.empty())
	{
		CUIRect FilterLabel, ResetButton;
		MainView.HMargin((MainView.h - (16.0f + 18.0f + 8.0f)) / 2.0f, &FilterLabel);
		FilterLabel.HSplitTop(16.0f, &FilterLabel, &ResetButton);
		ResetButton.HSplitTop(8.0f, nullptr, &ResetButton);
		ResetButton.VMargin((ResetButton.w - 200.0f) / 2.0f, &ResetButton);
		Ui()->DoLabel(&FilterLabel, Localize("No country flags match your filter criteria"), 16.0f, TEXTALIGN_MC);
		static CButtonContainer s_ResetButton;
		if(DoButton_Menu(&s_ResetButton, Localize("Reset filter"), 0, &ResetButton))
		{
			s_FlagFilterInput.Clear();
		}
	}

	Ui()->DoEditBox_Search(&s_FlagFilterInput, &QuickSearch, 14.0f, !Ui()->IsPopupOpen() && !GameClient()->m_GameConsole.IsActive());

	s_ScrollRegion.End();
}
