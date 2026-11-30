/* Cr1stal Client: lobby page, your team stands on pads and starts together. Based on DDNet, see licence.txt. */
#include "cclient_lobby.h"
#include "cclient_neon.h"
#include "cclient_style.h"
#include "menus.h"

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

// A filled ellipse or a ring (InnerScale > 0) made of quads. Everything on this page is geometry,
// so it stays sharp at any resolution, also in 4K.
void DrawEllipse(IGraphics *pGraphics, vec2 Center, vec2 Radius, float InnerScale, ColorRGBA Color)
{
	if(Color.a <= 0.0f || Radius.x <= 0.0f || Radius.y <= 0.0f)
		return;
	constexpr int MAX_SEGMENTS = 96;
	const int Segments = std::clamp((int)(Radius.x * 3.0f), 48, MAX_SEGMENTS);
	IGraphics::CFreeformItem aItems[MAX_SEGMENTS];
	for(int i = 0; i < Segments; i++)
	{
		const float A0 = 2.0f * pi * i / Segments;
		const float A1 = 2.0f * pi * (i + 1) / Segments;
		const vec2 Dir0(std::cos(A0), std::sin(A0));
		const vec2 Dir1(std::cos(A1), std::sin(A1));
		const vec2 Outer0 = Center + vec2(Dir0.x * Radius.x, Dir0.y * Radius.y);
		const vec2 Outer1 = Center + vec2(Dir1.x * Radius.x, Dir1.y * Radius.y);
		const vec2 Inner0 = Center + vec2(Dir0.x * Radius.x * InnerScale, Dir0.y * Radius.y * InnerScale);
		const vec2 Inner1 = Center + vec2(Dir1.x * Radius.x * InnerScale, Dir1.y * Radius.y * InnerScale);
		aItems[i] = IGraphics::CFreeformItem(Inner0, Outer0, Inner1, Outer1);
	}
	pGraphics->TextureClear();
	pGraphics->QuadsBegin();
	pGraphics->SetColor(Color);
	pGraphics->QuadsDrawFreeform(aItems, Segments);
	pGraphics->QuadsEnd();
}

void DrawEllipseRing(IGraphics *pGraphics, vec2 Center, vec2 Radius, float Thickness, ColorRGBA Color)
{
	DrawEllipse(pGraphics, Center, Radius, std::clamp(1.0f - Thickness / Radius.x, 0.0f, 0.99f), Color);
}

// faint copies of the shape around it, the same trick as CCNeon::Glow
void DrawEllipseGlow(IGraphics *pGraphics, vec2 Center, vec2 Radius, ColorRGBA Color, float Strength)
{
	for(int i = 7; i >= 1; i--)
	{
		const float Grow = i * 1.5f;
		DrawEllipse(pGraphics, Center, vec2(Radius.x + Grow, Radius.y + Grow * 0.45f), 0.0f, Color.WithAlpha(Color.a * Strength * 0.04f));
	}
}

struct SSlot
{
	vec2 m_Center;
	float m_Scale;
	float m_Depth; // 0 in front, 1 and 2 further back
};

} // namespace

