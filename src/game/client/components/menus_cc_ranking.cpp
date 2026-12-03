/* Cr1stal Client: the leaderboard page (main menu and Escape menu): your points of every kind, the ladder of each kind and the way to places 100 and 200. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_kogstats.h"
#include "cclient_neon.h"
#include "cclient_ranking.h"
#include "cclient_style.h"
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
constexpr float ROW_H = 22.0f;

// 16797 -> "16,797"
void Num(long long Value, char *pBuf, int Size)
{
	if(Value < 0)
	{
		str_copy(pBuf, "-", Size);
		return;
	}
	if(Value < 1000)
	{
		str_format(pBuf, Size, "%lld", Value);
		return;
	}
	if(Value < 1000000)
		str_format(pBuf, Size, "%lld,%03lld", Value / 1000, Value % 1000);
	else
		str_format(pBuf, Size, "%lld,%03lld,%03lld", Value / 1000000, (Value / 1000) % 1000, Value % 1000);
}

const char *KindName(const CCRanking &Ranking, int Kind)
{
	switch(Kind)
	{
	case CCRankParse::KIND_FIXED:
		return Localize("Fixed points");
	case CCRankParse::KIND_SEASON:
		return Localize("Season points");
	case CCRankParse::KIND_PVP:
		return Localize("PvP points");
	case CCRankParse::KIND_TEAM:
		return Localize("Team points");
	case CCRankParse::KIND_EXTRA0:
	case CCRankParse::KIND_EXTRA1:
	case CCRankParse::KIND_EXTRA2:
		return Ranking.ExtraLabel(Kind)[0] ? Ranking.ExtraLabel(Kind) : Localize("Points");
	default:
		return Localize("Total points");
	}
}

ColorRGBA KindColor(int Kind)
{
	switch(Kind)
	{
	case CCRankParse::KIND_FIXED:
		return CCNeon::Rgb(0xFFD05A);
	case CCRankParse::KIND_SEASON:
		return CCNeon::Rgb(0x6EC6FF);
	case CCRankParse::KIND_PVP:
		return CCNeon::Rgb(0x52EB73);
	case CCRankParse::KIND_TEAM:
		return CCNeon::Rgb(0xB48CFF);
	case CCRankParse::KIND_EXTRA0:
		return CCNeon::Rgb(0xFF8A5C);
	case CCRankParse::KIND_EXTRA1:
		return CCNeon::Rgb(0xFF6EB4);
	case CCRankParse::KIND_EXTRA2:
		return CCNeon::Rgb(0x5CE0D0);
	default:
		return CCNeon::ACCENT_TEXT;
	}
}

void CardTitle(const CCHubUi &H, CUIRect &Body, const char *pTitle)
{
	CUIRect Head;
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(5.0f, nullptr, &Body);
	H.Label(Head, CCStyle::Upper(pTitle).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
}

// "3 min ago" and the like
void AgoText(int64_t UpdatedAt, char *pBuf, int Size)
{
	if(UpdatedAt <= 0)
	{
		str_copy(pBuf, Localize("Not updated yet"), Size);
		return;
	}
	const int64_t Seconds = std::max<int64_t>(0, time_timestamp() - UpdatedAt);
	if(Seconds < 60)
		str_copy(pBuf, Localize("Updated just now"), Size);
	else if(Seconds < 3600)
		str_format(pBuf, Size, Localize("Updated %d min ago"), (int)(Seconds / 60));
	else if(Seconds < 86400)
		str_format(pBuf, Size, Localize("Updated %d h ago"), (int)(Seconds / 3600));
	else
		str_format(pBuf, Size, Localize("Updated %d d ago"), (int)(Seconds / 86400));
}

struct SRow
{
	int m_Place = 0;
	std::string m_Name;
	long long m_Points = -1;
	bool m_Own = false;
	bool m_Gap = false; // the "..." between two parts of the ladder
};

// the way to one of the two places that count: the texts, the bar
struct SGoal
{
	int m_Place = 0;
	long long m_Limit = -1;
	long long m_Missing = -1;
	bool m_In = false;
};

const ColorRGBA GOOD_COLOR = ColorRGBA(0.45f, 0.95f, 0.55f, 1.0f);

void DrawGoal(const CCHubUi &H, CUIRect Area, const SGoal &Goal, long long Mine, int MyRank, ColorRGBA Color)
{
	CUIRect Top, Bar;
	Area.HSplitTop(13.0f, &Top, &Bar);
	Bar.HSplitTop(3.0f, nullptr, &Bar);
	Bar.HSplitTop(6.0f, &Bar, nullptr);
	char aLeft[112], aRight[64], aNum[32];
	const bool Mid = Goal.m_Place == CCRanking::PLACE_MID;
	if(Goal.m_In)
		str_format(aLeft, sizeof(aLeft), "%s %d", Mid ? Localize("You are in the top 100, place") : Localize("You are in the top 200, place"), MyRank);
	else if(Goal.m_Missing >= 0)
	{
		Num(Goal.m_Missing, aNum, sizeof(aNum));
		str_format(aLeft, sizeof(aLeft), "%s %s", aNum, Mid ? Localize("points to the top 100") : Localize("points to the top 200"));
	}
	else
		str_copy(aLeft, Mid ? Localize("Distance to the top 100 is not known yet") : Localize("Distance to the top 200 is not known yet"));
	if(Goal.m_Limit >= 0)
	{
		Num(Goal.m_Limit, aNum, sizeof(aNum));
		str_format(aRight, sizeof(aRight), "%s: %s", Mid ? Localize("Place 100") : Localize("Place 200"), aNum);
	}
	else
		aRight[0] = '\0';
	CUIRect LeftText, RightText;
	Top.VSplitRight(H.m_pText->TextWidth(7.0f, aRight) + 4.0f, &LeftText, &RightText);
	H.Label(LeftText, aLeft, 7.6f, TEXTALIGN_ML, Goal.m_In ? GOOD_COLOR : CCNeon::TEXT);
	H.Label(RightText, aRight, 7.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	Bar.Draw(CCNeon::TRACK, IGraphics::CORNER_ALL, Bar.h / 2.0f);
	float Progress = 0.0f;
	if(Goal.m_In)
		Progress = 1.0f;
	else if(Goal.m_Limit > 0 && Mine >= 0)
		Progress = std::clamp((float)((double)Mine / (double)Goal.m_Limit), 0.0f, 1.0f);
	if(Progress > 0.0f)
	{
		CUIRect Fill = Bar;
		Fill.w = std::max(Bar.h, Bar.w * Progress);
		const ColorRGBA Paint = Goal.m_In ? CCNeon::Rgb(0x52EB73) : Color;
		Fill.Draw(Paint, IGraphics::CORNER_ALL, Bar.h / 2.0f);
		CCNeon::DrawTube(Fill, Bar.h / 2.0f, Paint, 0.6f);
	}
}
} // namespace

// the Escape menu: the same page, on its own backdrop
void CMenus::RenderCcRankingPage(CUIRect MainView)
{
	MainView.Draw(ColorRGBA(0.03f, 0.015f, 0.06f, 0.82f), IGraphics::CORNER_B, 10.0f);
	CUIRect Area;
	MainView.Margin(10.0f, &Area);
	RenderCcRanking(Area);
}

void CMenus::RenderCcRanking(CUIRect View)
{
	CCRanking &Ranking = GameClient()->m_CRanking;
	CCKogStats &Kog = GameClient()->m_CKogStats;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	static int s_Selected = CCRankParse::KIND_TOTAL;
	static int s_Tab = 0;

	Ranking.PageIsOpen(s_Selected);
	Kog.Request(false);

	const char *pOwnName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
	const bool CanAsk = Ranking.CanAsk();

	// the kinds that are shown: the first three always, the others when they are known or the server has a ladder for them
	std::vector<int> vKinds;
	for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
		if(Kind <= CCRankParse::KIND_SEASON || Ranking.KnownKind(Kind) || Ranking.HasLadder(Kind))
			vKinds.push_back(Kind);
	if(std::find(vKinds.begin(), vKinds.end(), s_Selected) == vKinds.end())
		s_Selected = CCRankParse::KIND_TOTAL;
	const int Selected = s_Selected;
	const CCRanking::SKind &Mine = Ranking.Kind(Selected);
	const long long MyPoints = Ranking.KnownKind(Selected) ? Mine.m_Value : -1;
	const int MyRank = Mine.m_Rank;
	const ColorRGBA SelectedColor = KindColor(Selected);

	CUIRect Left, Middle, Right;
	View.VSplitLeft(std::clamp(View.w * 0.25f, 124.0f, 176.0f), &Left, &Middle);
	Middle.VSplitRight(std::clamp(View.w * 0.28f, 138.0f, 198.0f), &Middle, &Right);
	Middle.VSplitLeft(8.0f, nullptr, &Middle);
	Middle.VSplitRight(8.0f, &Middle, nullptr);

	// =====================================================================
	// left: the kinds of points
	// =====================================================================
	{
		CCNeon::DrawGlass(Left, CCNeon::Scaled(8.0f, Left), CCNeon::NEON, 0.6f + 0.08f * std::sin(Time * 1.6f), 0.76f);
		CUIRect Body;
		Left.Margin(9.0f, &Body);
		CardTitle(H, Body, Localize("My points"));

		// refresh and the state at the bottom
		CUIRect Footer;
		Body.HSplitBottom(42.0f, &Body, &Footer);
		{
			CUIRect State, Button;
			Footer.HSplitTop(14.0f, &State, &Footer);
			Footer.HSplitTop(4.0f, nullptr, &Footer);
			Footer.HSplitTop(20.0f, &Button, &Footer);
			char aAgo[64];
			if(Ranking.Busy())
				str_copy(aAgo, Localize("Asking the server..."));
			else
				AgoText(Ranking.UpdatedAt(), aAgo, sizeof(aAgo));
			H.Label(State, aAgo, 6.8f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			static CButtonContainer s_Refresh;
			// away from a server only the numbers of the site can be asked, the ladders are collected while you play
			const bool Can = !Ranking.Busy() && !Kog.Loading();
			if(H.Button(&s_Refresh, Button, true, Can))
			{
				Ranking.Refresh(true);
				Kog.Request(true);
			}
			H.Label(Button, Localize("Refresh"), 8.4f, TEXTALIGN_MC, Can ? CCNeon::TEXT : CCNeon::TEXT_DIM);
			if(!CanAsk)
				GameClient()->m_Tooltips.DoToolTip(&s_Refresh, &Button, Localize("Updates your points from the KoG site. The ladder is collected while you play on a KoG server."));
		}

		const float RowH = std::clamp((Body.h - 3.0f * (float)vKinds.size()) / std::max<size_t>(1, vKinds.size()), 20.0f, 27.0f);
		static CButtonContainer s_aKind[CCRankParse::NUM_KINDS];
		for(const int Kind : vKinds)
		{
			CUIRect Row;
			Body.HSplitTop(RowH, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			if(Row.h < RowH - 0.5f)
				break;
			const bool IsSelected = Selected == Kind;
			const float Hover = Ui()->HoverAnim(&s_aKind[Kind]);
			if(IsSelected)
			{
				CCNeon::DrawFramed(Row, KindColor(Kind).WithAlpha(0.16f), KindColor(Kind).WithAlpha(0.6f), 6.0f);
				CCNeon::DrawTube(Row, 6.0f, KindColor(Kind), 0.5f);
			}
			else
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f + 0.05f * Hover), IGraphics::CORNER_ALL, 6.0f);
			if(Ui()->DoButtonLogic(&s_aKind[Kind], 0, &Row, BUTTONFLAG_LEFT))
				s_Selected = Kind;

			CUIRect Inner, Dot, Name, Value;
			Row.Margin(4.0f, &Inner);
			Inner.VSplitLeft(8.0f, &Dot, &Inner);
			Inner.VSplitLeft(4.0f, nullptr, &Inner);
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Dot.x + Dot.w / 2.0f, Dot.y + Dot.h / 2.0f), 12.0f, KindColor(Kind).WithAlpha(IsSelected ? 0.7f : 0.3f));
			CCCosmetics::DrawEllipse(Graphics(), vec2(Dot.x + Dot.w / 2.0f, Dot.y + Dot.h / 2.0f), vec2(2.4f, 2.4f), 0.0f, KindColor(Kind));
			Inner.HSplitTop(Inner.h * 0.5f, &Name, &Value);
			H.Label(Name, KindName(Ranking, Kind), 6.8f, TEXTALIGN_ML, IsSelected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			char aValue[48], aNum[32];
			const CCRanking::SKind &Slot = Ranking.Kind(Kind);
			if(Ranking.KnownKind(Kind))
			{
				Num(Slot.m_Value, aNum, sizeof(aNum));
				if(Slot.m_Rank > 0)
					str_format(aValue, sizeof(aValue), "%s  #%d", aNum, Slot.m_Rank);
				else
					str_copy(aValue, aNum);
			}
			else
				str_copy(aValue, "-");
			H.Label(Value, aValue, 8.4f, TEXTALIGN_ML, Ranking.KnownKind(Kind) ? KindColor(Kind) : CCNeon::TEXT_DIM);
		}
	}

	// =====================================================================
	// middle: the ladder of the chosen kind
	// =====================================================================
	{
		CCNeon::DrawGlass(Middle, CCNeon::Scaled(8.0f, Middle), CCNeon::NEON, 0.5f, 0.76f);
		CUIRect Body;
		Middle.Margin(9.0f, &Body);

		// the name of the ladder and how old it is
		{
			CUIRect Title, Dot;
			Body.HSplitTop(11.0f, &Title, &Body);
			Body.HSplitTop(4.0f, nullptr, &Body);
			int64_t LadderAt = Ranking.LadderTime(Selected);
			if(LadderAt <= 0)
				LadderAt = 0;
			if(LadderAt > 0)
			{
				char aAgo[64];
				const int64_t Seconds = std::max<int64_t>(0, time_timestamp() - LadderAt);
				if(Seconds < 60)
					str_copy(aAgo, Localize("Ladder: just now"));
				else if(Seconds < 3600)
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d min ago"), (int)(Seconds / 60));
				else if(Seconds < 86400)
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d h ago"), (int)(Seconds / 3600));
				else
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d d ago"), (int)(Seconds / 86400));
				CUIRect AgoRect;
				Title.VSplitRight(TextRender()->TextWidth(6.8f, aAgo) + 4.0f, &Title, &AgoRect);
				H.Label(AgoRect, aAgo, 6.8f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
			}
			Title.VSplitLeft(10.0f, &Dot, &Title);
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Dot.x + 4.0f, Dot.y + Dot.h / 2.0f), 12.0f, SelectedColor.WithAlpha(0.6f));
			CCCosmetics::DrawEllipse(Graphics(), vec2(Dot.x + 4.0f, Dot.y + Dot.h / 2.0f), vec2(2.4f, 2.4f), 0.0f, SelectedColor);
			H.Label(Title, CCStyle::Upper(KindName(Ranking, Selected)).c_str(), 8.0f, TEXTALIGN_ML, CCNeon::TEXT);
		}

		// tabs
		{
			const char *apTabs[4] = {Localize("Top players"), Localize("Around me"), Localize("Place 100"), Localize("Place 200")};
			static CButtonContainer s_aTab[4];
			CUIRect Strip;
			Body.HSplitTop(17.0f, &Strip, &Body);
			Body.HSplitTop(6.0f, nullptr, &Body);
			float Pad = 18.0f;
			float Total = 0.0f;
			for(const char *pTab : apTabs)
				Total += TextRender()->TextWidth(7.6f, pTab) + Pad + 3.0f;
			if(Total > Strip.w)
				Pad = std::max(8.0f, Pad - (Total - Strip.w) / 4.0f);
			for(int i = 0; i < 4; i++)
			{
				const float W = TextRender()->TextWidth(7.6f, apTabs[i]) + Pad;
				CUIRect Tab;
				Strip.VSplitLeft(W, &Tab, &Strip);
				Strip.VSplitLeft(3.0f, nullptr, &Strip);
				const bool Clicked = H.Button(&s_aTab[i], Tab, s_Tab == i);
				H.Label(Tab, apTabs[i], 7.6f, TEXTALIGN_MC, s_Tab == i ? CCNeon::TEXT : CCNeon::TEXT_SUB);
				if(Clicked)
					s_Tab = i;
			}
		}

		// the rows of the tab
		std::vector<SRow> vRows;
		const auto AddEntry = [&](int Place) {
			const CCRankParse::SLadderEntry *pEntry = Ranking.LadderAt(Selected, Place);
			if(!pEntry)
				return;
			SRow Row;
			Row.m_Place = Place;
			Row.m_Name = pEntry->m_Name;
			Row.m_Points = pEntry->m_Points;
			Row.m_Own = str_comp(pEntry->m_Name.c_str(), pOwnName) == 0 || (MyRank > 0 && Place == MyRank);
			vRows.push_back(Row);
		};
		const auto OwnInRows = [&]() {
			for(const SRow &Row : vRows)
				if(Row.m_Own)
					return true;
			return false;
		};
		const auto AddOwn = [&]() {
			if(MyRank <= 0 && MyPoints < 0)
				return;
			SRow Row;
			Row.m_Place = MyRank;
			Row.m_Name = pOwnName;
			Row.m_Points = MyPoints;
			Row.m_Own = true;
			vRows.push_back(Row);
		};
		const auto AddGap = [&]() {
			if(vRows.empty())
				return;
			SRow Gap;
			Gap.m_Gap = true;
			vRows.push_back(Gap);
		};
		if(s_Tab == 0)
		{
			// the places that are known: the first ten at once, more after "Load top 100"
			int Last = 0;
			for(int Place = 1; Place <= CCRanking::PLACE_MID; Place++)
			{
				if(!Ranking.LadderAt(Selected, Place))
					continue;
				if(Last != 0 && Place != Last + 1)
					AddGap();
				AddEntry(Place);
				Last = Place;
			}
			if(!OwnInRows() && (MyRank > Last || (MyRank <= 0 && MyPoints >= 0)))
			{
				AddGap();
				AddOwn();
			}
		}
		else if(s_Tab == 1)
		{
			if(MyRank > 0)
				for(int Place = std::max(1, MyRank - 2); Place <= MyRank + 2; Place++)
					AddEntry(Place);
			if(!OwnInRows())
				AddOwn();
			std::sort(vRows.begin(), vRows.end(), [](const SRow &A, const SRow &B) { return A.m_Place < B.m_Place; });
		}
		else
		{
			const int First = s_Tab == 2 ? CCRanking::PLACE_MID : CCRanking::PLACE_TOP;
			for(int Place = First; Place < First + 5; Place++)
				AddEntry(Place);
		}

		// the way to places 100 and 200 at the bottom
		CUIRect Foot;
		Body.HSplitBottom(2.0f * 24.0f + 4.0f, &Body, &Foot);
		Body.HSplitBottom(6.0f, &Body, nullptr);
		{
			SGoal aGoals[2];
			for(int i = 0; i < 2; i++)
			{
				const int Place = i == 0 ? CCRanking::PLACE_MID : CCRanking::PLACE_TOP;
				aGoals[i].m_Place = Place;
				aGoals[i].m_Limit = Ranking.Threshold(Selected, Place);
				aGoals[i].m_Missing = Ranking.MissingTo(Selected, Place);
				aGoals[i].m_In = Ranking.InTop(Selected, Place);
			}
			CUIRect First, Second;
			Foot.HSplitTop(24.0f, &First, &Foot);
			Foot.HSplitTop(4.0f, nullptr, &Second);
			DrawGoal(H, First, aGoals[0], MyPoints, MyRank, SelectedColor);
			DrawGoal(H, Second, aGoals[1], MyPoints, MyRank, SelectedColor);
		}

		// loading of the places 11..100 (about a minute, five places per question)
		const bool CanLoad = Ranking.HasLadder(Selected) && CanAsk;
		if(s_Tab == 0 && Ranking.HasLadder(Selected))
		{
			CUIRect Bar, Button, Info;
			Body.HSplitBottom(18.0f, &Body, &Bar);
			Body.HSplitBottom(4.0f, &Body, nullptr);
			Bar.VSplitRight(std::clamp(Bar.w * 0.4f, 80.0f, 130.0f), &Info, &Button);
			Info.VSplitRight(6.0f, &Info, nullptr);
			char aInfo[96];
			const int Loaded = Ranking.LoadedTop(Selected);
			const bool Loading = Ranking.DeepLoading();
			if(Loading)
				str_format(aInfo, sizeof(aInfo), Localize("Loading the top 100: %d of 100"), Loaded);
			else
				str_format(aInfo, sizeof(aInfo), Localize("Top 100 loaded: %d of 100"), Loaded);
			H.Label(Info, aInfo, 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			static CButtonContainer s_Load;
			const bool Can = CanLoad && !Ranking.Busy() && Loaded < CCRanking::PLACE_MID;
			if(H.Button(&s_Load, Button, false, Can))
				Ranking.LoadTop100(Selected);
			H.Label(Button, Localize("Load top 100"), 7.6f, TEXTALIGN_MC, Can ? CCNeon::TEXT : CCNeon::TEXT_DIM);
			if(!CanAsk)
				GameClient()->m_Tooltips.DoToolTip(&s_Load, &Button, Localize("Join a KoG server to load the top 100"));
		}

		// the head of the table
		{
			CUIRect Head, Place, Name, Points, Diff;
			Body.HSplitTop(11.0f, &Head, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			Head.VSplitLeft(34.0f, &Place, &Head);
			Head.VSplitRight(64.0f, &Head, &Diff);
			Head.VSplitRight(74.0f, &Name, &Points);
			Name.VSplitLeft(22.0f, nullptr, &Name);
			H.Label(Place, "#", 6.8f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			H.Label(Name, CCStyle::Upper(Localize("Player")).c_str(), 6.8f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			H.Label(Points, CCStyle::Upper(Localize("Points")).c_str(), 6.8f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
			H.Label(Diff, CCStyle::Upper(Localize("From you")).c_str(), 6.8f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		}

		if(vRows.empty())
		{
			CUIRect Empty = Body;
			Empty.HSplitTop(Empty.h * 0.3f, nullptr, &Empty);
			const char *pText = Localize("The ladder is collected while you play on a KoG server. Play a minute and it shows up here.");
			if(Ranking.Busy())
				pText = Localize("Asking the server...");
			else if(CanAsk && !Ranking.HasLadder(Selected))
				pText = Localize("This server has no ladder for these points");
			else if(CanAsk && Ranking.NoAnswer())
				pText = Localize("The server did not answer");
			else if(CanAsk)
				pText = Localize("The ladder shows up in a few seconds");
			H.Wrapped(Empty, pText, 8.4f, TEXTALIGN_TC, CCNeon::TEXT_DIM);
		}
		else
		{
			static CScrollRegion s_Scroll;
			CScrollRegionParams ScrollParams;
			ScrollParams.m_ScrollUnit = ROW_H * 2.0f;
			s_Scroll.Begin(&Body, &ScrollParams);
			for(const SRow &Entry : vRows)
			{
				CUIRect Row;
				Body.HSplitTop(ROW_H, &Row, &Body);
				Body.HSplitTop(2.0f, nullptr, &Body);
				if(!s_Scroll.AddRect(Row))
					continue;
				if(Entry.m_Gap)
				{
					H.Label(Row, "...", 9.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
					continue;
				}
				if(Entry.m_Own)
				{
					CCNeon::DrawFramed(Row, SelectedColor.WithAlpha(0.15f), SelectedColor.WithAlpha(0.55f), 6.0f);
					CCNeon::DrawTube(Row, 6.0f, SelectedColor, 0.5f);
				}
				else
					Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, Entry.m_Place % 2 ? 0.03f : 0.015f), IGraphics::CORNER_ALL, 6.0f);

				CUIRect Inner, Place, Avatar, Name, Points, Diff;
				Row.Margin(4.0f, &Inner);
				Inner.VSplitLeft(32.0f, &Place, &Inner);
				Inner.VSplitRight(64.0f, &Inner, &Diff);
				Inner.VSplitRight(74.0f, &Inner, &Points);
				Inner.VSplitLeft(14.0f, &Avatar, &Name);
				Name.VSplitLeft(6.0f, nullptr, &Name);

				// the place, the first three with a star
				char aPlace[16] = "-";
				if(Entry.m_Place > 0)
					str_format(aPlace, sizeof(aPlace), "%d", Entry.m_Place);
				if(Entry.m_Place >= 1 && Entry.m_Place <= 3)
				{
					const ColorRGBA aMedal[3] = {CCNeon::Rgb(0xFFD05A), CCNeon::Rgb(0xD5DAE8), CCNeon::Rgb(0xE59A62)};
					CUIRect Number, Star;
					Place.VSplitLeft(12.0f, &Number, &Star);
					H.Label(Number, aPlace, 8.4f, TEXTALIGN_ML, aMedal[Entry.m_Place - 1]);
					H.Icon(Star, FontIcon::STAR, 6.6f, aMedal[Entry.m_Place - 1]);
				}
				else
					H.Label(Place, aPlace, 8.4f, TEXTALIGN_ML, Entry.m_Own ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);

				Avatar.HMargin(std::max(0.0f, (Avatar.h - 14.0f) / 2.0f), &Avatar);
				Avatar.w = Avatar.h;
				CcDrawAvatar(Graphics(), H, Avatar, Entry.m_Name.c_str(), 0, false);
				H.Label(Name, Entry.m_Name.c_str(), 8.6f, TEXTALIGN_ML, Entry.m_Own ? CCNeon::TEXT : CCNeon::TEXT_SUB);

				char aPoints[32];
				Num(Entry.m_Points, aPoints, sizeof(aPoints));
				H.Label(Points, aPoints, 8.8f, TEXTALIGN_MR, CCNeon::ACCENT_TEXT);

				if(!Entry.m_Own && MyPoints >= 0 && Entry.m_Points >= 0)
				{
					const long long Delta = Entry.m_Points - MyPoints;
					char aDelta[32], aNum[32];
					Num(std::llabs(Delta), aNum, sizeof(aNum));
					str_format(aDelta, sizeof(aDelta), "%s%s", Delta > 0 ? "+" : (Delta < 0 ? "-" : ""), aNum);
					H.Label(Diff, aDelta, 7.4f, TEXTALIGN_MR, Delta > 0 ? ColorRGBA(1.0f, 0.55f, 0.55f, 1.0f) : ColorRGBA(0.45f, 0.9f, 0.55f, 1.0f));
				}
			}
			s_Scroll.End();
		}
	}

	// =====================================================================
	// right: you
	// =====================================================================
	{
		CCNeon::DrawGlass(Right, CCNeon::Scaled(8.0f, Right), CCNeon::NEON, 0.6f + 0.08f * std::sin(Time * 1.4f), 0.76f);
		CUIRect Body;
		Right.Margin(10.0f, &Body);

		// what the page knows about its sources, at the bottom: the site, the commands of the server, its last answer
		{
			std::string Notes;
			const auto AddNote = [&](const char *pText) {
				if(!Notes.empty())
					Notes += "\n";
				Notes += pText;
			};
			if(Kog.NotFound())
				AddNote(Localize("No such nickname on KoG"));
			else if(Kog.Failed() && !Ranking.KnownKind(CCRankParse::KIND_TOTAL))
				AddNote(Localize("No answer from the KoG site yet"));
			char aLine[192];
			if(!Ranking.CommandsText().empty())
			{
				str_format(aLine, sizeof(aLine), Localize("Ladder commands: %s"), Ranking.CommandsText().c_str());
				AddNote(aLine);
			}
			if(Ranking.LastReply()[0] != '\0' && (!Ranking.KnownKind(CCRankParse::KIND_FIXED) || !Ranking.KnownKind(CCRankParse::KIND_SEASON)))
			{
				str_format(aLine, sizeof(aLine), Localize("The server said: %s"), Ranking.LastReply());
				AddNote(aLine);
			}
			if(!Notes.empty() && Body.h > 150.0f)
			{
				CUIRect NotesRect;
				Body.HSplitBottom(std::min(Body.h * 0.3f, 64.0f), &Body, &NotesRect);
				Body.HSplitBottom(4.0f, &Body, nullptr);
				H.Wrapped(NotesRect, Notes.c_str(), 6.0f, TEXTALIGN_BL, CCNeon::TEXT_DIM);
			}
		}

		// the picture and the name
		CUIRect Avatar, Name;
		Body.HSplitTop(40.0f, &Avatar, &Body);
		Body.HSplitTop(5.0f, nullptr, &Body);
		Avatar.VMargin((Avatar.w - 40.0f) / 2.0f, &Avatar);
		CcDrawAvatar(Graphics(), H, Avatar, pOwnName, CanAsk ? 1 : 0, false);
		Body.HSplitTop(15.0f, &Name, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		H.Label(Name, pOwnName, 11.0f, TEXTALIGN_MC, CCNeon::TEXT);
		const bool InMid = Ranking.InTop(Selected, CCRanking::PLACE_MID);
		if(InMid || Ranking.InTop(Selected, CCRanking::PLACE_TOP))
		{
			CUIRect Badge;
			Body.HSplitTop(13.0f, &Badge, &Body);
			Body.HSplitTop(5.0f, nullptr, &Body);
			const std::string BadgeText = CCStyle::Upper(InMid ? Localize("Top 100") : Localize("Top 200"));
			const float W = TextRender()->TextWidth(6.8f, BadgeText.c_str()) + 16.0f;
			Badge.VMargin(std::max(0.0f, (Badge.w - W) / 2.0f), &Badge);
			H.Pill(Badge, BadgeText.c_str(), 6.8f, CCNeon::Rgb(0xFFD05A));
		}
		else
			Body.HSplitTop(8.0f, nullptr, &Body);

		{
			CUIRect Divider;
			Body.HSplitTop(1.0f, &Divider, &Body);
			Divider.Draw(CCNeon::LINE, IGraphics::CORNER_NONE, 0.0f);
			Body.HSplitTop(8.0f, nullptr, &Body);
		}

		// the chosen kind in big letters
		{
			CUIRect Title, Value, Place;
			Body.HSplitTop(10.0f, &Title, &Body);
			Body.HSplitTop(22.0f, &Value, &Body);
			Body.HSplitTop(12.0f, &Place, &Body);
			Body.HSplitTop(8.0f, nullptr, &Body);
			H.Label(Title, KindName(Ranking, Selected), 7.8f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
			char aValue[32], aPlace[48];
			if(MyPoints >= 0)
				Num(MyPoints, aValue, sizeof(aValue));
			else
				str_copy(aValue, "-");
			H.Label(Value, aValue, 19.0f, TEXTALIGN_MC, MyPoints >= 0 ? SelectedColor : CCNeon::TEXT_DIM);
			if(MyRank > 0)
				str_format(aPlace, sizeof(aPlace), "%s #%d", Localize("Place"), MyRank);
			else
				aPlace[0] = '\0';
			H.Label(Place, aPlace, 8.4f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
		}

		// the small lines: the two places and the way to them
		{
			const auto Line = [&](const char *pLabel, const char *pValue, ColorRGBA Color) {
				CUIRect Row, Label, Value;
				Body.HSplitTop(14.0f, &Row, &Body);
				if(Row.h < 13.0f)
					return;
				Row.VSplitRight(TextRender()->TextWidth(8.0f, pValue) + 4.0f, &Label, &Value);
				H.Label(Label, pLabel, 7.4f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
				H.Label(Value, pValue, 8.0f, TEXTALIGN_MR, Color);
			};
			for(int i = 0; i < 2; i++)
			{
				const int Place = i == 0 ? CCRanking::PLACE_MID : CCRanking::PLACE_TOP;
				const bool Mid = i == 0;
				char aNum[32];
				const long long Limit = Ranking.Threshold(Selected, Place);
				if(Limit >= 0)
				{
					Num(Limit, aNum, sizeof(aNum));
					Line(Mid ? Localize("Place 100") : Localize("Place 200"), aNum, CCNeon::TEXT);
				}
				const long long Missing = Ranking.MissingTo(Selected, Place);
				if(Ranking.InTop(Selected, Place))
					Line(Mid ? Localize("To the top 100") : Localize("To the top 200"), "0", GOOD_COLOR);
				else if(Missing >= 0)
				{
					Num(Missing, aNum, sizeof(aNum));
					Line(Mid ? Localize("To the top 100") : Localize("To the top 200"), aNum, CCNeon::ACCENT_TEXT);
				}
			}
			// the fixed points place matters for clans
			const CCRanking::SKind &Fixed = Ranking.Kind(CCRankParse::KIND_FIXED);
			if(Selected != CCRankParse::KIND_FIXED && Ranking.KnownKind(CCRankParse::KIND_FIXED) && Fixed.m_Rank > 0)
			{
				char aFixed[32];
				str_format(aFixed, sizeof(aFixed), "#%d", Fixed.m_Rank);
				Line(Localize("Fixed points place"), aFixed, KindColor(CCRankParse::KIND_FIXED));
			}
		}
	}
}
