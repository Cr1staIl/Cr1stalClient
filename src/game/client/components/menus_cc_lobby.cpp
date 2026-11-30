/* Cr1stal Client: the play page of the main menu, your team stands on pads and starts together. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"
#include "cclient_lobby.h"
#include "cclient_neon.h"
#include "cclient_season.h"
#include "cclient_style.h"
#include "menus.h"
#include "menus_cc_ui.h"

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

struct SSlot
{
	vec2 m_Center;
	float m_Radius; // horizontal radius of the pad
	float m_Depth; // 0 in front, 1 and 2 further back
};

} // namespace

// ---------------------------------------------------------------------------
// the play page: the left column, the stage with the pads, the cards on the right
// ---------------------------------------------------------------------------

void CMenus::RenderCcLobby(CUIRect View)
{
	CCLobby &Lobby = GameClient()->m_CLobby;
	Lobby.PageIsOpen();
	const bool Enabled = Lobby.Enabled();
	const bool Ready = Enabled && Lobby.Ready();
	const bool IsLeader = !Lobby.InLobby() || Lobby.IsLeader();
	const bool Launching = Lobby.Launching();
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const float Frame = std::min(Client()->RenderFrameTime(), 0.05f);

	// ---- the people who stand on the pads: you first, the others after you ----
	const char *pOwnName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
	std::vector<CCLobby::SMember> vPeople;
	{
		CCLobby::SMember Self;
		for(const CCLobby::SMember &Member : Lobby.Members())
			if(Member.m_Key == Lobby.OwnKey())
				Self = Member;
		Self.m_Key = Lobby.OwnKey();
		Self.m_Name = pOwnName;
		Self.m_Skin = g_Config.m_ClPlayerSkin;
		Self.m_Custom = g_Config.m_ClPlayerUseCustomColor != 0;
		Self.m_Body = g_Config.m_ClPlayerColorBody;
		Self.m_Feet = g_Config.m_ClPlayerColorFeet;
		Self.m_Leader = Lobby.InLobby() && IsLeader;
		{
			const CCSeason &Season = GameClient()->m_CSeason;
			Self.m_Emote = Season.Equipped(CCSeason::CAT_EMOTE);
			Self.m_Pad = Season.Equipped(CCSeason::CAT_PAD);
			Self.m_Plate = Season.Equipped(CCSeason::CAT_PLATE);
			Self.m_Title = Season.Equipped(CCSeason::CAT_TITLE);
			Self.m_Hat = Season.Equipped(CCSeason::CAT_HAT);
			Self.m_Face = Season.Equipped(CCSeason::CAT_FACE);
			Self.m_Acc = Season.Equipped(CCSeason::CAT_ACC);
		}
		vPeople.push_back(Self);
		for(const CCLobby::SMember &Member : Lobby.Members())
			if(Member.m_Key != Lobby.OwnKey() && (int)vPeople.size() < CCLobby::MAX_MEMBERS)
				vPeople.push_back(Member);
	}

	// ---- the columns ----
	constexpr float ColumnGap = 10.0f;
	const float LeftW = std::clamp(View.w * 0.215f, 104.0f, 142.0f);
	const float RightW = std::clamp(View.w * 0.245f, 116.0f, 152.0f);
	CUIRect Left, Right, Center;
	View.VSplitLeft(LeftW, &Left, &Center);
	Center.VSplitLeft(ColumnGap, nullptr, &Center);
	Center.VSplitRight(RightW, &Center, &Right);
	Center.VSplitRight(ColumnGap, &Center, nullptr);

	// ---- the stage in the middle, five places in a crown ----
	// You stand in front and big. A pair stands beside you a little further back and another pair behind, between you and the sides.
	// x and rise are in radii of your pad, scale is the size of the pad.
	struct SShape
	{
		float m_X;
		float m_Rise;
		float m_Scale;
		int m_Depth;
	};
	static const SShape s_aShapes[CCLobby::MAX_MEMBERS] = {
		{0.0f, 0.0f, 1.0f, 0},
		{-1.62f, 0.26f, 0.80f, 1},
		{1.62f, 0.26f, 0.80f, 1},
		{-0.88f, 0.98f, 0.62f, 2},
		{0.88f, 0.98f, 0.62f, 2}};
	CUIRect Stage = Center;
	CUIRect TopRow, BottomRow;
	Stage.HSplitTop(16.0f, &TopRow, &Stage);
	Stage.HSplitBottom(34.0f, &Stage, &BottomRow);
	const int Visible = std::clamp(std::max(3, (int)vPeople.size() + ((int)vPeople.size() < CCLobby::MAX_MEMBERS && Enabled ? 1 : 0)), 3, CCLobby::MAX_MEMBERS);
	float Rc, Cx, CenterY;
	{
		// the pads get bigger when the stage allows it, and fit between the two columns
		const float HalfSpan = 1.62f + 0.80f;
		const float HeightNeeded = Visible > 3 ? 2.45f : 2.05f;
		const float TargetR = std::clamp(std::min({Stage.w / 2.0f / HalfSpan - 1.5f, (Stage.h - 42.0f) / HeightNeeded, 72.0f}), 18.0f, 72.0f);
		static float s_R = -1.0f;
		if(s_R < 0.0f)
			s_R = TargetR;
		s_R += (TargetR - s_R) * std::clamp(Frame * 7.0f, 0.0f, 1.0f);
		Rc = s_R;
		Cx = Stage.x + Stage.w / 2.0f;
		CenterY = Stage.y + Stage.h - Rc * 0.34f - Rc * 0.19f - 5.0f;
	}
	// the hall behind everything (also behind the columns, which are glass)
	if(g_Config.m_CcLobbyBackdrop)
		RenderCcLobbyBackdrop(View, vec2(Cx, CenterY), Rc);

	const bool Picking = m_CcLobbyPicking && IsLeader;
	if(!IsLeader)
		m_CcLobbyPicking = false;

	// =====================================================================
	// the left column: the season, play, the way to other pages, the server
	// =====================================================================
	bool WantsPlay = false;
	CUIRect ServerRect;
	{
		constexpr float PlayH = 30.0f;
		constexpr float NavH = 16.0f;
		constexpr float NavGap = 2.5f;
		constexpr float ServerH = 26.0f;
		const float NavTotal = 4.0f * NavH + 3.0f * NavGap;
		const float Fixed = PlayH + NavTotal + ServerH + 3.0f * 6.0f;
		const float PromoH = std::clamp(Left.h - Fixed, 0.0f, 84.0f);
		CUIRect Col = Left;
		if(PromoH >= 42.0f)
		{
			CUIRect Promo;
			Col.HSplitTop(PromoH, &Promo, &Col);
			Col.HSplitTop(6.0f, nullptr, &Col);
			RenderCcPromo(Promo);
		}

		// play
		CUIRect PlayRect;
		Col.HSplitTop(PlayH, &PlayRect, &Col);
		Col.HSplitTop(6.0f, nullptr, &Col);
		{
			static CButtonContainer s_PlayButton;
			const bool CanClick = IsLeader && !Launching && !Picking && (!Lobby.InLobby() || Ready);
			const bool Hot = CanClick && Ui()->HotItem() == &s_PlayButton;
			const bool Pressed = CanClick && Ui()->CheckActiveItem(&s_PlayButton);
			const float Hover = Ui()->HoverAnim(&s_PlayButton);
			const float R = CCNeon::Scaled(7.0f, PlayRect);
			const float Pulse = 0.5f + 0.5f * std::sin(Time * 2.4f);
			const float Grow = CanClick ? 1.2f * Hover : 0.0f;
			CUIRect Body = PlayRect;
			Body.x -= Grow;
			Body.y -= Grow * 0.6f;
			Body.w += Grow * 2.0f;
			Body.h += Grow * 1.2f;
			if(CanClick)
			{
				CCNeon::SoftGlow(Body, 9.0f + 3.0f * Pulse, CCNeon::NEON.WithAlpha(0.42f + 0.18f * Pulse + 0.25f * Hover));
				const CCNeon::CExactRounding Exact;
				CUIRect Outer = Body;
				Outer.x -= 0.8f;
				Outer.y -= 0.8f;
				Outer.w += 1.6f;
				Outer.h += 1.6f;
				const ColorRGBA Hi = CCNeon::Rgb(0xFFC2D2);
				Outer.Draw4(Hi, Hi, CCNeon::Rgb(0xFF5A8A), CCNeon::Rgb(0xFF5A8A), IGraphics::CORNER_ALL, R + 0.8f);
				const ColorRGBA Top = Pressed ? CCNeon::Rgb(0xC81444) : (Hot ? CCNeon::Rgb(0xFF5C84) : CCNeon::Rgb(0xFF3F6E));
				const ColorRGBA Bottom = Pressed ? CCNeon::Rgb(0x8E0C30) : (Hot ? CCNeon::Rgb(0xE81B4F) : CCNeon::Rgb(0xD1123F));
				Body.Draw4(Top, Top, Bottom, Bottom, IGraphics::CORNER_ALL, R);
				// light runs over the button now and then
				Ui()->ClipEnable(&Body);
				const float Phase = std::fmod(Time * 0.45f, 1.7f);
				const float X = Body.x - 30.0f + Phase * (Body.w + 60.0f) * 0.62f * 1.6f;
				const float Skew = Body.h * 0.7f;
				const IGraphics::CFreeformItem LeftHalf(vec2(X + Skew, Body.y), vec2(X + Skew + 12.0f, Body.y), vec2(X, Body.y + Body.h), vec2(X + 12.0f, Body.y + Body.h));
				const IGraphics::CFreeformItem RightHalf(vec2(X + Skew + 12.0f, Body.y), vec2(X + Skew + 24.0f, Body.y), vec2(X + 12.0f, Body.y + Body.h), vec2(X + 24.0f, Body.y + Body.h));
				Graphics()->TextureClear();
				Graphics()->QuadsBegin();
				const ColorRGBA On(1.0f, 1.0f, 1.0f, 0.34f), Off(1.0f, 1.0f, 1.0f, 0.0f);
				Graphics()->SetColor4(Off, On, Off, On);
				Graphics()->QuadsDrawFreeform(&LeftHalf, 1);
				Graphics()->SetColor4(On, Off, On, Off);
				Graphics()->QuadsDrawFreeform(&RightHalf, 1);
				Graphics()->QuadsEnd();
				Ui()->ClipDisable();
			}
			else
				CCNeon::DrawGlass(Body, R, CCNeon::TEXT_DIM, 0.2f, 0.75f);
			char aPlay[96];
			if(Launching)
				str_copy(aPlay, Localize("Joining..."));
			else if(!IsLeader)
				str_copy(aPlay, Localize("Waiting for the leader"));
			else
				str_copy(aPlay, CCStyle::Upper(Localize("Play", "Start menu")).c_str());
			if(CanClick)
			{
				CUIRect IconRect, TextRect = Body;
				const float TextW = TextRender()->TextWidth(15.0f, aPlay);
				TextRect.x = Body.x + (Body.w - TextW) / 2.0f + 8.0f;
				TextRect.w = TextW + 4.0f;
				IconRect.w = 14.0f;
				IconRect.h = Body.h;
				IconRect.x = TextRect.x - IconRect.w - 3.0f;
				IconRect.y = Body.y;
				H.Icon(IconRect, FontIcon::PLAY, 11.0f, CCNeon::TEXT);
				H.Label(TextRect, aPlay, 15.0f, TEXTALIGN_MC, CCNeon::TEXT);
			}
			else
				H.Label(Body, aPlay, 9.5f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
			if(CanClick && Ui()->DoButtonLogic(&s_PlayButton, 0, &PlayRect, BUTTONFLAG_LEFT))
				WantsPlay = true;
		}

		// the way to other pages
		struct SNav
		{
			const char *m_pLabel;
			const char *m_pIcon;
			int m_Action; // m_CcHubMenuAction, -1 for quit
		};
		const SNav aNav[4] = {
			{Localize("Servers"), FontIcon::EARTH_AMERICAS, 0},
			{Localize("Editor"), FontIcon::PEN_TO_SQUARE, 2},
			{Localize("Settings"), FontIcon::GEAR, 5},
			{Localize("Exit"), FontIcon::POWER_OFF, -1}};
		static CButtonContainer s_aNav[4];
		for(int i = 0; i < 4; i++)
		{
			CUIRect Row;
			Col.HSplitTop(NavH, &Row, &Col);
			Col.HSplitTop(NavGap, nullptr, &Col);
			const float Hover = Ui()->HoverAnim(&s_aNav[i]);
			const bool Exit = aNav[i].m_Action < 0;
			const ColorRGBA Tint = Exit ? ColorRGBA(1.0f, 0.22f, 0.3f, 1.0f) : CCNeon::NEON;
			CUIRect Shown = Row;
			Shown.x += 2.0f * Hover;
			Shown.w -= 2.0f * Hover;
			CCNeon::DrawGlass(Shown, CCNeon::Scaled(5.0f, Shown), Tint, 0.12f + 1.1f * Hover, 0.62f + 0.2f * Hover);
			// a lit bar on the left grows when the mouse is over the button
			{
				CUIRect Bar = Shown;
				Bar.x += 3.0f;
				Bar.w = 1.6f;
				Bar.h = (Shown.h - 6.0f) * (0.25f + 0.75f * Hover);
				Bar.y = Shown.y + (Shown.h - Bar.h) / 2.0f;
				CCNeon::SoftGlow(Bar, 3.0f, Tint.WithAlpha(0.5f * Hover));
				Bar.Draw(CCNeon::Lerp(CCNeon::TEXT_DIM, Tint, Hover), IGraphics::CORNER_ALL, 0.8f);
			}
			CUIRect IconRect, TextRect;
			Shown.VSplitLeft(NavH + 2.0f, &IconRect, &TextRect);
			IconRect.x += 3.0f;
			H.Icon(IconRect, aNav[i].m_pIcon, 7.5f, CCNeon::Lerp(CCNeon::TEXT_SUB, Exit ? ColorRGBA(1.0f, 0.5f, 0.55f, 1.0f) : CCNeon::ACCENT_TEXT, Hover));
			H.Label(TextRect, CCStyle::Upper(aNav[i].m_pLabel).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, Hover));
			if(Ui()->DoButtonLogic(&s_aNav[i], 0, &Row, BUTTONFLAG_LEFT))
			{
				if(Exit)
					m_CcHubQuitRequest = true;
				else
					m_CcHubMenuAction = aNav[i].m_Action;
			}
		}

		// the server the lobby plays on
		Col.HSplitBottom(ServerH, &Col, &ServerRect);
		{
			static CButtonContainer s_ServerButton;
			const bool CanPick = IsLeader && !Launching && !Picking;
			const float Hover = CanPick ? Ui()->HoverAnim(&s_ServerButton) : 0.0f;
			const bool HasServer = Lobby.HasServer();
			const float Hint = !HasServer && IsLeader ? 0.5f + 0.5f * std::sin(Time * 3.0f) : 0.0f;
			CCNeon::DrawGlass(ServerRect, CCNeon::Scaled(6.0f, ServerRect), CCNeon::NEON, 0.35f + 0.9f * Hover + 0.9f * Hint, 0.7f);
			CUIRect Text, IconRect, Caption;
			ServerRect.Margin(6.0f, &Text);
			Text.VSplitRight(10.0f, &Text, &IconRect);
			Text.HSplitTop(7.5f, &Caption, &Text);
			H.Label(Caption, CCStyle::Upper(Localize("Server")).c_str(), 6.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			H.Label(Text, HasServer ? Lobby.ServerName() : (IsLeader ? Localize("Choose a server") : Localize("The leader has not chosen yet")), 9.0f, TEXTALIGN_ML, HasServer ? CCNeon::TEXT : CCNeon::ACCENT_TEXT);
			H.Icon(IconRect, IsLeader ? FontIcon::CHEVRON_RIGHT : FontIcon::LOCK, 7.0f, CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, Hover));
			if(CanPick && Ui()->DoButtonLogic(&s_ServerButton, 0, &ServerRect, BUTTONFLAG_LEFT))
			{
				m_CcLobbyPicking = true;
				m_CcLobbyPickAsked = false;
				m_CcEmoteOpen = false;
			}
		}
	}
	if(WantsPlay)
	{
		// nobody is with you: the button opens the list of servers; with friends in the lobby it starts the game
		const bool Alone = !Lobby.InLobby() || Lobby.Members().size() <= 1;
		if(g_Config.m_CcLobbySmartPlay && Alone)
			m_CcHubMenuAction = 0;
		else if(Lobby.CanPlay())
			Lobby.Play();
		else if(!Lobby.HasServer())
		{
			m_CcLobbyPicking = true;
			m_CcLobbyPickAsked = false;
			m_CcEmoteOpen = false;
		}
	}

	// =====================================================================
	// the right column
	// =====================================================================
	{
		constexpr float StatusH = 46.0f;
		CUIRect Col = Right, StatusRect;
		Col.HSplitBottom(StatusH, &Col, &StatusRect);
		Col.HSplitBottom(8.0f, &Col, nullptr);
		RenderCcStatusCard(StatusRect);

		if(!Enabled)
		{
			CCNeon::DrawGlass(Col, CCNeon::Scaled(8.0f, Col), CCNeon::NEON, 0.6f, 0.72f);
			CUIRect Body, Line;
			Col.Margin(9.0f, &Body);
			Body.HSplitTop(12.0f, &Line, &Body);
			H.Label(Line, CCStyle::Upper(Localize("The lobby is off")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
			Body.HSplitTop(4.0f, nullptr, &Body);
			CUIRect Text;
			Body.HSplitTop(std::min(Body.h - 22.0f, 74.0f), &Text, &Body);
			H.Wrapped(Text, Localize("Turn it on to invite friends and start a game together. Your nickname is then shared with other Cr1stal Client players."), 8.0f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
			CUIRect OnButton;
			Body.HSplitTop(18.0f, &OnButton, &Body);
			static CButtonContainer s_TurnOn;
			const bool Clicked = H.Button(&s_TurnOn, OnButton, true);
			H.Label(OnButton, Localize("Turn on"), 9.5f, TEXTALIGN_MC, CCNeon::TEXT);
			if(Clicked)
			{
				g_Config.m_CcLobby = 1;
				g_Config.m_CcSharePresence = 1;
			}
		}
		else
		{
			const int Invites = (int)Lobby.Invites().size();
			const float InvitesH = Invites == 0 ? 40.0f : 24.0f + std::min(Invites, 2) * 32.0f;
			CUIRect FriendsRect, InvitesRect;
			Col.HSplitBottom(InvitesH, &FriendsRect, &InvitesRect);
			FriendsRect.HSplitBottom(8.0f, &FriendsRect, nullptr);
			RenderCcFriends(FriendsRect);
			RenderCcInvites(InvitesRect);
		}
	}

	// =====================================================================
	// the stage
	// =====================================================================
	// the top: the lobby and the way out of it
	{
		char aTitle[64];
		if(Lobby.InLobby())
			str_format(aTitle, sizeof(aTitle), "%s  %d/%d", CCStyle::Upper(Localize("Lobby")).c_str(), (int)vPeople.size(), CCLobby::MAX_MEMBERS);
		else
			str_copy(aTitle, CCStyle::Upper(Localize("Lobby")).c_str());
		const float TitleW = TextRender()->TextWidth(8.5f, aTitle) + 18.0f;
		const float LeaveW = Lobby.InLobby() ? 46.0f : 0.0f;
		CUIRect Pill;
		Pill.w = TitleW + (LeaveW > 0.0f ? LeaveW + 4.0f : 0.0f);
		Pill.h = TopRow.h;
		Pill.x = TopRow.x + (TopRow.w - Pill.w) / 2.0f;
		Pill.y = TopRow.y;
		CCNeon::DrawGlass(Pill, Pill.h / 2.0f, CCNeon::NEON, 0.5f, 0.7f);
		CUIRect Title = Pill;
		Title.w = TitleW;
		H.Label(Title, aTitle, 8.5f, TEXTALIGN_MC, CCNeon::TEXT);
		if(Lobby.InLobby())
		{
			CUIRect LeaveRect = Pill;
			LeaveRect.x = Pill.x + TitleW;
			LeaveRect.w = LeaveW;
			LeaveRect.Margin(2.0f, &LeaveRect);
			static CButtonContainer s_LeaveButton;
			const bool Clicked = H.Button(&s_LeaveButton, LeaveRect, false, !Launching);
			H.Label(LeaveRect, Localize("Leave"), 8.0f, TEXTALIGN_MC, Launching ? CCNeon::TEXT_DIM : CCNeon::TEXT);
			if(Clicked)
				Lobby.Leave();
		}
	}

	// ---- the pads ----
	// the lights of the pads may reach a little into the gaps between the columns
	{
		CUIRect ClipRect = Center;
		ClipRect.x -= ColumnGap * 0.8f;
		ClipRect.w += ColumnGap * 1.6f;
		Ui()->ClipEnable(&ClipRect);
	}
	{
		SSlot aSlots[CCLobby::MAX_MEMBERS];
		for(int i = 0; i < CCLobby::MAX_MEMBERS; i++)
		{
			aSlots[i].m_Radius = Rc * s_aShapes[i].m_Scale;
			aSlots[i].m_Depth = (float)s_aShapes[i].m_Depth;
			aSlots[i].m_Center = vec2(Cx + s_aShapes[i].m_X * Rc, CenterY - s_aShapes[i].m_Rise * Rc);
		}

		static CButtonContainer s_aEmptyPads[CCLobby::MAX_MEMBERS];
		static float s_aShow[CCLobby::MAX_MEMBERS] = {1.0f, 1.0f, 1.0f, 0.0f, 0.0f};
		// the back ones first, so the front ones are over them
		for(int Pass = 2; Pass >= 0; Pass--)
		{
			for(int i = 0; i < CCLobby::MAX_MEMBERS; i++)
			{
				if(s_aShapes[i].m_Depth != Pass)
					continue;
				const bool Occupied = i < (int)vPeople.size();
				const bool Shown = i < Visible;
				s_aShow[i] += ((Shown ? 1.0f : 0.0f) - s_aShow[i]) * std::clamp(Frame * 8.0f, 0.0f, 1.0f);
				if(s_aShow[i] < 0.02f && !Shown)
					continue;
				const SSlot &Slot = aSlots[i];
				const float Appear = std::clamp(s_aShow[i], 0.0f, 1.0f);
				const vec2 C(Slot.m_Center.x, Slot.m_Center.y + (1.0f - Appear) * 8.0f);
				const float Radius = Slot.m_Radius * (0.85f + 0.15f * Appear);
				const vec2 RadiusV(Radius, Radius * 0.34f);
				const float Thick = RadiusV.y * 0.55f;
				const CCLobby::SMember *pMember = Occupied ? &vPeople[i] : nullptr;
				const bool IsSelf = Occupied && i == 0;

				if(Occupied)
				{
					CCCosmetics::SStand Stand;
					Stand.m_Center = C;
					Stand.m_Radius = Radius;
					Stand.m_pSkin = pMember->m_Skin.c_str();
					Stand.m_Custom = pMember->m_Custom;
					Stand.m_Body = pMember->m_Body;
					Stand.m_Feet = pMember->m_Feet;
					Stand.m_pName = pMember->m_Name.c_str();
					Stand.m_pPad = pMember->m_Pad.c_str();
					Stand.m_pPlate = pMember->m_Plate.c_str();
					Stand.m_pTitle = pMember->m_Title.c_str();
					Stand.m_pHat = pMember->m_Hat.c_str();
					Stand.m_pFace = pMember->m_Face.c_str();
					Stand.m_pAcc = pMember->m_Acc.c_str();
					Stand.m_pEmote = pMember->m_Emote.c_str();
					Stand.m_Self = IsSelf;
					Stand.m_Leader = pMember->m_Leader;
					Stand.m_Happy = Launching;
					Stand.m_Look = Ui()->MousePos();
					Stand.m_Depth = Slot.m_Depth;
					Stand.m_PlateAbove = true;
					Stand.m_Number = i + 1;
					Stand.m_Energy = IsSelf ? 1.0f : 0.8f;
					Stand.m_Seed = i;
					if(Launching)
					{
						Stand.m_pStatus = Localize("Ready");
						Stand.m_StatusColor = ColorRGBA(0.38f, 0.93f, 0.5f, 1.0f);
					}
					else if(Lobby.InLobby() && pMember->m_Leader)
						Stand.m_pStatus = Localize("Leader");
					else if(Lobby.InLobby())
						Stand.m_pStatus = Localize("Ready");
					else
						Stand.m_pStatus = IsSelf ? Localize("Ready") : "";
					if(Stand.m_pStatus[0] && str_comp(Stand.m_pStatus, Localize("Leader")) == 0)
						Stand.m_StatusColor = CCNeon::ACCENT_TEXT;

					// everybody plays the emote now and then, you also when you click your tee or an emote
					const float EmoteLength = CCCosmetics::EmoteLength(Stand.m_pEmote);
					if(IsSelf)
					{
						float T = Time - m_CcSelfEmoteStart;
						if(T < 0.0f || T > EmoteLength + 7.0f)
						{
							m_CcSelfEmoteStart = Time;
							T = 0.0f;
						}
						Stand.m_EmoteT = T;
						static CButtonContainer s_SelfTee;
						CUIRect TeeHit;
						TeeHit.x = C.x - Radius;
						TeeHit.y = C.y - Radius * 1.7f;
						TeeHit.w = Radius * 2.0f;
						TeeHit.h = Radius * 1.7f;
						if(!Picking && !m_CcEmoteOpen && Ui()->DoButtonLogic(&s_SelfTee, 0, &TeeHit, BUTTONFLAG_LEFT))
							m_CcSelfEmoteStart = Time;
					}
					else
					{
						const float Period = EmoteLength + 6.0f + i * 1.3f;
						const float T = std::fmod(Time + i * 2.9f, Period);
						Stand.m_EmoteT = T < EmoteLength ? T : -1.0f;
					}
					RenderCcStand(Stand);
				}
				else if(Enabled)
				{
					// an empty pad: quiet, with a plus to invite somebody
					CUIRect Hit;
					Hit.x = C.x - RadiusV.x;
					Hit.y = C.y - RadiusV.y - 12.0f;
					Hit.w = RadiusV.x * 2.0f;
					Hit.h = RadiusV.y * 2.0f + 18.0f;
					const float Hover = Ui()->HoverAnim(&s_aEmptyPads[i]);
					const bool Clicked = Ready && !Picking && !m_CcEmoteOpen && Ui()->DoButtonLogic(&s_aEmptyPads[i], 0, &Hit, BUTTONFLAG_LEFT);
					const ColorRGBA Edge = CCNeon::Lerp(CCNeon::Rgb(0xB5A9E0), CCNeon::Rgb(0xFF7C9E), Hover);
					CCCosmetics::DrawEllipseGlow(Graphics(), vec2(C.x, C.y + Thick * 0.5f), RadiusV, Edge, (0.55f + 1.1f * Hover) * Appear);
					CCCosmetics::DrawPadLife(Graphics(), C, RadiusV, Edge, Time, 0.35f + 0.6f * Hover, i, false);
					const ColorRGBA Side = CCNeon::Rgb(0x0A0710);
					CCCosmetics::DrawEllipse(Graphics(), vec2(C.x, C.y + Thick), RadiusV, 0.0f, Side);
					{
						CUIRect Band;
						Band.x = C.x - RadiusV.x;
						Band.y = C.y;
						Band.w = RadiusV.x * 2.0f;
						Band.h = Thick;
						Band.Draw4(Edge.WithAlpha(0.22f), Edge.WithAlpha(0.22f), Side, Side, IGraphics::CORNER_NONE, 0.0f);
					}
					CCCosmetics::DrawEllipseRing(Graphics(), vec2(C.x, C.y + Thick), RadiusV, 0.7f, Edge.WithAlpha(0.35f));
					CCCosmetics::DrawEllipse(Graphics(), C, RadiusV, 0.0f, CCNeon::Rgb(0x17121E));
					CCCosmetics::DrawEllipseRing(Graphics(), C, vec2(RadiusV.x * 1.01f, RadiusV.y * 1.01f), std::max(2.0f, Radius * 0.05f), Edge.WithAlpha(0.18f + 0.2f * Hover));
					CCCosmetics::DrawEllipseRing(Graphics(), C, RadiusV, std::max(1.0f, Radius * 0.025f), Edge.WithAlpha(0.5f + 0.5f * Hover));
					CCCosmetics::DrawEllipseRing(Graphics(), C, vec2(RadiusV.x * 0.72f, RadiusV.y * 0.72f), 0.5f, Edge.WithAlpha(0.2f));
					CCCosmetics::DrawPadLife(Graphics(), C, RadiusV, Edge, Time, 0.35f + 0.6f * Hover, i, true);

					// the plus floats over the pad
					const float PlusD = std::clamp(Radius * 0.62f, 9.0f, 22.0f) * (1.0f + 0.1f * Hover);
					const vec2 PlusC(C.x, C.y - PlusD * 0.95f - RadiusV.y * 0.4f + std::sin(Time * 2.0f + i) * 1.1f);
					CCCosmetics::DrawGlowDot(Graphics(), PlusC, PlusD * 2.8f, CCNeon::NEON.WithAlpha(0.28f + 0.4f * Hover));
					CCCosmetics::DrawEllipse(Graphics(), PlusC, vec2(PlusD / 2.0f, PlusD / 2.0f), 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1C1426), CCNeon::ACCENT, Hover));
					CCCosmetics::DrawEllipseRing(Graphics(), PlusC, vec2(PlusD / 2.0f, PlusD / 2.0f), 0.9f, CCNeon::Lerp(CCNeon::Rgb(0xE8D9F5, 0.8f), CCNeon::Rgb(0xFFC2D2), Hover));
					CUIRect PlusRect;
					PlusRect.x = PlusC.x - PlusD / 2.0f;
					PlusRect.y = PlusC.y - PlusD / 2.0f;
					PlusRect.w = PlusD;
					PlusRect.h = PlusD;
					H.Icon(PlusRect, FontIcon::PLUS, PlusD * 0.5f, CCNeon::TEXT);
					if(Clicked)
					{
						m_CcFocusInvite = true;
						m_CcInviteFlash = Time;
					}
				}
			}
		}
	}

	// ---- under the pads: the emotes, the locker and what is going on ----
	{
		const float CenterX = Center.x + Center.w / 2.0f;
		CUIRect Buttons = BottomRow;
		Buttons.h = 16.0f;
		struct SPill
		{
			const char *m_pLabel;
			const char *m_pIcon;
		};
		const SPill aPills[2] = {{Localize("Emotes"), FontIcon::HEART}, {Localize("Locker"), FontIcon::STAR}};
		float aW[2];
		for(int i = 0; i < 2; i++)
			aW[i] = TextRender()->TextWidth(8.0f, CCStyle::Upper(aPills[i].m_pLabel).c_str()) + 28.0f;
		float X = CenterX - (aW[0] + aW[1] + 6.0f) / 2.0f;
		static CButtonContainer s_aPills[2];
		for(int i = 0; i < 2; i++)
		{
			CUIRect Pill;
			Pill.x = X;
			Pill.y = Buttons.y;
			Pill.w = aW[i];
			Pill.h = Buttons.h;
			X += aW[i] + 6.0f;
			const bool Open = i == 0 && m_CcEmoteOpen;
			const float Hover = Ui()->HoverAnim(&s_aPills[i]);
			const bool Active = !Picking && !Launching;
			CCNeon::DrawGlass(Pill, Pill.h / 2.0f, CCNeon::NEON, 0.3f + 1.0f * Hover + (Open ? 0.9f : 0.0f), 0.66f + 0.2f * Hover);
			CUIRect IconRect, TextRect;
			Pill.VSplitLeft(Pill.h + 2.0f, &IconRect, &TextRect);
			IconRect.x += 3.0f;
			H.Icon(IconRect, aPills[i].m_pIcon, 7.5f, CCNeon::Lerp(CCNeon::ACCENT_TEXT, CCNeon::TEXT, Hover));
			H.Label(TextRect, CCStyle::Upper(aPills[i].m_pLabel).c_str(), 8.0f, TEXTALIGN_ML, CCNeon::Lerp(CCNeon::TEXT_SUB, CCNeon::TEXT, std::max(Hover, Open ? 1.0f : 0.0f)));
			if(Active && Ui()->DoButtonLogic(&s_aPills[i], 0, &Pill, BUTTONFLAG_LEFT))
			{
				if(i == 0)
				{
					m_CcEmoteOpen = !m_CcEmoteOpen;
					m_CcEmoteOpenedAt = Time;
				}
				else
				{
					m_CcEmoteOpen = false;
					m_CcHubTab = HUB_TAB_LOCKER;
				}
			}
		}

		// what is going on
		char aStatus[160];
		ColorRGBA StatusColor = CCNeon::TEXT_DIM;
		if(!Enabled)
			str_copy(aStatus, Localize("The lobby is off"));
		else if(!Ready)
			str_copy(aStatus, Localize("Connecting to the lobby service..."));
		else if(Launching)
		{
			str_copy(aStatus, Localize("Joining the server together..."));
			StatusColor = CCNeon::ACCENT_TEXT;
		}
		else if(!IsLeader)
			str_format(aStatus, sizeof(aStatus), Localize("Waiting for %s to press play"), Lobby.LeaderName());
		else if(vPeople.size() > 1)
			str_format(aStatus, sizeof(aStatus), Localize("%d players will join one locked team"), (int)vPeople.size());
		else
			str_copy(aStatus, Localize("Invite friends with a plus, then press play"));
		CUIRect StatusRect = BottomRow;
		StatusRect.HSplitTop(Buttons.h + 4.0f, nullptr, &StatusRect);
		H.Label(StatusRect, aStatus, 8.0f, TEXTALIGN_MC, StatusColor);
	}

	// the emotes open over the lower part of the stage
	if(m_CcEmoteOpen && !Picking)
	{
		CUIRect Panel;
		Panel.w = std::min(Center.w, 250.0f);
		Panel.h = std::min(Center.h - 40.0f, 104.0f);
		Panel.x = Center.x + (Center.w - Panel.w) / 2.0f;
		Panel.y = BottomRow.y - 4.0f - Panel.h;
		RenderCcEmotePanel(Panel);
	}
	Ui()->ClipDisable();

	// the list of servers covers the stage
	if(Picking)
	{
		CUIRect Over = Center;
		Over.HMargin(0.0f, &Over);
		RenderCcServerPicker(Over);
	}
}

// ---------------------------------------------------------------------------
// the emotes of your tee, a tap plays one and wears it
// ---------------------------------------------------------------------------

void CMenus::RenderCcEmotePanel(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	CCNeon::DrawGlass(View, CCNeon::Scaled(8.0f, View), CCNeon::NEON, 1.0f, 0.9f);

	CUIRect Body, Head;
	View.Margin(8.0f, &Body);
	Body.HSplitTop(11.0f, &Head, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);
	CUIRect Close;
	Head.VSplitRight(11.0f, &Head, &Close);
	H.Label(Head, CCStyle::Upper(Localize("Emotes")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
	static CButtonContainer s_CloseButton;
	if(Ui()->DoButtonLogic(&s_CloseButton, 0, &Close, BUTTONFLAG_LEFT))
		m_CcEmoteOpen = false;
	H.Icon(Close, FontIcon::XMARK, 7.0f, Ui()->HotItem() == &s_CloseButton ? CCNeon::TEXT : CCNeon::TEXT_SUB);

	// a line under the tiles: the name of the one under the mouse and how it is unlocked
	CUIRect Info;
	Body.HSplitBottom(9.0f, &Body, &Info);
	Body.HSplitBottom(3.0f, &Body, nullptr);

	const CCSeason::SItem *apItems[48];
	int NumItems = 0;
	for(int i = 0; i < CCSeason::NumItems() && NumItems < 48; i++)
		if(CCSeason::ItemAt(i).m_Cat == CCSeason::CAT_EMOTE)
			apItems[NumItems++] = &CCSeason::ItemAt(i);

	const float Tile = std::clamp(Body.h, 22.0f, 34.0f);
	const int PerRow = std::max(1, (int)((Body.w + 4.0f) / (Tile + 4.0f)));
	static CButtonContainer s_aTiles[48];
	const CCSeason::SItem *pHovered = nullptr;
	for(int i = 0; i < NumItems; i++)
	{
		const int Row = i / PerRow, Col = i % PerRow;
		CUIRect Cell;
		Cell.x = Body.x + Col * (Tile + 4.0f);
		Cell.y = Body.y + Row * (Tile + 4.0f);
		Cell.w = Tile;
		Cell.h = Tile;
		if(Cell.y + Cell.h > Body.y + Body.h + 0.5f)
			break;
		const CCSeason::SItem &Item = *apItems[i];
		const bool Owned = Season.Owned(Item);
		const bool Worn = str_comp(Season.Equipped(CCSeason::CAT_EMOTE), Item.m_pId) == 0;
		const float Hover = Ui()->HoverAnim(&s_aTiles[i]);
		const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
		const float R = CCNeon::Scaled(5.0f, Cell);
		if(Worn || Hover > 0.0f)
			CCNeon::SoftGlow(Cell, 5.0f, Rare.WithAlpha((Worn ? 0.5f : 0.3f * Hover) * (Owned ? 1.0f : 0.5f)));
		CCNeon::DrawFramed(Cell, CCNeon::Lerp(CCNeon::Rgb(0x120C1A), Rare, Worn ? 0.22f : 0.08f * (1.0f + Hover)), Owned ? Rare.WithAlpha(Worn ? 0.95f : 0.5f + 0.4f * Hover) : CCNeon::LINE, R);
		CUIRect Icon;
		Cell.Margin(3.0f, &Icon);
		CcDrawItemIcon(Graphics(), GameClient(), H, Item, Icon, Time, !Owned);
		if(!Owned)
			H.Icon(Cell, FontIcon::LOCK, 7.0f, CCNeon::TEXT.WithAlpha(0.75f));
		if(Ui()->DoButtonLogic(&s_aTiles[i], 0, &Cell, BUTTONFLAG_LEFT) && Owned)
		{
			Season.Equip(CCSeason::CAT_EMOTE, Item.m_pId);
			m_CcSelfEmoteStart = Time;
		}
		if(Ui()->HotItem() == &s_aTiles[i])
			pHovered = &Item;
	}

	char aInfo[160] = "";
	ColorRGBA InfoColor = CCNeon::TEXT_DIM;
	if(pHovered)
	{
		char aUnlock[64];
		Season.UnlockText(*pHovered, aUnlock, sizeof(aUnlock));
		if(Season.Owned(*pHovered))
			str_copy(aInfo, Localize(pHovered->m_pName));
		else
			str_format(aInfo, sizeof(aInfo), "%s - %s", Localize(pHovered->m_pName), aUnlock);
		InfoColor = CCSeason::RarityColor(pHovered->m_Rarity);
	}
	else
		str_copy(aInfo, Localize("Tap an emote to play it and wear it"));
	H.Label(Info, aInfo, 7.5f, TEXTALIGN_MC, InfoColor);

	// a click anywhere else closes the panel
	if(Time - m_CcEmoteOpenedAt > 0.2f && Ui()->MouseButtonClicked(0) && !Ui()->MouseHovered(&View))
		m_CcEmoteOpen = false;
}

// ---------------------------------------------------------------------------
// the list of servers the lobby can play on
// ---------------------------------------------------------------------------

void CMenus::RenderCcServerPicker(CUIRect Over)
{
	CCLobby &Lobby = GameClient()->m_CLobby;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	static CLineInput s_ServerSearchInput(m_aCcLobbyServerSearch, sizeof(m_aCcLobbyServerSearch));
	s_ServerSearchInput.SetEmptyText(Localize("Search a server"));
	const auto Label = [&](const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color) {
		H.Label(Rect, pText, Size, Align, Color);
	};
	const auto IconLabel = [&](const CUIRect &Rect, const char *pIcon, float Size, ColorRGBA Color) {
		H.Icon(Rect, pIcon, Size, Color);
	};
	const auto DoButton = [&](CButtonContainer *pId, const CUIRect &Rect, bool Primary, bool Active) {
		return H.Button(pId, Rect, Primary, Active);
	};
	// the card hides the pads behind it
	{
		const CCNeon::CExactRounding Exact;
		Over.Draw(ColorRGBA(0.02f, 0.01f, 0.04f, 0.55f), IGraphics::CORNER_ALL, 10.0f);
	}
	CUIRect Card = Over;
	Card.Margin(4.0f, &Card);
	CCNeon::DrawGlass(Card, CCNeon::Scaled(8.0f, Card), CCNeon::NEON, 1.0f, 0.93f);
	Over = Card;
	CUIRect Body, Top;
	Over.Margin(8.0f, &Body);
	Body.HSplitTop(16.0f, &Top, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);

	CUIRect Close, Refresh;
	Top.VSplitRight(16.0f, &Top, &Close);
	Top.VSplitRight(20.0f, &Top, &Refresh);
	Label(Top, CCStyle::Upper(Localize("Choose a server")).c_str(), 10.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
	static CButtonContainer s_CloseButton, s_RefreshButton;
	Refresh.VSplitLeft(16.0f, &Refresh, nullptr);
	if(DoButton(&s_RefreshButton, Refresh, false, true))
	{
		ServerBrowser()->Refresh(IServerBrowser::TYPE_INTERNET, true);
		m_CcLobbyPickAsked = true;
	}
	IconLabel(Refresh, FontIcon::ARROWS_ROTATE, 7.5f, CCNeon::TEXT);
	if(DoButton(&s_CloseButton, Close, false, true))
		m_CcLobbyPicking = false;
	IconLabel(Close, FontIcon::XMARK, 7.5f, CCNeon::TEXT);

	CUIRect Search;
	Body.HSplitTop(17.0f, &Search, &Body);
	Body.HSplitTop(5.0f, nullptr, &Body);
	Ui()->DoClearableEditBox(&s_ServerSearchInput, &Search, 9.5f);

	// the servers of the KoG community, the fullest first
	std::vector<const CServerInfo *> vpServers;
	const char *pSearch = m_aCcLobbyServerSearch;
	for(int i = 0; i < ServerBrowser()->NumServers(); i++)
	{
		const CServerInfo *pInfo = ServerBrowser()->Get(i);
		if(str_comp(pInfo->m_aCommunityId, "kog") != 0)
			continue;
		if(pSearch[0] && !str_find_nocase(pInfo->m_aName, pSearch) && !str_find_nocase(pInfo->m_aMap, pSearch))
			continue;
		vpServers.push_back(pInfo);
	}
	std::stable_sort(vpServers.begin(), vpServers.end(), [](const CServerInfo *pA, const CServerInfo *pB) {
		if(pA->m_NumPlayers != pB->m_NumPlayers)
			return pA->m_NumPlayers > pB->m_NumPlayers;
		return str_comp(pA->m_aName, pB->m_aName) < 0;
	});
	if(vpServers.empty() && !m_CcLobbyPickAsked && !ServerBrowser()->IsRefreshing())
	{
		ServerBrowser()->Refresh(IServerBrowser::TYPE_INTERNET);
		m_CcLobbyPickAsked = true;
	}

	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = 40.0f;
	s_ScrollRegion.Begin(&Body, &ScrollParams);
	static std::vector<CButtonContainer> s_vServerButtons;
	s_vServerButtons.resize(std::max(s_vServerButtons.size(), vpServers.size()));
	char aCurrent[128];
	str_copy(aCurrent, g_Config.m_CcLobbyServer);
	for(size_t i = 0; i < vpServers.size(); i++)
	{
		const CServerInfo *pInfo = vpServers[i];
		CUIRect Row;
		Body.HSplitTop(21.0f, &Row, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		if(!s_ScrollRegion.AddRect(Row))
			continue;
		char aFirst[128];
		str_copy(aFirst, pInfo->m_aAddress);
		char *pSpace = const_cast<char *>(str_find(aFirst, " "));
		if(pSpace)
			*pSpace = '\0';
		const bool Selected = str_comp(aFirst, aCurrent) == 0;
		const float Hover = Ui()->HoverAnim(&s_vServerButtons[i]);
		if(Selected)
			CCNeon::DrawSelected(Row, 4.0f);
		else
			CCNeon::DrawFramed(Row, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::HOVER, Hover), CCNeon::LINE, CCNeon::Scaled(4.0f, Row));
		if(Ui()->DoButtonLogic(&s_vServerButtons[i], 0, &Row, BUTTONFLAG_LEFT))
		{
			Lobby.SetServer(pInfo->m_aAddress, pInfo->m_aName);
			m_CcLobbyPicking = false;
		}
		CUIRect Left, Right, Line;
		Row.VMargin(6.0f, &Row);
		Row.VSplitRight(46.0f, &Left, &Right);
		Left.HSplitTop(11.0f, &Line, &Left);
		Label(Line, pInfo->m_aName, 9.5f, TEXTALIGN_ML, CCNeon::TEXT);
		Label(Left, pInfo->m_aMap, 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		char aBuf[32];
		Right.HSplitTop(11.0f, &Line, &Right);
		str_format(aBuf, sizeof(aBuf), "%d/%d", pInfo->m_NumPlayers, pInfo->m_MaxPlayers);
		Label(Line, aBuf, 9.0f, TEXTALIGN_MR, CCNeon::TEXT);
		if(pInfo->m_Latency > 0)
		{
			str_format(aBuf, sizeof(aBuf), "%d ms", pInfo->m_Latency);
			Label(Right, aBuf, 7.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		}
	}
	if(vpServers.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(30.0f, &Empty, &Body);
		Label(Empty, ServerBrowser()->IsRefreshing() || ServerBrowser()->IsGettingServerlist() ? Localize("Loading servers...") : Localize("No servers found"), 9.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	s_ScrollRegion.End();

}
