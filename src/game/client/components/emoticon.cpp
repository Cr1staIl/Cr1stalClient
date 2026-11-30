/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "emoticon.h"

#include "chat.h"
#include "cclient_cosmetics.h" // Cr1stal Client
#include "cclient_season.h" // Cr1stal Client
#include "menus_cc_ui.h" // Cr1stal Client

#include <engine/client/keyboard.h> // Cr1stal Client
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <generated/protocol.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h> // Cr1stal Client

CEmoticon::CEmoticon()
{
	CEmoticon::OnReset();
}

void CEmoticon::ConKeyEmoticon(IConsole::IResult *pResult, void *pUserData)
{
	CEmoticon *pSelf = (CEmoticon *)pUserData;

	if(pSelf->GameClient()->m_Scoreboard.IsActive())
		return;

	if(!pSelf->GameClient()->m_Snap.m_SpecInfo.m_Active && pSelf->Client()->State() != IClient::STATE_DEMOPLAYBACK)
	{
		if(pSelf->GameClient()->m_BindWheel.IsActive())
			pSelf->m_Active = false;
		else
		{
			const bool Down = pResult->GetInteger(0) != 0;
			if(Down && !pSelf->m_Active)
			{
				// Cr1stal Client: the wheel always opens on the emotes
				pSelf->m_DancePage = false;
				pSelf->m_SelectedDance = -1;
			}
			pSelf->m_Active = Down;
		}
	}
}

void CEmoticon::ConEmote(IConsole::IResult *pResult, void *pUserData)
{
	((CEmoticon *)pUserData)->Emote(pResult->GetInteger(0));
}

void CEmoticon::ConDancePage(IConsole::IResult *pResult, void *pUserData)
{
	((CEmoticon *)pUserData)->ToggleDancePage();
}

void CEmoticon::ToggleDancePage()
{
	if(!m_Active || !g_Config.m_CcDanceWheel)
		return;
	m_DancePage = !m_DancePage;
	m_SelectedEmote = -1;
	m_SelectedDance = -1;
	for(float &Time : m_aAnimationTimeEmotes)
		Time = 0.0f;
	for(float &Time : m_aAnimationTimeDances)
		Time = 0.0f;
}

void CEmoticon::OnConsoleInit()
{
	Console()->Register("+emote", "", CFGFLAG_CLIENT, ConKeyEmoticon, this, "Open emote selector");
	Console()->Register("emote", "i[emote-id]", CFGFLAG_CLIENT, ConEmote, this, "Use emote");
	Console()->Register("cc_dancepage", "", CFGFLAG_CLIENT, ConDancePage, this, "While the emote wheel is open: switch between the emotes and the dances of the season");
}

void CEmoticon::OnReset()
{
	m_WasActive = false;
	m_Active = false;
	m_SelectedEmote = -1;
	m_SelectedEyeEmote = -1;
	m_DancePage = false;
	m_SelectedDance = -1;
	m_TouchPressedOutside = false;
}

void CEmoticon::OnRelease()
{
	m_Active = false;
}

bool CEmoticon::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_Active)
		return false;

	Ui()->ConvertMouseMove(&x, &y, CursorType);
	m_SelectorMouse += vec2(x, y);
	return true;
}

bool CEmoticon::OnInput(const IInput::CEvent &Event)
{
	if(IsActive() && Event.m_Flags & IInput::FLAG_PRESS && Event.m_Key == KEY_ESCAPE)
	{
		OnRelease();
		return true;
	}
	return false;
}

// Cr1stal Client: how many dances the second page of the wheel has (the emotes of the season, not "none")
static int CcDanceCount()
{
	int Count = 0;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat == CCSeason::CAT_EMOTE && str_comp(Item.m_pId, "e_none") != 0)
			Count++;
	}
	return Count;
}

