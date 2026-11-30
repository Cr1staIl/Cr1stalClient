/* Cr1stal Client: the cards around the stage of the main menu (season, friends, invitations, status). Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_friends.h"
#include "cclient_lobby.h"
#include "cclient_neon.h"
#include "cclient_season.h"
#include "cclient_style.h"
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/graphics.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

namespace
{

// a round picture with the first letter of a name, every name has its own colour
void DrawAvatar(IGraphics *pGraphics, const CCHubUi &H, const CUIRect &Rect, const char *pName, bool Online, bool Unknown)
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
		const ColorRGBA DotColor = Online ? ColorRGBA(0.32f, 0.92f, 0.45f, 1.0f) : ColorRGBA(0.5f, 0.46f, 0.55f, 1.0f);
		if(Online)
			CCCosmetics::DrawGlowDot(pGraphics, Dot, 11.0f, DotColor.WithAlpha(0.6f));
		CCCosmetics::DrawEllipse(pGraphics, Dot, vec2(2.1f, 2.1f), 0.0f, DotColor);
	}
}

// the title row of a card: the name in the accent colour, a number and a small arrow
void PanelHead(const CCHubUi &H, CUIRect &Body, const char *pTitle, int Count)
{
	CUIRect Head, Arrow;
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);
	Head.VSplitRight(10.0f, &Head, &Arrow);
	char aTitle[96];
	if(Count >= 0)
		str_format(aTitle, sizeof(aTitle), "%s (%d)", CCStyle::Upper(pTitle).c_str(), Count);
	else
		str_copy(aTitle, CCStyle::Upper(pTitle).c_str());
	H.Label(Head, aTitle, 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
	H.Icon(Arrow, FontIcon::CHEVRON_DOWN, 6.0f, CCNeon::TEXT_DIM);
}

} // namespace

// ---------------------------------------------------------------------------
// the card of the season
// ---------------------------------------------------------------------------

void CMenus::RenderCcPromo(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	static CButtonContainer s_Card;
	const float Hover = Ui()->HoverAnim(&s_Card);
	const float R = CCNeon::Scaled(8.0f, View);

	CCNeon::Glow(View, R, CCNeon::NEON, 0.9f + 0.25f * std::sin(Time * 1.4f) + 0.8f * Hover, IGraphics::CORNER_ALL, 1.3f, 4);
	{
		const CCNeon::CExactRounding Exact;
		CUIRect Outer = View;
		Outer.x -= 0.7f;
		Outer.y -= 0.7f;
		Outer.w += 1.4f;
		Outer.h += 1.4f;
		const ColorRGBA Hi = CCNeon::Rgb(0xFF8FAE, 0.95f);
		const ColorRGBA Lo = CCNeon::Rgb(0xFF285A, 0.45f);
		Outer.Draw4(Hi, Hi, Lo, Lo, IGraphics::CORNER_ALL, R + 0.7f);
		View.Draw4(CCNeon::Rgb(0x6E1240, 0.97f), CCNeon::Rgb(0x2C0F55, 0.97f), CCNeon::Rgb(0x2A0A33, 0.97f), CCNeon::Rgb(0x120A33, 0.97f), IGraphics::CORNER_ALL, R);
	}

	Ui()->ClipEnable(&View);
	// a slow light that moves over the card
	{
		const float Phase = std::fmod(Time * 0.22f, 1.0f);
		const float X = View.x - View.w * 0.4f + Phase * View.w * 1.8f;
		const float Skew = View.h * 0.5f;
		const IGraphics::CFreeformItem Left(vec2(X + Skew, View.y), vec2(X + Skew + 14.0f, View.y), vec2(X, View.y + View.h), vec2(X + 14.0f, View.y + View.h));
		const IGraphics::CFreeformItem Right(vec2(X + Skew + 14.0f, View.y), vec2(X + Skew + 28.0f, View.y), vec2(X + 14.0f, View.y + View.h), vec2(X + 28.0f, View.y + View.h));
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		const ColorRGBA On(1.0f, 0.8f, 0.9f, 0.16f), Off(1.0f, 0.8f, 0.9f, 0.0f);
		Graphics()->SetColor4(Off, On, Off, On);
		Graphics()->QuadsDrawFreeform(&Left, 1);
		Graphics()->SetColor4(On, Off, On, Off);
		Graphics()->QuadsDrawFreeform(&Right, 1);
		Graphics()->QuadsEnd();
	}
	// snowflakes drift over it
	for(int i = 0; i < 7; i++)
	{
		const float Phase = std::fmod(Time * (0.05f + 0.02f * (i % 3)) + i * 0.173f, 1.0f);
		const vec2 P(View.x + View.w * (0.08f + 0.84f * std::fmod(i * 0.371f + 0.1f * std::sin(Time * 0.7f + i), 1.0f)), View.y - 4.0f + Phase * (View.h + 8.0f));
		CCCosmetics::DrawSnowflake(Graphics(), P, 4.0f + (i % 3) * 1.6f, Time * 0.4f + i, ColorRGBA(1.0f, 0.92f, 0.96f, 0.25f + 0.25f * (i % 2)));
	}

	// your tee at the right edge
	{
		CTeeRenderInfo TeeInfo;
		TeeInfo.Apply(GameClient()->m_Skins.Find(g_Config.m_ClPlayerSkin));
		TeeInfo.ApplyColors(g_Config.m_ClPlayerUseCustomColor, g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet);
		TeeInfo.m_Size = std::clamp(View.h * 0.62f, 24.0f, 46.0f);
		vec2 OffsetToMid;
		CRenderTools::GetRenderTeeOffsetToRenderedTee(CAnimState::GetIdle(), &TeeInfo, OffsetToMid);
		const vec2 Center(View.x + View.w - TeeInfo.m_Size * 0.62f - 4.0f, View.y + View.h * 0.5f + 1.0f + std::sin(Time * 1.8f) * 0.8f);
		CCCosmetics::DrawGlowDot(Graphics(), Center, TeeInfo.m_Size * 2.4f, CCNeon::Rgb(0xFF5A8A, 0.28f));
		vec2 Look = Ui()->MousePos() - Center;
		Look = length(Look) < 1.0f ? vec2(1.0f, 0.0f) : normalize(Look);
		RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, Hover > 0.3f ? EMOTE_HAPPY : EMOTE_NORMAL, Look, Center + vec2(0.0f, OffsetToMid.y));
	}
	Ui()->ClipDisable();

	// the text
	CUIRect Body, Line;
	View.Margin(8.0f, &Body);
	char aBuf[128];
	Body.HSplitTop(9.0f, &Line, &Body);
	H.Label(Line, CCStyle::Upper(Localize("Season")).c_str(), 7.5f, TEXTALIGN_ML, CCNeon::Rgb(0xFFB3C8));
	Body.HSplitTop(14.0f, &Line, &Body);
	CUIRect TextArea = Line;
	TextArea.w = std::max(40.0f, Body.w - 30.0f);
	H.Label(TextArea, CCStyle::Upper(Season.SeasonName()).c_str(), 12.5f, TEXTALIGN_ML, CCNeon::TEXT);
	Body.HSplitTop(10.0f, &Line, &Body);
	{
		CUIRect Sub = Line;
		Sub.w = std::max(40.0f, Body.w - 24.0f);
		str_format(aBuf, sizeof(aBuf), Localize("Tier %d of %d"), Season.Tier(), CCSeason::NUM_TIERS);
		H.Label(Sub, aBuf, 8.0f, TEXTALIGN_ML, CCNeon::Rgb(0xFFD3DE, 0.9f));
	}

	CUIRect Button;
	Body.HSplitBottom(14.0f, &Body, &Button);
	Button.VSplitLeft(std::min(Button.w, 68.0f), &Button, nullptr);
	static CButtonContainer s_More;
	const bool Hot = Ui()->HotItem() == &s_More;
	{
		const CCNeon::CExactRounding Exact;
		Button.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, Hot ? 0.92f : 0.82f), IGraphics::CORNER_ALL, Button.h / 2.0f);
	}
	char aMore[64];
	str_format(aMore, sizeof(aMore), "%s \xe2\x86\x92", Localize("Learn more"));
	H.Label(Button, aMore, 8.0f, TEXTALIGN_MC, CCNeon::Rgb(0x3A0A24));
	if(Ui()->DoButtonLogic(&s_More, 0, &Button, BUTTONFLAG_LEFT))
		m_CcHubTab = HUB_TAB_PASS;
	if(Ui()->DoButtonLogic(&s_Card, 0, &View, BUTTONFLAG_LEFT))
		m_CcHubTab = HUB_TAB_PASS;
}

// ---------------------------------------------------------------------------
// friends and the players who are online in Cr1stal Client
// ---------------------------------------------------------------------------

void CMenus::RenderCcFriends(CUIRect View)
{
	CCLobby &Lobby = GameClient()->m_CLobby;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const bool Ready = Lobby.Enabled() && Lobby.Ready();
	const bool Launching = Lobby.Launching();
	const char *pOwnName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();

	static CLineInput s_InviteInput(m_aCcLobbyInvite, sizeof(m_aCcLobbyInvite));
	s_InviteInput.SetEmptyText(Localize("Nickname"));
	if(m_CcFocusInvite)
	{
		Ui()->SetActiveItem(&s_InviteInput);
		m_CcFocusInvite = false;
	}

	// the card shines when a plus on the stage was pressed
	const float Flash = std::clamp(1.0f - (Time - m_CcInviteFlash) / 1.6f, 0.0f, 1.0f);
	CCNeon::DrawGlass(View, CCNeon::Scaled(8.0f, View), CCNeon::NEON, 0.55f + 1.4f * Flash, 0.72f);

	struct SRow
	{
		std::string m_Name;
		bool m_Online;
		bool m_Friend;
	};
	std::vector<SRow> vRows;
	IFriends *pFriends = GameClient()->Friends();
	const auto IsFriendName = [&](const char *pName) {
		for(int i = 0; i < pFriends->NumFriends(); i++)
		{
			const CFriendInfo *pFriend = pFriends->GetFriend(i);
			if(pFriend->m_aName[0] && str_comp(pFriend->m_aName, pName) == 0)
				return true;
		}
		return false;
	};
	int OnlineFriends = 0;
	for(const std::string &Name : Lobby.OnlineNames())
	{
		if(str_comp(Name.c_str(), pOwnName) == 0)
			continue;
		const bool IsFriend = IsFriendName(Name.c_str());
		OnlineFriends += IsFriend ? 1 : 0;
		vRows.push_back({Name, true, IsFriend});
	}
	for(int i = 0; i < pFriends->NumFriends(); i++)
	{
		const CFriendInfo *pFriend = pFriends->GetFriend(i);
		if(!pFriend->m_aName[0])
			continue;
		bool Known = false;
		for(const SRow &Row : vRows)
			if(Row.m_Name == pFriend->m_aName)
				Known = true;
		if(!Known)
			vRows.push_back({pFriend->m_aName, false, true});
	}
	// friends who are online, other players who are online, friends who are not
	std::stable_sort(vRows.begin(), vRows.end(), [](const SRow &A, const SRow &B) {
		const int RankA = A.m_Online ? (A.m_Friend ? 0 : 1) : 2;
		const int RankB = B.m_Online ? (B.m_Friend ? 0 : 1) : 2;
		return RankA < RankB;
	});
	const char *pFilter = m_aCcLobbyInvite;
	if(pFilter[0])
		vRows.erase(std::remove_if(vRows.begin(), vRows.end(), [&](const SRow &Row) { return !str_find_nocase(Row.m_Name.c_str(), pFilter); }), vRows.end());

	CUIRect Body, InputRow;
	View.Margin(8.0f, &Body);
	{
		CUIRect Head = Body;
		PanelHead(H, Body, Localize("Friends"), OnlineFriends);
		(void)Head;
	}
	const bool ShowInput = Body.h >= 66.0f;
	if(ShowInput)
	{
		Body.HSplitBottom(16.0f, &Body, &InputRow);
		Body.HSplitBottom(4.0f, &Body, nullptr);
	}

	static CScrollRegion s_Scroll;
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = 30.0f;
	s_Scroll.Begin(&Body, &ScrollParams);
	static std::vector<CButtonContainer> s_vButtons;
	s_vButtons.resize(std::max(s_vButtons.size(), vRows.size()));
	for(size_t i = 0; i < vRows.size(); i++)
	{
		const SRow &Entry = vRows[i];
		CUIRect Row;
		Body.HSplitTop(21.0f, &Row, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		bool InLobby = false;
		for(const CCLobby::SMember &Member : Lobby.Members())
			if(Member.m_Name == Entry.m_Name)
				InLobby = true;
		const bool Invited = Lobby.InvitedRecently(Entry.m_Name.c_str());
		const bool CanInviteHim = Ready && Entry.m_Online && !InLobby && !Invited && !Lobby.IsFull() && !Launching;
		const float Hover = Ui()->HoverAnim(&s_vButtons[i]);
		if(Hover > 0.0f)
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f * Hover), IGraphics::CORNER_ALL, 5.0f);
		CUIRect AvatarRect, Text, Action;
		Row.VMargin(2.0f, &Row);
		Row.VSplitLeft(17.0f, &AvatarRect, &Text);
		Text.VSplitLeft(4.0f, nullptr, &Text);
		AvatarRect.HMargin((AvatarRect.h - 17.0f) / 2.0f, &AvatarRect);
		DrawAvatar(Graphics(), H, AvatarRect, Entry.m_Name.c_str(), Entry.m_Online, false);
		Text.VSplitRight(18.0f, &Text, &Action);
		CUIRect NameLine, SubLine;
		Text.HSplitTop(Text.h * 0.55f, &NameLine, &SubLine);
		H.Label(NameLine, Entry.m_Name.c_str(), 9.0f, TEXTALIGN_BL, Entry.m_Online ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		const char *pStatus = InLobby ? Localize("In lobby") : (Invited ? Localize("Invited") : (Entry.m_Online ? Localize("Online") : Localize("Offline")));
		ColorRGBA StatusColor = InLobby ? CCNeon::ACCENT_TEXT : (Invited ? CCNeon::TEXT_DIM : (Entry.m_Online ? ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f) : CCNeon::TEXT_DIM));
		// a friend who plays somewhere: what and where
		char aPlays[120];
		if(!InLobby && !Invited)
		{
			for(const CCFriends::SFriend &Info : GameClient()->m_CFriends.Friends())
			{
				if(Info.m_Name != Entry.m_Name || !Info.m_Online)
					continue;
				if(Info.m_Playing && (Info.m_aMap[0] || Info.m_aServer[0]))
				{
					str_format(aPlays, sizeof(aPlays), "%s %s", Localize("Plays"), Info.m_aMap[0] ? Info.m_aMap : Info.m_aServer);
					pStatus = aPlays;
					StatusColor = CCNeon::ACCENT_TEXT;
				}
				else if(Info.m_Afk)
				{
					pStatus = "AFK";
					StatusColor = ColorRGBA(1.0f, 0.78f, 0.25f, 1.0f);
				}
				break;
			}
		}
		H.Label(SubLine, pStatus, 7.0f, TEXTALIGN_TL, StatusColor);
		if(CanInviteHim)
		{
			static CButtonContainer s_aInvite[64];
			CUIRect Plus = Action;
			Plus.w = 14.0f;
			Plus.h = 14.0f;
			Plus.x = Action.x + Action.w - Plus.w;
			Plus.y = Action.y + (Action.h - Plus.h) / 2.0f;
			CButtonContainer *pId = &s_aInvite[i % 64];
			const float PlusHover = Ui()->HoverAnim(pId);
			const vec2 Center(Plus.x + Plus.w / 2.0f, Plus.y + Plus.h / 2.0f);
			CCCosmetics::DrawEllipseGlow(Graphics(), Center, vec2(Plus.w / 2.0f, Plus.w / 2.0f), CCNeon::NEON, PlusHover * 1.2f);
			CCCosmetics::DrawEllipse(Graphics(), Center, vec2(Plus.w / 2.0f, Plus.w / 2.0f), 0.0f, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::ACCENT, PlusHover));
			CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(Plus.w / 2.0f, Plus.w / 2.0f), 0.6f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.2f + 0.3f * PlusHover));
			H.Icon(Plus, FontIcon::PLUS, 7.0f, CCNeon::TEXT);
			if(Ui()->DoButtonLogic(pId, 0, &Plus, BUTTONFLAG_LEFT))
				Lobby.Invite(Entry.m_Name.c_str());
		}
	}
	if(vRows.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(34.0f, &Empty, &Body);
		H.Wrapped(Empty, !Ready ? Localize("Connecting...") : (pFilter[0] ? Localize("Nobody with this name is online. You can still send the invite.") : Localize("Nobody else is online right now")), 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	s_Scroll.End();

	if(ShowInput)
	{
		CUIRect Input, InviteRect;
		InputRow.VSplitRight(38.0f, &Input, &InviteRect);
		Input.VSplitRight(3.0f, &Input, nullptr);
		Ui()->DoClearableEditBox(&s_InviteInput, &Input, 9.0f);
		const bool CanInvite = Ready && m_aCcLobbyInvite[0] && !Lobby.IsFull() && !Launching && str_comp(m_aCcLobbyInvite, pOwnName) != 0;
		static CButtonContainer s_InviteButton;
		bool Send = H.Button(&s_InviteButton, InviteRect, true, CanInvite);
		H.Label(InviteRect, Localize("Invite"), 8.5f, TEXTALIGN_MC, CanInvite ? CCNeon::TEXT : CCNeon::TEXT_DIM);
		if(CanInvite && s_InviteInput.IsActive() && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
			Send = true;
		if(Send)
		{
			Lobby.Invite(m_aCcLobbyInvite);
			s_InviteInput.Clear();
		}
	}
}

// ---------------------------------------------------------------------------
// invitations to the lobbies of other players
// ---------------------------------------------------------------------------

void CMenus::RenderCcInvites(CUIRect View)
{
	CCLobby &Lobby = GameClient()->m_CLobby;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const int Count = (int)Lobby.Invites().size();

	CCNeon::DrawGlass(View, CCNeon::Scaled(8.0f, View), CCNeon::NEON, Count > 0 ? 0.9f + 0.4f * std::sin(Time * 3.0f) : 0.45f, 0.72f);
	CUIRect Body;
	View.Margin(8.0f, &Body);
	PanelHead(H, Body, Localize("Invitations"), Count);
	if(Count == 0)
	{
		H.Label(Body, Localize("No invitations"), 8.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		return;
	}
	const int Shown = std::min(Count, 2);
	static CButtonContainer s_aAccept[2], s_aDecline[2];
	int Accepted = -1, Declined = -1;
	for(int i = 0; i < Shown; i++)
	{
		const int Index = Count - 1 - i; // the newest first
		const CCLobby::SInvite &Invite = Lobby.Invites()[Index];
		CUIRect Row, AvatarRect, Text, Buttons;
		Body.HSplitTop(30.0f, &Row, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		Row.VSplitLeft(18.0f, &AvatarRect, &Text);
		Text.VSplitLeft(4.0f, nullptr, &Text);
		AvatarRect.HMargin((AvatarRect.h - 18.0f) / 2.0f, &AvatarRect);
		DrawAvatar(Graphics(), H, AvatarRect, Invite.m_FromName.c_str(), true, true);
		CUIRect NameLine, SubLine;
		Text.HSplitTop(11.0f, &NameLine, &Text);
		Text.HSplitTop(9.0f, &SubLine, &Buttons);
		H.Label(NameLine, Invite.m_FromName.c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
		H.Label(SubLine, Localize("invites you"), 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		Buttons.HSplitTop(2.0f, nullptr, &Buttons);
		CUIRect Accept, Decline;
		Buttons.VSplitLeft(Buttons.w * 0.5f - 1.5f, &Accept, &Buttons);
		Buttons.VSplitLeft(3.0f, nullptr, &Decline);
		Accept.h = std::min(Accept.h, 11.0f);
		Decline.h = std::min(Decline.h, 11.0f);
		if(H.Button(&s_aAccept[i], Accept, true))
			Accepted = Index;
		H.Label(Accept, Localize("Accept"), 7.5f, TEXTALIGN_MC, CCNeon::TEXT);
		if(H.Button(&s_aDecline[i], Decline, false))
			Declined = Index;
		H.Label(Decline, Localize("Decline"), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
	}
	if(Accepted >= 0)
		Lobby.Accept(Accepted);
	else if(Declined >= 0)
		Lobby.Decline(Declined);
}

// ---------------------------------------------------------------------------
// how many people play King of Gores right now
// ---------------------------------------------------------------------------

void CMenus::RenderCcStatusCard(CUIRect View)
{
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();

	int Players = 0, Servers = 0;
	for(int i = 0; i < ServerBrowser()->NumServers(); i++)
	{
		const CServerInfo *pInfo = ServerBrowser()->Get(i);
		if(str_comp(pInfo->m_aCommunityId, "kog") != 0)
			continue;
		Players += pInfo->m_NumPlayers;
		Servers++;
	}
	// the list is empty until it was asked for once
	static int64_t s_NextAsk = 0;
	if(Servers == 0 && time_get() > s_NextAsk && !ServerBrowser()->IsRefreshing() && !ServerBrowser()->IsGettingServerlist())
	{
		ServerBrowser()->Refresh(IServerBrowser::TYPE_INTERNET);
		s_NextAsk = time_get() + time_freq() * 30;
	}

	CCNeon::DrawGlass(View, CCNeon::Scaled(8.0f, View), CCNeon::NEON, 0.6f, 0.72f);
	Ui()->ClipEnable(&View);
	// a skyline of the gores world at the right edge of the card
	{
		const float Floor = View.y + View.h;
		const float Left = View.x + View.w * 0.58f;
		const float aW[6] = {0.08f, 0.06f, 0.11f, 0.07f, 0.09f, 0.08f};
		const float aH[6] = {0.34f, 0.55f, 0.74f, 0.45f, 0.62f, 0.30f};
		float X = Left;
		for(int i = 0; i < 6; i++)
		{
			CUIRect Block;
			Block.x = X;
			Block.w = View.w * aW[i];
			Block.h = View.h * aH[i];
			Block.y = Floor - Block.h;
			Block.Draw4(CCNeon::Rgb(0x3A1A5C, 0.75f), CCNeon::Rgb(0x3A1A5C, 0.75f), CCNeon::Rgb(0x160A28, 0.75f), CCNeon::Rgb(0x160A28, 0.75f), IGraphics::CORNER_T, 1.0f);
			for(int Window = 0; Window < 3; Window++)
			{
				const float Twinkle = 0.5f + 0.5f * std::sin(Time * (0.8f + 0.3f * Window) + i * 1.9f + Window);
				CUIRect Light;
				Light.w = 1.4f;
				Light.h = 1.4f;
				Light.x = Block.x + Block.w * (0.25f + 0.28f * (Window % 2));
				Light.y = Block.y + 4.0f + Window * 6.0f;
				if(Light.y + Light.h < Floor)
					Light.Draw(CCNeon::Rgb(0xFF8FAE, 0.25f + 0.55f * Twinkle), IGraphics::CORNER_ALL, 0.7f);
			}
			X += Block.w + View.w * 0.012f;
		}
	}
	Ui()->ClipDisable();

	CUIRect Body, Line;
	View.Margin(8.0f, &Body);
	Body.HSplitTop(11.0f, &Line, &Body);
	H.Label(Line, CCStyle::Upper(Localize("King of Gores")).c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
	Body.HSplitTop(3.0f, nullptr, &Body);
	Body.HSplitTop(11.0f, &Line, &Body);
	{
		CUIRect Dot, Text;
		Line.VSplitLeft(10.0f, &Dot, &Text);
		const bool Online = Servers > 0;
		const ColorRGBA Color = Online ? ColorRGBA(0.34f, 0.93f, 0.46f, 1.0f) : CCNeon::TEXT_DIM;
		const vec2 Center(Dot.x + 4.0f, Dot.y + Dot.h / 2.0f);
		if(Online)
			CCCosmetics::DrawGlowDot(Graphics(), Center, 12.0f + 2.0f * std::sin(Time * 3.0f), Color.WithAlpha(0.55f));
		CCCosmetics::DrawEllipse(Graphics(), Center, vec2(2.6f, 2.6f), 0.0f, Color);
		H.Label(Text, Online ? Localize("Online") : Localize("Loading..."), 9.0f, TEXTALIGN_ML, Color);
	}
	Body.HSplitTop(11.0f, &Line, &Body);
	{
		CUIRect IconRect, Text;
		Line.VSplitLeft(10.0f, &IconRect, &Text);
		H.Icon(IconRect, FontIcon::ICON_USERS, 7.0f, CCNeon::TEXT_SUB);
		char aBuf[64];
		if(Servers > 0)
			str_format(aBuf, sizeof(aBuf), "%d %s", Players, Localize("players"));
		else
			str_copy(aBuf, "-");
		H.Label(Text, aBuf, 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
	}
}
