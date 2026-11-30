/* Cr1stal Client: the battle pass and the daily quests. Based on DDNet, see licence.txt. */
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

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

// "5 d 3 h", "3 h 20 min", "12 min"
static void FormatSpan(int64_t Seconds, char *pBuf, int BufSize)
{
	Seconds = std::max<int64_t>(0, Seconds);
	const int Days = (int)(Seconds / 86400);
	const int Hours = (int)((Seconds / 3600) % 24);
	const int Minutes = (int)((Seconds / 60) % 60);
	if(Days > 0)
		str_format(pBuf, BufSize, Localize("%d d %d h"), Days, Hours);
	else if(Hours > 0)
		str_format(pBuf, BufSize, Localize("%d h %d min"), Hours, Minutes);
	else
		str_format(pBuf, BufSize, Localize("%d min"), std::max(1, Minutes));
}

// ---------------------------------------------------------------------------
// the battle pass: 24 tiers, each one gives a cosmetic
// ---------------------------------------------------------------------------

void CMenus::RenderCcBattlePass(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const int Tier = Season.Tier();
	const int64_t Sp = Season.Sp();

	// ---- the head: the season, your tier, the way to the next one ----
	CUIRect Head, Track;
	View.HSplitTop(52.0f, &Head, &Track);
	Track.HSplitTop(8.0f, nullptr, &Track);
	{
		const float R = CCNeon::Scaled(8.0f, Head);
		CCNeon::Glow(Head, R, CCNeon::NEON, 0.35f);
		CCNeon::DrawFramed(Head, CCNeon::CARD, CCNeon::PRIMARY_EDGE.WithAlpha(0.3f), R);
		CUIRect Body, LeftPart, RightPart;
		Head.Margin(9.0f, &Body);
		Body.VSplitRight(std::clamp(Body.w * 0.42f, 140.0f, 230.0f), &LeftPart, &RightPart);

		CUIRect Line;
		LeftPart.HSplitTop(10.0f, &Line, &LeftPart);
		char aBuf[160];
		str_format(aBuf, sizeof(aBuf), "%s · %s", CCStyle::Upper(Localize("Season")).c_str(), CCStyle::Upper(Season.SeasonName()).c_str());
		H.Label(Line, aBuf, 8.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		LeftPart.HSplitTop(17.0f, &Line, &LeftPart);
		str_format(aBuf, sizeof(aBuf), Localize("Tier %d of %d"), Tier, CCSeason::NUM_TIERS);
		H.Label(Line, aBuf, 15.0f, TEXTALIGN_ML, CCNeon::TEXT);
		LeftPart.HSplitTop(10.0f, &Line, &LeftPart);
		char aSpan[64];
		FormatSpan(Season.SecondsLeft(), aSpan, sizeof(aSpan));
		if(Season.Phase() == CCSeason::PHASE_ACTIVE)
			str_format(aBuf, sizeof(aBuf), Localize("Ends in %s"), aSpan);
		else if(Season.Phase() == CCSeason::PHASE_BEFORE)
			str_format(aBuf, sizeof(aBuf), Localize("Starts in %s"), aSpan);
		else
			str_copy(aBuf, Localize("The season has ended"));
		H.Label(Line, aBuf, 8.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);

		// the bar to the next tier
		CUIRect BarLine, BarRect;
		RightPart.HSplitTop(11.0f, &BarLine, &RightPart);
		const int InTier = Tier >= CCSeason::NUM_TIERS ? CCSeason::SP_PER_TIER : (int)(Sp - (int64_t)Tier * CCSeason::SP_PER_TIER);
		str_format(aBuf, sizeof(aBuf), Tier >= CCSeason::NUM_TIERS ? Localize("All tiers reached") : Localize("%d / %d SP to the next tier"), InTier, CCSeason::SP_PER_TIER);
		H.Label(BarLine, aBuf, 8.5f, TEXTALIGN_MR, CCNeon::TEXT_SUB);
		RightPart.HSplitTop(5.0f, nullptr, &RightPart);
		RightPart.HSplitTop(7.0f, &BarRect, &RightPart);
		CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
		CUIRect Fill = BarRect;
		Fill.w = std::max(BarRect.h, BarRect.w * (Tier >= CCSeason::NUM_TIERS ? 1.0f : Season.TierProgress()));
		CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 1.0f, IGraphics::CORNER_ALL, 1.0f, 3);
		CCNeon::DrawFramed(Fill, CCNeon::ACCENT_HI, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
		RightPart.HSplitTop(4.0f, nullptr, &RightPart);
		RightPart.HSplitTop(10.0f, &Line, &RightPart);
		str_format(aBuf, sizeof(aBuf), Localize("%d season points"), (int)Sp);
		H.Label(Line, aBuf, 8.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}

	// ---- the tiers in one row that scrolls ----
	constexpr float CardW = 74.0f;
	constexpr float Gap = 6.0f;
	const float Total = CCSeason::NUM_TIERS * (CardW + Gap) - Gap;
	const float MaxScroll = std::max(0.0f, Total - Track.w);
	static float s_Scroll = -1.0f;
	static float s_Target = 0.0f;
	if(s_Scroll < 0.0f)
	{
		s_Target = s_Scroll = std::clamp((std::max(Tier - 1, 0) - 1) * (CardW + Gap), 0.0f, MaxScroll);
	}
	if(Ui()->MouseHovered(&Track))
	{
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_DOWN))
			s_Target += 2.0f * (CardW + Gap);
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_UP))
			s_Target -= 2.0f * (CardW + Gap);
	}
	s_Target = std::clamp(s_Target, 0.0f, MaxScroll);
	s_Scroll += (s_Target - s_Scroll) * std::clamp(Client()->RenderFrameTime() * 14.0f, 0.0f, 1.0f);

	CUIRect Strip = Track;
	Strip.HSplitBottom(16.0f, &Strip, nullptr);
	Ui()->ClipEnable(&Strip);
	for(int T = 1; T <= CCSeason::NUM_TIERS; T++)
	{
		CUIRect Card;
		Card.x = Strip.x + (T - 1) * (CardW + Gap) - s_Scroll;
		Card.y = Strip.y + 3.0f;
		Card.w = CardW;
		Card.h = Strip.h - 6.0f;
		if(Card.x + Card.w < Strip.x - 4.0f || Card.x > Strip.x + Strip.w + 4.0f)
			continue;

		const bool Reached = T <= Tier;
		const bool Next = T == Tier + 1;
		const CCSeason::SItem *apItems[2];
		const int NumItems = CCSeason::ItemsOfTier(T, apItems, 2);
		int BestRarity = 0;
		for(int i = 0; i < NumItems; i++)
			BestRarity = std::max(BestRarity, apItems[i]->m_Rarity);
		const ColorRGBA Rare = CCSeason::RarityColor(BestRarity);
		const float R = CCNeon::Scaled(7.0f, Card);

		if(Reached)
			CCNeon::Glow(Card, R, Rare, 0.7f, IGraphics::CORNER_ALL, 1.0f, 3);
		else if(Next)
			CCNeon::Glow(Card, R, CCNeon::NEON, 0.6f + 0.5f * (0.5f + 0.5f * std::sin(Time * 3.0f)), IGraphics::CORNER_ALL, 1.0f, 3);
		CCNeon::DrawFramed(Card, Reached ? CCNeon::Lerp(CCNeon::CARD, Rare, 0.10f) : CCNeon::CARD, Reached ? Rare.WithAlpha(0.8f) : (Next ? CCNeon::PRIMARY_EDGE : CCNeon::LINE), R);

		CUIRect Body, Top;
		Card.Margin(5.0f, &Body);
		Body.HSplitTop(11.0f, &Top, &Body);
		char aTier[16];
		str_format(aTier, sizeof(aTier), "%d", T);
		H.Label(Top, aTier, 9.0f, TEXTALIGN_ML, Reached ? Rare : (Next ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_DIM));
		{
			CUIRect StateRect = Top;
			StateRect.VSplitLeft(StateRect.w - 10.0f, nullptr, &StateRect);
			if(Reached)
			{
				const vec2 Dot(StateRect.x + StateRect.w / 2.0f, StateRect.y + StateRect.h / 2.0f);
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(4.5f, 4.5f), 0.0f, Rare);
				CCCosmetics::DrawCheck(Graphics(), Dot, 5.0f, CCNeon::Rgb(0x0C0911));
			}
			else
				H.Icon(StateRect, FontIcon::LOCK, 6.5f, CCNeon::TEXT_DIM);
		}

		// the cosmetics of the tier, one or two
		CUIRect Icons, Names;
		Body.HSplitBottom(22.0f, &Icons, &Names);
		for(int i = 0; i < NumItems; i++)
		{
			CUIRect Icon = Icons;
			if(NumItems == 2)
			{
				Icon.w = Icons.w / 2.0f;
				Icon.x = Icons.x + i * Icon.w;
			}
			CcDrawItemIcon(Graphics(), GameClient(), H, *apItems[i], Icon, Time, !Reached);
		}
		if(NumItems > 0)
		{
			CUIRect Line;
			Names.HSplitTop(10.0f, &Line, &Names);
			H.Label(Line, Localize(apItems[0]->m_pName), 7.5f, TEXTALIGN_MC, Reached ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			Names.HSplitTop(9.0f, &Line, &Names);
			H.Label(Line, NumItems == 2 ? Localize("and one more") : Localize(CCSeason::CategoryName(apItems[0]->m_Cat), "Locker"), 6.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		}
	}
	Ui()->ClipDisable();

	// the arrows under the row
	{
		CUIRect Bottom = Track;
		Bottom.HSplitTop(Strip.h, nullptr, &Bottom);
		CUIRect LeftArrow, RightArrow, Hint;
		Bottom.VSplitLeft(24.0f, &LeftArrow, &Bottom);
		Bottom.VSplitRight(24.0f, &Hint, &RightArrow);
		static CButtonContainer s_LeftButton, s_RightButton;
		if(H.Button(&s_LeftButton, LeftArrow, false))
			s_Target -= 3.0f * (CardW + Gap);
		H.Icon(LeftArrow, FontIcon::CHEVRON_LEFT, 7.0f, CCNeon::TEXT);
		if(H.Button(&s_RightButton, RightArrow, false))
			s_Target += 3.0f * (CardW + Gap);
		H.Icon(RightArrow, FontIcon::CHEVRON_RIGHT, 7.0f, CCNeon::TEXT);
		H.Label(Hint, Localize("Every tier unlocks a cosmetic for your tee. Wear them in the locker."), 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
}

// ---------------------------------------------------------------------------
// quests: three new ones every day
// ---------------------------------------------------------------------------

void CMenus::RenderCcQuests(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	CUIRect Left, Right;
	View.VSplitRight(std::clamp(View.w * 0.38f, 180.0f, 240.0f), &Left, &Right);
	Left.VSplitRight(10.0f, &Left, nullptr);

	// ---- the quests of the day ----
	{
		CCNeon::DrawFramed(Left, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, Left));
		CUIRect Body, Head;
		Left.Margin(9.0f, &Body);
		Body.HSplitTop(12.0f, &Head, &Body);
		Body.HSplitTop(6.0f, nullptr, &Body);
		CUIRect Title, Timer;
		Head.VSplitRight(110.0f, &Title, &Timer);
		H.Label(Title, CCStyle::Upper(Localize("Daily quests")).c_str(), 9.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		char aSpan[64], aBuf[128];
		FormatSpan(Season.SecondsToNewQuests(), aSpan, sizeof(aSpan));
		str_format(aBuf, sizeof(aBuf), Localize("New quests in %s"), aSpan);
		H.Label(Timer, aBuf, 8.5f, TEXTALIGN_MR, CCNeon::TEXT_DIM);

		const float Gap = 6.0f;
		const float RowH = std::clamp((Body.h - Gap * (CCSeason::NUM_QUESTS - 1)) / CCSeason::NUM_QUESTS, 36.0f, 56.0f);
		for(int i = 0; i < CCSeason::NUM_QUESTS; i++)
		{
			CUIRect Row;
			Body.HSplitTop(RowH, &Row, &Body);
			Body.HSplitTop(Gap, nullptr, &Body);
			const CCSeason::SQuest Quest = Season.Quest(i);
			const int Progress = std::min(Season.QuestProgress(i), Quest.m_Goal);
			const bool Done = Season.QuestDone(i);
			const float Fraction = Quest.m_Goal > 0 ? (float)Progress / Quest.m_Goal : 1.0f;
			const float R = CCNeon::Scaled(7.0f, Row);

			if(Done)
				CCNeon::Glow(Row, R, CCNeon::NEON, 0.5f + 0.2f * std::sin(Time * 2.5f), IGraphics::CORNER_ALL, 1.0f, 3);
			CCNeon::DrawFramed(Row, Done ? CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::ACCENT_LO, 0.28f) : CCNeon::ELEVATED, Done ? CCNeon::PRIMARY_EDGE.WithAlpha(0.6f) : CCNeon::LINE, R);

			CUIRect Inner, RingRect, RewardRect, TextRect;
			Row.Margin(7.0f, &Inner);
			Inner.VSplitLeft(Inner.h, &RingRect, &Inner);
			Inner.VSplitLeft(8.0f, nullptr, &Inner);
			Inner.VSplitRight(52.0f, &TextRect, &RewardRect);
			TextRect.VSplitRight(6.0f, &TextRect, nullptr);

			// the ring with the progress inside
			{
				const vec2 Center(RingRect.x + RingRect.w / 2.0f, RingRect.y + RingRect.h / 2.0f);
				const vec2 Radius(RingRect.w / 2.0f, RingRect.w / 2.0f);
				CCCosmetics::DrawEllipse(Graphics(), Center, Radius, 0.0f, CCNeon::Rgb(0x120E18));
				CCCosmetics::DrawEllipseRing(Graphics(), Center, Radius, 2.0f, CCNeon::TRACK);
				if(Fraction > 0.0f)
					CCCosmetics::DrawEllipseArc(Graphics(), Center, Radius, 2.0f, -pi / 2.0f, -pi / 2.0f + 2.0f * pi * std::max(Fraction, 0.02f), Done ? CCNeon::ACCENT_HI : CCNeon::NEON);
				if(Done)
					CCCosmetics::DrawCheck(Graphics(), Center, Radius.x * 0.9f, CCNeon::ACCENT_TEXT);
				else
				{
					str_format(aBuf, sizeof(aBuf), "%d%%", (int)(Fraction * 100.0f));
					H.Label(RingRect, aBuf, 7.5f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
				}
			}

			// what to do and how far you are
			{
				CUIRect Line, BarRect;
				TextRect.HSplitTop(TextRect.h / 2.0f, &Line, &TextRect);
				SLabelProperties Props;
				Props.SetColor(Done ? CCNeon::TEXT_SUB : CCNeon::TEXT);
				Props.m_MaxWidth = Line.w;
				Props.m_EllipsisAtEnd = true;
				CCSeason::QuestText(Quest, aBuf, sizeof(aBuf));
				Ui()->DoLabel(&Line, aBuf, 10.5f, TEXTALIGN_BL, Props);
				TextRect.HSplitTop(4.0f, nullptr, &TextRect);
				TextRect.HSplitTop(5.0f, &BarRect, &TextRect);
				CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
				CUIRect Fill = BarRect;
				Fill.w = std::max(BarRect.h, BarRect.w * Fraction);
				CCNeon::DrawFramed(Fill, Done ? CCNeon::ACCENT_HI : CCNeon::ACCENT, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
				TextRect.HSplitTop(10.0f, &Line, &TextRect);
				str_format(aBuf, sizeof(aBuf), "%d / %d", Progress, Quest.m_Goal);
				H.Label(Line, aBuf, 8.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
			}

			// the reward
			{
				RewardRect.HMargin((RewardRect.h - 16.0f) / 2.0f, &RewardRect);
				str_format(aBuf, sizeof(aBuf), "+%d SP", Quest.m_Reward);
				H.Pill(RewardRect, aBuf, 9.0f, Done ? CCNeon::TEXT_DIM : CCNeon::ACCENT_TEXT);
			}
		}
	}

	// ---- the map of the day and the way to the battle pass ----
	{
		CUIRect MapCard, PassCard;
		const float PassH = 64.0f;
		Right.HSplitBottom(PassH, &MapCard, &PassCard);
		MapCard.HSplitBottom(8.0f, &MapCard, nullptr);
		MapCard.h = std::min(MapCard.h, 165.0f);
		RenderCcDailyMap(MapCard);

		PassCard.y = MapCard.y + MapCard.h + 8.0f;
		PassCard.h = PassH;
		const float R = CCNeon::Scaled(8.0f, PassCard);
		static CButtonContainer s_PassButton;
		const float Hover = Ui()->HoverAnim(&s_PassButton);
		CCNeon::DrawFramed(PassCard, CCNeon::Lerp(CCNeon::CARD, CCNeon::ELEVATED, Hover), CCNeon::Lerp(CCNeon::LINE, CCNeon::PRIMARY_EDGE, Hover), R);
		CUIRect Body, Line;
		PassCard.Margin(9.0f, &Body);
		Body.HSplitTop(11.0f, &Line, &Body);
		char aBuf[96];
		str_format(aBuf, sizeof(aBuf), "%s · %s", CCStyle::Upper(Localize("Battle pass")).c_str(), CCStyle::Upper(Season.SeasonName()).c_str());
		H.Label(Line, aBuf, 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		Body.HSplitTop(4.0f, nullptr, &Body);
		Body.HSplitTop(14.0f, &Line, &Body);
		str_format(aBuf, sizeof(aBuf), Localize("Tier %d of %d"), Season.Tier(), CCSeason::NUM_TIERS);
		H.Label(Line, aBuf, 12.0f, TEXTALIGN_ML, CCNeon::TEXT);
		Body.HSplitTop(5.0f, nullptr, &Body);
		CUIRect BarRect;
		Body.HSplitTop(5.0f, &BarRect, &Body);
		CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
		CUIRect Fill = BarRect;
		Fill.w = std::max(BarRect.h, BarRect.w * (Season.Tier() >= CCSeason::NUM_TIERS ? 1.0f : Season.TierProgress()));
		CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 0.9f, IGraphics::CORNER_ALL, 1.0f, 3);
		CCNeon::DrawFramed(Fill, CCNeon::ACCENT_HI, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
		if(Ui()->DoButtonLogic(&s_PassButton, 0, &PassCard, BUTTONFLAG_LEFT))
			m_CcHubTab = HUB_TAB_PASS;
	}
}
