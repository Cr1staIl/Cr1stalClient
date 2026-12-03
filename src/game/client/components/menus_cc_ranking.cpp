/* Cr1stal Client: the leaderboard page of the main menu: your points of every kind, the top of the ladder and the way to place 200. Based on DDNet, see licence.txt. */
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

const char *KindName(int Kind)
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
	bool m_Gap = false; // the "..." between the top and your own line
};
} // namespace

void CMenus::RenderCcRanking(CUIRect View)
{
	CCRanking &Ranking = GameClient()->m_CRanking;
	CCKogStats &Kog = GameClient()->m_CKogStats;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	Ranking.PageIsOpen();
	Kog.Request(false);

	const char *pOwnName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
	const bool CanAsk = Ranking.CanAsk();
	const long long MyPoints = Ranking.Points();
	const int MyRank = Ranking.Rank();

	static int s_Selected = CCRankParse::KIND_TOTAL;
	static int s_Tab = 0;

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

		// the kinds that are known, and always the first three
		std::vector<int> vKinds;
		for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
			if(Kind <= CCRankParse::KIND_SEASON || Ranking.KnownKind(Kind))
				vKinds.push_back(Kind);

		static CButtonContainer s_aKind[CCRankParse::NUM_KINDS];
		for(const int Kind : vKinds)
		{
			CUIRect Row;
			Body.HSplitTop(27.0f, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			const bool Selected = s_Selected == Kind;
			const float Hover = Ui()->HoverAnim(&s_aKind[Kind]);
			if(Selected)
			{
				CCNeon::DrawFramed(Row, KindColor(Kind).WithAlpha(0.16f), KindColor(Kind).WithAlpha(0.6f), 6.0f);
				CCNeon::DrawTube(Row, 6.0f, KindColor(Kind), 0.5f);
			}
			else
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f + 0.05f * Hover), IGraphics::CORNER_ALL, 6.0f);
			if(Ui()->DoButtonLogic(&s_aKind[Kind], 0, &Row, BUTTONFLAG_LEFT))
				s_Selected = Kind;

			CUIRect Inner, Dot, Name, Value;
			Row.Margin(5.0f, &Inner);
			Inner.VSplitLeft(8.0f, &Dot, &Inner);
			Inner.VSplitLeft(4.0f, nullptr, &Inner);
			CCCosmetics::DrawGlowDot(Graphics(), vec2(Dot.x + Dot.w / 2.0f, Dot.y + Dot.h / 2.0f), 12.0f, KindColor(Kind).WithAlpha(Selected ? 0.7f : 0.3f));
			CCCosmetics::DrawEllipse(Graphics(), vec2(Dot.x + Dot.w / 2.0f, Dot.y + Dot.h / 2.0f), vec2(2.4f, 2.4f), 0.0f, KindColor(Kind));
			Inner.HSplitTop(Inner.h * 0.5f, &Name, &Value);
			H.Label(Name, KindName(Kind), 6.8f, TEXTALIGN_ML, Selected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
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
			H.Label(Value, aValue, 8.6f, TEXTALIGN_ML, Ranking.KnownKind(Kind) ? KindColor(Kind) : CCNeon::TEXT_DIM);
		}

		// refresh and the state
		CUIRect Footer;
		Body.HSplitBottom(46.0f, &Body, &Footer);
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
			// away from a server only the numbers of the site can be asked, the ladder is collected while you play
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
		// what the server said, when its answer could not be read
		if(Ranking.LastReply()[0] != '\0' && !Ranking.KnownKind(CCRankParse::KIND_FIXED) && !Ranking.KnownKind(CCRankParse::KIND_SEASON) && Body.h > 30.0f)
		{
			CUIRect Said;
			Body.HSplitBottom(std::min(Body.h, 38.0f), nullptr, &Said);
			H.Wrapped(Said, Ranking.LastReply(), 6.2f, TEXTALIGN_BL, CCNeon::TEXT_DIM);
		}
	}

	// =====================================================================
	// middle: the ladder
	// =====================================================================
	{
		CCNeon::DrawGlass(Middle, CCNeon::Scaled(8.0f, Middle), CCNeon::NEON, 0.5f, 0.76f);
		CUIRect Body;
		Middle.Margin(9.0f, &Body);

		// tabs
		{
			const char *apTabs[3] = {Localize("Top players"), Localize("Around me"), Localize("Place 200")};
			static CButtonContainer s_aTab[3];
			CUIRect Strip;
			Body.HSplitTop(18.0f, &Strip, &Body);
			Body.HSplitTop(6.0f, nullptr, &Body);
			// how old the ladder is, at the right end of the row
			if(Ranking.ServerAt() > 0)
			{
				char aAgo[64];
				const int64_t Seconds = std::max<int64_t>(0, time_timestamp() - Ranking.ServerAt());
				if(Seconds < 60)
					str_copy(aAgo, Localize("Ladder: just now"));
				else if(Seconds < 3600)
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d min ago"), (int)(Seconds / 60));
				else if(Seconds < 86400)
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d h ago"), (int)(Seconds / 3600));
				else
					str_format(aAgo, sizeof(aAgo), Localize("Ladder: %d d ago"), (int)(Seconds / 86400));
				CUIRect AgoRect;
				Strip.VSplitRight(TextRender()->TextWidth(6.8f, aAgo) + 4.0f, &Strip, &AgoRect);
				H.Label(AgoRect, aAgo, 6.8f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
			}
			for(int i = 0; i < 3; i++)
			{
				const float W = TextRender()->TextWidth(8.0f, apTabs[i]) + 20.0f;
				CUIRect Tab;
				Strip.VSplitLeft(W, &Tab, &Strip);
				Strip.VSplitLeft(4.0f, nullptr, &Strip);
				const bool Clicked = H.Button(&s_aTab[i], Tab, s_Tab == i);
				H.Label(Tab, apTabs[i], 8.0f, TEXTALIGN_MC, s_Tab == i ? CCNeon::TEXT : CCNeon::TEXT_SUB);
				if(Clicked)
					s_Tab = i;
			}
		}

		// the rows of the tab
		std::vector<SRow> vRows;
		const auto AddEntry = [&](int Place) {
			const CCRankParse::SLadderEntry *pEntry = Ranking.LadderAt(Place);
			if(!pEntry)
				return;
			SRow Row;
			Row.m_Place = Place;
			Row.m_Name = pEntry->m_Name;
			Row.m_Points = pEntry->m_Points;
			Row.m_Own = str_comp(pEntry->m_Name.c_str(), pOwnName) == 0 || (MyRank > 0 && Place == MyRank);
			vRows.push_back(Row);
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
		bool OwnInRows = false;
		if(s_Tab == 0 || (s_Tab == 1 && (MyRank <= 0 || MyRank <= CCRanking::SHOWN_TOP)))
		{
			for(int Place = 1; Place <= CCRanking::SHOWN_TOP; Place++)
				AddEntry(Place);
			for(const SRow &Row : vRows)
				OwnInRows = OwnInRows || Row.m_Own;
			if(!OwnInRows && (MyRank > CCRanking::SHOWN_TOP || (MyRank <= 0 && MyPoints >= 0)))
			{
				if(!vRows.empty())
				{
					SRow Gap;
					Gap.m_Gap = true;
					vRows.push_back(Gap);
				}
				AddOwn();
			}
		}
		else if(s_Tab == 1)
		{
			for(int Place = std::max(1, MyRank - 2); Place <= MyRank + 2; Place++)
				AddEntry(Place);
			for(const SRow &Row : vRows)
				OwnInRows = OwnInRows || Row.m_Own;
			if(!OwnInRows)
				AddOwn();
			std::sort(vRows.begin(), vRows.end(), [](const SRow &A, const SRow &B) { return A.m_Place < B.m_Place; });
		}
		else
		{
			for(int Place = CCRanking::TOP_LIMIT; Place < CCRanking::TOP_LIMIT + 5; Place++)
				AddEntry(Place);
		}

		// the strip with the way to place 200
		CUIRect Foot;
		Body.HSplitBottom(34.0f, &Body, &Foot);
		Body.HSplitBottom(6.0f, &Body, nullptr);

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
			Empty.HSplitTop(Empty.h * 0.4f, nullptr, &Empty);
			const char *pText = Localize("The ladder is collected while you play on a KoG server. Play a minute and it shows up here.");
			if(Ranking.Busy())
				pText = Localize("Asking the server...");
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
					CCNeon::DrawFramed(Row, CCNeon::NEON.WithAlpha(0.15f), CCNeon::NEON.WithAlpha(0.55f), 6.0f);
					CCNeon::DrawTube(Row, 6.0f, CCNeon::NEON, 0.5f);
				}
				else
					Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, Entry.m_Place % 2 ? 0.03f : 0.015f), IGraphics::CORNER_ALL, 6.0f);

				CUIRect Inner, Place, Avatar, Name, Points, Diff;
				Row.Margin(4.0f, &Inner);
				Inner.VSplitLeft(30.0f, &Place, &Inner);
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

		// the way to place 200
		{
			const long long Limit = Ranking.Threshold();
			const long long Missing = Ranking.MissingToTop();
			CUIRect Top, Bar;
			Foot.HSplitTop(14.0f, &Top, &Bar);
			Bar.HSplitTop(5.0f, nullptr, &Bar);
			Bar.HSplitTop(8.0f, &Bar, nullptr);
			char aLeft[96], aRight[64], aNum[32];
			if(Ranking.InTop())
				str_format(aLeft, sizeof(aLeft), "%s %d", Localize("You are in the top 200, place"), MyRank);
			else if(Missing >= 0)
			{
				Num(Missing, aNum, sizeof(aNum));
				str_format(aLeft, sizeof(aLeft), "%s %s", aNum, Localize("points to the top 200"));
			}
			else
				str_copy(aLeft, Localize("Distance to the top 200 is not known yet"));
			if(Limit >= 0)
			{
				Num(Limit, aNum, sizeof(aNum));
				str_format(aRight, sizeof(aRight), "%s: %s", Localize("Place 200"), aNum);
			}
			else
				aRight[0] = '\0';
			CUIRect LeftText, RightText;
			Top.VSplitRight(TextRender()->TextWidth(7.2f, aRight) + 4.0f, &LeftText, &RightText);
			H.Label(LeftText, aLeft, 7.8f, TEXTALIGN_ML, Ranking.InTop() ? ColorRGBA(0.45f, 0.95f, 0.55f, 1.0f) : CCNeon::TEXT);
			H.Label(RightText, aRight, 7.2f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
			Bar.Draw(CCNeon::TRACK, IGraphics::CORNER_ALL, Bar.h / 2.0f);
			float Progress = 0.0f;
			if(Ranking.InTop())
				Progress = 1.0f;
			else if(Limit > 0 && MyPoints >= 0)
				Progress = std::clamp((float)((double)MyPoints / (double)Limit), 0.0f, 1.0f);
			if(Progress > 0.0f)
			{
				CUIRect Fill = Bar;
				Fill.w = std::max(Bar.h, Bar.w * Progress);
				Fill.Draw(Ranking.InTop() ? CCNeon::Rgb(0x52EB73) : CCNeon::ACCENT_HI, IGraphics::CORNER_ALL, Bar.h / 2.0f);
				CCNeon::DrawTube(Fill, Bar.h / 2.0f, Ranking.InTop() ? CCNeon::Rgb(0x52EB73) : CCNeon::NEON, 0.6f);
			}
		}
	}

	// =====================================================================
	// right: you
	// =====================================================================
	{
		CCNeon::DrawGlass(Right, CCNeon::Scaled(8.0f, Right), CCNeon::NEON, 0.6f + 0.08f * std::sin(Time * 1.4f), 0.76f);
		CUIRect Body;
		Right.Margin(10.0f, &Body);

		// the picture and the name
		CUIRect Avatar, Name;
		Body.HSplitTop(40.0f, &Avatar, &Body);
		Body.HSplitTop(5.0f, nullptr, &Body);
		Avatar.VMargin((Avatar.w - 40.0f) / 2.0f, &Avatar);
		CcDrawAvatar(Graphics(), H, Avatar, pOwnName, CanAsk ? 1 : 0, false);
		Body.HSplitTop(15.0f, &Name, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		H.Label(Name, pOwnName, 11.0f, TEXTALIGN_MC, CCNeon::TEXT);
		if(Ranking.InTop())
		{
			CUIRect Badge;
			Body.HSplitTop(13.0f, &Badge, &Body);
			Body.HSplitTop(5.0f, nullptr, &Body);
			const float W = TextRender()->TextWidth(6.8f, CCStyle::Upper(Localize("Top 200")).c_str()) + 16.0f;
			Badge.VMargin(std::max(0.0f, (Badge.w - W) / 2.0f), &Badge);
			H.Pill(Badge, CCStyle::Upper(Localize("Top 200")).c_str(), 6.8f, CCNeon::Rgb(0xFFD05A));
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
			H.Label(Title, KindName(s_Selected), 7.8f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
			const CCRanking::SKind &Slot = Ranking.Kind(s_Selected);
			char aValue[32], aPlace[48];
			if(Ranking.KnownKind(s_Selected))
				Num(Slot.m_Value, aValue, sizeof(aValue));
			else
				str_copy(aValue, "-");
			H.Label(Value, aValue, 19.0f, TEXTALIGN_MC, Ranking.KnownKind(s_Selected) ? KindColor(s_Selected) : CCNeon::TEXT_DIM);
			if(Slot.m_Rank > 0)
				str_format(aPlace, sizeof(aPlace), "%s #%d", Localize("Place"), Slot.m_Rank);
			else
				aPlace[0] = '\0';
			H.Label(Place, aPlace, 8.4f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
		}

		// the small lines: the other kinds, the gap to place 200
		{
			const auto Line = [&](const char *pLabel, const char *pValue, ColorRGBA Color) {
				CUIRect Row, Label, Value;
				Body.HSplitTop(14.0f, &Row, &Body);
				Row.VSplitRight(TextRender()->TextWidth(8.0f, pValue) + 4.0f, &Label, &Value);
				H.Label(Label, pLabel, 7.4f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
				H.Label(Value, pValue, 8.0f, TEXTALIGN_MR, Color);
			};
			char aNum[32];
			if(Ranking.Threshold() >= 0)
			{
				Num(Ranking.Threshold(), aNum, sizeof(aNum));
				Line(Localize("Place 200"), aNum, CCNeon::TEXT);
			}
			const long long Missing = Ranking.MissingToTop();
			if(Ranking.InTop())
				Line(Localize("To the top 200"), "0", ColorRGBA(0.45f, 0.95f, 0.55f, 1.0f));
			else if(Missing >= 0)
			{
				Num(Missing, aNum, sizeof(aNum));
				Line(Localize("To the top 200"), aNum, CCNeon::ACCENT_TEXT);
			}
			const CCRanking::SKind &Fixed = Ranking.Kind(CCRankParse::KIND_FIXED);
			if(Ranking.KnownKind(CCRankParse::KIND_FIXED) && Fixed.m_Rank > 0)
			{
				char aFixed[32];
				str_format(aFixed, sizeof(aFixed), "#%d", Fixed.m_Rank);
				Line(Localize("Fixed points place"), aFixed, KindColor(CCRankParse::KIND_FIXED));
			}
		}
	}
}
