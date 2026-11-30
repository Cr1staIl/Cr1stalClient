/* Cr1stal Client: the team page of the main menu: your team of friends and their shared KoG records. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_friends.h"
#include "cclient_kogstats.h"
#include "cclient_neon.h"
#include "cclient_style.h"
#include "cclient_team.h"
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

namespace
{
constexpr float ROW_H = 32.0f;

// 16 797 -> "16,797"
void Num(int Value, char *pBuf, int Size)
{
	if(Value < 1000)
	{
		str_format(pBuf, Size, "%d", Value);
		return;
	}
	char aTail[8];
	str_format(aTail, sizeof(aTail), "%03d", Value % 1000);
	if(Value < 1000000)
		str_format(pBuf, Size, "%d,%s", Value / 1000, aTail);
	else
		str_format(pBuf, Size, "%d,%03d,%s", Value / 1000000, (Value / 1000) % 1000, aTail);
}

void CardTitle(const CCHubUi &H, CUIRect &Body, const char *pTitle)
{
	CUIRect Head;
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(5.0f, nullptr, &Body);
	H.Label(Head, CCStyle::Upper(pTitle).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
}
} // namespace

void CMenus::RenderCcTeam(CUIRect View)
{
	CCTeam &Team = GameClient()->m_CTeam;
	CCFriends &Friends = GameClient()->m_CFriends;
	CCKogStats &Kog = GameClient()->m_CKogStats;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	Team.PageIsOpen();
	Kog.Request(false);

	CUIRect Left, Right;
	View.VSplitLeft(std::clamp(View.w * 0.46f, 260.0f, 440.0f), &Left, &Right);
	Right.VSplitLeft(8.0f, nullptr, &Right);

	const char *pOwnName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
	const auto &vMembers = Team.Members();

	// =====================================================================
	// the team: name, numbers, members
	// =====================================================================
	{
		CCNeon::DrawGlass(Left, CCNeon::Scaled(8.0f, Left), CCNeon::NEON, 0.6f + 0.08f * std::sin(Time * 1.6f), 0.76f);
		CUIRect Body;
		Left.Margin(10.0f, &Body);
		CardTitle(H, Body, Localize("My team"));

		// the name of the team
		{
			static char s_aName[32] = "";
			static CLineInput s_NameInput(s_aName, sizeof(s_aName));
			static bool s_Inited = false;
			if(!s_Inited)
			{
				s_Inited = true;
				str_copy(s_aName, Team.TeamName());
				s_NameInput.Set(s_aName);
			}
			s_NameInput.SetEmptyText(Localize("Name of the team"));
			CUIRect Row, Refresh;
			Body.HSplitTop(18.0f, &Row, &Body);
			Body.HSplitTop(6.0f, nullptr, &Body);
			Row.VSplitRight(18.0f, &Row, &Refresh);
			Row.VSplitRight(4.0f, &Row, nullptr);
			Ui()->DoEditBox(&s_NameInput, &Row, 10.0f);
			Team.SetTeamName(s_aName);

			static CButtonContainer s_Refresh;
			const bool Clicked = H.Button(&s_Refresh, Refresh, false, !Team.Loading());
			H.Icon(Refresh, FontIcon::ARROW_ROTATE_RIGHT, 7.4f, Team.Loading() ? CCNeon::TEXT_DIM : CCNeon::TEXT);
			GameClient()->m_Tooltips.DoToolTip(&s_Refresh, &Refresh, Localize("Refresh the numbers of the team"));
			if(Clicked)
			{
				Team.RefreshAll();
				Kog.Request(true);
			}
		}

		// the sums
		{
			CUIRect Row;
			Body.HSplitTop(14.0f, &Row, &Body);
			Body.HSplitTop(7.0f, nullptr, &Body);
			char aPoints[48], aMaps[48], aPlayers[48], aNum[24];
			Num(Team.TotalPoints(), aNum, sizeof(aNum));
			str_format(aPoints, sizeof(aPoints), "%s %s", aNum, Localize("points"));
			Num(Team.TotalFinished(), aNum, sizeof(aNum));
			str_format(aMaps, sizeof(aMaps), "%s %s", aNum, Localize("maps finished"));
			str_format(aPlayers, sizeof(aPlayers), "%d/%d %s", (int)vMembers.size() + 1, CCTeam::MAX_MEMBERS + 1, Localize("players"));
			const float Gap = 4.0f;
			const float Wa = TextRender()->TextWidth(7.6f, aPoints) + 14.0f;
			const float Wb = TextRender()->TextWidth(7.6f, aMaps) + 14.0f;
			const float Wc = TextRender()->TextWidth(7.6f, aPlayers) + 14.0f;
			CUIRect A, B, C;
			Row.VSplitLeft(Wa, &A, &Row);
			Row.VSplitLeft(Gap, nullptr, &Row);
			Row.VSplitLeft(Wb, &B, &Row);
			Row.VSplitLeft(Gap, nullptr, &Row);
			Row.VSplitLeft(Wc, &C, &Row);
			H.Pill(A, aPoints, 7.6f, CCNeon::ACCENT_TEXT);
			H.Pill(B, aMaps, 7.6f, ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f));
			H.Pill(C, aPlayers, 7.6f, CCNeon::TEXT_SUB);
		}

		// the add row at the bottom and the friends who are not in the team yet
		CUIRect AddArea;
		Body.HSplitBottom(18.0f, &Body, &AddArea);
		Body.HSplitBottom(5.0f, &Body, nullptr);
		CUIRect Chips;
		Body.HSplitBottom(16.0f, &Body, &Chips);
		Body.HSplitBottom(4.0f, &Body, nullptr);

		// the members
		static CScrollRegion s_Scroll;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = ROW_H * 2.0f;
		s_Scroll.Begin(&Body, &ScrollParams);
		static CButtonContainer s_aRow[CCTeam::MAX_MEMBERS + 1], s_aRemove[CCTeam::MAX_MEMBERS + 1];
		int RemoveIndex = -1;
		for(int i = -1; i < (int)vMembers.size(); i++)
		{
			const bool Own = i < 0;
			const std::string Name = Own ? pOwnName : vMembers[i].m_Name;
			const int Points = Own ? Team.OwnPoints() : vMembers[i].m_Points;
			const int Rank = Own ? Team.OwnRank() : vMembers[i].m_Rank;
			const CCKogParse::SDetails &Details = Own ? Team.OwnDetails() : vMembers[i].m_Details;
			const bool Failed = !Own && vMembers[i].m_Failed && Points < 0;

			CUIRect Row;
			Body.HSplitTop(ROW_H, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			if(!s_Scroll.AddRect(Row))
				continue;
			const float Hover = Ui()->HoverAnim(&s_aRow[i + 1]);
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f + 0.05f * Hover), IGraphics::CORNER_ALL, 6.0f);
			if(Own)
				CCNeon::DrawTube(Row, 6.0f, CCNeon::NEON, 0.55f);

			// the status of a friend is the status of the dot
			int Status = Own ? 1 : 0;
			for(const CCFriends::SFriend &Friend : Friends.Friends())
				if(!Own && Friend.m_Name == Name && Friend.m_Online)
					Status = Friend.m_Afk ? 2 : 1;

			CUIRect Inner, Avatar, Text, Numbers, RemoveRect;
			Row.Margin(5.0f, &Inner);
			Inner.VSplitLeft(22.0f, &Avatar, &Text);
			Text.VSplitLeft(7.0f, nullptr, &Text);
			CcDrawAvatar(Graphics(), H, Avatar, Name.c_str(), Status, false);
			if(!Own)
			{
				Text.VSplitRight(14.0f, &Text, &RemoveRect);
				Text.VSplitRight(3.0f, &Text, nullptr);
			}
			Text.VSplitRight(Text.w * 0.4f, &Text, &Numbers);

			CUIRect NameLine, SubLine;
			Text.HSplitTop(Text.h * 0.5f, &NameLine, &SubLine);
			if(Own)
			{
				CUIRect Tag;
				const float TagW = TextRender()->TextWidth(6.4f, Localize("YOU")) + 8.0f;
				NameLine.VSplitRight(TagW, &NameLine, &Tag);
				Tag.HMargin(1.5f, &Tag);
				H.Pill(Tag, Localize("YOU"), 6.4f, CCNeon::ACCENT_TEXT);
			}
			H.Label(NameLine, Name.c_str(), 9.4f, TEXTALIGN_BL, CCNeon::TEXT);
			char aSub[96];
			ColorRGBA SubColor = CCNeon::TEXT_DIM;
			if(Points < 0)
			{
				str_copy(aSub, Failed ? Localize("No numbers from the KoG site") : Localize("Loading..."));
			}
			else if(Details.m_MapsFinished >= 0)
			{
				str_format(aSub, sizeof(aSub), "%d %s", Details.m_MapsFinished, Localize("maps finished"));
				SubColor = CCNeon::TEXT_SUB;
			}
			else
			{
				str_copy(aSub, Localize("KoG"));
			}
			H.Label(SubLine, aSub, 7.4f, TEXTALIGN_TL, SubColor);

			// rank and points
			if(Points >= 0)
			{
				char aPoints[32], aRank[32];
				Num(Points, aPoints, sizeof(aPoints));
				if(Rank > 0)
					str_format(aRank, sizeof(aRank), "#%d", Rank);
				else
					aRank[0] = '\0';
				CUIRect PointsLine, RankLine;
				Numbers.HSplitTop(Numbers.h * 0.5f, &PointsLine, &RankLine);
				H.Label(PointsLine, aPoints, 9.4f, TEXTALIGN_MR, CCNeon::ACCENT_TEXT);
				H.Label(RankLine, aRank, 7.4f, TEXTALIGN_TR, CCNeon::TEXT_SUB);
			}
			if(!Own)
			{
				const float RemoveHover = Ui()->HoverAnim(&s_aRemove[i + 1]);
				H.Icon(RemoveRect, FontIcon::XMARK, 7.4f, CCNeon::Lerp(CCNeon::TEXT_DIM, CCNeon::ACCENT_TEXT, RemoveHover));
				if(Ui()->DoButtonLogic(&s_aRemove[i + 1], 0, &RemoveRect, BUTTONFLAG_LEFT))
					RemoveIndex = i;
			}
		}
		s_Scroll.End();
		if(RemoveIndex >= 0)
			Team.Remove(RemoveIndex);

		// chips: friends who can be added with one click
		{
			static CButtonContainer s_aChip[6];
			int Shown = 0;
			CUIRect Rest = Chips;
			if(!Team.Full())
			{
				for(const CCFriends::SFriend &Friend : Friends.Friends())
				{
					if(Shown >= 6 || Team.IsMember(Friend.m_Name.c_str()) || str_comp_nocase(Friend.m_Name.c_str(), pOwnName) == 0)
						continue;
					char aLabel[48];
					str_format(aLabel, sizeof(aLabel), "+ %s", Friend.m_Name.c_str());
					const float W = TextRender()->TextWidth(7.4f, aLabel) + 12.0f;
					if(W > Rest.w)
						break;
					CUIRect Chip;
					Rest.VSplitLeft(W, &Chip, &Rest);
					Rest.VSplitLeft(4.0f, nullptr, &Rest);
					Chip.HMargin(1.0f, &Chip);
					const bool Clicked = H.Button(&s_aChip[Shown], Chip, false);
					H.Label(Chip, aLabel, 7.4f, TEXTALIGN_MC, CCNeon::TEXT);
					if(Clicked)
						Team.Add(Friend.m_Name.c_str());
					Shown++;
				}
			}
			if(Shown == 0)
				H.Label(Chips, Team.Full() ? Localize("The team is full") : Localize("Your friends can be added here with one click"), 7.4f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		}

		// add by nickname
		{
			static char s_aAdd[MAX_NAME_LENGTH] = "";
			static CLineInput s_AddInput(s_aAdd, sizeof(s_aAdd));
			s_AddInput.SetEmptyText(Localize("Nickname"));
			CUIRect Input, AddButton;
			AddArea.VSplitRight(44.0f, &Input, &AddButton);
			Input.VSplitRight(4.0f, &Input, nullptr);
			Ui()->DoClearableEditBox(&s_AddInput, &Input, 9.0f);
			const bool Can = s_aAdd[0] && !Team.Full() && !Team.IsMember(s_aAdd) && str_comp_nocase(s_aAdd, pOwnName) != 0;
			static CButtonContainer s_AddButton;
			bool Add = H.Button(&s_AddButton, AddButton, true, Can);
			H.Label(AddButton, Localize("Add"), 8.4f, TEXTALIGN_MC, Can ? CCNeon::TEXT : CCNeon::TEXT_DIM);
			if(Can && s_AddInput.IsActive() && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
				Add = true;
			if(Add && Can)
			{
				Team.Add(s_aAdd);
				s_AddInput.Clear();
			}
		}
	}

	// =====================================================================
	// the shared records
	// =====================================================================
	{
		CCNeon::DrawGlass(Right, CCNeon::Scaled(8.0f, Right), CCNeon::NEON, 0.5f, 0.76f);
		CUIRect Body;
		Right.Margin(10.0f, &Body);
		CardTitle(H, Body, Localize("Shared records"));
		const std::vector<CCTeam::SShared> vShared = Team.SharedRecords(12);
		if(vShared.empty())
		{
			CUIRect Empty = Body;
			Empty.HSplitTop(Empty.h * 0.5f, nullptr, &Empty);
			Empty.HSplitTop(60.0f, &Empty, nullptr);
			H.Wrapped(Empty, vMembers.empty() ? Localize("Add friends to the team. Maps where two or more of you have a place in the best-maps list of the KoG site show up here.") : Localize("No map in common yet: the maps where two or more of you have a best place show up here."), 8.4f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			return;
		}
		static CScrollRegion s_Scroll;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 60.0f;
		s_Scroll.Begin(&Body, &ScrollParams);
		for(const CCTeam::SShared &Shared : vShared)
		{
			// one block per map: the name with a place, and a line per player
			const float BlockH = 22.0f + Shared.m_vEntries.size() * 13.0f + 6.0f;
			CUIRect Block;
			Body.HSplitTop(BlockH, &Block, &Body);
			Body.HSplitTop(5.0f, nullptr, &Body);
			if(!s_Scroll.AddRect(Block))
				continue;
			Block.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f), IGraphics::CORNER_ALL, 6.0f);
			CUIRect Inner, Head;
			Block.Margin(6.0f, &Inner);
			Inner.HSplitTop(14.0f, &Head, &Inner);
			Inner.HSplitTop(2.0f, nullptr, &Inner);
			char aCount[24];
			str_format(aCount, sizeof(aCount), "%d %s", (int)Shared.m_vEntries.size(), Localize("players"));
			CUIRect Count;
			const float CountW = TextRender()->TextWidth(6.8f, aCount) + 12.0f;
			Head.VSplitRight(CountW, &Head, &Count);
			Count.HMargin(1.0f, &Count);
			H.Pill(Count, aCount, 6.8f, CCNeon::ACCENT_TEXT);
			H.Label(Head, Shared.m_Map.c_str(), 9.6f, TEXTALIGN_ML, CCNeon::TEXT);
			for(const CCTeam::SShared::SEntry &Entry : Shared.m_vEntries)
			{
				CUIRect Line, Name, TimeRect, Place;
				Inner.HSplitTop(13.0f, &Line, &Inner);
				Line.VSplitRight(60.0f, &Line, &Place);
				Line.VSplitRight(64.0f, &Name, &TimeRect);
				const bool Best = Entry.m_Place > 0 && Entry.m_Place == Shared.m_BestPlace;
				H.Label(Name, Entry.m_Name.c_str(), 8.0f, TEXTALIGN_ML, Best ? CCNeon::TEXT : CCNeon::TEXT_SUB);
				H.Label(TimeRect, Entry.m_Time.c_str(), 8.0f, TEXTALIGN_MR, Best ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);
				char aPlace[40];
				if(Entry.m_Place > 0)
				{
					if(Entry.m_Of > 0)
						str_format(aPlace, sizeof(aPlace), "#%d / %d", Entry.m_Place, Entry.m_Of);
					else
						str_format(aPlace, sizeof(aPlace), "#%d", Entry.m_Place);
				}
				else
					aPlace[0] = '\0';
				H.Label(Place, aPlace, 7.4f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
			}
		}
		s_Scroll.End();
	}
}
