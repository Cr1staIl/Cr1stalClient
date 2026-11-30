/* Cr1stal Client: the second wheel of emotes (cosmetic emotes of the season). Based on DDNet, see licence.txt. */
#include "cclient_emotewheel.h"

#include "binds.h"
#include "cclient_cosmetics.h"
#include "cclient_neon.h"
#include "cclient_season.h"
#include "menus_cc_ui.h"

#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <vector>

double CCEmoteWheel::Now()
{
	return (double)time_get() / (double)time_freq();
}

void CCEmoteWheel::OnConsoleInit()
{
	Console()->Register("+ccemote", "", CFGFLAG_CLIENT, ConKey, this, "Open the wheel with the emotes of the season");
	Console()->Register("cc_emote", "s[id]", CFGFLAG_CLIENT, ConPlay, this, "Play an emote of the season on your tee (for example cc_emote e_wave)");
}

void CCEmoteWheel::OnReset()
{
	m_Active = false;
	m_WasActive = false;
	m_Selected = -1;
	m_aPlaying[0] = '\0';
}

void CCEmoteWheel::OnRelease()
{
	m_Active = false;
}

void CCEmoteWheel::ConKey(IConsole::IResult *pResult, void *pUserData)
{
	CCEmoteWheel *pSelf = (CCEmoteWheel *)pUserData;
	const bool Down = pResult->GetInteger(0) != 0;
	if(!Down)
	{
		pSelf->m_Active = false;
		return;
	}
	CGameClient *pGame = pSelf->GameClient();
	if(pGame->m_Scoreboard.IsActive() || pGame->m_Emoticon.IsActive() || pGame->m_BindWheel.IsActive())
		return;
	if(pSelf->Client()->State() != IClient::STATE_ONLINE || pGame->m_Snap.m_SpecInfo.m_Active || !pGame->m_Snap.m_pLocalCharacter)
		return;
	if(!pSelf->m_Active)
		pSelf->m_SelectorMouse = vec2(0.0f, 0.0f);
	pSelf->m_Active = true;
}

void CCEmoteWheel::ConPlay(IConsole::IResult *pResult, void *pUserData)
{
	((CCEmoteWheel *)pUserData)->Play(pResult->GetString(0));
}

void CCEmoteWheel::Play(const char *pId)
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	const CCSeason &Season = GameClient()->m_CSeason;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat != CCSeason::CAT_EMOTE || str_comp(Item.m_pId, pId) != 0)
			continue;
		if(str_comp(pId, "e_none") == 0 || !Season.Owned(Item) || CCCosmetics::EmoteLength(pId) <= 0.0f)
			return;
		str_copy(m_aPlaying, Item.m_pId);
		m_PlayStart = Now();
		return;
	}
}

void CCEmoteWheel::Stop()
{
	m_aPlaying[0] = '\0';
}

bool CCEmoteWheel::Playing(const char **ppId, float *pSeconds)
{
	if(m_aPlaying[0] == '\0')
		return false;
	const float T = (float)(Now() - m_PlayStart);
	if(T < 0.0f || T >= CCCosmetics::EmoteLength(m_aPlaying))
	{
		m_aPlaying[0] = '\0';
		return false;
	}
	*ppId = m_aPlaying;
	*pSeconds = T;
	return true;
}

void CCEmoteWheel::OnUpdate()
{
	// the key E is given to the wheel once, and only when it is free (the config with the binds is read after
	// the components start, so not before the first update)
	if(!m_KeyChecked)
	{
		m_KeyChecked = true;
		if(!g_Config.m_CcEmoteKeySet)
		{
			g_Config.m_CcEmoteKeySet = 1;
			GameClient()->m_Binds.Bind(KEY_E, "+ccemote", true);
		}
	}
	if(m_Active && (Client()->State() != IClient::STATE_ONLINE || GameClient()->m_Menus.IsActive() || GameClient()->m_GameConsole.IsActive()))
		m_Active = false;
}

bool CCEmoteWheel::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_Active)
		return false;
	Ui()->ConvertMouseMove(&x, &y, CursorType);
	m_SelectorMouse += vec2(x, y);
	return true;
}

