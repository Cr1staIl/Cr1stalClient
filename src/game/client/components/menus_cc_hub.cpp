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
	const vec2 Radius(S.m_Radius, S.m_Radius * 0.34f);
	const float Thick = Radius.y * 0.55f;
	const vec2 C = S.m_Center;
	const CCCosmetics::SPadStyle Pad = CCCosmetics::PadStyle(S.m_pPad);
	const bool DefaultPad = str_comp(S.m_pPad, "p_neon") == 0;
	const ColorRGBA Edge = S.m_Leader && DefaultPad ? CCNeon::ACCENT_HI : Pad.m_Edge;
	const float Energy = std::clamp(S.m_Energy, 0.0f, 1.0f);
	const float Pulse = 0.85f + 0.15f * std::sin(Time * 1.6f + S.m_Seed * 1.3f);

	// the light of the pad on the floor, then the column of light and the waves behind the tee
	CCCosmetics::DrawEllipseGlow(Graphics(), vec2(C.x, C.y + Thick * 0.5f), Radius, Pad.m_Edge, (S.m_Self ? 1.9f : 1.3f) * Pulse);
	CCCosmetics::DrawPadLife(Graphics(), C, Radius, Edge, Time, Energy, S.m_Seed, false);

	// the body of the pad: a flat cylinder with a lit edge
	const ColorRGBA SideColor = CCNeon::Rgb(0x0A0710);
	CCCosmetics::DrawEllipse(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.0f, SideColor);
	{
		CUIRect Band;
		Band.x = C.x - Radius.x;
		Band.y = C.y;
		Band.w = Radius.x * 2.0f;
		Band.h = Thick;
		Band.Draw4(Edge.WithAlpha(0.34f), Edge.WithAlpha(0.34f), SideColor, SideColor, IGraphics::CORNER_NONE, 0.0f);
	}
	CCCosmetics::DrawEllipseRing(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.9f, Edge.WithAlpha(0.55f));
	CCCosmetics::DrawEllipse(Graphics(), C, Radius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Pad.m_Fill, S.m_Self ? 1.0f : 0.75f));
	CCCosmetics::DrawEllipseRing(Graphics(), C, vec2(Radius.x * 1.012f, Radius.y * 1.012f), std::max(2.4f, S.m_Radius * 0.05f), Edge.WithAlpha(0.22f * Pulse));
	CCCosmetics::DrawEllipseRing(Graphics(), C, Radius, std::max(1.2f, S.m_Radius * 0.026f), Edge);
	CCCosmetics::DrawEllipseRing(Graphics(), C, vec2(Radius.x * 0.72f, Radius.y * 0.72f), 0.6f, Edge.WithAlpha(0.45f));
	CCCosmetics::DrawPadDecor(Graphics(), Pad, C, Radius, Time, false);

	// the tee, it breathes a little
	CTeeRenderInfo TeeInfo;
	TeeInfo.Apply(GameClient()->m_Skins.Find(S.m_pSkin));
	TeeInfo.ApplyColors(S.m_Custom, S.m_Body, S.m_Feet);
	TeeInfo.m_Size = S.m_Radius * 1.35f;
	const CAnimState *pIdle = CAnimState::GetIdle();
	vec2 OffsetToMid;
	CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdle, &TeeInfo, OffsetToMid);
	const float Bob = std::sin(Time * 1.7f + S.m_Seed * 0.9f) * TeeInfo.m_Size * 0.008f;
	const float MidY = C.y - TeeInfo.m_Size * 0.50f + Radius.y * 0.15f + Bob;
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
	CCCosmetics::DrawPadLife(Graphics(), C, Radius, Edge, Time, Energy, S.m_Seed, true);

	if(S.m_NoPlate)
		return;

	// the name plate
	const CCCosmetics::SPlateStyle Plate = CCCosmetics::PlateStyle(S.m_pPlate);
	const bool ClassicPlate = str_comp(S.m_pPlate, "n_classic") == 0;
	const float Scale = 1.0f - 0.09f * S.m_Depth;
	const float NameSize = S.m_PlateAbove ? std::clamp(S.m_Radius * 0.17f, 7.5f, 11.0f) : 8.5f * (0.88f + 0.12f * Scale);
	const float PlateH = S.m_PlateAbove ? NameSize * 1.55f : 12.5f;
	const bool Badge = S.m_PlateAbove && S.m_Number > 0;
	const bool CrownOnPlate = S.m_PlateAbove && S.m_Leader;
	const float IconW = (S.m_Leader && !S.m_PlateAbove) ? 9.0f : 0.0f;
	const float BadgeW = Badge ? PlateH - 1.0f : 0.0f;
	const float PlateW = std::clamp(TextRender()->TextWidth(NameSize, S.m_pName) + 12.0f + IconW + BadgeW, 34.0f, std::max(34.0f, S.m_PlateAbove ? S.m_Radius * 3.2f : Radius.x * 2.5f));
	CUIRect PlateRect;
	PlateRect.w = PlateW;
	PlateRect.h = PlateH;
	PlateRect.x = C.x - PlateW / 2.0f;
	const bool HasTitle = str_comp(S.m_pTitle, "t_none") != 0 && CCSeason::Find(S.m_pTitle) != nullptr;
	if(S.m_PlateAbove)
		PlateRect.y = MidY - TeeInfo.m_Size * 0.62f - PlateH - (S.m_pStatus[0] ? NameSize * 1.05f : 0.0f) - (HasTitle ? 8.5f : 0.0f) - 5.0f;
	else
		PlateRect.y = C.y + Radius.y + Thick + 3.0f;
	const float R = PlateRect.h / 2.0f;
	const bool SelfClassic = S.m_Self && ClassicPlate;
	const float GlowStrength = SelfClassic ? 0.9f : std::max(Plate.m_Glow, S.m_PlateAbove ? 0.5f : 0.0f);
	if(GlowStrength > 0.0f)
		CCNeon::Glow(PlateRect, R, SelfClassic || (ClassicPlate && S.m_PlateAbove) ? CCNeon::NEON : Plate.m_Edge, GlowStrength, IGraphics::CORNER_ALL, 1.0f, 3);
	if(SelfClassic)
		CCNeon::DrawFramed(PlateRect, ColorRGBA(CCNeon::ACCENT.r * 0.55f, CCNeon::ACCENT.g * 0.4f, CCNeon::ACCENT.b * 0.5f, 0.82f), CCNeon::PRIMARY_EDGE, R);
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
	else if(S.m_PlateAbove && ClassicPlate)
		CCNeon::DrawFramed(PlateRect, ColorRGBA(0.07f, 0.04f, 0.11f, 0.86f), CCNeon::PRIMARY_EDGE.WithAlpha(0.55f), R);
	else
		CCNeon::DrawFramed(PlateRect, ClassicPlate ? CCNeon::ELEVATED : Plate.m_Fill, ClassicPlate ? CCNeon::LINE : Plate.m_Edge, R);

	CUIRect NameRect = PlateRect;
	if(Badge)
	{
		// the place on the stage in a small ring, the crown of the leader sits on it
		CUIRect BadgeRect;
		NameRect.VSplitLeft(BadgeW + 2.0f, &BadgeRect, &NameRect);
		const vec2 BadgeCenter(BadgeRect.x + BadgeW / 2.0f + 1.0f, PlateRect.y + PlateRect.h / 2.0f);
		const vec2 BadgeRadius(BadgeW / 2.0f - 1.0f, BadgeW / 2.0f - 1.0f);
		CCCosmetics::DrawEllipse(Graphics(), BadgeCenter, BadgeRadius, 0.0f, CCNeon::Rgb(0x0A0710));
		CCCosmetics::DrawEllipseRing(Graphics(), BadgeCenter, BadgeRadius, 0.8f, CCNeon::ACCENT_HI);
		char aNumber[8];
		str_format(aNumber, sizeof(aNumber), "%d", S.m_Number);
		CUIRect NumberRect;
		NumberRect.x = BadgeCenter.x - BadgeRadius.x;
		NumberRect.y = BadgeCenter.y - BadgeRadius.y;
		NumberRect.w = BadgeRadius.x * 2.0f;
		NumberRect.h = BadgeRadius.y * 2.0f;
		H.Label(NumberRect, aNumber, NameSize * 0.9f, TEXTALIGN_MC, CCNeon::TEXT);
		if(CrownOnPlate)
		{
			const float CrownW = BadgeW * 0.85f;
			CCCosmetics::DrawGlowDot(Graphics(), vec2(BadgeCenter.x, PlateRect.y - CrownW * 0.15f), CrownW * 2.2f, ColorRGBA(1.0f, 0.78f, 0.3f, 0.35f));
			CCCosmetics::DrawCrown(Graphics(), vec2(BadgeCenter.x, PlateRect.y - CrownW * 0.2f), CrownW, ColorRGBA(1.0f, 0.82f, 0.36f, 1.0f));
		}
		NameRect.VMargin(3.0f, &NameRect);
		H.Label(NameRect, S.m_pName, NameSize, TEXTALIGN_ML, ClassicPlate ? CCNeon::TEXT : Plate.m_Text);
	}
	else
	{
		if(S.m_Leader && !S.m_PlateAbove)
		{
			CUIRect IconRect;
			NameRect.VSplitLeft(IconW + 4.0f, &IconRect, &NameRect);
			IconRect.VSplitLeft(IconRect.w - 1.0f, &IconRect, nullptr);
			H.Icon(IconRect, FontIcon::STAR, 6.0f, CCNeon::ACCENT_TEXT);
		}
		else
			NameRect.VMargin(4.0f, &NameRect);
		H.Label(NameRect, S.m_pName, NameSize, (S.m_Leader && !S.m_PlateAbove) ? TEXTALIGN_ML : TEXTALIGN_MC, ClassicPlate ? CCNeon::TEXT : Plate.m_Text);
	}

	// the lines under the plate: a status in green, the title in the colour of its rarity
	float LineY = PlateRect.y + PlateRect.h + 0.5f;
	if(S.m_PlateAbove && S.m_pStatus[0])
	{
		CUIRect StatusRect;
		StatusRect.w = std::max(PlateW, S.m_Radius * 1.6f);
		StatusRect.h = NameSize * 1.0f;
		StatusRect.x = C.x - StatusRect.w / 2.0f;
		StatusRect.y = LineY + 0.5f;
		H.Label(StatusRect, S.m_pStatus, NameSize * 0.82f, TEXTALIGN_MC, S.m_StatusColor);
		LineY += StatusRect.h + 0.5f;
	}
	if(str_comp(S.m_pTitle, "t_none") != 0)
	{
		const CCSeason::SItem *pTitle = CCSeason::Find(S.m_pTitle);
		if(pTitle)
		{
			CUIRect TitleRect;
			TitleRect.w = std::max(PlateW, Radius.x * 2.2f);
			TitleRect.h = 8.0f;
			TitleRect.x = C.x - TitleRect.w / 2.0f;
			TitleRect.y = LineY;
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
	CCNeon::DrawGlass(Card, CCNeon::Scaled(8.0f, Card), CCNeon::NEON, 0.55f + 0.35f * Breath + 0.8f * s_Hover, 0.74f);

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
// the light behind the menu
// ---------------------------------------------------------------------------

static float HubHash(int A, int B)
{
	uint32_t X = (uint32_t)A * 374761393u + (uint32_t)B * 668265263u;
	X = (X ^ (X >> 13)) * 1274126177u;
	X ^= X >> 16;
	return (float)(X & 0xFFFFFF) / (float)0xFFFFFF;
}

void CMenus::RenderCcHubBackdrop(CUIRect Screen, const CUIRect *pStage)
{
	const float Time = CcMenuTime();
	const ColorRGBA Shade(0.02f, 0.01f, 0.04f, 1.0f);
	// the top and the bottom get a little darker so the bar and the footer stay readable
	{
		CUIRect Top = Screen;
		Top.h = Screen.h * 0.22f;
		Top.Draw4(Shade.WithAlpha(0.55f), Shade.WithAlpha(0.55f), Shade.WithAlpha(0.0f), Shade.WithAlpha(0.0f), IGraphics::CORNER_NONE, 0.0f);
		CUIRect Bottom = Screen;
		Bottom.y = Screen.y + Screen.h * 0.72f;
		Bottom.h = Screen.h * 0.28f;
		Bottom.Draw4(Shade.WithAlpha(0.0f), Shade.WithAlpha(0.0f), Shade.WithAlpha(0.5f), Shade.WithAlpha(0.5f), IGraphics::CORNER_NONE, 0.0f);
	}

	// a few slow beams of light fall from the top
	for(int i = 0; i < 3; i++)
	{
		const float Sway = std::sin(Time * (0.17f + 0.05f * i) + i * 2.1f) * 0.12f;
		const float X = Screen.x + Screen.w * (0.22f + 0.28f * i);
		const float Length = Screen.h * 0.78f;
		const float Lean = Sway * Length;
		const IGraphics::CFreeformItem Item(vec2(X - 5.0f, Screen.y), vec2(X + 5.0f, Screen.y), vec2(X - 34.0f + Lean, Screen.y + Length), vec2(X + 34.0f + Lean, Screen.y + Length));
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		const ColorRGBA On(1.0f, 0.55f, 0.72f, 0.075f), Off(1.0f, 0.55f, 0.72f, 0.0f);
		Graphics()->SetColor4(On, On, Off, Off);
		Graphics()->QuadsDrawFreeform(&Item, 1);
		Graphics()->QuadsEnd();
	}

	// a spotlight behind the stage
	if(pStage)
	{
		const vec2 Spot(pStage->x + pStage->w * 0.5f, pStage->y + pStage->h * 0.58f);
		const float Breath = 0.88f + 0.12f * std::sin(Time * 1.1f);
		CCCosmetics::DrawGlowDot(Graphics(), Spot, pStage->h * 2.5f, CCNeon::Rgb(0xFF285A, 0.30f * Breath));
		CCCosmetics::DrawGlowDot(Graphics(), Spot + vec2(pStage->w * 0.1f * std::sin(Time * 0.3f), -pStage->h * 0.1f), pStage->h * 1.5f, CCNeon::Rgb(0x8A4DFF, 0.20f * Breath));
	}

	// motes of light rise slowly over the whole screen
	constexpr int NUM_MOTES = 34;
	for(int i = 0; i < NUM_MOTES; i++)
	{
		const float Rise = 0.010f + 0.020f * HubHash(i, 3);
		const float Phase = std::fmod(HubHash(i, 2) + Time * Rise, 1.0f);
		const float X = Screen.x + std::fmod(HubHash(i, 1) + 0.012f * std::sin(Time * 0.5f + i), 1.0f) * Screen.w;
		const float Y = Screen.y + Screen.h * (1.05f - 1.1f * Phase);
		const float Twinkle = 0.55f + 0.45f * std::sin(Time * (1.2f + HubHash(i, 4)) + i * 2.3f);
		const float Size = 3.0f + 5.0f * HubHash(i, 5);
		const bool Violet = HubHash(i, 6) > 0.7f;
		const ColorRGBA Color = Violet ? CCNeon::Rgb(0xB48CFF) : CCNeon::Rgb(0xFF7C9E);
		CCCosmetics::DrawGlowDot(Graphics(), vec2(X, Y), Size * 3.4f, Color.WithAlpha(0.20f * Twinkle * std::sin(pi * Phase)));
		CCCosmetics::DrawDiamond(Graphics(), vec2(X, Y), Size * 0.2f, Size * 0.5f, 0.0f, ColorRGBA(1.0f, 0.95f, 0.98f, 0.55f * Twinkle * std::sin(pi * Phase)));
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

	CUIRect Body, Bar, Content, Footer;
	Screen.Margin(10.0f, &Body);
	Body.HSplitTop(30.0f, &Bar, &Content);
	Content.HSplitTop(8.0f, nullptr, &Content);
	Content.HSplitBottom(22.0f, &Content, &Footer);
	Content.HSplitBottom(6.0f, &Content, nullptr);

	// moving light and sparks behind everything, the snow of a winter season
	RenderCcHubBackdrop(Screen, m_CcHubTab == HUB_TAB_PLAY ? &Content : nullptr);
	if(Season.SnowOn())
		CCCosmetics::DrawSnow(Graphics(), Screen.x, Screen.y, Screen.w, Screen.h, Time, 0.9f);

	// =====================================================================
	// the top bar
	// =====================================================================
	const float BarR = CCNeon::Scaled(10.0f, Bar);
	CCNeon::DrawGlass(Bar, BarR, CCNeon::NEON, 0.55f, 0.66f);
	CUIRect Inner;
	Bar.Margin(4.0f, &Inner);

	// right side: level, profile, menu
	CUIRect Right = Inner;
	CUIRect MenuRect, ProfileRect, LevelRect;
	Right.VSplitRight(14.0f, &Right, &MenuRect);
	Right.VSplitRight(3.0f, &Right, nullptr);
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

	// the small arrow beside the profile opens the menu with the other pages
	{
		static CButtonContainer s_MenuButton;
		const bool Open = Ui()->IsPopupOpen(&m_CcHubMenuId);
		const float Hover = Ui()->HoverAnim(&s_MenuButton);
		CUIRect Arrow = MenuRect;
		Arrow.h = Arrow.w;
		Arrow.y = MenuRect.y + (MenuRect.h - Arrow.h) / 2.0f;
		if(Hover > 0.0f || Open)
			Arrow.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f * std::max(Hover, Open ? 1.0f : 0.0f)), IGraphics::CORNER_ALL, Arrow.h / 2.0f);
		H.Icon(Arrow, FontIcon::CHEVRON_DOWN, 7.0f, CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, std::max(Hover, Open ? 1.0f : 0.0f)));
		if(Ui()->DoButtonLogic(&s_MenuButton, 0, &MenuRect, BUTTONFLAG_LEFT))
		{
			if(Open)
				Ui()->ClosePopupMenu(&m_CcHubMenuId);
			else
			{
				SPopupMenuProperties Props;
				Props.m_BackgroundColor = ColorRGBA(0.07f, 0.04f, 0.11f, 0.97f);
				Props.m_BorderColor = CCNeon::PRIMARY_EDGE.WithAlpha(0.5f);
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
				aWidths[i] = TextRender()->TextWidth(FontSize, aLabels[i].c_str()) + 24.0f;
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
			{
				if(Selected)
				{
					CCNeon::SoftGlow(Tab, 7.0f, CCNeon::NEON.WithAlpha(0.55f + 0.12f * std::sin(Time * 2.6f)));
					const CCNeon::CExactRounding Exact;
					CUIRect Outer = Tab;
					Outer.x -= 0.7f;
					Outer.y -= 0.7f;
					Outer.w += 1.4f;
					Outer.h += 1.4f;
					const ColorRGBA Hi = CCNeon::Rgb(0xFFC2D2);
					Outer.Draw4(Hi, Hi, CCNeon::Rgb(0xFF5A8A), CCNeon::Rgb(0xFF5A8A), IGraphics::CORNER_ALL, Tab.h / 2.0f + 0.7f);
					Tab.Draw4(CCNeon::Rgb(0xC81A52, 0.95f), CCNeon::Rgb(0xC81A52, 0.95f), CCNeon::Rgb(0x7A0F36, 0.95f), CCNeon::Rgb(0x7A0F36, 0.95f), IGraphics::CORNER_ALL, Tab.h / 2.0f);
				}
				else if(Hover > 0.0f)
				{
					CCNeon::SoftGlow(Tab, 5.0f, CCNeon::NEON.WithAlpha(0.25f * Hover));
					const CCNeon::CExactRounding Exact;
					Tab.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f * Hover), IGraphics::CORNER_ALL, Tab.h / 2.0f);
				}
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
		RenderCcLobby(Content);
		break;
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
		bool WantsQuit = Ui()->DoButtonLogic(&s_QuitButton, 0, &QuitButton, BUTTONFLAG_LEFT) != 0 || m_CcHubQuitRequest;
		m_CcHubQuitRequest = false;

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
			if(m_CcHubTab == HUB_TAB_PLAY && m_CcEmoteOpen)
			{
				if(Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
					m_CcEmoteOpen = false;
			}
			else if(m_CcHubTab == HUB_TAB_PLAY && m_CcLobbyPicking)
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
