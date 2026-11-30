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
	View.HSplitTop(50.0f, &Head, &Track);
	Track.HSplitTop(8.0f, nullptr, &Track);
	{
		const float R = CCNeon::Scaled(8.0f, Head);
		CCNeon::DrawGlass(Head, R, CCNeon::NEON, 0.8f, 0.74f);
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
		CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 1.4f, IGraphics::CORNER_ALL, 1.0f, 3);
		{
			const CCNeon::CExactRounding Exact;
			Fill.Draw4(CCNeon::ACCENT, CCNeon::ACCENT_HI, CCNeon::ACCENT, CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, Fill.h / 2.0f);
		}
		RightPart.HSplitTop(4.0f, nullptr, &RightPart);
		RightPart.HSplitTop(10.0f, &Line, &RightPart);
		str_format(aBuf, sizeof(aBuf), Localize("%d season points"), (int)Sp);
		H.Label(Line, aBuf, 8.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}

	// ---- the reward that comes next, big, on the left ----
	CUIRect Featured, Strip;
	Track.VSplitLeft(std::clamp(Track.w * 0.22f, 104.0f, 132.0f), &Featured, &Strip);
	Strip.VSplitLeft(8.0f, nullptr, &Strip);
	{
		const int NextTier = std::min(Tier + 1, CCSeason::NUM_TIERS);
		const CCSeason::SItem *apNext[2];
		const int NumNext = CCSeason::ItemsOfTier(NextTier, apNext, 2);
		int Best = 0;
		for(int i = 0; i < NumNext; i++)
			Best = std::max(Best, apNext[i]->m_Rarity);
		const ColorRGBA Rare = CCSeason::RarityColor(Best);
		const float R = CCNeon::Scaled(8.0f, Featured);
		CCNeon::DrawGlass(Featured, R, Rare, 0.9f + 0.3f * std::sin(Time * 2.0f), 0.76f);

		CUIRect Body, Line;
		Featured.Margin(8.0f, &Body);
		Body.HSplitTop(10.0f, &Line, &Body);
		H.Label(Line, CCStyle::Upper(Tier >= CCSeason::NUM_TIERS ? Localize("All rewards unlocked") : Localize("Next reward")).c_str(), 7.5f, TEXTALIGN_ML, Rare);
		Body.HSplitTop(2.0f, nullptr, &Body);

		// the reward stands on a small pad that lives like the pads of the lobby
		CUIRect Stage;
		Body.HSplitBottom(std::min(Body.h * 0.38f, 52.0f), &Stage, &Body);
		const float PadR = std::clamp(Featured.w * 0.30f, 20.0f, 36.0f);
		const vec2 PadC(Stage.x + Stage.w / 2.0f, Stage.y + Stage.h - PadR * 0.34f - 2.0f);
		const vec2 PadRadius(PadR, PadR * 0.34f);
		CCCosmetics::DrawEllipseGlow(Graphics(), PadC, PadRadius, Rare, 1.2f);
		CCCosmetics::DrawPadLife(Graphics(), PadC, PadRadius, Rare, Time, 0.9f, 7, false);
		CCCosmetics::DrawEllipse(Graphics(), vec2(PadC.x, PadC.y + PadRadius.y * 0.5f), PadRadius, 0.0f, CCNeon::Rgb(0x0A0710));
		CCCosmetics::DrawEllipse(Graphics(), PadC, PadRadius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Rare, 0.16f));
		CCCosmetics::DrawEllipseRing(Graphics(), PadC, PadRadius, 1.0f, Rare);
		CCCosmetics::DrawPadLife(Graphics(), PadC, PadRadius, Rare, Time, 0.9f, 7, true);
		CUIRect IconArea;
		IconArea.w = PadR * 1.5f;
		IconArea.h = PadR * 1.5f;
		IconArea.x = PadC.x - IconArea.w / 2.0f;
		IconArea.y = PadC.y - IconArea.h - PadRadius.y * 0.2f + std::sin(Time * 2.0f) * 1.2f;
		if(NumNext > 0)
		{
			if(NumNext == 1)
				CcDrawItemIcon(Graphics(), GameClient(), H, *apNext[0], IconArea, Time, false);
			else
				for(int i = 0; i < NumNext; i++)
				{
					CUIRect Half = IconArea;
					Half.w = IconArea.w / 2.0f;
					Half.x = IconArea.x + i * Half.w;
					CcDrawItemIcon(Graphics(), GameClient(), H, *apNext[i], Half, Time, false);
				}
		}

		if(NumNext > 0)
		{
			Body.HSplitTop(11.0f, &Line, &Body);
			H.Label(Line, Localize(apNext[0]->m_pName), 9.5f, TEXTALIGN_MC, CCNeon::TEXT);
			Body.HSplitTop(9.0f, &Line, &Body);
			char aSub[96];
			if(NumNext == 2)
				str_format(aSub, sizeof(aSub), "%s + %s", Localize(CCSeason::RarityName(Best)), Localize("and one more"));
			else
				str_copy(aSub, Localize(CCSeason::RarityName(Best)));
			H.Label(Line, aSub, 7.5f, TEXTALIGN_MC, Rare);
			if(Tier < CCSeason::NUM_TIERS && Body.h >= 9.0f)
			{
				Body.HSplitTop(9.0f, &Line, &Body);
				char aLeft[64];
				str_format(aLeft, sizeof(aLeft), Localize("%d SP to go"), (int)((int64_t)NextTier * CCSeason::SP_PER_TIER - Sp));
				H.Label(Line, aLeft, 7.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			}
		}
	}

	// ---- the tiers: square tiles in one row that scrolls ----
	const float TileS = std::clamp(Strip.h - 34.0f, 64.0f, 116.0f);
	constexpr float Gap = 8.0f;
	const float Total = CCSeason::NUM_TIERS * (TileS + Gap) - Gap;
	const float MaxScroll = std::max(0.0f, Total - Strip.w);
	static float s_Scroll = -1.0f;
	static float s_Target = 0.0f;
	if(s_Scroll < 0.0f)
		s_Target = s_Scroll = std::clamp((std::max(Tier - 1, 0) - 0.5f) * (TileS + Gap), 0.0f, MaxScroll);
	if(Ui()->MouseHovered(&Strip))
	{
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_DOWN))
			s_Target += 2.0f * (TileS + Gap);
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_UP))
			s_Target -= 2.0f * (TileS + Gap);
	}
	s_Target = std::clamp(s_Target, 0.0f, MaxScroll);
	s_Scroll += (s_Target - s_Scroll) * std::clamp(Client()->RenderFrameTime() * 12.0f, 0.0f, 1.0f);

	const float TileY = Strip.y + 6.0f;
	const float LineY = TileY + TileS + 11.0f;

	// the road under the tiles: a thin line with a dot for each tier, lit up to your tier
	Ui()->ClipEnable(&Strip);
	{
		CUIRect Road;
		Road.x = Strip.x - 4.0f;
		Road.w = Strip.w + 8.0f;
		Road.h = 2.0f;
		Road.y = LineY - 1.0f;
		Road.Draw(CCNeon::TRACK, IGraphics::CORNER_ALL, 1.0f);
		const float DoneX = Strip.x + (Tier > 0 ? (Tier - 1) * (TileS + Gap) + TileS / 2.0f + (Tier < CCSeason::NUM_TIERS ? Season.TierProgress() * (TileS + Gap) : 0.0f) : 0.0f) - s_Scroll;
		CUIRect Lit = Road;
		Lit.x = std::max(Road.x, Strip.x - 4.0f);
		Lit.w = std::clamp(DoneX - Lit.x, 0.0f, Road.w);
		if(Lit.w > 0.5f)
		{
			CCNeon::SoftGlow(Lit, 4.0f, CCNeon::NEON.WithAlpha(0.6f));
			const CCNeon::CExactRounding Exact;
			Lit.Draw4(CCNeon::ACCENT, CCNeon::ACCENT_HI, CCNeon::ACCENT, CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, 1.0f);
		}
	}

	for(int T = 1; T <= CCSeason::NUM_TIERS; T++)
	{
		CUIRect Tile;
		Tile.x = Strip.x + (T - 1) * (TileS + Gap) - s_Scroll;
		Tile.y = TileY;
		Tile.w = TileS;
		Tile.h = TileS;
		if(Tile.x + Tile.w < Strip.x - 12.0f || Tile.x > Strip.x + Strip.w + 12.0f)
			continue;

		const bool Reached = T <= Tier;
		const bool Next = T == Tier + 1;
		const bool Milestone = T % 5 == 0 || T == CCSeason::NUM_TIERS;
		const CCSeason::SItem *apItems[2];
		const int NumItems = CCSeason::ItemsOfTier(T, apItems, 2);
		int BestRarity = 0;
		for(int i = 0; i < NumItems; i++)
			BestRarity = std::max(BestRarity, apItems[i]->m_Rarity);
		const ColorRGBA Rare = CCSeason::RarityColor(BestRarity);
		const float R = CCNeon::Scaled(7.0f, Tile);
		const float Pulse = 0.5f + 0.5f * std::sin(Time * 3.0f);

		// the dot on the road
		{
			const vec2 Dot(Tile.x + Tile.w / 2.0f, LineY);
			if(Reached)
			{
				CCCosmetics::DrawGlowDot(Graphics(), Dot, 14.0f, Rare.WithAlpha(0.6f));
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(3.2f, 3.2f), 0.0f, Rare);
			}
			else
			{
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(3.0f, 3.0f), 0.0f, CCNeon::Rgb(0x120C1A));
				CCCosmetics::DrawEllipseRing(Graphics(), Dot, vec2(3.0f, 3.0f), 0.9f, Next ? CCNeon::ACCENT_HI.WithAlpha(0.6f + 0.4f * Pulse) : CCNeon::TEXT_DIM);
			}
		}

		// the tile: the colour of its rarity, bright when it is yours, quiet while it is locked
		if(Reached)
			CCNeon::SoftGlow(Tile, Milestone ? 10.0f : 7.0f, Rare.WithAlpha(Milestone ? 0.5f : 0.34f));
		else if(Next)
			CCNeon::SoftGlow(Tile, 9.0f, CCNeon::NEON.WithAlpha(0.35f + 0.3f * Pulse));
		{
			const CCNeon::CExactRounding Exact;
			CUIRect Outer = Tile;
			Outer.x -= 0.7f;
			Outer.y -= 0.7f;
			Outer.w += 1.4f;
			Outer.h += 1.4f;
			ColorRGBA EdgeHi = Reached ? Rare : (Next ? CCNeon::Rgb(0xFFC2D2) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.16f));
			ColorRGBA EdgeLo = Reached ? Rare.WithAlpha(0.45f) : (Next ? CCNeon::Rgb(0xFF5A8A, 0.7f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f));
			Outer.Draw4(EdgeHi, EdgeHi, EdgeLo, EdgeLo, IGraphics::CORNER_ALL, R + 0.7f);
			const ColorRGBA Dark(0.045f, 0.027f, 0.075f, 0.94f);
			ColorRGBA Top = Reached ? CCNeon::Lerp(Dark, Rare.WithAlpha(0.94f), 0.34f) : (Next ? CCNeon::Lerp(Dark, CCNeon::NEON.WithAlpha(0.94f), 0.2f + 0.06f * Pulse) : CCNeon::Lerp(Dark, ColorRGBA(0.6f, 0.55f, 0.7f, 0.94f), 0.08f));
			Tile.Draw4(Top, Top, Dark, Dark, IGraphics::CORNER_ALL, R);
		}
		Ui()->ClipEnable(&Tile);
		// a light behind the picture
		if(Reached || Next)
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Tile.x + Tile.w / 2.0f, Tile.y + Tile.h * 0.46f), TileS * 1.25f, (Reached ? Rare : CCNeon::NEON).WithAlpha(Reached ? 0.38f : 0.2f + 0.1f * Pulse));
		// a light runs over the tile that is next and over the milestones
		if(Next || (Reached && Milestone))
		{
			const float Phase = std::fmod(Time * 0.5f + T * 0.31f, 1.9f);
			const float X = Tile.x - TileS * 0.5f + Phase * TileS * 1.1f;
			const float Skew = TileS * 0.5f;
			const IGraphics::CFreeformItem LeftHalf(vec2(X + Skew, Tile.y), vec2(X + Skew + 10.0f, Tile.y), vec2(X, Tile.y + Tile.h), vec2(X + 10.0f, Tile.y + Tile.h));
			const IGraphics::CFreeformItem RightHalf(vec2(X + Skew + 10.0f, Tile.y), vec2(X + Skew + 20.0f, Tile.y), vec2(X + 10.0f, Tile.y + Tile.h), vec2(X + 20.0f, Tile.y + Tile.h));
			Graphics()->TextureClear();
			Graphics()->QuadsBegin();
			const ColorRGBA On(1.0f, 1.0f, 1.0f, 0.16f), Off(1.0f, 1.0f, 1.0f, 0.0f);
			Graphics()->SetColor4(Off, On, Off, On);
			Graphics()->QuadsDrawFreeform(&LeftHalf, 1);
			Graphics()->SetColor4(On, Off, On, Off);
			Graphics()->QuadsDrawFreeform(&RightHalf, 1);
			Graphics()->QuadsEnd();
		}

		// the cosmetics of the tier, one or two
		CUIRect Icons = Tile;
		Icons.y += TileS * 0.17f;
		Icons.h = TileS * 0.52f;
		Icons.VMargin(TileS * 0.1f, &Icons);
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

		// the number of the tier, the state, the name
		{
			CUIRect Badge = Tile;
			Badge.x += 4.0f;
			Badge.y += 4.0f;
			Badge.h = 10.0f;
			char aTier[16];
			str_format(aTier, sizeof(aTier), "%d", T);
			Badge.w = std::max(11.0f, TextRender()->TextWidth(7.5f, aTier) + 7.0f);
			{
				const CCNeon::CExactRounding Exact;
				Badge.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.5f), IGraphics::CORNER_ALL, Badge.h / 2.0f);
			}
			H.Label(Badge, aTier, 7.5f, TEXTALIGN_MC, Reached ? Rare : (Next ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB));

			const vec2 StateC(Tile.x + Tile.w - 9.0f, Tile.y + 9.0f);
			if(Reached)
			{
				CCCosmetics::DrawEllipse(Graphics(), StateC, vec2(5.0f, 5.0f), 0.0f, Rare);
				CCCosmetics::DrawCheck(Graphics(), StateC, 6.0f, CCNeon::Rgb(0x0C0911));
			}
			else
			{
				CUIRect StateRect;
				StateRect.x = StateC.x - 6.0f;
				StateRect.y = StateC.y - 6.0f;
				StateRect.w = 12.0f;
				StateRect.h = 12.0f;
				H.Icon(StateRect, FontIcon::LOCK, 7.0f, CCNeon::TEXT_DIM);
			}
			if(Milestone)
			{
				CUIRect StarRect;
				StarRect.w = 10.0f;
				StarRect.h = 10.0f;
				StarRect.x = Tile.x + Tile.w / 2.0f - 5.0f;
				StarRect.y = Tile.y + 3.0f;
				CCCosmetics::DrawGlowDot(Graphics(), vec2(StarRect.x + 5.0f, StarRect.y + 5.0f), 16.0f, CCNeon::Rgb(0xFFC266, Reached ? 0.5f : 0.22f));
				H.Icon(StarRect, FontIcon::STAR, 7.5f, Reached ? CCNeon::Rgb(0xFFD27A) : CCNeon::Rgb(0xFFC266, 0.55f));
			}
		}
		if(NumItems > 0)
		{
			CUIRect Names = Tile;
			Names.HSplitBottom(TileS * 0.27f, nullptr, &Names);
			Names.Margin(4.0f, &Names);
			const CCNeon::CExactRounding Exact;
			CUIRect Line;
			Names.HSplitTop(Names.h * 0.52f, &Line, &Names);
			H.Label(Line, Localize(apItems[0]->m_pName), 8.0f, TEXTALIGN_MC, Reached ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			H.Label(Names, NumItems == 2 ? Localize("and one more") : Localize(CCSeason::RarityName(BestRarity)), 6.5f, TEXTALIGN_MC, Reached ? Rare : CCNeon::TEXT_DIM);
		}
		Ui()->ClipDisable();
	}
	Ui()->ClipDisable();

	// the arrows at the edges of the row
	{
		const float D = 18.0f;
		static CButtonContainer s_LeftButton, s_RightButton;
		CUIRect LeftArrow, RightArrow;
		LeftArrow.w = D;
		LeftArrow.h = D;
		LeftArrow.x = Strip.x - 5.0f;
		LeftArrow.y = TileY + TileS / 2.0f - D / 2.0f;
		RightArrow = LeftArrow;
		RightArrow.x = Strip.x + Strip.w - D + 5.0f;
		const auto Arrow = [&](CButtonContainer *pId, const CUIRect &Rect, const char *pIcon, float Alpha) {
			if(Alpha <= 0.01f)
				return false;
			const float Hover = Ui()->HoverAnim(pId);
			const vec2 Center(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f);
			CCCosmetics::DrawGlowDot(Graphics(), Center, D * 2.4f, CCNeon::NEON.WithAlpha((0.25f + 0.4f * Hover) * Alpha));
			CCCosmetics::DrawEllipse(Graphics(), Center, vec2(D / 2.0f, D / 2.0f), 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x140E1C, 0.95f), CCNeon::ACCENT, Hover).WithAlpha(0.95f * Alpha));
			CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(D / 2.0f, D / 2.0f), 0.8f, CCNeon::Rgb(0xFFC2D2, (0.4f + 0.4f * Hover) * Alpha));
			H.Icon(Rect, pIcon, 8.0f, CCNeon::TEXT.WithAlpha(Alpha));
			return Ui()->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT) != 0;
		};
		if(Arrow(&s_LeftButton, LeftArrow, FontIcon::CHEVRON_LEFT, std::clamp(s_Scroll / 30.0f, 0.0f, 1.0f)))
			s_Target -= 3.0f * (TileS + Gap);
		if(Arrow(&s_RightButton, RightArrow, FontIcon::CHEVRON_RIGHT, std::clamp((MaxScroll - s_Scroll) / 30.0f, 0.0f, 1.0f)))
			s_Target += 3.0f * (TileS + Gap);
	}

	// a line under the road
	{
		CUIRect Hint = Strip;
		Hint.y = LineY + 7.0f;
		Hint.h = 10.0f;
		H.Label(Hint, Localize("Every tier unlocks a cosmetic for your tee. Wear them in the locker."), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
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
		CCNeon::DrawGlass(Left, CCNeon::Scaled(8.0f, Left), CCNeon::NEON, 0.5f, 0.74f);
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
		CCNeon::DrawGlass(PassCard, R, CCNeon::NEON, 0.5f + 1.0f * Hover, 0.74f);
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
