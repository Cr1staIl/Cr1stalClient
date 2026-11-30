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
// the battle pass: 40 levels, each one gives a cosmetic
// ---------------------------------------------------------------------------

// text with a soft neon glow around it
static void CcNeonText(const CCHubUi &H, const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color)
{
	for(int i = 0; i < 8; i++)
	{
		const float Angle = i * pi / 4.0f;
		const float Dist = i % 2 == 0 ? 0.9f : 0.6f;
		CUIRect Shadow = Rect;
		Shadow.x += std::cos(Angle) * Dist;
		Shadow.y += std::sin(Angle) * Dist;
		H.Label(Shadow, pText, Size, Align, Color.WithAlpha(0.15f));
	}
	H.Label(Rect, pText, Size, Align, Color);
}

// a quest of the day in the compact style of the battle pass page: what to do, the progress or the reward, a thin bar
static void CcDrawPassQuest(const CCHubUi &H, const CUIRect &Row, const CCSeason::SQuest &Quest, int ProgressNow, bool Done)
{
	const int Progress = std::min(ProgressNow, Quest.m_Goal);
	const float Fraction = Quest.m_Goal > 0 ? (float)Progress / Quest.m_Goal : 1.0f;
	const float R = CCNeon::Scaled(5.0f, Row);
	CCNeon::DrawFramed(Row, CCNeon::Lerp(CCNeon::INPUT, CCNeon::ACCENT_LO, Done ? 0.5f : 0.2f), Done ? CCNeon::PRIMARY_EDGE.WithAlpha(0.5f) : CCNeon::LINE, R);

	CUIRect Inner, Top, BarRect, Text, Value;
	Row.VMargin(6.0f, &Inner);
	Inner.HMargin(2.5f, &Inner);
	Inner.HSplitBottom(2.5f, &Top, &BarRect);
	Top.HSplitBottom(1.0f, &Top, nullptr);
	Top.VSplitRight(38.0f, &Text, &Value);
	Text.VSplitRight(3.0f, &Text, nullptr);

	char aBuf[128];
	CCSeason::QuestText(Quest, aBuf, sizeof(aBuf));
	H.Label(Text, aBuf, 7.5f, TEXTALIGN_ML, Done ? CCNeon::TEXT_SUB : CCNeon::TEXT);
	if(Done)
		str_format(aBuf, sizeof(aBuf), "+%d XP", Quest.m_Reward);
	else if(Progress > 0)
		str_format(aBuf, sizeof(aBuf), "%d / %d", Progress, Quest.m_Goal);
	else
		str_format(aBuf, sizeof(aBuf), "+%d XP", Quest.m_Reward);
	H.Label(Value, aBuf, 7.5f, TEXTALIGN_MR, Done ? CCNeon::TEXT_DIM : CCNeon::ACCENT_TEXT);

	CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
	CUIRect Fill = BarRect;
	Fill.w = std::max(BarRect.h, BarRect.w * Fraction);
	CCNeon::DrawFramed(Fill, Done ? CCNeon::ACCENT_HI : CCNeon::ACCENT, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
}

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

	// ---- the sizes: the page is a little taller than the window, the quests below the rewards slide into view ----
	constexpr float HeadH = 40.0f;
	constexpr float Gap = 6.0f;
	constexpr float RailH = 8.0f;
	constexpr float QuestRowH = 17.0f;
	constexpr float QuestGap = 3.0f;
	constexpr int QuestRows = (CCSeason::NUM_QUESTS + 1) / 2;
	constexpr float QuestH = 6.0f + 11.0f + 3.0f + QuestRows * QuestRowH + (QuestRows - 1) * QuestGap + 6.0f;
	const float StripH = std::clamp(View.h * 0.46f, 84.0f, 130.0f);
	const float TotalH = HeadH + Gap + StripH + 2.0f + RailH + Gap + QuestH;
	const float MaxPage = std::max(0.0f, TotalH - View.h);
	static float s_Page = 0.0f, s_PageTarget = 0.0f;
	s_PageTarget = std::clamp(s_PageTarget, 0.0f, MaxPage);
	s_Page += (s_PageTarget - s_Page) * std::clamp(Client()->RenderFrameTime() * 12.0f, 0.0f, 1.0f);
	s_Page = std::clamp(s_Page, 0.0f, MaxPage);

	CUIRect Page = View, Head, Rest, Strip, Rail, Quests;
	Page.y -= s_Page;
	Page.h = TotalH;
	Page.HSplitTop(HeadH, &Head, &Rest);
	Rest.HSplitTop(Gap, nullptr, &Rest);
	Rest.HSplitTop(StripH, &Strip, &Rest);
	Rest.HSplitTop(2.0f, nullptr, &Rest);
	Rest.HSplitTop(RailH, &Rail, &Rest);
	Rest.HSplitTop(Gap, nullptr, &Rest);
	Quests = Rest;

	Ui()->ClipEnable(&View);

	// ---- the head: the neon name of the pass, your level, the way to the next one ----
	{
		const float R = CCNeon::Scaled(8.0f, Head);
		CCNeon::DrawGlass(Head, R, CCNeon::NEON, 0.8f, 0.74f);
		CUIRect Body, LeftPart, RightPart;
		Head.Margin(7.0f, &Body);
		Body.VSplitRight(std::clamp(Body.w * 0.36f, 130.0f, 200.0f), &LeftPart, &RightPart);
		LeftPart.VSplitLeft(10.0f, nullptr, &LeftPart);

		// two thin neon lines frame the name
		{
			const CCNeon::CExactRounding Exact;
			CUIRect Line = Head;
			Line.x += 9.0f;
			Line.w = std::min(LeftPart.w * 0.78f, 230.0f);
			Line.y = Head.y + 4.0f;
			Line.h = 0.9f;
			CCNeon::SoftGlow(Line, 3.0f, CCNeon::NEON.WithAlpha(0.45f));
			Line.Draw(CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, 0.45f);
			Line.x += 22.0f;
			Line.y = Head.y + Head.h - 5.0f;
			const ColorRGBA Blue = CCNeon::Rgb(0x4DA3FF);
			CCNeon::SoftGlow(Line, 3.0f, Blue.WithAlpha(0.45f));
			Line.Draw(Blue, IGraphics::CORNER_ALL, 0.45f);
		}
		CUIRect TitleRect, SubRect;
		LeftPart.HSplitTop(LeftPart.h - 8.0f, &TitleRect, &SubRect);
		const float TitleSize = 16.0f;
		const char *pBrand = "KOG BATTLE PASS";
		CcNeonText(H, TitleRect, pBrand, TitleSize, TEXTALIGN_ML, CCNeon::ACCENT_HI);
		char aBuf[160];
		str_format(aBuf, sizeof(aBuf), "\xc2\xb7 %s", CCStyle::Upper(Season.SeasonName()).c_str());
		CUIRect SeasonRect = TitleRect;
		const float BrandW = TextRender()->TextWidth(TitleSize, pBrand);
		SeasonRect.x += BrandW + 7.0f;
		SeasonRect.w = std::max(0.0f, TitleRect.w - BrandW - 7.0f);
		CcNeonText(H, SeasonRect, aBuf, TitleSize, TEXTALIGN_ML, CCNeon::Rgb(0x4DA3FF));

		char aSpan[64];
		FormatSpan(Season.SecondsLeft(), aSpan, sizeof(aSpan));
		if(Season.Phase() == CCSeason::PHASE_ACTIVE)
			str_format(aBuf, sizeof(aBuf), Localize("Ends in %s"), aSpan);
		else if(Season.Phase() == CCSeason::PHASE_BEFORE)
			str_format(aBuf, sizeof(aBuf), Localize("Starts in %s"), aSpan);
		else
			str_copy(aBuf, Localize("The season has ended"));
		char aRewards[48];
		str_format(aRewards, sizeof(aRewards), Localize("%d / %d rewards"), RewardsOwned, RewardsTotal);
		str_append(aBuf, "  \xc2\xb7  ");
		str_append(aBuf, aRewards);
		H.Label(SubRect, aBuf, 6.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);

		// the level, the experience and the bar to the next level
		CUIRect Line, LevelRect, XpRect, BarRect;
		RightPart.HSplitTop(2.0f, nullptr, &RightPart);
		RightPart.HSplitTop(11.0f, &Line, &RightPart);
		Line.VSplitMid(&LevelRect, &XpRect);
		str_format(aBuf, sizeof(aBuf), Localize("Level %d"), Tier);
		H.Label(LevelRect, CCStyle::Upper(aBuf).c_str(), 10.0f, TEXTALIGN_ML, CCNeon::TEXT);
		const int InTier = Tier >= CCSeason::NUM_TIERS ? CCSeason::SP_PER_TIER : (int)(Sp - (int64_t)Tier * CCSeason::SP_PER_TIER);
		str_format(aBuf, sizeof(aBuf), "%d / %d XP", InTier, CCSeason::SP_PER_TIER);
		H.Label(XpRect, CCStyle::Upper(aBuf).c_str(), 7.5f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		RightPart.HSplitTop(4.0f, nullptr, &RightPart);
		RightPart.HSplitTop(6.0f, &BarRect, &RightPart);
		CCNeon::DrawFramed(BarRect, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), BarRect.h / 2.0f);
		CUIRect Fill = BarRect;
		Fill.w = std::max(BarRect.h, BarRect.w * (Tier >= CCSeason::NUM_TIERS ? 1.0f : Season.TierProgress()));
		CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 1.4f, IGraphics::CORNER_ALL, 1.0f, 3);
		{
			const CCNeon::CExactRounding Exact;
			Fill.Draw4(CCNeon::ACCENT, CCNeon::ACCENT_HI, CCNeon::ACCENT, CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, Fill.h / 2.0f);
		}
	}

	// the level that is shown on the left: the next one, or the one you tapped
	static int s_Selected = 0;
	const int NextTier = std::min(Tier + 1, CCSeason::NUM_TIERS);
	const int ShownTier = s_Selected > 0 ? s_Selected : NextTier;

	// ---- the reward that is shown, on the left of the row ----
	CUIRect Info, Grid;
	Strip.VSplitLeft(std::clamp(Strip.w * 0.19f, 86.0f, 124.0f), &Info, &Grid);
	Grid.VSplitLeft(8.0f, nullptr, &Grid);
	{
		const CCSeason::SItem *apShown[2];
		const int NumShown = CCSeason::ItemsOfTier(ShownTier, apShown, 2);
		int Best = 0;
		bool AllOwned = NumShown > 0, AllWorn = NumShown > 0, AnyWearable = false;
		for(int i = 0; i < NumShown; i++)
		{
			Best = std::max(Best, apShown[i]->m_Rarity);
			AllOwned = AllOwned && Season.Owned(*apShown[i]);
			// the pictures of a clan are chosen in the clan, they are not worn
			if(apShown[i]->m_Cat < CCSeason::NUM_CATS)
			{
				AnyWearable = true;
				AllWorn = AllWorn && str_comp(Season.Equipped(apShown[i]->m_Cat), apShown[i]->m_pId) == 0;
			}
		}
		const ColorRGBA Rare = CCSeason::RarityColor(Best);
		CCNeon::DrawGlass(Info, CCNeon::Scaled(8.0f, Info), Rare, 0.8f + 0.25f * std::sin(Time * 2.0f), 0.76f);

		CUIRect Body, Line;
		Info.Margin(7.0f, &Body);
		Body.HSplitTop(9.0f, &Line, &Body);
		char aTitle[96];
		if(s_Selected > 0)
			str_format(aTitle, sizeof(aTitle), Localize("Reward of tier %d"), s_Selected);
		else
			str_copy(aTitle, Tier >= CCSeason::NUM_TIERS ? Localize("All rewards unlocked") : Localize("Next reward"));
		H.Label(Line, CCStyle::Upper(aTitle).c_str(), 6.5f, TEXTALIGN_ML, Rare);
		Body.HSplitTop(2.0f, nullptr, &Body);

		CUIRect Bottom, Stage;
		Body.HSplitBottom(NumShown > 0 ? 33.0f : 8.0f, &Stage, &Bottom);
		// the pictures of the reward, one or two
		for(int i = 0; i < NumShown; i++)
		{
			CUIRect Icon = Stage;
			const float Size = std::min(Stage.h, Stage.w / NumShown);
			Icon.w = Size;
			Icon.h = Size;
			Icon.y = Stage.y + (Stage.h - Size) / 2.0f;
			Icon.x = Stage.x + (Stage.w - Size * NumShown) / 2.0f + i * Size;
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Icon.x + Icon.w / 2.0f, Icon.y + Icon.h / 2.0f), Size * 1.5f, Rare.WithAlpha(0.3f));
			CcDrawItemIcon(Graphics(), GameClient(), H, *apShown[i], Icon, Time, !Season.Owned(*apShown[i]));
		}
		if(NumShown > 0)
		{
			Bottom.HSplitTop(10.0f, &Line, &Bottom);
			H.Label(Line, Localize(apShown[0]->m_pName), 8.0f, TEXTALIGN_MC, CCNeon::TEXT);
			Bottom.HSplitTop(8.0f, &Line, &Bottom);
			char aSub[96];
			if(NumShown == 2)
				str_format(aSub, sizeof(aSub), "%s + %s", Localize(CCSeason::RarityName(Best)), Localize("and one more"));
			else
				str_copy(aSub, Localize(CCSeason::RarityName(Best)));
			H.Label(Line, aSub, 6.5f, TEXTALIGN_MC, Rare);
			Bottom.HSplitTop(2.0f, nullptr, &Bottom);
			if(AllOwned && !AnyWearable)
				H.Label(Bottom, Localize("Choose it in your clan"), 7.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			else if(AllOwned)
			{
				// wear the reward right here
				CUIRect Button;
				Bottom.HSplitTop(12.0f, &Button, &Bottom);
				Button.VMargin(Button.w * 0.08f, &Button);
				static CButtonContainer s_WearButton;
				const bool Clicked = H.Button(&s_WearButton, Button, !AllWorn, !AllWorn);
				H.Label(Button, AllWorn ? Localize("Equipped") : Localize("Wear"), 7.5f, TEXTALIGN_MC, AllWorn ? CCNeon::TEXT_DIM : CCNeon::TEXT);
				if(Clicked)
				{
					for(int i = 0; i < NumShown; i++)
						Season.Equip(apShown[i]->m_Cat, apShown[i]->m_pId);
				}
			}
			else if(Tier < CCSeason::NUM_TIERS)
			{
				char aLeft[64];
				str_format(aLeft, sizeof(aLeft), Localize("%d XP to go"), std::max(0, (int)((int64_t)ShownTier * CCSeason::SP_PER_TIER - Sp)));
				H.Label(Bottom, aLeft, 7.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			}
		}
	}

	// ---- the levels: one row of tall cards with the number on top, it scrolls sideways ----
	constexpr float PlateH = 11.0f;
	constexpr float CardGap = 6.0f;
	const float CardY = Grid.y + 3.0f + PlateH + 3.0f;
	const float CardH = std::max(30.0f, Grid.y + Grid.h - 3.0f - CardY);
	const float CardW = std::clamp(CardH * 0.8f, 48.0f, 84.0f);
	const float Total = CCSeason::NUM_TIERS * (CardW + CardGap) - CardGap;
	const float MaxScroll = std::max(0.0f, Total - Grid.w);
	static float s_Scroll = -1.0f;
	static float s_Target = 0.0f;
	if(s_Scroll < 0.0f)
		s_Target = s_Scroll = std::clamp((std::max(Tier - 1, 0) - 0.6f) * (CardW + CardGap), 0.0f, MaxScroll);
	if(Ui()->MouseHovered(&View))
	{
		const bool OverRow = Ui()->MouseHovered(&Grid);
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_DOWN))
		{
			if(OverRow)
				s_Target += 2.0f * (CardW + CardGap);
			else
				s_PageTarget += 22.0f;
		}
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_SCROLL_UP))
		{
			if(OverRow)
				s_Target -= 2.0f * (CardW + CardGap);
			else
				s_PageTarget -= 22.0f;
		}
		s_PageTarget = std::clamp(s_PageTarget, 0.0f, MaxPage);
	}
	s_Target = std::clamp(s_Target, 0.0f, MaxScroll);
	s_Scroll += (s_Target - s_Scroll) * std::clamp(Client()->RenderFrameTime() * 12.0f, 0.0f, 1.0f);

	static CButtonContainer s_aTileButtons[CCSeason::NUM_TIERS];
	Ui()->ClipEnable(&Grid);
	for(int T = 1; T <= CCSeason::NUM_TIERS; T++)
	{
		CUIRect Tile;
		Tile.x = Grid.x + (T - 1) * (CardW + CardGap) - s_Scroll;
		Tile.y = CardY;
		Tile.w = CardW;
		Tile.h = CardH;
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
		const ColorRGBA Dark(0.045f, 0.027f, 0.075f, 0.94f);

		// the number plate above the card
		{
			CUIRect Plate = Tile;
			Plate.y = Tile.y - 3.0f - PlateH;
			Plate.h = PlateH;
			const ColorRGBA PlateFill = Reached ? CCNeon::Lerp(Dark, Rare.WithAlpha(0.94f), 0.5f) : (Next ? CCNeon::Lerp(Dark, CCNeon::NEON.WithAlpha(0.94f), 0.3f + 0.1f * Pulse) : CCNeon::Lerp(Dark, ColorRGBA(0.6f, 0.55f, 0.7f, 0.94f), 0.07f));
			CCNeon::DrawFramed(Plate, PlateFill, Reached ? Rare.WithAlpha(0.7f) : (Next ? CCNeon::PRIMARY_EDGE.WithAlpha(0.6f) : CCNeon::LINE), CCNeon::Scaled(4.0f, Plate));
			char aTier[16];
			str_format(aTier, sizeof(aTier), "%d", T);
			ColorRGBA NumberColor = Reached ? CCNeon::TEXT : (Next ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_DIM);
			if(Milestone)
				NumberColor = Reached ? CCNeon::Rgb(0xFFD27A) : CCNeon::Rgb(0xFFC266, 0.7f);
			H.Label(Plate, aTier, 7.5f, TEXTALIGN_MC, NumberColor);
		}

		// the card: the colour of its rarity, bright when it is yours, quiet while it is locked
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
			ColorRGBA Top = Reached ? CCNeon::Lerp(Dark, Rare.WithAlpha(0.94f), 0.34f) : (Next ? CCNeon::Lerp(Dark, CCNeon::NEON.WithAlpha(0.94f), 0.2f + 0.06f * Pulse) : CCNeon::Lerp(Dark, ColorRGBA(0.6f, 0.55f, 0.7f, 0.94f), 0.08f + 0.05f * Hover));
			Tile.Draw4(Top, Top, Dark, Dark, IGraphics::CORNER_ALL, R);
		}
		Ui()->ClipEnable(&Tile);
		// a light behind the picture
		if(Reached || Next)
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Tile.x + Tile.w / 2.0f, Tile.y + Tile.h * 0.42f), CardW * 1.25f, (Reached ? Rare : CCNeon::NEON).WithAlpha(Reached ? 0.38f : 0.2f + 0.1f * Pulse));
		// a light runs over the card that is next and over the milestones
		if(Next || (Reached && Milestone))
		{
			const float Phase = std::fmod(Time * 0.5f + T * 0.31f, 1.9f);
			const float X = Tile.x - CardW * 0.5f + Phase * CardW * 1.1f;
			const float Skew = CardH * 0.35f;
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

		// the cosmetics of the level, one or two
		CUIRect Icons = Tile;
		Icons.y += CardH * 0.12f;
		Icons.h = CardH * 0.52f;
		Icons.VMargin(CardW * 0.07f, &Icons);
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

		// the state in the corner and the name below
		{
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
		}
		if(NumItems > 0)
		{
			CUIRect Names = Tile;
			Names.HSplitBottom(CardH * 0.27f, nullptr, &Names);
			Names.Margin(3.0f, &Names);
			CUIRect Line;
			Names.HSplitTop(Names.h * 0.54f, &Line, &Names);
			H.Label(Line, Localize(apItems[0]->m_pName), 6.8f, TEXTALIGN_MC, Reached ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			H.Label(Names, NumItems == 2 ? Localize("and one more") : Localize(CCSeason::RarityName(BestRarity)), 5.8f, TEXTALIGN_MC, Reached ? Rare : CCNeon::TEXT_DIM);
		}
		Ui()->ClipDisable();

		if(Ui()->DoButtonLogic(&s_aTileButtons[T - 1], 0, &Tile, BUTTONFLAG_LEFT))
			s_Selected = Chosen ? 0 : T;
	}
	Ui()->ClipDisable();

	// the arrows at the edges of the row
	{
		const float D = 18.0f;
		static CButtonContainer s_LeftButton, s_RightButton;
		CUIRect LeftArrow, RightArrow;
		LeftArrow.w = D;
		LeftArrow.h = D;
		LeftArrow.x = Grid.x - 5.0f;
		LeftArrow.y = CardY + CardH / 2.0f - D / 2.0f;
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
			s_Target -= 3.0f * (CardW + CardGap);
		if(Arrow(&s_RightButton, RightArrow, FontIcon::CHEVRON_RIGHT, std::clamp((MaxScroll - s_Scroll) / 30.0f, 0.0f, 1.0f)))
			s_Target += 3.0f * (CardW + CardGap);
	}

	// ---- the bar under the row: the whole season, the pink part is what you see now, a tap or a drag goes there ----
	{
		CUIRect Bar = Rail;
		Bar.HMargin((Rail.h - 5.0f) / 2.0f, &Bar);
		CCNeon::DrawFramed(Bar, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), Bar.h / 2.0f);
		// how far you are in the season
		const float Done = std::clamp((Tier + (Tier < CCSeason::NUM_TIERS ? Season.TierProgress() : 0.0f)) / CCSeason::NUM_TIERS, 0.0f, 1.0f);
		CUIRect Reach = Bar;
		Reach.w = std::max(Bar.h, Bar.w * Done);
		Reach.Draw(CCNeon::ACCENT_LO.WithAlpha(0.55f), IGraphics::CORNER_ALL, Reach.h / 2.0f);
		// what is on the screen now
		CUIRect Thumb = Bar;
		if(Total > Grid.w)
		{
			Thumb.x = Bar.x + Bar.w * (s_Scroll / Total);
			Thumb.w = std::max(14.0f, Bar.w * (Grid.w / Total));
			Thumb.x = std::min(Thumb.x, Bar.x + Bar.w - Thumb.w);
		}
		CCNeon::SoftGlow(Thumb, 5.0f, CCNeon::NEON.WithAlpha(0.5f));
		{
			const CCNeon::CExactRounding Exact;
			Thumb.Draw4(CCNeon::ACCENT, CCNeon::ACCENT_HI, CCNeon::ACCENT, CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, Thumb.h / 2.0f);
		}
		static CButtonContainer s_RailButton;
		CUIRect Hit = Rail;
		Hit.y -= 3.0f;
		Hit.h += 6.0f;
		const bool Clicked = Ui()->DoButtonLogic(&s_RailButton, 0, &Hit, BUTTONFLAG_LEFT) != 0;
		if((Clicked || Ui()->CheckActiveItem(&s_RailButton)) && Bar.w > 0.0f)
			s_Target = std::clamp((Ui()->MouseX() - Bar.x) / Bar.w * Total - Grid.w / 2.0f, 0.0f, MaxScroll);
	}

	// ---- the quests of the day ----
	{
		CCNeon::DrawGlass(Quests, CCNeon::Scaled(8.0f, Quests), CCNeon::NEON, 0.5f, 0.74f);
		CUIRect Body, Head2, Title, Timer;
		Quests.Margin(6.0f, &Body);
		Body.VMargin(3.0f, &Body);
		Body.HSplitTop(11.0f, &Head2, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		Head2.VSplitMid(&Title, &Timer);
		int Done = 0;
		for(int i = 0; i < CCSeason::NUM_QUESTS; i++)
			Done += Season.QuestDone(i) ? 1 : 0;
		char aBuf[128], aSpan[64];
		str_format(aBuf, sizeof(aBuf), "%s  %d / %d", CCStyle::Upper(Localize("Daily quests")).c_str(), Done, CCSeason::NUM_QUESTS);
		H.Label(Title, aBuf, 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		FormatSpan(Season.SecondsToNewQuests(), aSpan, sizeof(aSpan));
		str_format(aBuf, sizeof(aBuf), Localize("New quests in %s"), aSpan);
		H.Label(Timer, aBuf, 7.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);

		const float ColW = (Body.w - 8.0f) / 2.0f;
		for(int i = 0; i < CCSeason::NUM_QUESTS; i++)
		{
			CUIRect Row;
			Row.x = Body.x + (i % 2) * (ColW + 8.0f);
			Row.y = Body.y + (i / 2) * (QuestRowH + QuestGap);
			Row.w = ColW;
			Row.h = QuestRowH;
			CcDrawPassQuest(H, Row, Season.Quest(i), Season.QuestProgress(i), Season.QuestDone(i));
		}
	}

	Ui()->ClipDisable();

	// the page is taller than the window: a thin mark on the right shows where you are
	if(MaxPage > 0.5f)
	{
		CUIRect Track = View;
		Track.x += Track.w - 2.5f;
		Track.w = 2.5f;
		Track.y += 3.0f;
		Track.h -= 6.0f;
		Track.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f), IGraphics::CORNER_ALL, 1.25f);
		CUIRect Mark = Track;
		Mark.h = std::max(10.0f, Track.h * View.h / TotalH);
		Mark.y = Track.y + (Track.h - Mark.h) * (s_Page / MaxPage);
		Mark.Draw(CCNeon::ACCENT.WithAlpha(0.7f), IGraphics::CORNER_ALL, 1.25f);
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
		str_format(aBuf, sizeof(aBuf), "+%d XP", Quest.m_Reward);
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
