/* Cr1stal Client: the locker, where the look of your tee in the lobby is chosen. Based on DDNet, see licence.txt. */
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
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <vector>

// a small picture of what an item is, drawn from shapes in the given area
void CcDrawItemIcon(IGraphics *pGraphics, CGameClient *pGameClient, const CCHubUi &H, const CCSeason::SItem &Item, const CUIRect &Area, float Time, bool Dim)
{
	const vec2 C(Area.x + Area.w / 2.0f, Area.y + Area.h / 2.0f);
	const float S = std::min(Area.w, Area.h);
	const float Fade = Dim ? 0.55f : 1.0f;
	const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
	const char *pId = Item.m_pId;

	switch(Item.m_Cat)
	{
	case CCSeason::CAT_EMOTE:
		if(str_comp(pId, "e_none") == 0)
		{
			CCCosmetics::DrawEllipseRing(pGraphics, C, vec2(S * 0.28f, S * 0.28f), 1.2f, CCNeon::TEXT_DIM.WithAlpha(Fade));
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.05f, S * 0.58f, pi / 4.0f, CCNeon::TEXT_DIM.WithAlpha(Fade));
		}
		else if(str_comp(pId, "e_wave") == 0)
		{
			for(int i = 0; i < 3; i++)
				CCCosmetics::DrawEllipseArc(pGraphics, C + vec2(-S * 0.18f, S * 0.12f), vec2(S * (0.14f + 0.12f * i), S * (0.14f + 0.12f * i)), 1.2f, -pi * 0.42f, pi * 0.05f, CCNeon::ACCENT_TEXT.WithAlpha(Fade * (1.0f - 0.25f * i)));
		}
		else if(str_comp(pId, "e_spin") == 0)
		{
			const float A = Time * 3.0f;
			CCCosmetics::DrawEllipseArc(pGraphics, C, vec2(S * 0.28f, S * 0.28f), 1.5f, A, A + pi * 1.5f, CCNeon::ACCENT_TEXT.WithAlpha(Fade));
			CCCosmetics::DrawDiamond(pGraphics, C + vec2(std::cos(A + pi * 1.5f), std::sin(A + pi * 1.5f)) * S * 0.28f, S * 0.14f, S * 0.2f, A + pi * 1.5f, CCNeon::ACCENT_TEXT.WithAlpha(Fade));
		}
		else if(str_comp(pId, "e_snowflake") == 0)
			CCCosmetics::DrawSnowflake(pGraphics, C, S * 0.62f, Time * 0.6f, ColorRGBA(0.85f, 0.95f, 1.0f, Fade));
		else if(str_comp(pId, "e_hop") == 0)
			CCCosmetics::DrawEmoticon(pGameClient, EMOTICON_MUSIC, C + vec2(0.0f, -std::fabs(std::sin(Time * 4.0f)) * S * 0.08f), S * 0.6f, Fade);
		else if(str_comp(pId, "e_shiver") == 0)
		{
			for(int i = 0; i < 3; i++)
				CCCosmetics::DrawDiamond(pGraphics, C + vec2((i - 1) * S * 0.2f, (i == 1 ? -S * 0.04f : S * 0.06f)), S * 0.13f, S * (i == 1 ? 0.48f : 0.36f), 0.0f, ColorRGBA(0.7f, 0.93f, 1.0f, Fade * 0.95f));
		}
		else if(str_comp(pId, "e_heart") == 0)
			CCCosmetics::DrawEmoticon(pGameClient, EMOTICON_HEARTS, C, S * (0.58f + 0.05f * std::sin(Time * 6.0f)), Fade);
		else if(str_comp(pId, "e_salute") == 0)
		{
			static const ColorRGBA s_aColors[3] = {ColorRGBA(1.0f, 0.82f, 0.38f, 1.0f), ColorRGBA(1.0f, 0.4f, 0.62f, 1.0f), ColorRGBA(0.45f, 0.9f, 1.0f, 1.0f)};
			for(int i = 0; i < 12; i++)
			{
				const float A = 2.0f * pi * i / 12.0f;
				const float Len = S * (i % 2 ? 0.22f : 0.3f);
				CCCosmetics::DrawEllipse(pGraphics, C + vec2(std::cos(A), std::sin(A)) * Len, vec2(S * 0.035f, S * 0.035f), 0.0f, s_aColors[i % 3].WithAlpha(Fade));
			}
		}
		else if(str_comp(pId, "e_crystal") == 0)
		{
			CCCosmetics::DrawEllipseGlow(pGraphics, C, vec2(S * 0.1f, S * 0.1f), Rare, Fade);
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.3f, S * 0.58f, 0.0f, ColorRGBA(0.82f, 0.92f, 1.0f, Fade));
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.14f, S * 0.58f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f * Fade));
		}
		break;
	case CCSeason::CAT_PAD:
	{
		const CCCosmetics::SPadStyle Pad = CCCosmetics::PadStyle(pId);
		const vec2 Radius(S * 0.42f, S * 0.17f);
		const vec2 PadC = C + vec2(0.0f, S * 0.06f);
		CCCosmetics::DrawEllipseGlow(pGraphics, PadC, Radius, Pad.m_Edge.WithAlpha(Fade), 1.0f);
		CCCosmetics::DrawEllipse(pGraphics, PadC + vec2(0.0f, S * 0.06f), Radius, 0.0f, CCNeon::Rgb(0x0C0911));
		CCCosmetics::DrawEllipse(pGraphics, PadC, Radius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Pad.m_Fill, 1.0f).WithAlpha(Fade));
		CCCosmetics::DrawEllipseRing(pGraphics, PadC, Radius, 1.0f, Pad.m_Edge.WithAlpha(Fade));
		CCCosmetics::DrawPadDecor(pGraphics, Pad, PadC, Radius, Time, false);
		CCCosmetics::DrawPadDecor(pGraphics, Pad, PadC, Radius, Time, true);
		break;
	}
	case CCSeason::CAT_PLATE:
	{
		const CCCosmetics::SPlateStyle Plate = CCCosmetics::PlateStyle(pId);
		CUIRect Rect;
		Rect.w = std::min(Area.w - 8.0f, S * 1.15f);
		Rect.h = std::min(14.0f, S * 0.30f);
		Rect.x = C.x - Rect.w / 2.0f;
		Rect.y = C.y - Rect.h / 2.0f;
		if(Plate.m_Glow > 0.0f)
			CCNeon::Glow(Rect, Rect.h / 2.0f, Plate.m_Edge.WithAlpha(Fade), Plate.m_Glow, IGraphics::CORNER_ALL, 1.0f, 3);
		const float R = Rect.h / 2.0f;
		if(Plate.m_Gradient)
		{
			CUIRect Outer = Rect;
			Outer.x -= 0.5f;
			Outer.y -= 0.5f;
			Outer.w += 1.0f;
			Outer.h += 1.0f;
			Outer.Draw(Plate.m_Edge.WithAlpha(Plate.m_Edge.a * Fade), IGraphics::CORNER_ALL, R + 0.5f);
			Rect.Draw4(Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Fill2.WithAlpha(Plate.m_Fill2.a * Fade), Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Fill2.WithAlpha(Plate.m_Fill2.a * Fade), IGraphics::CORNER_ALL, R);
		}
		else
			CCNeon::DrawFramed(Rect, Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Edge.WithAlpha(Plate.m_Edge.a * Fade), R);
		H.Label(Rect, g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name", 7.0f, TEXTALIGN_MC, Plate.m_Text.WithAlpha(Fade));
		break;
	}
	default:
	{
		if(str_comp(pId, "t_none") == 0)
			H.Label(Area, "-", 12.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM.WithAlpha(Fade));
		else
		{
			CUIRect Text = Area;
			Text.VMargin(3.0f, &Text);
			H.Wrapped(Text, Localize(Item.m_pName), 8.0f, TEXTALIGN_MC, Rare.WithAlpha(Fade));
		}
		break;
	}
	}
}

