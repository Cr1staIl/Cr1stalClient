/* Cr1stal Client: the "Invite" page of the Escape menu: friends online, where they play, invites and the want-to-play list. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_friends.h"
#include "cclient_lobby.h"
#include "cclient_neon.h"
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

// a round picture with the first letter of a name, every name has its own colour. Status: 0 offline, 1 online, 2 AFK
void CcDrawAvatar(IGraphics *pGraphics, const CCHubUi &H, const CUIRect &Rect, const char *pName, int Status, bool Unknown)
{
	const vec2 Center(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f);
	const vec2 Radius(Rect.w / 2.0f, Rect.w / 2.0f);
	unsigned Hash = 5381;
	for(const char *p = pName; *p; p++)
		Hash = Hash * 33 + (unsigned char)*p;
	const ColorRGBA Fill = Unknown ? CCNeon::Rgb(0x241A30) : color_cast<ColorRGBA>(ColorHSLA((Hash % 360) / 360.0f, 0.5f, 0.36f));
	CCCosmetics::DrawEllipse(pGraphics, Center, Radius, 0.0f, Fill);
	CCCosmetics::DrawEllipseRing(pGraphics, Center, Radius, 0.7f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.35f));
	char aLetter[8] = "?";
	if(!Unknown && pName[0])
	{
		const unsigned char First = (unsigned char)pName[0];
		const int Len = First < 0x80 ? 1 : (First < 0xE0 ? 2 : (First < 0xF0 ? 3 : 4));
		for(int i = 0; i < Len && i < 4; i++)
			aLetter[i] = pName[i];
		aLetter[Len] = '\0';
		if(Len == 1 && aLetter[0] >= 'a' && aLetter[0] <= 'z')
			aLetter[0] = (char)(aLetter[0] - 'a' + 'A');
	}
	H.Label(Rect, aLetter, Rect.h * 0.56f, TEXTALIGN_MC, CCNeon::TEXT);
	if(!Unknown)
	{
		const vec2 Dot(Center.x + Radius.x * 0.72f, Center.y + Radius.y * 0.72f);
		CCCosmetics::DrawEllipse(pGraphics, Dot, vec2(2.9f, 2.9f), 0.0f, CCNeon::Rgb(0x0A0710));
		ColorRGBA DotColor = ColorRGBA(0.5f, 0.46f, 0.55f, 1.0f);
		if(Status == 1)
			DotColor = ColorRGBA(0.32f, 0.92f, 0.45f, 1.0f);
		else if(Status == 2)
			DotColor = ColorRGBA(1.0f, 0.78f, 0.25f, 1.0f);
		if(Status != 0)
			CCCosmetics::DrawGlowDot(pGraphics, Dot, 11.0f, DotColor.WithAlpha(0.6f));
		CCCosmetics::DrawEllipse(pGraphics, Dot, vec2(2.1f, 2.1f), 0.0f, DotColor);
	}
}

namespace
{
constexpr float ROW_H = 30.0f;

void Title(const CCHubUi &H, CUIRect &Body, const char *pTitle, int Count)
{
	CUIRect Head;
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);
	char aTitle[96];
	if(Count >= 0)
		str_format(aTitle, sizeof(aTitle), "%s (%d)", CCStyle::Upper(pTitle).c_str(), Count);
	else
		str_copy(aTitle, CCStyle::Upper(pTitle).c_str());
	H.Label(Head, aTitle, 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
}
} // namespace

void CMenus::RenderCcFriendsPage(CUIRect MainView)
{
	CCFriends &Friends = GameClient()->m_CFriends;
	CCLobby &Lobby = GameClient()->m_CLobby;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	// the notes of the others are read faster while this page is open
	Lobby.PageIsOpen();
	static int64_t s_LastSeen = 0;
	if(time_get() - s_LastSeen > time_freq() / 2)
		Friends.Refresh();
	s_LastSeen = time_get();

	MainView.Draw(ColorRGBA(0.03f, 0.015f, 0.06f, 0.82f), IGraphics::CORNER_B, 10.0f);
	CUIRect Area, Left, Right;
	MainView.Margin(10.0f, &Area);
	Area.VSplitRight(std::clamp(Area.w * 0.38f, 200.0f, 320.0f), &Left, &Right);
	Left.VSplitRight(8.0f, &Left, nullptr);

	// =====================================================================
	// the friends
	// =====================================================================
	{
		CCNeon::DrawGlass(Left, CCNeon::Scaled(8.0f, Left), CCNeon::NEON, 0.6f, 0.76f);
		CUIRect Body;
		Left.Margin(9.0f, &Body);
		CUIRect Head;
		Body.HSplitTop(14.0f, &Head, &Body);
		Body.HSplitTop(5.0f, nullptr, &Body);
		const auto &vAll = Friends.Friends();
		char aTitle[96];
		str_format(aTitle, sizeof(aTitle), "%s (%d/%d)", CCStyle::Upper(Localize("Friends")).c_str(), Friends.NumOnline(), (int)vAll.size());
		CUIRect Search;
		Head.VSplitRight(std::min(120.0f, Head.w * 0.4f), &Head, &Search);
		H.Label(Head, aTitle, 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
		static char s_aSearch[MAX_NAME_LENGTH] = "";
		static CLineInput s_SearchInput(s_aSearch, sizeof(s_aSearch));
		s_SearchInput.SetEmptyText(Localize("Search"));
		Ui()->DoClearableEditBox(&s_SearchInput, &Search, 8.0f);

		static CScrollRegion s_Scroll;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = ROW_H * 2.0f;
		s_Scroll.Begin(&Body, &ScrollParams);
		static CButtonContainer s_aRow[256], s_aJoin[256], s_aInvite[256];
		int Shown = 0;
		for(size_t i = 0; i < vAll.size() && i < 256; i++)
		{
			const CCFriends::SFriend &Friend = vAll[i];
			if(s_aSearch[0] && !str_find_nocase(Friend.m_Name.c_str(), s_aSearch))
				continue;
			Shown++;
			CUIRect Row;
			Body.HSplitTop(ROW_H, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			if(!s_Scroll.AddRect(Row))
				continue;
			const float Hover = Ui()->HoverAnim(&s_aRow[i]);
			if(Friend.m_Online || Hover > 0.0f)
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, (Friend.m_Online ? 0.035f : 0.0f) + 0.05f * Hover), IGraphics::CORNER_ALL, 6.0f);
			if(Friend.m_WithYou)
				CCNeon::DrawTube(Row, 6.0f, CCNeon::Rgb(0x52EB73), 0.6f);

			CUIRect Inner, Avatar, Text, Actions;
			Row.Margin(4.0f, &Inner);
			Inner.VSplitLeft(22.0f, &Avatar, &Text);
			Text.VSplitLeft(7.0f, nullptr, &Text);
			CcDrawAvatar(Graphics(), H, Avatar, Friend.m_Name.c_str(), Friend.m_Online ? (Friend.m_Afk ? 2 : 1) : 0, false);

			// the buttons on the right
			const bool CanJoin = Friend.m_Playing && !Friend.m_WithYou && Friend.m_aAddress[0];
			const bool CanInvite = Friend.m_Online && Friend.m_Crystal && !Friend.m_WithYou && Friends.CanInviteToServer();
			const bool Invited = Friends.InvitedToServerRecently(Friend.m_Name.c_str());
			float ActionsW = 0.0f;
			if(CanJoin)
				ActionsW += 46.0f + 4.0f;
			if(CanInvite)
				ActionsW += 54.0f + 4.0f;
			Text.VSplitRight(ActionsW, &Text, &Actions);
			if(CanInvite)
			{
				CUIRect Button;
				Actions.VSplitRight(54.0f, &Actions, &Button);
				Actions.VSplitRight(4.0f, &Actions, nullptr);
				Button.HMargin((Button.h - 16.0f) / 2.0f, &Button);
				const bool Clicked = H.Button(&s_aInvite[i], Button, false, !Invited);
				H.Label(Button, Invited ? Localize("Invited") : Localize("Invite"), 7.6f, TEXTALIGN_MC, Invited ? CCNeon::TEXT_DIM : CCNeon::TEXT);
				if(Clicked)
					Friends.InviteToServer(Friend.m_Name.c_str());
			}
			if(CanJoin)
			{
				CUIRect Button;
				Actions.VSplitRight(46.0f, &Actions, &Button);
				Button.HMargin((Button.h - 16.0f) / 2.0f, &Button);
				const bool Clicked = H.Button(&s_aJoin[i], Button, true);
				H.Label(Button, Localize("Join"), 7.6f, TEXTALIGN_MC, CCNeon::TEXT);
				if(Clicked)
					Friends.Join(Friend);
			}

			// name and what he does
			CUIRect NameLine, SubLine;
			Text.HSplitTop(Text.h * 0.5f, &NameLine, &SubLine);
			H.Label(NameLine, Friend.m_Name.c_str(), 9.4f, TEXTALIGN_BL, Friend.m_Online ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			char aStatus[220];
			ColorRGBA StatusColor = CCNeon::TEXT_DIM;
			if(!Friend.m_Online)
				str_copy(aStatus, Localize("Offline"));
			else if(Friend.m_WithYou)
			{
				str_copy(aStatus, Localize("On your server"));
				StatusColor = ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f);
			}
			else if(Friend.m_Playing)
			{
				if(Friend.m_aMap[0] && Friend.m_aServer[0])
					str_format(aStatus, sizeof(aStatus), "%s %s · %s", Localize("Plays"), Friend.m_aMap, Friend.m_aServer);
				else if(Friend.m_aMap[0] || Friend.m_aServer[0])
					str_format(aStatus, sizeof(aStatus), "%s %s", Localize("Plays"), Friend.m_aMap[0] ? Friend.m_aMap : Friend.m_aServer);
				else
					str_copy(aStatus, Localize("Plays on a server"));
				StatusColor = CCNeon::ACCENT_TEXT;
			}
			else if(Friend.m_Hidden)
			{
				str_copy(aStatus, Localize("Online · server is hidden"));
				StatusColor = ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f);
			}
			else
			{
				str_copy(aStatus, Localize("Online · in the menu"));
				StatusColor = ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f);
			}
			if(Friend.m_Online && Friend.m_Afk)
			{
				str_append(aStatus, " · AFK");
				StatusColor = ColorRGBA(1.0f, 0.78f, 0.25f, 1.0f);
			}
			H.Label(SubLine, aStatus, 7.4f, TEXTALIGN_TL, StatusColor);
		}
		if(Shown == 0)
		{
			CUIRect Empty;
			Body.HSplitTop(60.0f, &Empty, &Body);
			H.Wrapped(Empty, vAll.empty() ? Localize("No friends yet. Add them with the heart in the player list or in the server list.") : Localize("Nobody with this name"), 8.4f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		}
		s_Scroll.End();
	}

	// =====================================================================
	// the right column: invite to this server, want to play
	// =====================================================================
	CUIRect InviteCard, WantCard;
	Right.HSplitTop(112.0f, &InviteCard, &WantCard);
	WantCard.HSplitTop(8.0f, nullptr, &WantCard);

	{
		const bool CanInvite = Friends.CanInviteToServer();
		CCNeon::DrawGlass(InviteCard, CCNeon::Scaled(8.0f, InviteCard), CCNeon::NEON, 0.55f + 0.1f * std::sin(Time * 2.0f), 0.76f);
		CUIRect Body;
		InviteCard.Margin(9.0f, &Body);
		Title(H, Body, Localize("Invite to play"), -1);
		char aWhere[200];
		if(Client()->State() == IClient::STATE_ONLINE)
		{
			const char *pMap = GameClient()->Map() ? GameClient()->Map()->BaseName() : "";
			if(g_Config.m_CcStreamerMode)
				str_format(aWhere, sizeof(aWhere), "%s", Localize("Streamer mode: the server is not shown"));
			else
				str_format(aWhere, sizeof(aWhere), "%s · %s", pMap, Client()->ServerInfo().m_aName);
		}
		else
			str_copy(aWhere, Localize("You are not on a server"));
		CUIRect Line;
		Body.HSplitTop(10.0f, &Line, &Body);
		H.Label(Line, aWhere, 8.2f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
		Body.HSplitTop(3.0f, nullptr, &Body);
		CUIRect Hint;
		Body.HSplitTop(20.0f, &Hint, &Body);
		H.Wrapped(Hint, !g_Config.m_CcSharePresence || !g_Config.m_CcLobby ? Localize("Turn on the lobby and sharing in the settings to invite friends.") : Localize("A friend with Cr1stal Client gets a card with a join button."), 7.2f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		CUIRect Button;
		Body.HSplitBottom(18.0f, &Body, &Button);
		int Count = 0;
		for(const CCFriends::SFriend &Friend : Friends.Friends())
			if(Friend.m_Online && Friend.m_Crystal && !Friend.m_WithYou && !Friends.InvitedToServerRecently(Friend.m_Name.c_str()))
				Count++;
		static CButtonContainer s_InviteAll;
		const bool Active = CanInvite && Count > 0;
		const bool Clicked = H.Button(&s_InviteAll, Button, true, Active);
		char aLabel[96];
		str_format(aLabel, sizeof(aLabel), "%s (%d)", Localize("Invite all online friends"), Count);
		H.Label(Button, aLabel, 8.2f, TEXTALIGN_MC, Active ? CCNeon::TEXT : CCNeon::TEXT_DIM);
		if(Clicked)
		{
			for(const CCFriends::SFriend &Friend : Friends.Friends())
				if(Friend.m_Online && Friend.m_Crystal && !Friend.m_WithYou && !Friends.InvitedToServerRecently(Friend.m_Name.c_str()))
					Friends.InviteToServer(Friend.m_Name.c_str());
		}
	}

	{
		CCNeon::DrawGlass(WantCard, CCNeon::Scaled(8.0f, WantCard), CCNeon::NEON, 0.5f, 0.76f);
		CUIRect Body;
		WantCard.Margin(9.0f, &Body);
		const auto &vWant = Friends.WantList();
		Title(H, Body, Localize("Want to play"), (int)vWant.size());

		// the entry at the bottom
		CUIRect InputRow, AddCurrent;
		Body.HSplitBottom(16.0f, &Body, &InputRow);
		Body.HSplitBottom(4.0f, &Body, nullptr);
		static char s_aWant[64] = "";
		static CLineInput s_WantInput(s_aWant, sizeof(s_aWant));
		s_WantInput.SetEmptyText(Localize("Map name"));
		CUIRect InputRect, AddButton;
		InputRow.VSplitRight(34.0f, &InputRect, &AddButton);
		InputRect.VSplitRight(3.0f, &InputRect, nullptr);
		const bool Online = Client()->State() == IClient::STATE_ONLINE && GameClient()->Map();
		if(Online)
		{
			InputRect.VSplitRight(16.0f, &InputRect, &AddCurrent);
			InputRect.VSplitRight(3.0f, &InputRect, nullptr);
		}
		Ui()->DoClearableEditBox(&s_WantInput, &InputRect, 8.4f);
		static CButtonContainer s_AddButton, s_AddCurrent;
		bool Add = H.Button(&s_AddButton, AddButton, true, s_aWant[0] != '\0');
		H.Label(AddButton, Localize("Add"), 8.0f, TEXTALIGN_MC, s_aWant[0] ? CCNeon::TEXT : CCNeon::TEXT_DIM);
		if(s_aWant[0] && s_WantInput.IsActive() && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
			Add = true;
		if(Add)
		{
			Friends.AddWant(s_aWant);
			s_WantInput.Clear();
		}
		if(Online)
		{
			const char *pMap = GameClient()->Map()->BaseName();
			const bool Already = Friends.IsWanted(pMap);
			const bool Clicked = H.Button(&s_AddCurrent, AddCurrent, false, !Already);
			H.Icon(AddCurrent, Already ? FontIcon::STAR : FontIcon::PLUS, 7.0f, Already ? CCNeon::ACCENT_TEXT : CCNeon::TEXT);
			GameClient()->m_Tooltips.DoToolTip(&s_AddCurrent, &AddCurrent, Localize("Add the map you are on"));
			if(Clicked)
				Friends.AddWant(pMap);
		}

		static CScrollRegion s_Scroll;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 40.0f;
		s_Scroll.Begin(&Body, &ScrollParams);
		static CButtonContainer s_aMap[48], s_aRemove[48];
		int Remove = -1;
		for(size_t i = 0; i < vWant.size() && i < 48; i++)
		{
			CUIRect Row;
			Body.HSplitTop(20.0f, &Row, &Body);
			Body.HSplitTop(2.0f, nullptr, &Body);
			if(!s_Scroll.AddRect(Row))
				continue;
			const float Hover = Ui()->HoverAnim(&s_aMap[i]);
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f + 0.05f * Hover), IGraphics::CORNER_ALL, 5.0f);
			CUIRect Name, RemoveRect;
			Row.VMargin(5.0f, &Row);
			Row.VSplitRight(14.0f, &Name, &RemoveRect);
			H.Label(Name, vWant[i].c_str(), 8.6f, TEXTALIGN_ML, CCNeon::TEXT);
			if(Ui()->DoButtonLogic(&s_aMap[i], 0, &Name, BUTTONFLAG_LEFT))
				Input()->SetClipboardText(vWant[i].c_str());
			GameClient()->m_Tooltips.DoToolTip(&s_aMap[i], &Name, Localize("Click to copy the name"));
			const float RemoveHover = Ui()->HoverAnim(&s_aRemove[i]);
			H.Icon(RemoveRect, FontIcon::XMARK, 7.0f, CCNeon::Lerp(CCNeon::TEXT_DIM, CCNeon::ACCENT_TEXT, RemoveHover));
			if(Ui()->DoButtonLogic(&s_aRemove[i], 0, &RemoveRect, BUTTONFLAG_LEFT))
				Remove = (int)i;
		}
		if(vWant.empty())
		{
			CUIRect Empty;
			Body.HSplitTop(40.0f, &Empty, &Body);
			H.Wrapped(Empty, Localize("Write down the maps you want to play. Click one to copy its name."), 7.8f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		}
		s_Scroll.End();
		if(Remove >= 0)
			Friends.RemoveWant(Remove);
	}
}