void CEmoticon::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	static const auto QuadEaseInOut = [](float t) -> float {
		if(t == 0.0f)
			return 0.0f;
		if(t == 1.0f)
			return 1.0f;
		return (t < 0.5f) ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2) / 2.0f);
	};
	static const auto PositiveMod = [](float x, float y) -> float {
		return std::fmod(x + y, y);
	};

	// bestclient
	const float WheelScale = std::clamp(g_Config.m_BcWheelScale / 100.0f, 0.5f, 1.0f);
	const float s_InnerMouseLimitRadius = 40.0f * WheelScale;
	const float s_InnerOuterMouseBoundaryRadius = 110.0f * WheelScale;
	const float s_OuterMouseLimitRadius = 170.0f * WheelScale;
	const float s_InnerItemRadius = 70.0f * WheelScale;
	const float s_OuterItemRadius = 150.0f * WheelScale;
	const float s_InnerCircleRadius = 100.0f * WheelScale;
	const float s_OuterCircleRadius = 190.0f * WheelScale;
	// bestclient

	const float AnimationTime = (float)g_Config.m_TcAnimateWheelTime / 1000.0f;
	const float ItemAnimationTime = AnimationTime / 2.0f;

	if(AnimationTime != 0.0f)
	{
		for(float &Time : m_aAnimationTimeEmotes)
			Time = std::max(0.0f, Time - Client()->RenderFrameTime());
		for(float &Time : m_aAnimationTimeEyeEmotes)
			Time = std::max(0.0f, Time - Client()->RenderFrameTime());
		for(float &Time : m_aAnimationTimeDances) // Cr1stal Client
			Time = std::max(0.0f, Time - Client()->RenderFrameTime());
	}

	if(!m_Active)
	{
		if(m_TouchPressedOutside)
		{
			m_SelectedEmote = -1;
			m_SelectedEyeEmote = -1;
			m_SelectedDance = -1;
			m_TouchPressedOutside = false;
		}

		if(m_WasActive && m_SelectedEmote != -1)
			Emote(m_SelectedEmote);
		if(m_WasActive && m_SelectedEyeEmote != -1)
			EyeEmote(m_SelectedEyeEmote);
		// Cr1stal Client: the dance that was chosen on the second page
		if(m_WasActive && m_SelectedDance != -1)
		{
			int Slot = 0;
			for(int i = 0; i < CCSeason::NumItems(); i++)
			{
				const CCSeason::SItem &Item = CCSeason::ItemAt(i);
				if(Item.m_Cat != CCSeason::CAT_EMOTE || str_comp(Item.m_pId, "e_none") == 0)
					continue;
				if(Slot++ == m_SelectedDance)
				{
					GameClient()->m_CcEmoteWheel.Play(Item.m_pId);
					break;
				}
			}
		}
		m_WasActive = false;

		if(AnimationTime == 0.0f)
			return;

		m_AnimationTime -= Client()->RenderFrameTime() * 3.0f; // Close animation 3x faster
		if(m_AnimationTime <= 0.0f)
		{
			m_AnimationTime = 0.0f;
			return;
		}
	}
	else
	{
		if(AnimationTime != 0.0f)
		{
			m_AnimationTime += Client()->RenderFrameTime();
			if(m_AnimationTime > AnimationTime)
				m_AnimationTime = AnimationTime;
		}
		m_WasActive = true;
	}

	if(GameClient()->m_Snap.m_SpecInfo.m_Active || !GameClient()->m_Snap.m_pLocalCharacter)
	{
		m_Active = false;
		m_WasActive = false;
	}

	const CUIRect Screen = *Ui()->Screen();

	const bool WasTouchPressed = m_TouchState.m_AnyPressed;
	Ui()->UpdateTouchState(m_TouchState);
	if(m_TouchState.m_AnyPressed)
	{
		const vec2 TouchPos = (m_TouchState.m_PrimaryPosition - vec2(0.5f, 0.5f)) * Screen.Size();
		const float TouchCenterDistance = length(TouchPos);
		if(TouchCenterDistance <= s_OuterMouseLimitRadius)
		{
			m_SelectorMouse = TouchPos;
		}
		else if(TouchCenterDistance > s_OuterCircleRadius)
		{
			m_TouchPressedOutside = true;
		}
	}
	else if(WasTouchPressed)
	{
		m_Active = false;
	}

	std::array<float, 5> aAnimationPhase;
	if(AnimationTime == 0.0f)
	{
		aAnimationPhase.fill(1.0f);
	}
	else
	{
		aAnimationPhase[0] = QuadEaseInOut(m_AnimationTime / AnimationTime);
		aAnimationPhase[1] = aAnimationPhase[0] * aAnimationPhase[0];
		aAnimationPhase[2] = aAnimationPhase[1] * aAnimationPhase[1];
		aAnimationPhase[3] = aAnimationPhase[2] * aAnimationPhase[2];
		aAnimationPhase[4] = aAnimationPhase[3] * aAnimationPhase[3];
	}

	if(length(m_SelectorMouse) > s_OuterMouseLimitRadius)
		m_SelectorMouse = normalize(m_SelectorMouse) * s_OuterMouseLimitRadius;

	const float SelectorAngle = angle(m_SelectorMouse);

	m_SelectedEmote = -1;
	m_SelectedEyeEmote = -1;
	m_SelectedDance = -1;
	const int NumDances = CcDanceCount();
	if(!g_Config.m_CcDanceWheel || NumDances <= 0)
		m_DancePage = false;
	if(length(m_SelectorMouse) > s_InnerOuterMouseBoundaryRadius)
	{
		if(m_DancePage)
			m_SelectedDance = PositiveMod(std::round(SelectorAngle / (2.0f * pi) * (float)NumDances), NumDances);
		else
			m_SelectedEmote = PositiveMod(std::round(SelectorAngle / (2.0f * pi) * (float)NUM_EMOTICONS), NUM_EMOTICONS);
	}
	else if(length(m_SelectorMouse) > s_InnerMouseLimitRadius)
		m_SelectedEyeEmote = PositiveMod(std::round(SelectorAngle / (2.0f * pi) * (float)NUM_EMOTES), NUM_EMOTES);

	if(m_SelectedEmote != -1)
	{
		m_aAnimationTimeEmotes[m_SelectedEmote] += Client()->RenderFrameTime() * 2.0f; // To counteract earlier decrement
		if(m_aAnimationTimeEmotes[m_SelectedEmote] >= ItemAnimationTime)
			m_aAnimationTimeEmotes[m_SelectedEmote] = ItemAnimationTime;
	}
	if(m_SelectedDance != -1 && m_SelectedDance < (int)std::size(m_aAnimationTimeDances))
	{
		m_aAnimationTimeDances[m_SelectedDance] += Client()->RenderFrameTime() * 2.0f; // To counteract earlier decrement
		if(m_aAnimationTimeDances[m_SelectedDance] >= ItemAnimationTime)
			m_aAnimationTimeDances[m_SelectedDance] = ItemAnimationTime;
	}
	if(m_SelectedEyeEmote != -1)
	{
		m_aAnimationTimeEyeEmotes[m_SelectedEyeEmote] += Client()->RenderFrameTime() * 2.0f; // To counteract earlier decrement
		if(m_aAnimationTimeEyeEmotes[m_SelectedEyeEmote] >= ItemAnimationTime)
			m_aAnimationTimeEyeEmotes[m_SelectedEyeEmote] = ItemAnimationTime;
	}

	const vec2 ScreenCenter = Screen.Center();

	Ui()->MapScreen();

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.3f * aAnimationPhase[0]);
	Graphics()->DrawCircle(ScreenCenter.x, ScreenCenter.y, s_OuterCircleRadius * aAnimationPhase[0], 64);
	Graphics()->QuadsEnd();

	if(m_DancePage)
		RenderDancePage(ScreenCenter, aAnimationPhase, ItemAnimationTime, s_OuterItemRadius); // Cr1stal Client
	else
	{
		Graphics()->WrapClamp();
		for(int Emote = 0; Emote < NUM_EMOTICONS; Emote++)
		{
			float Angle = 2 * pi * Emote / (float)NUM_EMOTICONS;
			if(Angle > pi)
				Angle -= 2.0f * pi;

			Graphics()->TextureSet(GameClient()->m_EmoticonsSkin.m_aSpriteEmoticons[Emote]);
			Graphics()->QuadsSetSubset(0, 0, 1, 1);
			Graphics()->QuadsBegin();
			const vec2 Nudge = direction(Angle) * s_OuterItemRadius * aAnimationPhase[1];
			const float Phase = ItemAnimationTime == 0.0f ? (Emote == m_SelectedEmote ? 1.0f : 0.0f) : QuadEaseInOut(m_aAnimationTimeEmotes[Emote] / ItemAnimationTime);
			const float Size = (50.0f + Phase * 30.0f) * aAnimationPhase[1];
			IGraphics::CQuadItem QuadItem(ScreenCenter.x + Nudge.x, ScreenCenter.y + Nudge.y, Size * aAnimationPhase[1], Size * aAnimationPhase[1]);
			Graphics()->QuadsDraw(&QuadItem, 1);
			Graphics()->QuadsEnd();
		}
		Graphics()->WrapNormal();
	}

	if(GameClient()->m_GameInfo.m_AllowEyeWheel && g_Config.m_ClEyeWheel && GameClient()->m_aLocalIds[g_Config.m_ClDummy] >= 0)
	{
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.3f * aAnimationPhase[2]);
		Graphics()->DrawCircle(ScreenCenter.x, ScreenCenter.y, s_InnerCircleRadius * aAnimationPhase[2], 64);
		Graphics()->QuadsEnd();

		CTeeRenderInfo TeeInfo = GameClient()->m_aClients[GameClient()->m_aLocalIds[g_Config.m_ClDummy]].m_RenderInfo;

		for(int Emote = 0; Emote < NUM_EMOTES; Emote++)
		{
			float Angle = 2 * pi * Emote / (float)NUM_EMOTES;
			if(Angle > pi)
				Angle -= 2.0f * pi;

			const vec2 Nudge = direction(Angle) * s_InnerItemRadius * aAnimationPhase[3];
			const float Phase = ItemAnimationTime == 0.0f ? (Emote == m_SelectedEyeEmote ? 1.0f : 0.0f) : QuadEaseInOut(m_aAnimationTimeEyeEmotes[Emote] / ItemAnimationTime);
			TeeInfo.m_Size = (48.0f + Phase * 18.0f) * aAnimationPhase[3];
			RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, Emote, vec2(-1.0f, 0.0f), ScreenCenter + Nudge, aAnimationPhase[3]);
		}

		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.3f * aAnimationPhase[4]);
		Graphics()->DrawCircle(ScreenCenter.x, ScreenCenter.y, 30.0f * aAnimationPhase[4], 64);
		Graphics()->QuadsEnd();
	}
	else
		m_SelectedEyeEmote = -1;

	// Cr1stal Client: a hint for the key of the second page
	if(!m_DancePage && g_Config.m_CcDanceWheel && NumDances > 0)
	{
		char aKey[64];
		GameClient()->m_Binds.GetKey("cc_dancepage", aKey, sizeof(aKey));
		if(aKey[0] != '\0')
		{
			char aHint[128];
			str_format(aHint, sizeof(aHint), Localize("%s: dances"), aKey);
			const CCHubUi H(Ui(), TextRender(), Graphics());
			CUIRect Hint;
			Hint.w = 240.0f;
			Hint.h = 18.0f;
			Hint.x = ScreenCenter.x - Hint.w / 2.0f;
			Hint.y = ScreenCenter.y + s_OuterCircleRadius + 4.0f;
			H.Label(Hint, aHint, 13.0f, TEXTALIGN_MC, ColorRGBA(1.0f, 1.0f, 1.0f, 0.75f * aAnimationPhase[0]));
		}
	}

	RenderTools()->RenderCursor(ScreenCenter + m_SelectorMouse, 24.0f, aAnimationPhase[0]);
}