void CMenus::RenderCcLocker(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	static int s_Cat = CCSeason::CAT_EMOTE;
	static char s_aaPreview[CCSeason::NUM_CATS][24];
	static float s_EmoteStart = -100.0f;
	static CButtonContainer s_TeeButton;
	static CButtonContainer s_aCatButtons[CCSeason::NUM_CATS];
	static std::vector<CButtonContainer> s_vItemButtons;
	static CScrollRegion s_Scroll;
	s_vItemButtons.resize(std::max<size_t>(s_vItemButtons.size(), CCSeason::NumItems()));

	// the item that is shown in a category: the one the player looks at when it is locked, else the worn one
	const auto Shown = [&](int Cat) -> const char * {
		const CCSeason::SItem *pPreview = s_aaPreview[Cat][0] ? CCSeason::Find(s_aaPreview[Cat]) : nullptr;
		if(pPreview && !Season.Owned(*pPreview))
			return s_aaPreview[Cat];
		return Season.Equipped(Cat);
	};

	CUIRect Left, Right;
	View.VSplitLeft(std::clamp(View.w * 0.38f, 170.0f, 230.0f), &Left, &Right);
	Right.VSplitLeft(10.0f, nullptr, &Right);

	// =====================================================================
	// your tee on its pad and what you look at
	// =====================================================================
	{
		CUIRect Body = H.Card(Left, CCStyle::Upper(Localize("Locker")).c_str());
		CUIRect Stage, Info;
		Body.HSplitBottom(58.0f, &Stage, &Info);

		CCCosmetics::SStand Stand;
		const float Rx = std::clamp(std::min(Stage.w * 0.30f, Stage.h * 0.34f), 18.0f, 52.0f);
		Stand.m_Radius = Rx;
		Stand.m_Center = vec2(Stage.x + Stage.w / 2.0f, Stage.y + Stage.h * 0.64f);
		Stand.m_pSkin = g_Config.m_ClPlayerSkin;
		Stand.m_Custom = g_Config.m_ClPlayerUseCustomColor != 0;
		Stand.m_Body = g_Config.m_ClPlayerColorBody;
		Stand.m_Feet = g_Config.m_ClPlayerColorFeet;
		Stand.m_pName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name";
		Stand.m_pPad = Shown(CCSeason::CAT_PAD);
		Stand.m_pPlate = Shown(CCSeason::CAT_PLATE);
		Stand.m_pTitle = Shown(CCSeason::CAT_TITLE);
		Stand.m_pEmote = Shown(CCSeason::CAT_EMOTE);
		Stand.m_Self = true;
		Stand.m_Look = Ui()->MousePos();

		// the emote plays again and again, a click on the tee plays it now
		const float Length = CCCosmetics::EmoteLength(Stand.m_pEmote);
		float T = Time - s_EmoteStart;
		if(T < 0.0f || T > Length + 2.2f)
		{
			s_EmoteStart = Time;
			T = 0.0f;
		}
		Stand.m_EmoteT = T;
		Ui()->ClipEnable(&Stage);
		RenderCcStand(Stand);
		Ui()->ClipDisable();

		CUIRect TeeHit;
		TeeHit.x = Stand.m_Center.x - Rx;
		TeeHit.y = Stand.m_Center.y - Rx * 1.8f;
		TeeHit.w = Rx * 2.0f;
		TeeHit.h = Rx * 1.8f;
		if(Ui()->DoButtonLogic(&s_TeeButton, 0, &TeeHit, BUTTONFLAG_LEFT))
			s_EmoteStart = Time;

		// what you look at: its name, its rarity and how it is unlocked
		const CCSeason::SItem *pItem = CCSeason::Find(Shown(s_Cat));
		if(pItem)
		{
			const ColorRGBA Rare = CCSeason::RarityColor(pItem->m_Rarity);
			const bool Owned = Season.Owned(*pItem);
			CUIRect Line;
			Info.HSplitTop(14.0f, &Line, &Info);
			H.Label(Line, Localize(pItem->m_pName), 12.0f, TEXTALIGN_MC, Rare);
			Info.HSplitTop(10.0f, &Line, &Info);
			char aBuf[96];
			str_format(aBuf, sizeof(aBuf), "%s · %s", Localize(CCSeason::RarityName(pItem->m_Rarity)), Localize(CCSeason::CategoryName(pItem->m_Cat), "Locker"));
			H.Label(Line, aBuf, 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			Info.HSplitTop(4.0f, nullptr, &Info);
			Info.HSplitTop(14.0f, &Line, &Info);
			if(Owned)
			{
				const bool Worn = str_comp(Season.Equipped(pItem->m_Cat), pItem->m_pId) == 0;
				CUIRect Chip = Line;
				Chip.w = std::min(Line.w, 80.0f);
				Chip.x = Line.x + (Line.w - Chip.w) / 2.0f;
				H.Pill(Chip, Worn ? Localize("Equipped") : Localize("Unlocked"), 8.0f, Worn ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);
			}
			else
			{
				char aUnlock[96];
				Season.UnlockText(*pItem, aUnlock, sizeof(aUnlock));
				CUIRect IconRect, TextRect;
				const float TextW = TextRender()->TextWidth(8.5f, aUnlock);
				TextRect = Line;
				TextRect.w = TextW + 4.0f;
				TextRect.x = Line.x + (Line.w - TextRect.w) / 2.0f + 6.0f;
				IconRect = TextRect;
				IconRect.w = 10.0f;
				IconRect.x = TextRect.x - 11.0f;
				H.Icon(IconRect, FontIcon::LOCK, 7.0f, CCNeon::TEXT_SUB);
				H.Label(TextRect, aUnlock, 8.5f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
			}
		}
	}

	// =====================================================================
	// the things you can wear
	// =====================================================================
	CCNeon::DrawFramed(Right, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, Right));
	CUIRect Body, Tabs;
	Right.Margin(9.0f, &Body);
	Body.HSplitTop(18.0f, &Tabs, &Body);
	Body.HSplitTop(7.0f, nullptr, &Body);

	for(int Cat = 0; Cat < CCSeason::NUM_CATS; Cat++)
	{
		int Owned = 0, Total = 0;
		for(int i = 0; i < CCSeason::NumItems(); i++)
		{
			const CCSeason::SItem &Item = CCSeason::ItemAt(i);
			if(Item.m_Cat != Cat)
				continue;
			Total++;
			Owned += Season.Owned(Item) ? 1 : 0;
		}
		CUIRect Tab;
		const int Remaining = CCSeason::NUM_CATS - Cat;
		Tabs.VSplitLeft((Tabs.w - 4.0f * (Remaining - 1)) / Remaining, &Tab, &Tabs);
		Tabs.VSplitLeft(4.0f, nullptr, &Tabs);
		const bool Selected = s_Cat == Cat;
		if(Selected)
			CCNeon::DrawSelected(Tab, 5.0f);
		else
			CCNeon::DrawSecondary(Tab, Ui()->HotItem() == &s_aCatButtons[Cat], Ui()->CheckActiveItem(&s_aCatButtons[Cat]), IGraphics::CORNER_ALL, 5.0f);
		char aLabel[64];
		str_format(aLabel, sizeof(aLabel), "%s  %d/%d", CCStyle::Upper(Localize(CCSeason::CategoryName(Cat), "Locker")).c_str(), Owned, Total);
		H.Label(Tab, aLabel, 8.5f, TEXTALIGN_MC, Selected ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);
		if(Ui()->DoButtonLogic(&s_aCatButtons[Cat], 0, &Tab, BUTTONFLAG_LEFT))
			s_Cat = Cat;
	}

	// the grid
	const int Cols = std::clamp((int)((Body.w + 4.0f) / 80.0f), 3, 6);
	const float Gap = 5.0f;
	const float CardW = (Body.w - 8.0f - Gap * (Cols - 1)) / Cols;
	const float CardH = std::min(CardW * 0.95f, 70.0f);
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = CardH + Gap;
	s_Scroll.Begin(&Body, &ScrollParams);

	std::vector<int> vItems;
	for(int i = 0; i < CCSeason::NumItems(); i++)
		if(CCSeason::ItemAt(i).m_Cat == s_Cat)
			vItems.push_back(i);

	int Clicked = -1;
	for(size_t Index = 0; Index < vItems.size(); Index += Cols)
	{
		CUIRect Row;
		Body.HSplitTop(CardH, &Row, &Body);
		Body.HSplitTop(Gap, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		for(int Col = 0; Col < Cols && Index + Col < vItems.size(); Col++)
		{
			const int ItemIndex = vItems[Index + Col];
			const CCSeason::SItem &Item = CCSeason::ItemAt(ItemIndex);
			CUIRect Card;
			Card.x = Row.x + Col * (CardW + Gap);
			Card.y = Row.y;
			Card.w = CardW;
			Card.h = CardH;

			const bool Owned = Season.Owned(Item);
			const bool Worn = str_comp(Season.Equipped(Item.m_Cat), Item.m_pId) == 0;
			const bool Looked = str_comp(Shown(Item.m_Cat), Item.m_pId) == 0;
			const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
			const float Hover = Ui()->HoverAnim(&s_vItemButtons[ItemIndex]);
			const float R = CCNeon::Scaled(6.0f, Card);

			if(Worn)
				CCNeon::Glow(Card, R, Rare, 0.8f, IGraphics::CORNER_ALL, 1.0f, 3);
			CCNeon::DrawFramed(Card, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::HOVER, Hover), Looked || Worn ? Rare.WithAlpha(0.9f) : Rare.WithAlpha(0.22f + 0.3f * Hover), R);

			CUIRect IconArea, NameArea;
			Card.HSplitBottom(12.0f, &IconArea, &NameArea);
			IconArea.Margin(3.0f, &IconArea);
			Ui()->ClipEnable(&Card);
			CcDrawItemIcon(Graphics(), GameClient(), H, Item, IconArea, Time, !Owned);
			Ui()->ClipDisable();
			if(Item.m_Cat != CCSeason::CAT_TITLE)
			{
				NameArea.VMargin(3.0f, &NameArea);
				H.Label(NameArea, Localize(Item.m_pName), 7.5f, TEXTALIGN_MC, Owned ? CCNeon::TEXT : CCNeon::TEXT_DIM);
			}

			if(!Owned)
			{
				Card.Draw(ColorRGBA(0.03f, 0.02f, 0.05f, 0.35f), IGraphics::CORNER_ALL, R);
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

			if(Ui()->DoButtonLogic(&s_vItemButtons[ItemIndex], 0, &Card, BUTTONFLAG_LEFT))
				Clicked = ItemIndex;
		}
	}
	s_Scroll.End();

	if(Clicked >= 0)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(Clicked);
		str_copy(s_aaPreview[Item.m_Cat], Item.m_pId);
		if(Season.Owned(Item))
			Season.Equip(Item.m_Cat, Item.m_pId);
		if(Item.m_Cat == CCSeason::CAT_EMOTE)
			s_EmoteStart = Time;
	}
}
