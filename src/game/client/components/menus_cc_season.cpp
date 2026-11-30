/* Cr1stal Client: the battle pass and the quests. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_dress.h"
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

#include <game/client/animstate.h>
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
// the battle pass: 40 tiers, each one gives a cosmetic
// ---------------------------------------------------------------------------

void CMenus::RenderCcBattlePass(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const int Tier = Season.Tier();
	const int64_t Sp = Season.Sp();

	// how many of the rewards of the pass are yours
	int RewardsOwned = 0, RewardsTotal = 0;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Tier <= 0)
			continue;
		RewardsTotal++;
		RewardsOwned += Season.Owned(Item) ? 1 : 0;
	}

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
		CUIRect RewardsLine, PointsLine;
		Line.VSplitMid(&RewardsLine, &PointsLine);
		str_format(aBuf, sizeof(aBuf), Localize("%d / %d rewards"), RewardsOwned, RewardsTotal);
		H.Label(RewardsLine, aBuf, 8.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		str_format(aBuf, sizeof(aBuf), Localize("%d season points"), (int)Sp);
		H.Label(PointsLine, aBuf, 8.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}

	// the tier that is shown on the left: the next one, or the one you tapped
	static int s_Selected = 0;
	const int NextTier = std::min(Tier + 1, CCSeason::NUM_TIERS);
	const int ShownTier = s_Selected > 0 ? s_Selected : NextTier;

	// ---- the reward on your tee, on the left ----
	CUIRect Featured, Strip;
	Track.VSplitLeft(std::clamp(Track.w * 0.27f, 116.0f, 156.0f), &Featured, &Strip);
	Strip.VSplitLeft(8.0f, nullptr, &Strip);
	{
		const CCSeason::SItem *apShown[2];
		const int NumShown = CCSeason::ItemsOfTier(ShownTier, apShown, 2);
		int Best = 0;
		bool AllOwned = NumShown > 0, AllWorn = NumShown > 0;
		for(int i = 0; i < NumShown; i++)
		{
			Best = std::max(Best, apShown[i]->m_Rarity);
			AllOwned = AllOwned && Season.Owned(*apShown[i]);
			AllWorn = AllWorn && str_comp(Season.Equipped(apShown[i]->m_Cat), apShown[i]->m_pId) == 0;
		}
		const ColorRGBA Rare = CCSeason::RarityColor(Best);
		const float R = CCNeon::Scaled(8.0f, Featured);
		CCNeon::DrawGlass(Featured, R, Rare, 0.9f + 0.3f * std::sin(Time * 2.0f), 0.76f);

		CUIRect Body, Line;
		Featured.Margin(8.0f, &Body);
		Body.HSplitTop(10.0f, &Line, &Body);
		char aTitle[96];
		if(s_Selected > 0)
			str_format(aTitle, sizeof(aTitle), Localize("Reward of tier %d"), s_Selected);
		else
			str_copy(aTitle, Tier >= CCSeason::NUM_TIERS ? Localize("All rewards unlocked") : Localize("Next reward"));
		H.Label(Line, CCStyle::Upper(aTitle).c_str(), 7.5f, TEXTALIGN_ML, Rare);
		Body.HSplitTop(2.0f, nullptr, &Body);

		// the lines and the button below the picture
		CUIRect Bottom, Stage;
		Body.HSplitBottom(NumShown > 0 ? 54.0f : 30.0f, &Stage, &Bottom);

		// your tee wears the reward on a pad that lives like the pads of the lobby
		CCCosmetics::SStand Stand;
		Stand.m_pSkin = g_Config.m_ClPlayerSkin;
		Stand.m_Custom = g_Config.m_ClPlayerUseCustomColor != 0;
		Stand.m_Body = g_Config.m_ClPlayerColorBody;
		Stand.m_Feet = g_Config.m_ClPlayerColorFeet;
		Stand.m_pName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name";
		Stand.m_pPad = Season.Equipped(CCSeason::CAT_PAD);
		Stand.m_pPlate = Season.Equipped(CCSeason::CAT_PLATE);
		Stand.m_pTitle = Season.Equipped(CCSeason::CAT_TITLE);
		Stand.m_pEmote = Season.Equipped(CCSeason::CAT_EMOTE);
		Stand.m_pHat = Season.Equipped(CCSeason::CAT_HAT);
		Stand.m_pFace = Season.Equipped(CCSeason::CAT_FACE);
		Stand.m_pAcc = Season.Equipped(CCSeason::CAT_ACC);
		for(int i = 0; i < NumShown; i++)
		{
			switch(apShown[i]->m_Cat)
			{
			case CCSeason::CAT_EMOTE: Stand.m_pEmote = apShown[i]->m_pId; break;
			case CCSeason::CAT_PAD: Stand.m_pPad = apShown[i]->m_pId; break;
			case CCSeason::CAT_PLATE: Stand.m_pPlate = apShown[i]->m_pId; break;
			case CCSeason::CAT_TITLE: Stand.m_pTitle = apShown[i]->m_pId; break;
			case CCSeason::CAT_HAT: Stand.m_pHat = apShown[i]->m_pId; break;
			case CCSeason::CAT_FACE: Stand.m_pFace = apShown[i]->m_pId; break;
			case CCSeason::CAT_ACC: Stand.m_pAcc = apShown[i]->m_pId; break;
			default: break;
			}
		}
		const float HatH = CCCosmetics::HatHeight(Stand.m_pHat);
		const float PadR = std::clamp(std::min({Featured.w * 0.30f, Stage.h * 0.30f, (Stage.h - 30.0f) / (1.35f * (0.93f + HatH) + 0.9f)}), 16.0f, 40.0f);
		Stand.m_Radius = PadR;
		Stand.m_Center = vec2(Stage.x + Stage.w / 2.0f, Stage.y + Stage.h - 26.0f - PadR * 0.53f);
		Stand.m_Self = true;
		Stand.m_Look = Ui()->MousePos();
		Stand.m_Energy = 0.9f;
		Stand.m_Seed = 7;
		// its emote plays again and again
		{
			const float Length = CCCosmetics::EmoteLength(Stand.m_pEmote);
			static float s_Start = -100.0f;
			static char s_aLastEmote[24] = "";
			if(str_comp(s_aLastEmote, Stand.m_pEmote) != 0)
			{
				str_copy(s_aLastEmote, Stand.m_pEmote);
				s_Start = Time;
			}
			float T = Time - s_Start;
			if(T < 0.0f || T > Length + 2.5f)
			{
				s_Start = Time;
				T = 0.0f;
			}
			Stand.m_EmoteT = Length > 0.0f ? T : -1.0f;
		}
		Ui()->ClipEnable(&Stage);
		RenderCcStand(Stand);
		Ui()->ClipDisable();

		if(NumShown > 0)
		{
			Bottom.HSplitTop(11.0f, &Line, &Bottom);
			H.Label(Line, Localize(apShown[0]->m_pName), 9.5f, TEXTALIGN_MC, CCNeon::TEXT);
			Bottom.HSplitTop(9.0f, &Line, &Bottom);
			char aSub[96];
			if(NumShown == 2)
				str_format(aSub, sizeof(aSub), "%s + %s", Localize(CCSeason::RarityName(Best)), Localize("and one more"));
			else
				str_copy(aSub, Localize(CCSeason::RarityName(Best)));
			H.Label(Line, aSub, 7.5f, TEXTALIGN_MC, Rare);
			Bottom.HSplitTop(2.0f, nullptr, &Bottom);
			if(AllOwned)
			{
				// wear the reward right here
				CUIRect Button;
				Bottom.HSplitTop(14.0f, &Button, &Bottom);
				Button.VMargin(Button.w * 0.12f, &Button);
				static CButtonContainer s_WearButton;
				const bool Clicked = H.Button(&s_WearButton, Button, !AllWorn, !AllWorn);
				H.Label(Button, AllWorn ? Localize("Equipped") : Localize("Wear"), 8.5f, TEXTALIGN_MC, AllWorn ? CCNeon::TEXT_DIM : CCNeon::TEXT);
				if(Clicked)
				{
					for(int i = 0; i < NumShown; i++)
						Season.Equip(apShown[i]->m_Cat, apShown[i]->m_pId);
				}
			}
			else if(Tier < CCSeason::NUM_TIERS)
			{
				char aLeft[64];
				str_format(aLeft, sizeof(aLeft), Localize("%d SP to go"), std::max(0, (int)((int64_t)ShownTier * CCSeason::SP_PER_TIER - Sp)));
				H.Label(Bottom, aLeft, 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			}
		}
	}

	// ---- the tiers: square tiles in two rows that scroll sideways ----
	CUIRect Grid, Rail;
	Strip.HSplitBottom(16.0f, &Grid, &Rail);
	Grid.HSplitBottom(3.0f, &Grid, nullptr);
	constexpr int Rows = 2;
	constexpr int Cols = (CCSeason::NUM_TIERS + Rows - 1) / Rows;
	constexpr float Gap = 7.0f;
	const float TileS = std::clamp((Grid.h - 8.0f - Gap * (Rows - 1)) / Rows, 50.0f, 112.0f);
	const float Total = Cols * (TileS + Gap) - Gap;
	const float MaxScroll = std::max(0.0f, Total - Grid.w);
	static float s_Scroll = -1.0f;
	static float s_Target = 0.0f;
	if(s_Scroll < 0.0f)
		s_Target = s_Scroll = std::clamp(((std::max(Tier - 1, 0)) / Rows - 0.6f) * (TileS + Gap), 0.0f, MaxScroll);
	if(Ui()->MouseHovered(&Strip))
	{
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_DOWN))
			s_Target += 2.0f * (TileS + Gap);
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_UP))
			s_Target -= 2.0f * (TileS + Gap);
	}
	s_Target = std::clamp(s_Target, 0.0f, MaxScroll);
	s_Scroll += (s_Target - s_Scroll) * std::clamp(Client()->RenderFrameTime() * 12.0f, 0.0f, 1.0f);

	static CButtonContainer s_aTileButtons[CCSeason::NUM_TIERS];
	Ui()->ClipEnable(&Grid);
	for(int T = 1; T <= CCSeason::NUM_TIERS; T++)
	{
		const int Col = (T - 1) / Rows, Row = (T - 1) % Rows;
		CUIRect Tile;
		Tile.x = Grid.x + Col * (TileS + Gap) - s_Scroll;
		Tile.y = Grid.y + 4.0f + Row * (TileS + Gap);
		Tile.w = TileS;
		Tile.h = TileS;
		if(Tile.x + Tile.w < Grid.x - 12.0f || Tile.x > Grid.x + Grid.w + 12.0f)
			continue;

		const bool Reached = T <= Tier;
		const bool Next = T == Tier + 1;
		const bool Chosen = T == s_Selected;
		const bool Milestone = T % 5 == 0 || T == CCSeason::NUM_TIERS;
		const CCSeason::SItem *apItems[2];
		const int NumItems = CCSeason::ItemsOfTier(T, apItems, 2);
		int BestRarity = 0;
		for(int i = 0; i < NumItems; i++)
			BestRarity = std::max(BestRarity, apItems[i]->m_Rarity);
		const ColorRGBA Rare = CCSeason::RarityColor(BestRarity);
		const float R = CCNeon::Scaled(7.0f, Tile);
		const float Pulse = 0.5f + 0.5f * std::sin(Time * 3.0f);
		const float Hover = Ui()->HoverAnim(&s_aTileButtons[T - 1]);

		// the tile: the colour of its rarity, bright when it is yours, quiet while it is locked
		if(Reached)
			CCNeon::SoftGlow(Tile, Milestone ? 10.0f : 7.0f, Rare.WithAlpha((Milestone ? 0.5f : 0.34f) + 0.2f * Hover));
		else if(Next)
			CCNeon::SoftGlow(Tile, 9.0f, CCNeon::NEON.WithAlpha(0.35f + 0.3f * Pulse));
		else if(Hover > 0.0f)
			CCNeon::SoftGlow(Tile, 6.0f, Rare.WithAlpha(0.3f * Hover));
		{
			const CCNeon::CExactRounding Exact;
			CUIRect Outer = Tile;
			Outer.x -= 0.7f;
			Outer.y -= 0.7f;
			Outer.w += 1.4f;
			Outer.h += 1.4f;
			ColorRGBA EdgeHi = Chosen ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f) : (Reached ? Rare : (Next ? CCNeon::Rgb(0xFFC2D2) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.16f + 0.2f * Hover)));
			ColorRGBA EdgeLo = Chosen ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f) : (Reached ? Rare.WithAlpha(0.45f) : (Next ? CCNeon::Rgb(0xFF5A8A, 0.7f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f)));
			Outer.Draw4(EdgeHi, EdgeHi, EdgeLo, EdgeLo, IGraphics::CORNER_ALL, R + 0.7f);
			const ColorRGBA Dark(0.045f, 0.027f, 0.075f, 0.94f);
			ColorRGBA Top = Reached ? CCNeon::Lerp(Dark, Rare.WithAlpha(0.94f), 0.34f) : (Next ? CCNeon::Lerp(Dark, CCNeon::NEON.WithAlpha(0.94f), 0.2f + 0.06f * Pulse) : CCNeon::Lerp(Dark, ColorRGBA(0.6f, 0.55f, 0.7f, 0.94f), 0.08f + 0.05f * Hover));
			Tile.Draw4(Top, Top, Dark, Dark, IGraphics::CORNER_ALL, R);
		}
		Ui()->ClipEnable(&Tile);
		// a light behind the picture
		if(Reached || Next)
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Tile.x + Tile.w / 2.0f, Tile.y + Tile.h * 0.44f), TileS * 1.25f, (Reached ? Rare : CCNeon::NEON).WithAlpha(Reached ? 0.38f : 0.2f + 0.1f * Pulse));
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
		Icons.y += TileS * 0.16f;
		Icons.h = TileS * 0.52f;
		Icons.VMargin(TileS * 0.06f, &Icons);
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
			Badge.x += 3.5f;
			Badge.y += 3.5f;
			Badge.h = 9.0f;
			char aTier[16];
			str_format(aTier, sizeof(aTier), "%d", T);
			Badge.w = std::max(10.0f, TextRender()->TextWidth(7.0f, aTier) + 6.0f);
			{
				const CCNeon::CExactRounding Exact;
				Badge.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.5f), IGraphics::CORNER_ALL, Badge.h / 2.0f);
			}
			H.Label(Badge, aTier, 7.0f, TEXTALIGN_MC, Reached ? Rare : (Next ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB));

			const vec2 StateC(Tile.x + Tile.w - 8.0f, Tile.y + 8.0f);
			if(Reached)
			{
				CCCosmetics::DrawEllipse(Graphics(), StateC, vec2(4.5f, 4.5f), 0.0f, Rare);
				CCCosmetics::DrawCheck(Graphics(), StateC, 5.5f, CCNeon::Rgb(0x0C0911));
			}
			else
			{
				CUIRect StateRect;
				StateRect.x = StateC.x - 5.0f;
				StateRect.y = StateC.y - 5.0f;
				StateRect.w = 10.0f;
				StateRect.h = 10.0f;
				H.Icon(StateRect, FontIcon::LOCK, 6.5f, CCNeon::TEXT_DIM);
			}
			if(Milestone)
			{
				CUIRect StarRect;
				StarRect.w = 9.0f;
				StarRect.h = 9.0f;
				StarRect.x = Tile.x + Tile.w / 2.0f - 4.5f;
				StarRect.y = Tile.y + 3.0f;
				CCCosmetics::DrawGlowDot(Graphics(), vec2(StarRect.x + 4.5f, StarRect.y + 4.5f), 15.0f, CCNeon::Rgb(0xFFC266, Reached ? 0.5f : 0.22f));
				H.Icon(StarRect, FontIcon::STAR, 7.0f, Reached ? CCNeon::Rgb(0xFFD27A) : CCNeon::Rgb(0xFFC266, 0.55f));
			}
		}
		if(NumItems > 0)
		{
			CUIRect Names = Tile;
			Names.HSplitBottom(TileS * 0.28f, nullptr, &Names);
			Names.Margin(3.0f, &Names);
			CUIRect Line;
			Names.HSplitTop(Names.h * 0.54f, &Line, &Names);
			H.Label(Line, Localize(apItems[0]->m_pName), 7.0f, TEXTALIGN_MC, Reached ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			H.Label(Names, NumItems == 2 ? Localize("and one more") : Localize(CCSeason::RarityName(BestRarity)), 6.0f, TEXTALIGN_MC, Reached ? Rare : CCNeon::TEXT_DIM);
		}
		Ui()->ClipDisable();

		if(Ui()->DoButtonLogic(&s_aTileButtons[T - 1], 0, &Tile, BUTTONFLAG_LEFT))
			s_Selected = Chosen ? 0 : T;
	}
	Ui()->ClipDisable();

	// the arrows at the edges of the grid
	{
		const float D = 18.0f;
		static CButtonContainer s_LeftButton, s_RightButton;
		CUIRect LeftArrow, RightArrow;
		LeftArrow.w = D;
		LeftArrow.h = D;
		LeftArrow.x = Grid.x - 5.0f;
		LeftArrow.y = Grid.y + Grid.h / 2.0f - D / 2.0f;
		RightArrow = LeftArrow;
		RightArrow.x = Grid.x + Grid.w - D + 5.0f;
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

	// the rail under the grid shows the whole season: how far you are, the milestones, and what you see now
	{
		CUIRect RailLine = Rail;
		RailLine.HSplitTop(5.0f, nullptr, &RailLine);
		RailLine.h = 3.0f;
		RailLine.Draw(CCNeon::TRACK, IGraphics::CORNER_ALL, 1.5f);
		const float Done = std::clamp((Tier + (Tier < CCSeason::NUM_TIERS ? Season.TierProgress() : 0.0f)) / CCSeason::NUM_TIERS, 0.0f, 1.0f);
		CUIRect Lit = RailLine;
		Lit.w = RailLine.w * Done;
		if(Lit.w > 1.0f)
		{
			CCNeon::SoftGlow(Lit, 4.0f, CCNeon::NEON.WithAlpha(0.55f));
			const CCNeon::CExactRounding Exact;
			Lit.Draw4(CCNeon::ACCENT, CCNeon::ACCENT_HI, CCNeon::ACCENT, CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, 1.5f);
		}
		for(int M = 5; M <= CCSeason::NUM_TIERS; M += 5)
		{
			const float X = RailLine.x + RailLine.w * M / CCSeason::NUM_TIERS;
			const bool Reached = M <= Tier;
			const vec2 Dot(X - 1.0f, RailLine.y + RailLine.h / 2.0f);
			if(Reached)
			{
				CCCosmetics::DrawGlowDot(Graphics(), Dot, 10.0f, CCNeon::Rgb(0xFFC266, 0.5f));
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(2.4f, 2.4f), 0.0f, CCNeon::Rgb(0xFFD27A));
			}
			else
			{
				CCCosmetics::DrawEllipse(Graphics(), Dot, vec2(2.4f, 2.4f), 0.0f, CCNeon::Rgb(0x120C1A));
				CCCosmetics::DrawEllipseRing(Graphics(), Dot, vec2(2.4f, 2.4f), 0.7f, CCNeon::TEXT_DIM);
			}
			char aNumber[8];
			str_format(aNumber, sizeof(aNumber), "%d", M);
			CUIRect NumberRect;
			NumberRect.w = 16.0f;
			NumberRect.h = 7.0f;
			NumberRect.x = X - 1.0f - NumberRect.w / 2.0f;
			NumberRect.y = RailLine.y + RailLine.h + 1.0f;
			H.Label(NumberRect, aNumber, 5.5f, TEXTALIGN_MC, Reached ? CCNeon::Rgb(0xFFD27A) : CCNeon::TEXT_DIM);
		}
		// what is on the screen now
		if(Total > Grid.w)
		{
			CUIRect View = RailLine;
			View.x = RailLine.x + RailLine.w * (s_Scroll / Total);
			View.w = RailLine.w * (Grid.w / Total);
			View.y -= 2.0f;
			View.h += 4.0f;
			const CCNeon::CExactRounding Exact;
			View.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.12f), IGraphics::CORNER_ALL, 2.5f);
		}
		// a tap on the rail goes there
		static CButtonContainer s_RailButton;
		CUIRect Hit = Rail;
		Hit.h = 11.0f;
		if(Ui()->DoButtonLogic(&s_RailButton, 0, &Hit, BUTTONFLAG_LEFT))
			s_Target = std::clamp((Ui()->MouseX() - RailLine.x) / RailLine.w * Total - Grid.w / 2.0f, 0.0f, MaxScroll);
	}
}

// ---------------------------------------------------------------------------
// quests: five new ones every day, three new ones every week
// ---------------------------------------------------------------------------

// one quest: a ring with the progress, what to do, a bar, the reward
static void CcDrawQuestRow(CMenus *pMenus, const CCHubUi &H, CUi *pUi, IGraphics *pGraphics, const CUIRect &Row, const CCSeason::SQuest &Quest, int ProgressNow, bool Done, float Time)
{
	const int Progress = std::min(ProgressNow, Quest.m_Goal);
	const float Fraction = Quest.m_Goal > 0 ? (float)Progress / Quest.m_Goal : 1.0f;
	const float R = CCNeon::Scaled(7.0f, Row);
	if(Done)
		CCNeon::Glow(Row, R, CCNeon::NEON, 0.5f + 0.2f * std::sin(Time * 2.5f), IGraphics::CORNER_ALL, 1.0f, 3);
	CCNeon::DrawFramed(Row, Done ? CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::ACCENT_LO, 0.28f) : CCNeon::ELEVATED, Done ? CCNeon::PRIMARY_EDGE.WithAlpha(0.6f) : CCNeon::LINE, R);

	char aBuf[128];
	CUIRect Inner, RingRect, RewardRect, TextRect;
	Row.Margin(6.0f, &Inner);
	const float RingD = std::min(Inner.h, 30.0f);
	Inner.VSplitLeft(RingD, &RingRect, &Inner);
	RingRect.y += (RingRect.h - RingD) / 2.0f;
	RingRect.h = RingD;
	Inner.VSplitLeft(6.0f, nullptr, &Inner);
	Inner.VSplitRight(42.0f, &TextRect, &RewardRect);
	TextRect.VSplitRight(4.0f, &TextRect, nullptr);

	// the ring with the progress inside
	{
		const vec2 Center(RingRect.x + RingRect.w / 2.0f, RingRect.y + RingRect.h / 2.0f);
		const vec2 Radius(RingRect.w / 2.0f, RingRect.w / 2.0f);
		CCCosmetics::DrawEllipse(pGraphics, Center, Radius, 0.0f, CCNeon::Rgb(0x120E18));
		CCCosmetics::DrawEllipseRing(pGraphics, Center, Radius, 1.8f, CCNeon::TRACK);
		if(Fraction > 0.0f)
			CCCosmetics::DrawEllipseArc(pGraphics, Center, Radius, 1.8f, -pi / 2.0f, -pi / 2.0f + 2.0f * pi * std::max(Fraction, 0.02f), Done ? CCNeon::ACCENT_HI : CCNeon::NEON);
		if(Done)
			CCCosmetics::DrawCheck(pGraphics, Center, Radius.x * 0.9f, CCNeon::ACCENT_TEXT);
		else
		{
			str_format(aBuf, sizeof(aBuf), "%d%%", (int)(Fraction * 100.0f));
			H.Label(RingRect, aBuf, 6.5f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
		}
	}

	// what to do, and a bar
	{
		CUIRect BarRect, Line;
		CCSeason::QuestText(Quest, aBuf, sizeof(aBuf));
		TextRect.HSplitBottom(8.0f, &TextRect, &Line);
		TextRect.HSplitBottom(4.0f, &TextRect, &BarRect);
		H.Wrapped(TextRect, aBuf, 8.0f, TEXTALIGN_ML, Done ? CCNeon::TEXT_SUB : CCNeon::TEXT);
		CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
		CUIRect Fill = BarRect;
		Fill.w = std::max(BarRect.h, BarRect.w * Fraction);
		CCNeon::DrawFramed(Fill, Done ? CCNeon::ACCENT_HI : CCNeon::ACCENT, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
		str_format(aBuf, sizeof(aBuf), "%d / %d", Progress, Quest.m_Goal);
		H.Label(Line, aBuf, 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
	}

	// the reward
	{
		CUIRect Pill = RewardRect;
		Pill.h = std::min(Pill.h, 14.0f);
		Pill.y = RewardRect.y + (RewardRect.h - Pill.h) / 2.0f;
		str_format(aBuf, sizeof(aBuf), "+%d SP", Quest.m_Reward);
		H.Pill(Pill, aBuf, 7.5f, Done ? CCNeon::TEXT_DIM : CCNeon::ACCENT_TEXT);
	}
	(void)pMenus;
	(void)pUi;
}

void CMenus::RenderCcQuests(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	CUIRect Daily, Weekly, Right;
	View.VSplitRight(std::clamp(View.w * 0.28f, 132.0f, 190.0f), &Daily, &Right);
	Daily.VSplitRight(10.0f, &Daily, nullptr);
	Daily.VSplitRight(std::clamp(View.w * 0.30f, 140.0f, 200.0f), &Daily, &Weekly);
	Daily.VSplitRight(10.0f, &Daily, nullptr);

	const auto Section = [&](const CUIRect &Card, const char *pTitle, int64_t SecondsLeft, const char *pTimerText, int Count, int Done, int Total) {
		CCNeon::DrawGlass(Card, CCNeon::Scaled(8.0f, Card), CCNeon::NEON, 0.5f, 0.74f);
		CUIRect Body, Head;
		Card.Margin(8.0f, &Body);
		Body.HSplitTop(11.0f, &Head, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		CUIRect Title, Timer;
		Head.VSplitMid(&Title, &Timer);
		H.Label(Title, CCStyle::Upper(pTitle).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		char aSpan[64], aBuf[128];
		FormatSpan(SecondsLeft, aSpan, sizeof(aSpan));
		str_format(aBuf, sizeof(aBuf), pTimerText, aSpan);
		H.Label(Timer, aBuf, 7.5f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		// how many are done today
		CUIRect Count_;
		Body.HSplitTop(8.0f, &Count_, &Body);
		str_format(aBuf, sizeof(aBuf), Localize("%d of %d done"), Done, Total);
		H.Label(Count_, aBuf, 7.0f, TEXTALIGN_ML, Done >= Total ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_DIM);
		Body.HSplitTop(3.0f, nullptr, &Body);
		(void)Count;
		return Body;
	};

	// ---- the quests of the day ----
	{
		int Done = 0;
		for(int i = 0; i < CCSeason::NUM_QUESTS; i++)
			Done += Season.QuestDone(i) ? 1 : 0;
		CUIRect Body = Section(Daily, Localize("Daily quests"), Season.SecondsToNewQuests(), Localize("New quests in %s"), CCSeason::NUM_QUESTS, Done, CCSeason::NUM_QUESTS);
		const float Gap = 4.0f;
		const float RowH = (Body.h - Gap * (CCSeason::NUM_QUESTS - 1)) / CCSeason::NUM_QUESTS;
		for(int i = 0; i < CCSeason::NUM_QUESTS; i++)
		{
			CUIRect Row;
			Body.HSplitTop(RowH, &Row, &Body);
			Body.HSplitTop(Gap, nullptr, &Body);
			CcDrawQuestRow(this, H, Ui(), Graphics(), Row, Season.Quest(i), Season.QuestProgress(i), Season.QuestDone(i), Time);
		}
	}

	// ---- the quests of the week ----
	{
		int Done = 0;
		for(int i = 0; i < CCSeason::NUM_WEEKLY; i++)
			Done += Season.WeeklyDone(i) ? 1 : 0;
		CUIRect Body = Section(Weekly, Localize("Weekly quests"), Season.SecondsToNewWeek(), Localize("New in %s"), CCSeason::NUM_WEEKLY, Done, CCSeason::NUM_WEEKLY);
		const float Gap = 5.0f;
		const float RowH = (Body.h - Gap * (CCSeason::NUM_WEEKLY - 1)) / CCSeason::NUM_WEEKLY;
		for(int i = 0; i < CCSeason::NUM_WEEKLY; i++)
		{
			CUIRect Row;
			Body.HSplitTop(RowH, &Row, &Body);
			Body.HSplitTop(Gap, nullptr, &Body);
			CcDrawQuestRow(this, H, Ui(), Graphics(), Row, Season.Weekly(i), Season.WeeklyProgress(i), Season.WeeklyDone(i), Time);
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