void CMenus::RenderCcLobby(CUIRect MainView)
{
	CCLobby &Lobby = GameClient()->m_CLobby;
	Lobby.PageIsOpen();
	const bool Enabled = Lobby.Enabled();
	const bool Ready = Enabled && Lobby.Ready();
	const bool IsLeader = !Lobby.InLobby() || Lobby.IsLeader();
	const bool Launching = Lobby.Launching();

	static CLineInput s_InviteInput(m_aCcLobbyInvite, sizeof(m_aCcLobbyInvite));
	static CLineInput s_ServerSearchInput(m_aCcLobbyServerSearch, sizeof(m_aCcLobbyServerSearch));
	s_InviteInput.SetEmptyText(Localize("Nickname"));
	s_ServerSearchInput.SetEmptyText(Localize("Search a server"));

	const auto Label = [&](const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color) {
		SLabelProperties Props;
		Props.SetColor(Color);
		Props.m_MaxWidth = Rect.w;
		Props.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Rect, pText, Size, Align, Props);
	};
	const auto WrappedLabel = [&](const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color) {
		SLabelProperties Props;
		Props.SetColor(Color);
		Props.m_MaxWidth = Rect.w;
		Ui()->DoLabel(&Rect, pText, Size, Align, Props);
	};
	const auto IconLabel = [&](const CUIRect &Rect, const char *pIcon, float Size, ColorRGBA Color) {
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		TextRender()->TextColor(Color);
		Ui()->DoLabel(&Rect, pIcon, Size, TEXTALIGN_MC);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	};
	const auto Pill = [&](const CUIRect &Rect, const char *pText, float Size, ColorRGBA Color) {
		CCNeon::DrawFramed(Rect, Color.WithAlpha(0.16f), Color.WithAlpha(0.55f), Rect.h / 2.0f);
		Label(Rect, pText, Size, TEXTALIGN_MC, Color);
	};
	// a button of the new design, true when it was clicked
	const auto DoButton = [&](CButtonContainer *pId, const CUIRect &Rect, bool Primary, bool Active) {
		const bool Hot = Active && Ui()->HotItem() == pId;
		const bool Pressed = Active && Ui()->CheckActiveItem(pId);
		if(!Active)
			CCNeon::DrawFramed(Rect, CCNeon::INPUT, CCNeon::LINE, CCNeon::Scaled(5.0f, Rect));
		else if(Primary)
			CCNeon::DrawPrimary(Rect, Hot, Pressed, IGraphics::CORNER_ALL, 5.0f);
		else
			CCNeon::DrawSecondary(Rect, Hot, Pressed, IGraphics::CORNER_ALL, 5.0f);
		return Active && Ui()->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
	};
	const auto IsFriendName = [&](const char *pName) {
		IFriends *pFriends = GameClient()->Friends();
		for(int i = 0; i < pFriends->NumFriends(); i++)
		{
			const CFriendInfo *pFriend = pFriends->GetFriend(i);
			if(pFriend->m_aName[0] && str_comp(pFriend->m_aName, pName) == 0)
				return true;
		}
		return false;
	};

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
		Self.m_Leader = IsLeader;
		vPeople.push_back(Self);
		for(const CCLobby::SMember &Member : Lobby.Members())
			if(Member.m_Key != Lobby.OwnKey() && (int)vPeople.size() < CCLobby::MAX_MEMBERS)
				vPeople.push_back(Member);
	}

	MainView.Margin(14.0f, &MainView);
	CUIRect Stage, Side;
	const float SideW = std::clamp(MainView.w * 0.34f, 190.0f, 250.0f);
	MainView.VSplitRight(SideW, &Stage, &Side);
	Stage.VSplitRight(12.0f, &Stage, nullptr);

	const bool Picking = m_CcLobbyPicking && IsLeader && Enabled;
	if(!IsLeader)
		m_CcLobbyPicking = false;

	// =====================================================================
	// the stage
	// =====================================================================
	CCNeon::DrawFramed(Stage, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, Stage));
	CUIRect Inner;
	Stage.Margin(12.0f, &Inner);

	// header: title, how many are in, leave
	{
		CUIRect Head, Title;
		Inner.HSplitTop(20.0f, &Head, &Inner);
		Head.VSplitLeft(62.0f, &Title, &Head);
		Label(Title, CCStyle::Upper(Localize("Lobby")).c_str(), 15.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);

		char aCount[32];
		str_format(aCount, sizeof(aCount), "%d/%d", (int)vPeople.size(), CCLobby::MAX_MEMBERS);
		CUIRect Chip;
		Head.VSplitLeft(32.0f, &Chip, &Head);
		Chip.HMargin(3.0f, &Chip);
		Pill(Chip, aCount, 8.0f, CCNeon::ACCENT_HI);

		if(Lobby.InLobby())
		{
			Head.VSplitLeft(6.0f, nullptr, &Head);
			CUIRect Role;
			Head.VSplitLeft(52.0f, &Role, &Head);
			Role.HMargin(3.0f, &Role);
			Pill(Role, Lobby.IsLeader() ? Localize("Leader") : Localize("Member"), 7.5f, Lobby.IsLeader() ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);

			CUIRect LeaveRect;
			Head.VSplitRight(56.0f, &Head, &LeaveRect);
			LeaveRect.HMargin(1.0f, &LeaveRect);
			static CButtonContainer s_LeaveButton;
			const bool Clicked = DoButton(&s_LeaveButton, LeaveRect, false, !Launching);
			Label(LeaveRect, Localize("Leave"), 9.0f, TEXTALIGN_MC, Launching ? CCNeon::TEXT_DIM : CCNeon::TEXT);
			if(Clicked)
				Lobby.Leave();
		}
	}

	// bottom block: status, server, play
	constexpr float StatusH = 11.0f;
	constexpr float ServerH = 26.0f;
	constexpr float PlayH = 38.0f;
	const float BottomH = StatusH + 4.0f + ServerH + 6.0f + PlayH;
	CUIRect Area, Bottom;
	Inner.HSplitBottom(BottomH, &Area, &Bottom);
	Area.HSplitBottom(6.0f, &Area, nullptr);
	{
		// the bottom block is a bit narrower than the stage so the button does not look stretched
		const float Wide = std::min(Bottom.w, 270.0f);
		CUIRect Centered;
		Centered.x = Bottom.x + (Bottom.w - Wide) / 2.0f;
		Centered.y = Bottom.y;
		Centered.w = Wide;
		Centered.h = Bottom.h;
		Bottom = Centered;
	}

	// ---- the pads ----
	Ui()->ClipEnable(&Stage);
	{
		const float Cx = Area.x + Area.w / 2.0f;
		constexpr float aScale[3] = {1.0f, 0.92f, 0.82f};
		const float Rx = std::clamp(Area.w / 2.0f / 4.7f, 12.0f, 38.0f);
		const float BaseY = Area.y + Area.h * 0.60f;
		float aOffset[3];
		aOffset[0] = 0.0f;
		aOffset[1] = 1.06f * Rx * (aScale[0] + aScale[1]);
		aOffset[2] = aOffset[1] + 1.06f * Rx * (aScale[1] + aScale[2]);

		// the floor under the group, a soft light with a thin edge
		{
			const vec2 FloorCenter(Cx, BaseY - 1.0f);
			const vec2 FloorRadius(std::min(Area.w * 0.48f, aOffset[2] + Rx * 1.5f), Area.h * 0.30f);
			for(int i = 0; i < 5; i++)
				DrawEllipse(Graphics(), FloorCenter, vec2(FloorRadius.x * (1.0f - i * 0.17f), FloorRadius.y * (1.0f - i * 0.17f)), 0.0f, CCNeon::NEON.WithAlpha(0.028f));
			DrawEllipseRing(Graphics(), FloorCenter, FloorRadius, 0.5f, CCNeon::NEON.WithAlpha(0.20f));
		}

		// slot order: you in the middle, then left, right, left, right
		constexpr int aSlotDepth[CCLobby::MAX_MEMBERS] = {0, 1, 1, 2, 2};
		constexpr int aSlotSide[CCLobby::MAX_MEMBERS] = {0, -1, 1, -1, 1};
		SSlot aSlots[CCLobby::MAX_MEMBERS];
		for(int i = 0; i < CCLobby::MAX_MEMBERS; i++)
		{
			const int Depth = aSlotDepth[i];
			aSlots[i].m_Scale = aScale[Depth];
			aSlots[i].m_Depth = (float)Depth;
			aSlots[i].m_Center = vec2(Cx + aSlotSide[i] * aOffset[Depth], BaseY - Depth * Area.h * 0.05f);
		}

		static CButtonContainer s_aEmptyPads[CCLobby::MAX_MEMBERS];
		// the back ones first, so the front ones are over them
		for(int Pass = 2; Pass >= 0; Pass--)
		{
			for(int i = 0; i < CCLobby::MAX_MEMBERS; i++)
			{
				if(aSlotDepth[i] != Pass)
					continue;
				const SSlot &Slot = aSlots[i];
				const bool Occupied = i < (int)vPeople.size();
				const vec2 Radius(Rx * Slot.m_Scale, Rx * Slot.m_Scale * 0.40f);
				const float Thick = Radius.y * 0.45f;
				const vec2 C = Slot.m_Center;
				const CCLobby::SMember *pMember = Occupied ? &vPeople[i] : nullptr;
				const bool IsSelf = Occupied && i == 0;

				float Hover = 0.0f;
				bool Clicked = false;
				if(!Occupied && Ready && !Picking)
				{
					CUIRect Hit;
					Hit.x = C.x - Radius.x;
					Hit.y = C.y - Radius.y - 10.0f;
					Hit.w = Radius.x * 2.0f;
					Hit.h = Radius.y * 2.0f + 16.0f;
					Hover = Ui()->HoverAnim(&s_aEmptyPads[i]);
					Clicked = Ui()->DoButtonLogic(&s_aEmptyPads[i], 0, &Hit, BUTTONFLAG_LEFT) != 0;
				}

				const ColorRGBA Edge = Occupied ? (pMember->m_Leader ? CCNeon::ACCENT_HI : CCNeon::NEON) : CCNeon::TEXT_SUB;
				const float Strength = Occupied ? (IsSelf ? 1.6f : 1.1f) : 0.25f + 1.2f * Hover;
				DrawEllipseGlow(Graphics(), C, Radius, Occupied ? CCNeon::NEON : CCNeon::TEXT_SUB, Strength);

				// the body of the pad: a flat cylinder
				const ColorRGBA Side = CCNeon::Rgb(0x0C0911);
				DrawEllipse(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.0f, Side);
				{
					CUIRect Band;
					Band.x = C.x - Radius.x;
					Band.y = C.y;
					Band.w = Radius.x * 2.0f;
					Band.h = Thick;
					Band.Draw(Side, IGraphics::CORNER_NONE, 0.0f);
				}
				DrawEllipseRing(Graphics(), vec2(C.x, C.y + Thick), Radius, 0.7f, Edge.WithAlpha(Occupied ? 0.45f : 0.12f));
				DrawEllipse(Graphics(), C, Radius, 0.0f, Occupied ? CCNeon::Lerp(CCNeon::Rgb(0x1A1322), CCNeon::ACCENT_LO, IsSelf ? 0.55f : 0.35f) : CCNeon::Rgb(0x17121E));
				DrawEllipseRing(Graphics(), C, Radius, 1.3f, Edge.WithAlpha(Occupied ? 1.0f : 0.30f + 0.5f * Hover));
				DrawEllipseRing(Graphics(), C, vec2(Radius.x * 0.72f, Radius.y * 0.72f), 0.6f, Edge.WithAlpha(Occupied ? 0.45f : 0.12f));

				if(Occupied)
				{
					// the tee stands on the pad and looks at the mouse
					CTeeRenderInfo TeeInfo;
					TeeInfo.Apply(GameClient()->m_Skins.Find(pMember->m_Skin.c_str()));
					TeeInfo.ApplyColors(pMember->m_Custom, pMember->m_Body, pMember->m_Feet);
					TeeInfo.m_Size = Rx * Slot.m_Scale * 1.35f;
					const CAnimState *pIdle = CAnimState::GetIdle();
					vec2 OffsetToMid;
					CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdle, &TeeInfo, OffsetToMid);
					const float MidY = C.y - TeeInfo.m_Size * 0.50f + Radius.y * 0.15f;
					const vec2 TeePos(C.x, MidY + OffsetToMid.y);
					vec2 Dir = Ui()->MousePos() - vec2(C.x, MidY);
					Dir = length(Dir) < 1.0f ? vec2(1.0f, 0.1f) : normalize(Dir);
					RenderTools()->RenderTee(pIdle, &TeeInfo, Launching ? EMOTE_HAPPY : EMOTE_NORMAL, Dir, TeePos);

					// the name plate
					const float NameSize = 8.5f * (0.88f + 0.12f * Slot.m_Scale);
					const float IconW = pMember->m_Leader ? 9.0f : 0.0f;
					const float PlateW = std::clamp(TextRender()->TextWidth(NameSize, pMember->m_Name.c_str()) + 12.0f + IconW, 34.0f, Radius.x * 2.5f);
					CUIRect Plate;
					Plate.w = PlateW;
					Plate.h = 12.5f;
					Plate.x = C.x - PlateW / 2.0f;
					Plate.y = C.y + Radius.y + Thick + 3.0f;
					if(IsSelf)
						CCNeon::Glow(Plate, Plate.h / 2.0f, CCNeon::NEON, 0.7f, IGraphics::CORNER_ALL, 1.0f, 3);
					CCNeon::DrawFramed(Plate, IsSelf ? ColorRGBA(CCNeon::ACCENT.r, CCNeon::ACCENT.g, CCNeon::ACCENT.b, 0.40f) : CCNeon::ELEVATED, IsSelf ? CCNeon::PRIMARY_EDGE : CCNeon::LINE, Plate.h / 2.0f);
					CUIRect NameRect = Plate;
					if(pMember->m_Leader)
					{
						CUIRect IconRect;
						NameRect.VSplitLeft(IconW + 4.0f, &IconRect, &NameRect);
						IconRect.VSplitLeft(IconRect.w - 1.0f, &IconRect, nullptr);
						IconLabel(IconRect, FontIcon::STAR, 6.0f, CCNeon::ACCENT_TEXT);
					}
					else
						NameRect.VMargin(4.0f, &NameRect);
					Label(NameRect, pMember->m_Name.c_str(), NameSize, pMember->m_Leader ? TEXTALIGN_ML : TEXTALIGN_MC, CCNeon::TEXT);
				}
				else if(Enabled)
				{
					// an empty pad: a round plus button, click it to write a nickname
					CUIRect Plus;
					Plus.w = 13.0f + 2.0f * Hover;
					Plus.h = Plus.w;
					Plus.x = C.x - Plus.w / 2.0f;
					Plus.y = C.y - Plus.h / 2.0f - Radius.y * 0.1f;
					DrawEllipseGlow(Graphics(), vec2(C.x, Plus.y + Plus.h / 2.0f), vec2(Plus.w / 2.0f, Plus.h / 2.0f), CCNeon::NEON, Hover * 1.4f);
					DrawEllipse(Graphics(), vec2(C.x, Plus.y + Plus.h / 2.0f), vec2(Plus.w / 2.0f, Plus.h / 2.0f), 0.0f, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::ACCENT, Hover));
					DrawEllipseRing(Graphics(), vec2(C.x, Plus.y + Plus.h / 2.0f), vec2(Plus.w / 2.0f, Plus.h / 2.0f), 0.6f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.18f + 0.3f * Hover));
					IconLabel(Plus, FontIcon::PLUS, 8.0f, CCNeon::TEXT);
					CUIRect Caption;
					Caption.w = Radius.x * 2.0f;
					Caption.h = 10.0f;
					Caption.x = C.x - Caption.w / 2.0f;
					Caption.y = C.y + Radius.y + Thick + 4.0f;
					Label(Caption, Localize("Invite"), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM.WithAlpha(0.6f + 0.4f * Hover));
				}
				if(Clicked)
					Ui()->SetActiveItem(&s_InviteInput);
			}
		}
	}
	Ui()->ClipDisable();

	// ---- status line, server and play ----
	CUIRect ServerRect;
	{
		CUIRect StatusRect, PlayRect;
		Bottom.HSplitTop(StatusH, &StatusRect, &Bottom);
		Bottom.HSplitTop(4.0f, nullptr, &Bottom);
		Bottom.HSplitTop(ServerH, &ServerRect, &Bottom);
		Bottom.HSplitTop(6.0f, nullptr, &Bottom);
		PlayRect = Bottom;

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
		Label(StatusRect, aStatus, 8.5f, TEXTALIGN_MC, StatusColor);

		// server
		{
			static CButtonContainer s_ServerButton;
			const bool CanPick = IsLeader && Enabled && !Launching && !Picking;
			const bool Hot = CanPick && Ui()->HotItem() == &s_ServerButton;
			CCNeon::DrawFramed(ServerRect, Hot ? CCNeon::HOVER : CCNeon::ELEVATED, Hot ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.14f) : CCNeon::LINE, CCNeon::Scaled(6.0f, ServerRect));
			CUIRect Text, IconRect, Caption;
			ServerRect.Margin(5.0f, &Text);
			Text.VSplitRight(12.0f, &Text, &IconRect);
			Text.HSplitTop(8.0f, &Caption, &Text);
			Label(Caption, CCStyle::Upper(Localize("Server")).c_str(), 6.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			const bool HasServer = Lobby.HasServer();
			Label(Text, HasServer ? Lobby.ServerName() : (IsLeader ? Localize("Choose a server") : Localize("The leader has not chosen yet")), 10.5f, TEXTALIGN_ML, HasServer ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			IconLabel(IconRect, IsLeader ? FontIcon::CHEVRON_DOWN : FontIcon::LOCK, 8.0f, CCNeon::TEXT_SUB);
			if(CanPick && Ui()->DoButtonLogic(&s_ServerButton, 0, &ServerRect, BUTTONFLAG_LEFT))
			{
				m_CcLobbyPicking = true;
				m_CcLobbyPickAsked = false;
			}
		}

		// play
		{
			static CButtonContainer s_PlayButton;
			const bool CanPlay = Lobby.CanPlay() && !Launching && !Picking && (!Lobby.InLobby() || Ready);
			const bool Hot = CanPlay && Ui()->HotItem() == &s_PlayButton;
			const bool Pressed = CanPlay && Ui()->CheckActiveItem(&s_PlayButton);
			if(CanPlay)
				CCNeon::DrawPrimary(PlayRect, Hot, Pressed, IGraphics::CORNER_ALL, 7.0f);
			else
				CCNeon::DrawFramed(PlayRect, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::ACCENT_LO, 0.25f), CCNeon::LINE, CCNeon::Scaled(7.0f, PlayRect));
			char aPlay[96];
			if(CanPlay)
				str_copy(aPlay, CCStyle::Upper(Localize("Play", "Start menu")).c_str());
			else if(Launching)
				str_copy(aPlay, Localize("Joining..."));
			else if(!IsLeader)
				str_copy(aPlay, Localize("Waiting for the leader"));
			else if(!Lobby.HasServer())
				str_copy(aPlay, Localize("Choose a server"));
			else
				str_copy(aPlay, CCStyle::Upper(Localize("Play", "Start menu")).c_str());
			CUIRect TextRect = PlayRect;
			if(CanPlay)
			{
				CUIRect IconRect;
				const float TextW = TextRender()->TextWidth(17.0f, aPlay);
				TextRect.x = PlayRect.x + (PlayRect.w - TextW) / 2.0f + 8.0f;
				TextRect.w = TextW + 4.0f;
				IconRect.w = 14.0f;
				IconRect.h = PlayRect.h;
				IconRect.x = TextRect.x - IconRect.w - 4.0f;
				IconRect.y = PlayRect.y;
				IconLabel(IconRect, FontIcon::PLAY, 12.0f, CCNeon::TEXT);
				Label(TextRect, aPlay, 17.0f, TEXTALIGN_MC, CCNeon::TEXT);
			}
			else
				Label(PlayRect, aPlay, 11.0f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
			if(CanPlay && Ui()->DoButtonLogic(&s_PlayButton, 0, &PlayRect, BUTTONFLAG_LEFT))
				Lobby.Play();
		}
	}

	// ---- server picker, over the pads ----
	if(Picking)
	{
		CUIRect Over;
		Over.x = Inner.x;
		Over.w = Inner.w;
		Over.y = Area.y;
		Over.h = std::max(ServerRect.y + ServerRect.h - Area.y, 60.0f);
		const float R = CCNeon::Scaled(7.0f, Over);
		CCNeon::Glow(Over, R, CCNeon::NEON, 0.8f);
		CCNeon::DrawFramed(Over, CCNeon::PANEL, CCNeon::PRIMARY_EDGE.WithAlpha(0.35f), R);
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

	// =====================================================================
	// the side: invites, a nickname to invite, who is online
	// =====================================================================
	if(!Enabled)
	{
		CCNeon::DrawFramed(Side, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, Side));
		CUIRect Body, Line;
		Side.Margin(12.0f, &Body);
		Body.HSplitTop(14.0f, &Line, &Body);
		Label(Line, CCStyle::Upper(Localize("The lobby is off")).c_str(), 10.0f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		Body.HSplitTop(4.0f, nullptr, &Body);
		CUIRect Text;
		Body.HSplitTop(66.0f, &Text, &Body);
		WrappedLabel(Text, Localize("Turn it on to invite friends and start a game together. Your nickname is then shared with other Cr1stal Client players."), 8.5f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
		CUIRect OnButton;
		Body.HSplitTop(20.0f, &OnButton, &Body);
		static CButtonContainer s_TurnOn;
		const bool Clicked = DoButton(&s_TurnOn, OnButton, true, true);
		Label(OnButton, Localize("Turn on"), 10.0f, TEXTALIGN_MC, CCNeon::TEXT);
		if(Clicked)
		{
			g_Config.m_CcLobby = 1;
			g_Config.m_CcSharePresence = 1;
		}
		return;
	}

	CUIRect SideRest = Side;

	// invites
	if(!Lobby.Invites().empty())
	{
		const int Shown = std::min((int)Lobby.Invites().size(), 3);
		CUIRect Card;
		SideRest.HSplitTop(26.0f + Shown * 27.0f, &Card, &SideRest);
		SideRest.HSplitTop(8.0f, nullptr, &SideRest);
		CCNeon::Glow(Card, CCNeon::Scaled(8.0f, Card), CCNeon::NEON, 0.6f);
		CCNeon::DrawFramed(Card, CCNeon::CARD, CCNeon::PRIMARY_EDGE.WithAlpha(0.4f), CCNeon::Scaled(8.0f, Card));
		CUIRect Body, Line;
		Card.Margin(8.0f, &Body);
		Body.HSplitTop(12.0f, &Line, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		Label(Line, CCStyle::Upper(Localize("Invites")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		static CButtonContainer s_aAccept[3], s_aDecline[3];
		int Accepted = -1, Declined = -1;
		for(int i = 0; i < Shown; i++)
		{
			// the newest one first
			const int Index = (int)Lobby.Invites().size() - 1 - i;
			const CCLobby::SInvite &Invite = Lobby.Invites()[Index];
			CUIRect Row;
			Body.HSplitTop(25.0f, &Row, &Body);
			Body.HSplitTop(2.0f, nullptr, &Body);
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.04f), IGraphics::CORNER_ALL, 5.0f);
			Row.VMargin(5.0f, &Row);
			CUIRect Decline, Join, Text;
			Row.VSplitRight(16.0f, &Row, &Decline);
			Row.VSplitRight(3.0f, &Row, nullptr);
			Row.VSplitRight(34.0f, &Text, &Join);
			Text.VSplitRight(3.0f, &Text, nullptr);
			Join.HMargin(4.0f, &Join);
			Decline.HMargin(4.0f, &Decline);
			CUIRect NameLine = Text;
			NameLine.h = Text.h * 0.5f + 1.0f;
			NameLine.y = Text.y + Text.h * 0.5f - NameLine.h + 1.0f;
			CUIRect SubLine = Text;
			SubLine.y = NameLine.y + NameLine.h;
			SubLine.h = Text.h * 0.5f;
			Label(NameLine, Invite.m_FromName.c_str(), 9.5f, TEXTALIGN_BL, CCNeon::TEXT);
			Label(SubLine, Localize("invites you"), 7.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
			if(DoButton(&s_aAccept[i], Join, true, true))
				Accepted = Index;
			Label(Join, Localize("Join"), 8.0f, TEXTALIGN_MC, CCNeon::TEXT);
			if(DoButton(&s_aDecline[i], Decline, false, true))
				Declined = Index;
			IconLabel(Decline, FontIcon::XMARK, 6.5f, CCNeon::TEXT_SUB);
		}
		if(Accepted >= 0)
			Lobby.Accept(Accepted);
		else if(Declined >= 0)
			Lobby.Decline(Declined);
	}

	// invite by nickname
	{
		CUIRect Card;
		SideRest.HSplitTop(52.0f, &Card, &SideRest);
		SideRest.HSplitTop(8.0f, nullptr, &SideRest);
		CCNeon::DrawFramed(Card, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, Card));
		CUIRect Body, Line, Input, InviteRect;
		Card.Margin(8.0f, &Body);
		Body.HSplitTop(12.0f, &Line, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		Label(Line, CCStyle::Upper(Localize("Invite a player")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		Body.VSplitRight(44.0f, &Input, &InviteRect);
		Input.VSplitRight(4.0f, &Input, nullptr);
		Ui()->DoClearableEditBox(&s_InviteInput, &Input, 9.5f);

		const bool CanInvite = Ready && m_aCcLobbyInvite[0] && !Lobby.IsFull() && !Launching && str_comp(m_aCcLobbyInvite, pOwnName) != 0;
		static CButtonContainer s_InviteButton;
		bool Send = DoButton(&s_InviteButton, InviteRect, true, CanInvite);
		Label(InviteRect, Localize("Invite"), 9.0f, TEXTALIGN_MC, CanInvite ? CCNeon::TEXT : CCNeon::TEXT_DIM);
		if(CanInvite && s_InviteInput.IsActive() && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
			Send = true;
		if(Send)
		{
			Lobby.Invite(m_aCcLobbyInvite);
			s_InviteInput.Clear();
		}
	}

	// who is online right now (friends first); the box above filters it
	{
		CCNeon::DrawFramed(SideRest, CCNeon::CARD, CCNeon::LINE, CCNeon::Scaled(8.0f, SideRest));
		CUIRect Body, Line;
		SideRest.Margin(8.0f, &Body);

		std::vector<const std::string *> vpOnline;
		for(const std::string &Name : Lobby.OnlineNames())
			if(!m_aCcLobbyInvite[0] || str_find_nocase(Name.c_str(), m_aCcLobbyInvite))
				vpOnline.push_back(&Name);
		std::stable_partition(vpOnline.begin(), vpOnline.end(), [&](const std::string *pName) { return IsFriendName(pName->c_str()); });

		Body.HSplitTop(12.0f, &Line, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		char aTitle[64];
		str_format(aTitle, sizeof(aTitle), "%s  %d", CCStyle::Upper(Localize("Online")).c_str(), (int)vpOnline.size());
		Label(Line, aTitle, 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);

		static CScrollRegion s_OnlineScroll;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 30.0f;
		s_OnlineScroll.Begin(&Body, &ScrollParams);
		static std::vector<CButtonContainer> s_vInviteButtons;
		s_vInviteButtons.resize(std::max(s_vInviteButtons.size(), vpOnline.size()));
		for(size_t i = 0; i < vpOnline.size(); i++)
		{
			const std::string &Name = *vpOnline[i];
			CUIRect Row;
			Body.HSplitTop(19.0f, &Row, &Body);
			Body.HSplitTop(2.0f, nullptr, &Body);
			if(!s_OnlineScroll.AddRect(Row))
				continue;
			bool InLobby = false;
			for(const CCLobby::SMember &Member : Lobby.Members())
				if(Member.m_Name == Name)
					InLobby = true;
			const bool Invited = Lobby.InvitedRecently(Name.c_str());
			const bool CanInviteHim = Ready && !InLobby && !Invited && !Lobby.IsFull() && !Launching;
			Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.035f + 0.04f * Ui()->HoverAnim(&s_vInviteButtons[i])), IGraphics::CORNER_ALL, 5.0f);
			Row.VMargin(5.0f, &Row);
			CUIRect NameRect, Action;
			Row.VSplitRight(34.0f, &NameRect, &Action);
			if(IsFriendName(Name.c_str()))
			{
				CUIRect Heart;
				NameRect.VSplitLeft(9.0f, &Heart, &NameRect);
				IconLabel(Heart, FontIcon::HEART, 6.0f, CCNeon::ACCENT_TEXT);
			}
			Label(NameRect, Name.c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
			if(CanInviteHim)
			{
				Action.HMargin(2.0f, &Action);
				Action.VSplitRight(30.0f, nullptr, &Action);
				if(DoButton(&s_vInviteButtons[i], Action, false, true))
					Lobby.Invite(Name.c_str());
				IconLabel(Action, FontIcon::PLUS, 7.0f, CCNeon::TEXT);
			}
			else
				Label(Action, InLobby ? Localize("In lobby") : (Invited ? Localize("Invited") : ""), 7.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
		}
		if(vpOnline.empty())
		{
			CUIRect Empty;
			Body.HSplitTop(40.0f, &Empty, &Body);
			WrappedLabel(Empty, !Ready ? Localize("Connecting...") : (m_aCcLobbyInvite[0] ? Localize("Nobody with this name is online. You can still send the invite.") : Localize("Nobody else is online right now")), 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		}
		s_OnlineScroll.End();
	}
}