bool CCEmoteWheel::OnInput(const IInput::CEvent &Event)
{
	if(m_Active && (Event.m_Flags & IInput::FLAG_PRESS) && Event.m_Key == KEY_ESCAPE)
	{
		m_Active = false;
		m_WasActive = false;
		m_Selected = -1;
		return true;
	}
	return false;
}

void CCEmoteWheel::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;

	const float Dt = Client()->RenderFrameTime();
	if(m_Active)
		m_Anim = std::min(1.0f, m_Anim + Dt * 7.0f);
	else
		m_Anim = std::max(0.0f, m_Anim - Dt * 10.0f);

	if(GameClient()->m_Snap.m_SpecInfo.m_Active || !GameClient()->m_Snap.m_pLocalCharacter)
	{
		m_Active = false;
		m_WasActive = false;
	}

	if(!m_Active)
	{
		// let go of the key: the emote that was chosen plays
		if(m_WasActive && m_Selected >= 0)
			Play(CCSeason::ItemAt(m_Selected).m_pId);
		m_WasActive = false;
		m_Selected = -1;
		if(m_Anim <= 0.0f)
			return;
	}
	else
		m_WasActive = true;

	// the emotes of the season, in the order of the catalog
	std::vector<int> vEmotes;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat == CCSeason::CAT_EMOTE && str_comp(Item.m_pId, "e_none") != 0)
			vEmotes.push_back(i);
	}
	const int Count = (int)vEmotes.size();
	if(Count == 0)
		return;

	const CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const CUIRect Screen = *Ui()->Screen();
	Ui()->MapScreen();
	const float K = Screen.h / 300.0f; // the wheel is made for a screen 300 units high
	const vec2 Center = Screen.Center();
	const float Time = (float)std::fmod(Now(), 3600.0);
	const float Ease = 1.0f - (1.0f - m_Anim) * (1.0f - m_Anim);

	const float OuterR = 130.0f * K * Ease;
	const float ItemR = 98.0f * K * Ease;
	const float InnerR = 58.0f * K * Ease;
	const float MouseLimit = 128.0f * K;
	if(length(m_SelectorMouse) > MouseLimit)
		m_SelectorMouse = normalize(m_SelectorMouse) * MouseLimit;

	// the emote under the cursor
	const float Step = 2.0f * pi / Count;
	m_Selected = -1;
	int SelectedSlot = -1;
	if(m_Active && length(m_SelectorMouse) > 30.0f * K)
	{
		const float A = angle(m_SelectorMouse) + pi / 2.0f; // slot 0 is at the top
		SelectedSlot = ((int)std::round(A / Step) % Count + Count) % Count;
		m_Selected = vEmotes[SelectedSlot];
	}

	// the disc, a neon ring and the light of the chosen slot
	CCCosmetics::DrawGlowDot(Graphics(), Center, OuterR * 2.5f, CCNeon::NEON.WithAlpha(0.22f * Ease));
	CCCosmetics::DrawEllipse(Graphics(), Center, vec2(OuterR, OuterR), 0.0f, ColorRGBA(0.03f, 0.02f, 0.06f, 0.78f * Ease));
	CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(OuterR, OuterR), 1.6f * K, CCNeon::NEON.WithAlpha(0.8f * Ease));
	CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(InnerR, InnerR), 1.0f * K, CCNeon::NEON.WithAlpha(0.45f * Ease));
	CCCosmetics::DrawEllipseRing(Graphics(), Center, vec2(OuterR * 0.985f, OuterR * 0.985f), 5.0f * K, CCNeon::NEON.WithAlpha(0.12f * Ease));
	if(SelectedSlot >= 0)
	{
		const float Mid = SelectedSlot * Step - pi / 2.0f;
		CCCosmetics::DrawEllipseArc(Graphics(), Center, vec2(OuterR, OuterR), OuterR - InnerR, Mid - Step / 2.0f, Mid + Step / 2.0f, CCNeon::NEON.WithAlpha(0.22f * Ease));
	}
	// slow light that runs round the ring
	{
		const float A = Time * 0.9f;
		CCCosmetics::DrawEllipseArc(Graphics(), Center, vec2(OuterR, OuterR), 2.4f * K, A, A + 0.5f, CCNeon::ACCENT_HI.WithAlpha(0.9f * Ease));
	}

	// the emotes
	for(int Slot = 0; Slot < Count; Slot++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(vEmotes[Slot]);
		const bool Owned = Season.Owned(Item);
		const bool Chosen = Slot == SelectedSlot;
		const float A = Slot * Step - pi / 2.0f;
		const vec2 P = Center + vec2(std::cos(A), std::sin(A)) * ItemR;
		const float Plate = (Chosen ? 23.0f : 18.0f) * K * Ease;
		const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
		if(Chosen)
			CCCosmetics::DrawGlowDot(Graphics(), P, Plate * 3.4f, Rare.WithAlpha(0.6f * Ease));
		CCCosmetics::DrawEllipse(Graphics(), P, vec2(Plate, Plate), 0.0f, ColorRGBA(0.07f, 0.045f, 0.11f, 0.95f * Ease));
		CCCosmetics::DrawEllipseRing(Graphics(), P, vec2(Plate, Plate), (Chosen ? 1.6f : 1.0f) * K, Rare.WithAlpha((Owned ? (Chosen ? 1.0f : 0.7f) : 0.28f) * Ease));
		CUIRect Area;
		Area.w = Plate * 1.45f;
		Area.h = Plate * 1.45f;
		Area.x = P.x - Area.w / 2.0f;
		Area.y = P.y - Area.h / 2.0f;
		CcDrawItemIcon(Graphics(), GameClient(), H, Item, Area, Time, !Owned);
		if(!Owned)
		{
			CCCosmetics::DrawEllipse(Graphics(), P, vec2(Plate, Plate), 0.0f, ColorRGBA(0.02f, 0.01f, 0.04f, 0.45f * Ease));
			CUIRect LockRect;
			LockRect.w = 10.0f * K;
			LockRect.h = 10.0f * K;
			LockRect.x = P.x - LockRect.w / 2.0f;
			LockRect.y = P.y - LockRect.h / 2.0f;
			H.Icon(LockRect, FontIcon::LOCK, 7.0f * K, CCNeon::TEXT.WithAlpha(0.8f * Ease));
		}
	}

	// the middle: the name of the chosen emote, or the title of the wheel
	{
		CCCosmetics::DrawEllipse(Graphics(), Center, vec2(InnerR * 0.92f, InnerR * 0.92f), 0.0f, ColorRGBA(0.0f, 0.0f, 0.0f, 0.35f * Ease));
		CUIRect Text;
		Text.w = InnerR * 1.7f;
		Text.h = 40.0f * K;
		Text.x = Center.x - Text.w / 2.0f;
		Text.y = Center.y - Text.h / 2.0f;
		CUIRect Top, Bottom;
		Text.HSplitMid(&Top, &Bottom);
		if(m_Selected >= 0)
		{
			const CCSeason::SItem &Item = CCSeason::ItemAt(m_Selected);
			const bool Owned = Season.Owned(Item);
			H.Label(Top, Localize(Item.m_pName), 9.5f * K, TEXTALIGN_MC, (Owned ? CCNeon::TEXT : CCNeon::TEXT_DIM).WithAlpha(Ease));
			H.Label(Bottom, Owned ? Localize(CCSeason::RarityName(Item.m_Rarity)) : Localize("Locked"), 7.5f * K, TEXTALIGN_MC, (Owned ? CCSeason::RarityColor(Item.m_Rarity) : CCNeon::TEXT_DIM).WithAlpha(Ease));
		}
		else
		{
			H.Label(Top, Localize("Emotes"), 9.5f * K, TEXTALIGN_MC, CCNeon::ACCENT_TEXT.WithAlpha(Ease));
			H.Label(Bottom, Localize("Season"), 7.5f * K, TEXTALIGN_MC, CCNeon::TEXT_DIM.WithAlpha(Ease));
		}
	}

	RenderTools()->RenderCursor(Center + m_SelectorMouse, 24.0f * K, Ease);
}