// Cr1stal Client: the second page of the wheel, the dances of the season in the places of the emoticons
void CEmoticon::RenderDancePage(vec2 ScreenCenter, const std::array<float, 5> &aAnimationPhase, float ItemAnimationTime, float OuterItemRadius)
{
	static const auto QuadEaseInOut = [](float t) -> float {
		if(t <= 0.0f)
			return 0.0f;
		if(t >= 1.0f)
			return 1.0f;
		return (t < 0.5f) ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2) / 2.0f);
	};
	const CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = Client()->LocalTime();
	const int Count = CcDanceCount();
	const float Fade = aAnimationPhase[1];
	int Slot = 0;
	const CCSeason::SItem *pChosen = nullptr;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat != CCSeason::CAT_EMOTE || str_comp(Item.m_pId, "e_none") == 0)
			continue;
		float Angle = 2 * pi * Slot / (float)Count;
		if(Angle > pi)
			Angle -= 2.0f * pi;
		const vec2 Center = ScreenCenter + direction(Angle) * OuterItemRadius * Fade;
		const float Phase = ItemAnimationTime == 0.0f ? (Slot == m_SelectedDance ? 1.0f : 0.0f) : QuadEaseInOut(m_aAnimationTimeDances[Slot] / ItemAnimationTime);
		const float Size = (50.0f + Phase * 30.0f) * Fade;
		const bool Owned = Season.Owned(Item);
		const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
		if(Slot == m_SelectedDance)
			pChosen = &Item;

		CCCosmetics::DrawEllipse(Graphics(), Center, vec2(Size * 0.56f, Size * 0.56f), 0.0f, ColorRGBA(0.05f, 0.03f, 0.09f, 0.78f * Fade));
		CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(Size * 0.56f, Size * 0.56f), 1.2f + 1.6f * Phase, Rare.WithAlpha((Owned ? 0.55f + 0.45f * Phase : 0.25f) * Fade));
		CUIRect Area;
		Area.w = Size * 1.02f;
		Area.h = Size * 1.02f;
		Area.x = Center.x - Area.w / 2.0f;
		Area.y = Center.y - Area.h / 2.0f;
		CcDrawItemIcon(Graphics(), GameClient(), H, Item, Area, Time + Slot * 0.37f, !Owned);
		if(!Owned)
		{
			CUIRect LockRect;
			LockRect.w = Size * 0.3f;
			LockRect.h = Size * 0.3f;
			LockRect.x = Center.x - LockRect.w / 2.0f;
			LockRect.y = Center.y + Size * 0.12f;
			H.Icon(LockRect, FontIcon::LOCK, Size * 0.22f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.85f * Fade));
		}
		Slot++;
	}

	// the name of the dance under the wheel
	CUIRect Name, Sub;
	Name.w = 300.0f;
	Name.h = 22.0f;
	Name.x = ScreenCenter.x - Name.w / 2.0f;
	Name.y = ScreenCenter.y + OuterItemRadius + 44.0f;
	Sub = Name;
	Sub.y += Name.h;
	Sub.h = 16.0f;
	if(pChosen)
	{
		const bool Owned = Season.Owned(*pChosen);
		H.Label(Name, Localize(pChosen->m_pName), 18.0f, TEXTALIGN_MC, ColorRGBA(1.0f, 1.0f, 1.0f, aAnimationPhase[0]));
		char aSub[96];
		if(Owned)
			str_copy(aSub, Localize(CCSeason::RarityName(pChosen->m_Rarity)));
		else
		{
			if(pChosen->m_Tier > 0)
				str_format(aSub, sizeof(aSub), Localize("Unlocks at tier %d"), pChosen->m_Tier);
			else
				str_format(aSub, sizeof(aSub), Localize("Unlocks at level %d"), pChosen->m_Level);
		}
		H.Label(Sub, aSub, 12.0f, TEXTALIGN_MC, (Owned ? CCSeason::RarityColor(pChosen->m_Rarity) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.6f)).WithAlpha(aAnimationPhase[0]));
	}
	else
	{
		H.Label(Name, Localize("Dances"), 18.0f, TEXTALIGN_MC, ColorRGBA(1.0f, 1.0f, 1.0f, aAnimationPhase[0]));
		H.Label(Sub, Localize("Choose a dance and let go of the wheel key"), 12.0f, TEXTALIGN_MC, ColorRGBA(1.0f, 1.0f, 1.0f, 0.6f * aAnimationPhase[0]));
	}
}

