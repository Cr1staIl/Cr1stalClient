/* Cr1stal Client: the main menu, a hub with a top bar like a game. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_neon.h"
#include "cclient_season.h"
#include "cclient_style.h"
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/math.h>
#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/client_data.h>

#include <game/client/animstate.h>
#include <game/client/cclient_version.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>
#include <game/version.h>

#include <algorithm>
#include <cmath>

float CMenus::CcMenuTime()
{
	return (float)(time_get() % (time_freq() * 3600)) / (float)time_freq();
}

// ---------------------------------------------------------------------------
// a tee on its pad
// ---------------------------------------------------------------------------

void CMenus::RenderCcStand(const CCCosmetics::SStand &S)
{
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const vec2 Radius(S.m_Radius, S.m_Radius * 0.40f);
	const float Thick = Radius.y * 0.45f;
	const vec2 C = S.m_Center;
	const CCCosmetics::SPadStyle Pad = CCCosmetics::PadStyle(S.m_pPad);
	const bool DefaultPad = str_comp(S.m_pPad, "p_neon") == 0;
	const ColorRGBA Edge = S.m_Leader && DefaultPad ? CCNeon::ACCENT_HI : Pad.m_Edge;

	CCCosmetics::DrawEllipseGlow(Graphics(), C, Radius, Pad.m_Edge, S.m_Self ? 1.6f : 1.1f);

	// the body of the pad: a flat cylinder
	const ColorRGBA SideColor = CCNeon::Rgb(0x0C0911);
	CCCosmetics::DrawEllipse(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.0f, SideColor);
	{
		CUIRect Band;
		Band.x = C.x - Radius.x;
		Band.y = C.y;
		Band.w = Radius.x * 2.0f;
		Band.h = Thick;
		Band.Draw(SideColor, IGraphics::CORNER_NONE, 0.0f);
	}
	CCCosmetics::DrawEllipseRing(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.7f, Edge.WithAlpha(0.45f));
	CCCosmetics::DrawEllipse(Graphics(), C, Radius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Pad.m_Fill, S.m_Self ? 1.0f : 0.75f));
	CCCosmetics::DrawEllipseRing(Graphics(), C, Radius, 1.3f, Edge);
	CCCosmetics::DrawEllipseRing(Graphics(), C, vec2(Radius.x * 0.72f, Radius.y * 0.72f), 0.6f, Edge.WithAlpha(0.45f));
	CCCosmetics::DrawPadDecor(Graphics(), Pad, C, Radius, Time, false);

	// the tee
	CTeeRenderInfo TeeInfo;
	TeeInfo.Apply(GameClient()->m_Skins.Find(S.m_pSkin));
	TeeInfo.ApplyColors(S.m_Custom, S.m_Body, S.m_Feet);
	TeeInfo.m_Size = S.m_Radius * 1.35f;
	const CAnimState *pIdle = CAnimState::GetIdle();
	vec2 OffsetToMid;
	CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdle, &TeeInfo, OffsetToMid);
	const float MidY = C.y - TeeInfo.m_Size * 0.50f + Radius.y * 0.15f;
	const bool Playing = S.m_EmoteT >= 0.0f && S.m_EmoteT < CCCosmetics::EmoteLength(S.m_pEmote);
	const CCCosmetics::SPose Pose = Playing ? CCCosmetics::EmotePose(S.m_pEmote, S.m_EmoteT, TeeInfo.m_Size) : CCCosmetics::SPose();
	const vec2 Mid(C.x + Pose.m_Offset.x, MidY + Pose.m_Offset.y);
	vec2 Dir = S.m_Look - Mid;
	Dir = length(Dir) < 1.0f ? vec2(1.0f, 0.1f) : normalize(Dir);
	const int Eye = Playing ? Pose.m_Eye : (S.m_Happy ? EMOTE_HAPPY : EMOTE_NORMAL);
	RenderTools()->RenderTee(pIdle, &TeeInfo, Eye, Dir, vec2(Mid.x, Mid.y + OffsetToMid.y), 1.0f, false, Pose.m_BodyScale, Pose.m_FeetScale, Pose.m_BodyAngle, Pose.m_FeetAngle);
	if(Playing)
		CCCosmetics::DrawEmoteFx(GameClient(), S.m_pEmote, S.m_EmoteT, vec2(C.x, MidY), C, TeeInfo.m_Size);
	CCCosmetics::DrawPadDecor(Graphics(), Pad, C, Radius, Time, true);

	if(S.m_NoPlate)
		return;

	// the name plate
	const CCCosmetics::SPlateStyle Plate = CCCosmetics::PlateStyle(S.m_pPlate);
	const bool ClassicPlate = str_comp(S.m_pPlate, "n_classic") == 0;
	const float Scale = 1.0f - 0.09f * S.m_Depth;
	const float NameSize = 8.5f * (0.88f + 0.12f * Scale);
	const float IconW = S.m_Leader ? 9.0f : 0.0f;
	const float PlateW = std::clamp(TextRender()->TextWidth(NameSize, S.m_pName) + 12.0f + IconW, 34.0f, std::max(34.0f, Radius.x * 2.5f));
	CUIRect PlateRect;
	PlateRect.w = PlateW;
	PlateRect.h = 12.5f;
	PlateRect.x = C.x - PlateW / 2.0f;
	PlateRect.y = C.y + Radius.y + Thick + 3.0f;
	const float R = PlateRect.h / 2.0f;
	const bool SelfClassic = S.m_Self && ClassicPlate;
	const float GlowStrength = SelfClassic ? 0.7f : Plate.m_Glow;
	if(GlowStrength > 0.0f)
		CCNeon::Glow(PlateRect, R, SelfClassic ? CCNeon::NEON : Plate.m_Edge, GlowStrength, IGraphics::CORNER_ALL, 1.0f, 3);
	if(SelfClassic)
		CCNeon::DrawFramed(PlateRect, ColorRGBA(CCNeon::ACCENT.r, CCNeon::ACCENT.g, CCNeon::ACCENT.b, 0.40f), CCNeon::PRIMARY_EDGE, R);
	else if(Plate.m_Gradient)
	{
		CUIRect Outer = PlateRect;
		Outer.x -= 0.5f;
		Outer.y -= 0.5f;
		Outer.w += 1.0f;
		Outer.h += 1.0f;
		Outer.Draw(Plate.m_Edge, IGraphics::CORNER_ALL, R + 0.5f);
		PlateRect.Draw4(Plate.m_Fill, Plate.m_Fill2, Plate.m_Fill, Plate.m_Fill2, IGraphics::CORNER_ALL, R);
	}
	else
		CCNeon::DrawFramed(PlateRect, ClassicPlate ? CCNeon::ELEVATED : Plate.m_Fill, ClassicPlate ? CCNeon::LINE : Plate.m_Edge, R);

	CUIRect NameRect = PlateRect;
	if(S.m_Leader)
	{
		CUIRect IconRect;
		NameRect.VSplitLeft(IconW + 4.0f, &IconRect, &NameRect);
		IconRect.VSplitLeft(IconRect.w - 1.0f, &IconRect, nullptr);
		H.Icon(IconRect, FontIcon::STAR, 6.0f, CCNeon::ACCENT_TEXT);
	}
	else
		NameRect.VMargin(4.0f, &NameRect);
	H.Label(NameRect, S.m_pName, NameSize, S.m_Leader ? TEXTALIGN_ML : TEXTALIGN_MC, ClassicPlate ? CCNeon::TEXT : Plate.m_Text);

	// the title under the plate
	if(str_comp(S.m_pTitle, "t_none") != 0)
	{
		const CCSeason::SItem *pTitle = CCSeason::Find(S.m_pTitle);
		if(pTitle)
		{
			CUIRect TitleRect;
			TitleRect.w = std::max(PlateW, Radius.x * 2.2f);
			TitleRect.h = 8.0f;
			TitleRect.x = C.x - TitleRect.w / 2.0f;
			TitleRect.y = PlateRect.y + PlateRect.h + 0.5f;
			H.Label(TitleRect, Localize(pTitle->m_pName), 6.5f, TEXTALIGN_MC, CCSeason::RarityColor(pTitle->m_Rarity));
		}
	}
}

// ---------------------------------------------------------------------------
// the menu behind the three bars
// ---------------------------------------------------------------------------

CUi::EPopupMenuFunctionResult CMenus::PopupCcHubMenu(void *pContext, CUIRect View, bool Active)
{
	CMenus *pThis = static_cast<CMenus *>(pContext);
	const CCHubUi H(pThis->Ui(), pThis->TextRender(), pThis->Graphics());
	const bool ServerRunning = pThis->GameClient()->m_LocalServer.IsServerRunning();

	struct SEntry
	{
		const char *m_pLabel;
		const char *m_pIcon;
	};
	const SEntry aEntries[] = {
		{Localize("Servers"), FontIcon::EARTH_AMERICAS},
		{Localize("Demos"), FontIcon::CLAPPERBOARD},
		{Localize("Editor"), FontIcon::PEN_TO_SQUARE},
		{Localize("Statistics"), FontIcon::FLAG_CHECKERED},
		{ServerRunning ? Localize("Stop server") : Localize("Run server"), FontIcon::NETWORK_WIRED},
		{Localize("Settings"), FontIcon::GEAR},
	};
	constexpr int NumEntries = sizeof(aEntries) / sizeof(aEntries[0]);
	static CButtonContainer s_aButtons[NumEntries];

	View.Margin(5.0f, &View);
	for(int i = 0; i < NumEntries; i++)
	{
		CUIRect Row;
		View.HSplitTop(20.0f, &Row, &View);
		View.HSplitTop(1.0f, nullptr, &View);
		const bool Hot = Active && pThis->Ui()->HotItem() == &s_aButtons[i];
		if(Hot)
			CCNeon::DrawFramed(Row, CCNeon::HOVER, CCNeon::LINE, 5.0f);
		CUIRect IconRect, TextRect;
		Row.VSplitLeft(22.0f, &IconRect, &TextRect);
		H.Icon(IconRect, aEntries[i].m_pIcon, 9.0f, Hot ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);
		H.Label(TextRect, aEntries[i].m_pLabel, 10.5f, TEXTALIGN_ML, CCNeon::TEXT);
		if(Active && pThis->Ui()->DoButtonLogic(&s_aButtons[i], 0, &Row, BUTTONFLAG_LEFT))
		{
			pThis->m_CcHubMenuAction = i;
			return CUi::POPUP_CLOSE_CURRENT;
		}
	}
	return CUi::POPUP_KEEP_OPEN;
}

// ---------------------------------------------------------------------------
// the map of the day
// ---------------------------------------------------------------------------

void CMenus::RenderCcDailyMap(CUIRect Card)
{
	const CCHubUi H(Ui(), TextRender(), Graphics());
	CCDaily &Daily = GameClient()->m_CDaily;
	Daily.RefreshTable();
	const bool Full = Card.h >= 130.0f;
	const bool Hot = Ui()->MouseHovered(&Card);
	static float s_Hover = 0.0f;
	s_Hover = std::clamp(s_Hover + (Hot ? 1.0f : -1.0f) * std::min(Client()->RenderFrameTime(), 0.05f) * 6.0f, 0.0f, 1.0f);
	// a soft breathing neon edge, a little stronger under the mouse
	const float Breath = 0.5f + 0.5f * std::sin(CcMenuTime() * 2.2f);
	CCNeon::Glow(Card, CCNeon::Scaled(8.0f, Card), CCNeon::NEON, 0.55f + 0.35f * Breath + 0.6f * s_Hover);
	CCNeon::DrawFramed(Card, CCNeon::Lerp(CCNeon::CARD, CCNeon::ELEVATED, s_Hover), CCNeon::Lerp(CCNeon::PRIMARY_EDGE.WithAlpha(0.35f), CCNeon::PRIMARY_EDGE, s_Hover), CCNeon::Scaled(8.0f, Card));

	CUIRect Body, Head;
	Card.Margin(9.0f, &Body);
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);
	{
		CUIRect Title, Left;
		Head.VSplitRight(80.0f, &Title, &Left);
		H.Label(Title, CCStyle::Upper(Localize("Map of the day")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		char aLeft[64];
		const int SecondsLeft = Daily.SecondsLeft();
		if(SecondsLeft >= 3600)
			str_format(aLeft, sizeof(aLeft), Localize("new in %d h"), SecondsLeft / 3600);
		else
			str_format(aLeft, sizeof(aLeft), Localize("new in %d min"), std::max(1, SecondsLeft / 60));
		H.Label(Left, aLeft, 8.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}

	if(!Daily.HasMap())
	{
		CUIRect Line;
		Body.HSplitTop(16.0f, &Line, &Body);
		H.Label(Line, Localize("Loading..."), 10.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
		return;
	}
	const CCDailyPick::SMap &Map = Daily.Map();
	{
		CUIRect Line, Chip;
		Body.HSplitTop(20.0f, &Line, &Body);
		const float ChipW = TextRender()->TextWidth(8.5f, Map.m_Category.c_str()) + 12.0f;
		Line.VSplitLeft(ChipW, &Chip, &Line);
		Line.VSplitLeft(6.0f, nullptr, &Line);
		Chip.HMargin(3.5f, &Chip);
		CCNeon::DrawFramed(Chip, CCNeon::ACCENT.WithAlpha(0.18f), CCNeon::NEON.WithAlpha(0.55f), 4.0f);
		H.Label(Chip, Map.m_Category.c_str(), 8.5f, TEXTALIGN_MC, CCNeon::ACCENT_TEXT);
		H.Label(Line, Map.m_Name.c_str(), 15.0f, TEXTALIGN_ML, CCNeon::TEXT);
	}
	{
		CUIRect Line;
		Body.HSplitTop(13.0f, &Line, &Body);
		char aInfo[128];
		ColorRGBA InfoColor = CCNeon::TEXT_SUB;
		const int MyMs = Daily.MyBestMs();
		if(MyMs > 0)
		{
			char aTime[32];
			CCDaily::FormatMs(MyMs, aTime, sizeof(aTime));
			const int Place = Daily.MyPlace();
			if(Place > 0)
				str_format(aInfo, sizeof(aInfo), "%s  %s · #%d", Localize("Yours:"), aTime, Place);
			else
				str_format(aInfo, sizeof(aInfo), "%s  %s", Localize("Yours:"), aTime);
			InfoColor = CCNeon::ACCENT_TEXT;
		}
		else
		{
			std::string Stars;
			for(int i = 0; i < Map.m_Stars && i < 5; i++)
				Stars += "★";
			str_format(aInfo, sizeof(aInfo), "%s  %d %s  ·  %s", Stars.c_str(), Map.m_Points, Localize("pts"), Localize("+150 XP on KoG"));
		}
		H.Label(Line, aInfo, 9.5f, TEXTALIGN_ML, InfoColor);
	}

	CUIRect ButtonRect;
	Body.HSplitBottom(18.0f, &Body, &ButtonRect);
	Body.HSplitBottom(4.0f, &Body, nullptr);

	// the three fastest of today
	if(Full)
	{
		Body.HSplitTop(3.0f, nullptr, &Body);
		const std::vector<CCDaily::SEntry> &vTable = Daily.Table();
		if(vTable.empty())
		{
			CUIRect Line;
			Body.HSplitTop(12.0f, &Line, &Body);
			H.Label(Line, Daily.TableLoading() ? Localize("Loading...") : Localize("Nobody has finished it yet. Be the first!"), 9.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		}
		for(size_t i = 0; i < vTable.size() && i < 3 && Body.h >= 11.0f; i++)
		{
			CUIRect Line, Place, Name, Time;
			Body.HSplitTop(11.5f, &Line, &Body);
			Line.VSplitLeft(16.0f, &Place, &Line);
			Line.VSplitRight(56.0f, &Name, &Time);
			char aPlace[8], aTime[32];
			str_format(aPlace, sizeof(aPlace), "%d", (int)i + 1);
			CCDaily::FormatMs(vTable[i].m_Ms, aTime, sizeof(aTime));
			static const ColorRGBA s_aMedal[3] = {CCNeon::Rgb(0xFFC266), CCNeon::Rgb(0xD9D4E0), CCNeon::Rgb(0xE0905A)};
			H.Label(Place, aPlace, 9.0f, TEXTALIGN_ML, s_aMedal[i]);
			H.Label(Name, vTable[i].m_Name.c_str(), 9.0f, TEXTALIGN_ML, str_comp(vTable[i].m_Name.c_str(), g_Config.m_PlayerName) == 0 ? CCNeon::ACCENT_TEXT : CCNeon::TEXT);
			H.Label(Time, aTime, 9.0f, TEXTALIGN_MR, CCNeon::TEXT_SUB);
		}
	}

	// finds servers with this map
	static CButtonContainer s_FindButton;
	const bool Clicked = H.Button(&s_FindButton, ButtonRect, true);
	H.Label(ButtonRect, Localize("Find a server"), 11.0f, TEXTALIGN_MC, CCNeon::TEXT);
	if(Clicked)
	{
		str_copy(g_Config.m_BrFilterString, Map.m_Name.c_str());
		ServerBrowser()->Refresh(IServerBrowser::TYPE_INTERNET);
		SetShowStart(false);
		SetMenuPage(PAGE_INTERNET);
	}
}

// ---------------------------------------------------------------------------
// the hub
// ---------------------------------------------------------------------------

void CMenus::RenderCcHub(CUIRect Screen)
{
	GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_START);
	CCSeason &Season = GameClient()->m_CSeason;
	CCDaily &Daily = GameClient()->m_CDaily;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const bool LocalServerRunning = GameClient()->m_LocalServer.IsServerRunning();

	// something was chosen in the menu behind the three bars
	int NewPage = -1;
	if(m_CcHubMenuAction >= 0)
	{
		switch(m_CcHubMenuAction)
		{
		case 0:
			NewPage = g_Config.m_UiPage >= PAGE_INTERNET && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5 ? g_Config.m_UiPage : PAGE_INTERNET;
			break;
		case 1:
			NewPage = PAGE_DEMOS;
			break;
		case 2:
			g_Config.m_ClEditor = 1;
			Input()->MouseModeRelative();
			break;
		case 3:
			NewPage = PAGE_CC_STATS;
			break;
		case 4:
			if(LocalServerRunning)
				GameClient()->m_LocalServer.KillServer();
			else
				GameClient()->m_LocalServer.RunServer({});
			break;
		default:
			NewPage = PAGE_SETTINGS;
			break;
		}
		m_CcHubMenuAction = -1;
	}

	// the picture behind the menu gets darker so the neon stands out, with snow while a winter season runs
	Screen.Draw4(ColorRGBA(0.02f, 0.01f, 0.04f, 0.74f), ColorRGBA(0.02f, 0.01f, 0.04f, 0.74f), ColorRGBA(0.02f, 0.01f, 0.04f, 0.38f), ColorRGBA(0.02f, 0.01f, 0.04f, 0.38f), IGraphics::CORNER_NONE, 0.0f);
	if(Season.SnowOn())
		CCCosmetics::DrawSnow(Graphics(), Screen.x, Screen.y, Screen.w, Screen.h, Time, 0.9f);

	CUIRect Body, Bar, Content, Footer;
	Screen.Margin(10.0f, &Body);
	Body.HSplitTop(30.0f, &Bar, &Content);
	Content.HSplitTop(8.0f, nullptr, &Content);
	Content.HSplitBottom(22.0f, &Content, &Footer);
	Content.HSplitBottom(6.0f, &Content, nullptr);

	// =====================================================================
	// the top bar
	// =====================================================================
	const float BarR = CCNeon::Scaled(10.0f, Bar);
	CCNeon::Glow(Bar, BarR, CCNeon::NEON, 0.25f);
	CCNeon::DrawFramed(Bar, CCNeon::PANEL, CCNeon::LINE, BarR);
	CUIRect Inner;
	Bar.Margin(4.0f, &Inner);

	// right side: level, profile, menu
	CUIRect Right = Inner;
	CUIRect MenuRect, ProfileRect, LevelRect;
	Right.VSplitRight(22.0f, &Right, &MenuRect);
	Right.VSplitRight(8.0f, &Right, nullptr);
	Right.VSplitRight(22.0f, &Right, &ProfileRect);
	Right.VSplitRight(8.0f, &Right, nullptr);
	Right.VSplitRight(22.0f, &Right, &LevelRect);
	Right.VSplitRight(10.0f, &Right, nullptr);

	const int Level = Daily.Level();
	const CCDailyPick::STier &Tier = CCDailyPick::TierOf(Level);
	const ColorRGBA TierColor = CCNeon::Rgb(Tier.m_Color);

	// the level of the client: a ring that fills on the way to the next level
	{
		const vec2 Center(LevelRect.x + LevelRect.w / 2.0f, LevelRect.y + LevelRect.h / 2.0f);
		const vec2 Radius(LevelRect.w / 2.0f, LevelRect.w / 2.0f);
		CCCosmetics::DrawEllipseGlow(Graphics(), Center, Radius, TierColor, 0.5f);
		CCCosmetics::DrawEllipse(Graphics(), Center, Radius, 0.0f, CCNeon::Rgb(0x120E18));
		CCCosmetics::DrawEllipseRing(Graphics(), Center, Radius, 1.7f, CCNeon::TRACK);
		const float Progress = std::clamp(Daily.LevelProgress(), 0.0f, 1.0f);
		if(Progress > 0.0f)
			CCCosmetics::DrawEllipseArc(Graphics(), Center, Radius, 1.7f, -pi / 2.0f, -pi / 2.0f + 2.0f * pi * std::max(Progress, 0.02f), TierColor);
		char aLevel[16];
		str_format(aLevel, sizeof(aLevel), "%d", Level);
		H.Label(LevelRect, aLevel, Level >= 100 ? 7.0f : 9.0f, TEXTALIGN_MC, TierColor);
	}

	// the profile: your tee in a circle, a click opens the statistics
	{
		static CButtonContainer s_ProfileButton;
		const vec2 Center(ProfileRect.x + ProfileRect.w / 2.0f, ProfileRect.y + ProfileRect.h / 2.0f);
		const vec2 Radius(ProfileRect.w / 2.0f, ProfileRect.w / 2.0f);
		const float Hover = Ui()->HoverAnim(&s_ProfileButton);
		CCCosmetics::DrawEllipseGlow(Graphics(), Center, Radius, CCNeon::NEON, 0.35f + 1.1f * Hover);
		CCCosmetics::DrawEllipse(Graphics(), Center, Radius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), CCNeon::Rgb(0x2C2038), Hover));
		CCCosmetics::DrawEllipseRing(Graphics(), Center, Radius, 1.1f, CCNeon::Lerp(CCNeon::ACCENT, CCNeon::ACCENT_HI, Hover));
		CTeeRenderInfo TeeInfo;
		TeeInfo.Apply(GameClient()->m_Skins.Find(g_Config.m_ClPlayerSkin));
		TeeInfo.ApplyColors(g_Config.m_ClPlayerUseCustomColor, g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet);
		TeeInfo.m_Size = 17.0f;
		vec2 OffsetToMid;
		CRenderTools::GetRenderTeeOffsetToRenderedTee(CAnimState::GetIdle(), &TeeInfo, OffsetToMid);
		vec2 Look = Ui()->MousePos() - Center;
		Look = length(Look) < 1.0f ? vec2(1.0f, 0.0f) : normalize(Look);
		RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, Hover > 0.3f ? EMOTE_HAPPY : EMOTE_NORMAL, Look, Center + vec2(0.0f, OffsetToMid.y - 0.5f));
		if(Ui()->DoButtonLogic(&s_ProfileButton, 0, &ProfileRect, BUTTONFLAG_LEFT))
			NewPage = PAGE_CC_STATS;
	}

	// the three bars
	{
		static CButtonContainer s_MenuButton;
		const bool Open = Ui()->IsPopupOpen(&m_CcHubMenuId);
		CCNeon::DrawSecondary(MenuRect, Ui()->HotItem() == &s_MenuButton, Open || Ui()->CheckActiveItem(&s_MenuButton), IGraphics::CORNER_ALL, 6.0f);
		for(int i = 0; i < 3; i++)
		{
			CUIRect Stripe;
			Stripe.w = 10.0f;
			Stripe.h = 1.3f;
			Stripe.x = MenuRect.x + (MenuRect.w - Stripe.w) / 2.0f;
			Stripe.y = MenuRect.y + MenuRect.h / 2.0f - 1.0f + (i - 1) * 3.4f;
			Stripe.Draw(Open || Ui()->HotItem() == &s_MenuButton ? CCNeon::TEXT : CCNeon::TEXT_SUB, IGraphics::CORNER_ALL, 0.6f);
		}
		if(Ui()->DoButtonLogic(&s_MenuButton, 0, &MenuRect, BUTTONFLAG_LEFT))
		{
			if(Open)
				Ui()->ClosePopupMenu(&m_CcHubMenuId);
			else
			{
				SPopupMenuProperties Props;
				Props.m_BackgroundColor = CCNeon::PANEL;
				Props.m_BorderColor = CCNeon::PRIMARY_EDGE.WithAlpha(0.4f);
				const float PopupW = 130.0f;
				Ui()->DoPopupMenu(&m_CcHubMenuId, MenuRect.x + MenuRect.w - PopupW, MenuRect.y + MenuRect.h + 6.0f, PopupW, 6 * 21.0f + 10.0f, this, PopupCcHubMenu, Props);
			}
		}
	}

	// left side: the logo, then the tabs
	CUIRect Left = Inner;
	const bool ShowLogo = Left.w >= 440.0f;
	if(ShowLogo)
	{
		constexpr float LogoH = 20.0f;
		constexpr float LogoW = LogoH * 3072.0f / 879.0f;
		const IGraphics::CTextureHandle &LogoTexture = BcLogoTexture();
		Graphics()->TextureSet(LogoTexture.IsValid() && !LogoTexture.IsNullTexture() ? LogoTexture : g_pData->m_aImages[IMAGE_BANNER].m_Id);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1, 1, 1, 1);
		const IGraphics::CQuadItem LogoQuad(Left.x + 2.0f, Left.y + (Left.h - LogoH) / 2.0f, LogoW, LogoH);
		Graphics()->QuadsDrawTL(&LogoQuad, 1);
		Graphics()->QuadsEnd();
		Left.VSplitLeft(LogoW + 16.0f, nullptr, &Left);
	}
	{
		const std::string aLabels[NUM_HUB_TABS] = {
			CCStyle::Upper(Localize("Play", "Start menu")),
			CCStyle::Upper(Localize("Locker")),
			CCStyle::Upper(Localize("Battle pass")),
			CCStyle::Upper(Localize("Quests"))};
		float FontSize = 10.5f;
		float aWidths[NUM_HUB_TABS];
		const float Available = std::max(0.0f, Right.x + Right.w - Left.x);
		for(int Try = 0; Try < 3; Try++)
		{
			float Sum = 0.0f;
			for(int i = 0; i < NUM_HUB_TABS; i++)
			{
				aWidths[i] = TextRender()->TextWidth(FontSize, aLabels[i].c_str()) + (i == HUB_TAB_PLAY ? 34.0f : 20.0f);
				Sum += aWidths[i] + 4.0f;
			}
			if(Sum <= Available)
				break;
			FontSize -= 1.2f;
		}

		static CButtonContainer s_aTabButtons[NUM_HUB_TABS];
		float X = Left.x;
		for(int i = 0; i < NUM_HUB_TABS; i++)
		{
			CUIRect Tab;
			Tab.x = X;
			Tab.y = Inner.y;
			Tab.w = aWidths[i];
			Tab.h = Inner.h;
			X += Tab.w + 4.0f;
			const bool Selected = m_CcHubTab == i;
			const bool Hot = Ui()->HotItem() == &s_aTabButtons[i];
			const float Hover = Ui()->HoverAnim(&s_aTabButtons[i]);
			if(i == HUB_TAB_PLAY)
			{
				if(Selected)
					CCNeon::Glow(Tab, 6.0f, CCNeon::NEON, 0.8f, IGraphics::CORNER_ALL, 1.0f, 3);
				CCNeon::DrawPrimary(Tab, Hot, Ui()->CheckActiveItem(&s_aTabButtons[i]), IGraphics::CORNER_ALL, 6.0f);
				CUIRect IconRect, TextRect;
				Tab.VSplitLeft(18.0f, &IconRect, &TextRect);
				IconRect.x += 4.0f;
				H.Icon(IconRect, FontIcon::PLAY, FontSize * 0.8f, CCNeon::TEXT);
				H.Label(TextRect, aLabels[i].c_str(), FontSize, TEXTALIGN_ML, CCNeon::TEXT);
			}
			else
			{
				if(Selected)
				{
					CUIRect Underline;
					Underline.w = Tab.w - 10.0f;
					Underline.h = 1.6f;
					Underline.x = Tab.x + 5.0f;
					Underline.y = Tab.y + Tab.h - 2.0f;
					CCNeon::Glow(Underline, 0.8f, CCNeon::NEON, 1.4f, IGraphics::CORNER_ALL, 1.0f, 3);
					Underline.Draw(CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, 0.8f);
					Tab.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.045f), IGraphics::CORNER_ALL, 6.0f);
				}
				else if(Hover > 0.0f)
					Tab.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.04f * Hover), IGraphics::CORNER_ALL, 6.0f);
				H.Label(Tab, aLabels[i].c_str(), FontSize, TEXTALIGN_MC, Selected ? CCNeon::TEXT : CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, Hover));
			}
			if(Ui()->DoButtonLogic(&s_aTabButtons[i], 0, &Tab, BUTTONFLAG_LEFT))
				m_CcHubTab = i;
		}
	}

	// =====================================================================
	// the page of the tab
	// =====================================================================
	switch(m_CcHubTab)
	{
	case HUB_TAB_LOCKER:
		RenderCcLocker(Content);
		break;
	case HUB_TAB_PASS:
		RenderCcBattlePass(Content);
		break;
	case HUB_TAB_QUESTS:
		RenderCcQuests(Content);
		break;
	default:
	{
		// the lobby keeps a margin of its own
		CUIRect Wide = Content;
		Wide.Margin(-14.0f, &Wide);
		RenderCcLobby(Wide);
		break;
	}
	}

	// =====================================================================
	// the bottom row: quit and console, the update, the toast and the versions
	// =====================================================================
	{
		const float Size = Footer.h;
		CUIRect QuitButton = Footer;
		QuitButton.w = Size;
		CUIRect ConsoleButton = QuitButton;
		ConsoleButton.x += Size + 5.0f;

		static CButtonContainer s_QuitButton, s_ConsoleButton;
		const bool QuitHot = Ui()->HotItem() == &s_QuitButton;
		if(QuitHot)
			CCNeon::DrawFramed(QuitButton, ColorRGBA(0.75f, 0.1f, 0.2f, 0.55f), CCNeon::LINE, Size / 2.0f);
		else
			CCNeon::DrawSecondary(QuitButton, false, Ui()->CheckActiveItem(&s_QuitButton), IGraphics::CORNER_ALL, Size / 2.0f);
		H.Icon(QuitButton, FontIcon::POWER_OFF, Size * 0.46f, QuitHot ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		bool WantsQuit = Ui()->DoButtonLogic(&s_QuitButton, 0, &QuitButton, BUTTONFLAG_LEFT) != 0;

		CCNeon::DrawSecondary(ConsoleButton, Ui()->HotItem() == &s_ConsoleButton, Ui()->CheckActiveItem(&s_ConsoleButton), IGraphics::CORNER_ALL, Size / 2.0f);
		H.Icon(ConsoleButton, FontIcon::TERMINAL, Size * 0.46f, Ui()->HotItem() == &s_ConsoleButton ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		if(Ui()->DoButtonLogic(&s_ConsoleButton, 0, &ConsoleButton, BUTTONFLAG_LEFT))
			GameClient()->m_GameConsole.Toggle(CGameConsole::CONSOLETYPE_LOCAL);

		// versions
		CUIRect Versions, Line1, Line2;
		Versions.w = 150.0f;
		Versions.h = Footer.h;
		Versions.x = Footer.x + Footer.w - Versions.w;
		Versions.y = Footer.y;
		Versions.HSplitTop(Versions.h / 2.0f, &Line1, &Line2);
		char aDDNetBuf[64];
		char aCrystalBuf[64];
		str_format(aDDNetBuf, sizeof(aDDNetBuf), "DDNet %s", GAME_RELEASE_VERSION);
		str_format(aCrystalBuf, sizeof(aCrystalBuf), "Cr\xe2\x99\xb1stal Client %d", (int)CCLIENT_BUILD);
		H.Label(Line1, aDDNetBuf, 9.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		H.Label(Line2, aCrystalBuf, 9.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);

		// the update: one pill in the middle
		{
			CCUpdate &Update = GameClient()->m_CUpdate;
			const CCUpdate::EState State = Update.State();
			if(State == CCUpdate::EState::AVAILABLE || State == CCUpdate::EState::FAILED ||
				State == CCUpdate::EState::DOWNLOADING || State == CCUpdate::EState::INSTALLING)
			{
				CUIRect Pill;
				Pill.w = 140.0f;
				Pill.h = 18.0f;
				Pill.x = Footer.x + (Footer.w - Pill.w) / 2.0f;
				Pill.y = Footer.y + (Footer.h - Pill.h) / 2.0f;
				char aLabel[128];
				static CButtonContainer s_UpdatePill;
				if(State == CCUpdate::EState::DOWNLOADING || State == CCUpdate::EState::INSTALLING)
				{
					CCNeon::DrawFramed(Pill, CCNeon::TRACK, CCNeon::LINE, Pill.h / 2.0f);
					CUIRect Fill = Pill;
					Fill.w = std::max(Pill.h, Pill.w * Update.Progress());
					CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 0.8f, IGraphics::CORNER_ALL, 1.0f, 3);
					CCNeon::DrawFramed(Fill, CCNeon::ACCENT, CCNeon::PRIMARY_EDGE, Fill.h / 2.0f);
					str_format(aLabel, sizeof(aLabel), "%s %d%%", Localize("Downloading update"), round_to_int(Update.Progress() * 100.0f));
					H.Label(Pill, aLabel, 9.5f, TEXTALIGN_MC, CCNeon::TEXT);
				}
				else
				{
					const bool Hot = Ui()->HotItem() == &s_UpdatePill;
					CCNeon::Glow(Pill, Pill.h / 2.0f, CCNeon::NEON, 0.6f + 0.4f * std::sin(Time * 3.0f), IGraphics::CORNER_ALL, 1.0f, 3);
					CCNeon::DrawPrimary(Pill, Hot, Ui()->CheckActiveItem(&s_UpdatePill), IGraphics::CORNER_ALL, 9.0f);
					if(State == CCUpdate::EState::FAILED)
						str_copy(aLabel, Localize("Update failed, try again"));
					else
						str_format(aLabel, sizeof(aLabel), "%s #%d", Localize("Update"), Update.LatestBuild());
					H.Label(Pill, aLabel, 10.0f, TEXTALIGN_MC, CCNeon::TEXT);
					if(Ui()->DoButtonLogic(&s_UpdatePill, 0, &Pill, BUTTONFLAG_LEFT))
						Update.Start();
				}
			}
		}

		// escape closes the server list of the lobby first, then asks to quit
		bool UsedEscape = false;
		if(!Ui()->IsPopupOpen() && !WantsQuit)
		{
			if(m_CcHubTab == HUB_TAB_PLAY && m_CcLobbyPicking)
			{
				if(Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
					m_CcLobbyPicking = false;
			}
			else if(m_CcHubTab != HUB_TAB_PLAY && Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
				m_CcHubTab = HUB_TAB_PLAY;
			else
				WantsQuit = UsedEscape = Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE);
		}
		if(WantsQuit)
		{
			if(g_Config.m_BcConfirmQuit || UsedEscape || GameClient()->Editor()->HasUnsavedData() || (GameClient()->CurrentRaceTime() / 60 >= g_Config.m_ClConfirmQuitTime && g_Config.m_ClConfirmQuitTime >= 0))
				ShowQuitPopup();
			else
				Client()->Quit();
		}
	}

	// a message of the season ("Quest done +80") slides in under the bar
	{
		const float Alpha = Season.ToastAlpha();
		if(Alpha > 0.0f && Season.Toast()[0])
		{
			CUIRect Toast;
			Toast.w = TextRender()->TextWidth(10.5f, Season.Toast()) + 34.0f;
			Toast.h = 20.0f;
			Toast.x = Screen.x + (Screen.w - Toast.w) / 2.0f;
			Toast.y = Bar.y + Bar.h + 8.0f - (1.0f - Alpha) * 8.0f;
			CCNeon::Glow(Toast, Toast.h / 2.0f, CCNeon::NEON, 1.2f * Alpha, IGraphics::CORNER_ALL, 1.2f, 4);
			CCNeon::DrawFramed(Toast, ColorRGBA(CCNeon::ACCENT_LO.r, CCNeon::ACCENT_LO.g, CCNeon::ACCENT_LO.b, 0.94f * Alpha), CCNeon::PRIMARY_EDGE.WithAlpha(0.8f * Alpha), Toast.h / 2.0f);
			H.Label(Toast, Season.Toast(), 10.5f, TEXTALIGN_MC, CCNeon::TEXT.WithAlpha(Alpha));
		}
	}

	if(NewPage != -1)
	{
		SetShowStart(false);
		SetMenuPage(NewPage);
	}
}