void CEmoticon::Emote(int Emoticon)
{
	CNetMsg_Cl_Emoticon Msg;
	Msg.m_Emoticon = Emoticon;
	Client()->SendPackMsgActive(&Msg, MSGFLAG_VITAL);

	if(g_Config.m_ClDummyCopyMoves)
	{
		CMsgPacker MsgDummy(NETMSGTYPE_CL_EMOTICON, false);
		MsgDummy.AddInt(Emoticon);
		Client()->SendMsg(!g_Config.m_ClDummy, &MsgDummy, MSGFLAG_VITAL);
	}
}

void CEmoticon::EyeEmote(int Emote)
{
	char aBuf[32];
	switch(Emote)
	{
	case EMOTE_NORMAL:
		str_format(aBuf, sizeof(aBuf), "/emote normal %d", g_Config.m_ClEyeDuration);
		break;
	case EMOTE_PAIN:
		str_format(aBuf, sizeof(aBuf), "/emote pain %d", g_Config.m_ClEyeDuration);
		break;
	case EMOTE_HAPPY:
		str_format(aBuf, sizeof(aBuf), "/emote happy %d", g_Config.m_ClEyeDuration);
		break;
	case EMOTE_SURPRISE:
		str_format(aBuf, sizeof(aBuf), "/emote surprise %d", g_Config.m_ClEyeDuration);
		break;
	case EMOTE_ANGRY:
		str_format(aBuf, sizeof(aBuf), "/emote angry %d", g_Config.m_ClEyeDuration);
		break;
	case EMOTE_BLINK:
		str_format(aBuf, sizeof(aBuf), "/emote blink %d", g_Config.m_ClEyeDuration);
		break;
	}
	GameClient()->m_Chat.SendChat(0, aBuf);
}
