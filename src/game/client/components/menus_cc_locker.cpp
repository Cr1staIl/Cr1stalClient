/* Cr1stal Client: the locker, where the look of your tee in the lobby is chosen. Based on DDNet, see licence.txt. */
#include "cclient_clan.h"
#include "cclient_cosmetics.h"
#include "cclient_dress.h"
#include "cclient_neon.h"
#include "cclient_profile_art.h"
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

#include <generated/protocol.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <vector>

// Your own tee in a small picture. It wears what Dress says and plays the emote (EmoteT seconds after its start,
// below 0 for none). Mid is the middle of the tee, Size the size of the tee.
static void CcDrawPreviewTee(IGraphics *pGraphics, CGameClient *pGameClient, vec2 Mid, float Size, const char *pEmote, float EmoteT, const CCCosmetics::SDress &Dress, float Time, float Fade, vec2 Look)
{
	CTeeRenderInfo TeeInfo;
	TeeInfo.Apply(pGameClient->m_Skins.Find(g_Config.m_ClPlayerSkin));
	TeeInfo.ApplyColors(g_Config.m_ClPlayerUseCustomColor != 0, g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet);
	TeeInfo.m_Size = Size;
	const CAnimState *pIdle = CAnimState::GetIdle();
	vec2 OffsetToMid;
	CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdle, &TeeInfo, OffsetToMid);
	const bool Playing = EmoteT >= 0.0f && EmoteT < CCCosmetics::EmoteLength(pEmote);
	const CCCosmetics::SPose Pose = Playing ? CCCosmetics::EmotePose(pEmote, EmoteT, Size) : CCCosmetics::SPose();
	const vec2 TeeMid(Mid.x + Pose.m_Offset.x, Mid.y + Pose.m_Offset.y);
	const vec2 BodyMid(TeeMid.x, TeeMid.y + OffsetToMid.y - Size * 4.0f / 64.0f);
	const ColorRGBA ArmColor = TeeInfo.m_CustomColoredSkin ? TeeInfo.m_ColorBody : TeeInfo.m_BloodColor;

	CCCosmetics::SDressView View;
	View.m_Body = BodyMid;
	View.m_Size = Size;
	View.m_Dir = Look;
	View.m_Angle = Pose.m_BodyAngle;
	View.m_Scale = Pose.m_BodyScale;
	View.m_Time = Time;
	View.m_Alpha = Fade;
	CCCosmetics::DrawDressBack(pGraphics, Dress, View);
	if(!Pose.m_ArmsFront)
		CCCosmetics::DrawArms(pGraphics, Pose, BodyMid, Size, ArmColor, Fade);
	pGameClient->RenderTools()->RenderTee(pIdle, &TeeInfo, Playing ? Pose.m_Eye : EMOTE_NORMAL, Look, vec2(TeeMid.x, TeeMid.y + OffsetToMid.y), Fade, false, Pose.m_BodyScale, Pose.m_FeetScale, Pose.m_BodyAngle, Pose.m_FeetAngle);
	if(Pose.m_ArmsFront)
		CCCosmetics::DrawArms(pGraphics, Pose, BodyMid, Size, ArmColor, Fade);
	CCCosmetics::DrawDressFront(pGraphics, Dress, View);
	if(Playing)
		CCCosmetics::DrawEmoteFx(pGameClient, pEmote, EmoteT, vec2(Mid.x, Mid.y), vec2(Mid.x, Mid.y + Size * 0.5f), Size);
	pGraphics->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

// the light on the floor under a small tee
static void CcDrawPreviewFloor(IGraphics *pGraphics, vec2 Feet, float Size, ColorRGBA Color, float Fade)
{
	CCCosmetics::DrawEllipseGlow(pGraphics, Feet, vec2(Size * 0.55f, Size * 0.14f), Color.WithAlpha(Fade), 0.9f);
	CCCosmetics::DrawEllipse(pGraphics, Feet, vec2(Size * 0.5f, Size * 0.12f), 0.0f, ColorRGBA(0.04f, 0.025f, 0.07f, 0.8f * Fade));
	CCCosmetics::DrawEllipseRing(pGraphics, Feet, vec2(Size * 0.5f, Size * 0.12f), 0.9f, Color.WithAlpha(0.9f * Fade));
}

// a small picture of what an item is, drawn from shapes in the given area
void CcDrawItemIcon(IGraphics *pGraphics, CGameClient *pGameClient, const CCHubUi &H, const CCSeason::SItem &Item, const CUIRect &Area, float Time, bool Dim)
{
	const vec2 C(Area.x + Area.w / 2.0f, Area.y + Area.h / 2.0f);
	const float S = std::min(Area.w, Area.h);
	const float Fade = Dim ? 0.55f : 1.0f;
	const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
	const char *pId = Item.m_pId;

	switch(Item.m_Cat)
	{
	case CCSeason::CAT_EMOTE:
		if(g_Config.m_CcPreviewTees && str_comp(pId, "e_none") != 0 && CCCosmetics::EmoteLength(pId) > 0.0f)
		{
			// your tee dances, then stands for a moment, and again
			const float Size = std::min(Area.w, Area.h) * 0.56f;
			const float Length = CCCosmetics::EmoteLength(pId);
			const float Cycle = Length + 0.9f;
			const float T = std::fmod(Time, Cycle);
			const vec2 Mid(C.x, C.y - S * 0.04f);
			CcDrawPreviewFloor(pGraphics, vec2(C.x, Mid.y + Size * 0.52f), Size, Rare, Fade);
			CcDrawPreviewTee(pGraphics, pGameClient, Mid, Size, pId, T < Length ? T : -1.0f, CCCosmetics::SDress(), Time, Fade, vec2(1.0f, 0.12f));
			break;
		}
		if(str_comp(pId, "e_none") == 0)
		{
			CCCosmetics::DrawEllipseRing(pGraphics, C, vec2(S * 0.28f, S * 0.28f), 1.2f, CCNeon::TEXT_DIM.WithAlpha(Fade));
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.05f, S * 0.58f, pi / 4.0f, CCNeon::TEXT_DIM.WithAlpha(Fade));
		}
		else if(str_comp(pId, "e_wave") == 0)
		{
			for(int i = 0; i < 3; i++)
				CCCosmetics::DrawEllipseArc(pGraphics, C + vec2(-S * 0.18f, S * 0.12f), vec2(S * (0.14f + 0.12f * i), S * (0.14f + 0.12f * i)), 1.2f, -pi * 0.42f, pi * 0.05f, CCNeon::ACCENT_TEXT.WithAlpha(Fade * (1.0f - 0.25f * i)));
		}
		else if(str_comp(pId, "e_spin") == 0)
		{
			const float A = Time * 3.0f;
			CCCosmetics::DrawEllipseArc(pGraphics, C, vec2(S * 0.28f, S * 0.28f), 1.5f, A, A + pi * 1.5f, CCNeon::ACCENT_TEXT.WithAlpha(Fade));
			CCCosmetics::DrawDiamond(pGraphics, C + vec2(std::cos(A + pi * 1.5f), std::sin(A + pi * 1.5f)) * S * 0.28f, S * 0.14f, S * 0.2f, A + pi * 1.5f, CCNeon::ACCENT_TEXT.WithAlpha(Fade));
		}
		else if(str_comp(pId, "e_snowflake") == 0)
			CCCosmetics::DrawSnowflake(pGraphics, C, S * 0.62f, Time * 0.6f, ColorRGBA(0.85f, 0.95f, 1.0f, Fade));
		else if(str_comp(pId, "e_hop") == 0)
			CCCosmetics::DrawEmoticon(pGameClient, EMOTICON_MUSIC, C + vec2(0.0f, -std::fabs(std::sin(Time * 4.0f)) * S * 0.08f), S * 0.6f, Fade);
		else if(str_comp(pId, "e_shiver") == 0)
		{
			for(int i = 0; i < 3; i++)
				CCCosmetics::DrawDiamond(pGraphics, C + vec2((i - 1) * S * 0.2f, (i == 1 ? -S * 0.04f : S * 0.06f)), S * 0.13f, S * (i == 1 ? 0.48f : 0.36f), 0.0f, ColorRGBA(0.7f, 0.93f, 1.0f, Fade * 0.95f));
		}
		else if(str_comp(pId, "e_heart") == 0)
			CCCosmetics::DrawEmoticon(pGameClient, EMOTICON_HEARTS, C, S * (0.58f + 0.05f * std::sin(Time * 6.0f)), Fade);
		else if(str_comp(pId, "e_salute") == 0)
		{
			static const ColorRGBA s_aColors[3] = {ColorRGBA(1.0f, 0.82f, 0.38f, 1.0f), ColorRGBA(1.0f, 0.4f, 0.62f, 1.0f), ColorRGBA(0.45f, 0.9f, 1.0f, 1.0f)};
			for(int i = 0; i < 12; i++)
			{
				const float A = 2.0f * pi * i / 12.0f;
				const float Len = S * (i % 2 ? 0.22f : 0.3f);
				CCCosmetics::DrawEllipse(pGraphics, C + vec2(std::cos(A), std::sin(A)) * Len, vec2(S * 0.035f, S * 0.035f), 0.0f, s_aColors[i % 3].WithAlpha(Fade));
			}
		}
		else if(str_comp(pId, "e_crystal") == 0)
		{
			CCCosmetics::DrawEllipseGlow(pGraphics, C, vec2(S * 0.1f, S * 0.1f), Rare, Fade);
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.3f, S * 0.58f, 0.0f, ColorRGBA(0.82f, 0.92f, 1.0f, Fade));
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.14f, S * 0.58f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f * Fade));
		}
		else if(str_comp(pId, "e_clap") == 0)
		{
			const float Apart = 0.5f + 0.5f * std::cos(Time * 8.0f);
			const float X = S * (0.05f + 0.17f * Apart);
			for(int Side = -1; Side <= 1; Side += 2)
				CCCosmetics::DrawEllipse(pGraphics, C + vec2(Side * X, 0.0f), vec2(S * 0.12f, S * 0.15f), 0.0f, ColorRGBA(1.0f, 0.82f, 0.6f, Fade));
			if(Apart < 0.2f)
			{
				for(int i = 0; i < 5; i++)
				{
					const float A = -pi / 2.0f + (i - 2) * 0.5f;
					CCCosmetics::DrawDiamond(pGraphics, C + vec2(std::cos(A), std::sin(A)) * S * 0.3f, S * 0.04f, S * 0.14f, A + pi / 2.0f, ColorRGBA(1.0f, 0.95f, 0.6f, Fade));
				}
			}
		}
		else if(str_comp(pId, "e_cheer") == 0)
		{
			for(int i = 0; i < 9; i++)
			{
				const float Phase = std::fmod(Time * 0.6f + i * 0.13f, 1.0f);
				const vec2 P = C + vec2((i % 5 - 2) * S * 0.14f + std::sin(Time * 2.0f + i) * S * 0.03f, -S * 0.34f + Phase * S * 0.68f);
				const float Hue = std::fmod(i * 0.19f, 1.0f);
				CCCosmetics::DrawDiamond(pGraphics, P, S * 0.07f, S * 0.15f, Time * 3.0f + i, ColorRGBA(0.6f + 0.4f * std::sin(Hue * 6.28f), 0.6f + 0.4f * std::sin(Hue * 6.28f + 2.1f), 0.6f + 0.4f * std::sin(Hue * 6.28f + 4.2f), Fade * std::sin(pi * Phase)));
			}
		}
		else if(str_comp(pId, "e_disco") == 0)
		{
			CCCosmetics::DrawGlowDot(pGraphics, C, S * 0.9f, ColorRGBA(0.8f, 0.5f, 1.0f, 0.5f * Fade));
			CCCosmetics::DrawEllipse(pGraphics, C, vec2(S * 0.25f, S * 0.25f), 0.0f, ColorRGBA(0.72f, 0.76f, 0.92f, Fade));
			for(int i = 0; i < 6; i++)
			{
				const float A = Time * 2.0f + i * pi / 3.0f;
				const float Tw = 0.5f + 0.5f * std::sin(Time * 6.0f + i * 1.7f);
				CCCosmetics::DrawDiamond(pGraphics, C + vec2(std::cos(A) * S * 0.12f, std::sin(A) * S * 0.12f), S * 0.05f, S * 0.12f * Tw + S * 0.03f, A, ColorRGBA(1.0f, 1.0f, 1.0f, Fade * (0.4f + 0.6f * Tw)));
			}
		}
		else if(str_comp(pId, "e_robot") == 0)
		{
			const ColorRGBA Cyan(0.3f, 0.95f, 1.0f, 1.0f);
			const int Step = (int)(Time * 3.0f);
			for(int Y = 0; Y < 3; Y++)
			{
				for(int X = 0; X < 3; X++)
				{
					const bool On = ((X * 7 + Y * 3 + Step) % 4) != 0;
					CCCosmetics::DrawDiamond(pGraphics, C + vec2((X - 1) * S * 0.2f, (Y - 1) * S * 0.2f), S * 0.13f, S * 0.13f, pi / 4.0f, Cyan.WithAlpha(Fade * (On ? 0.95f : 0.2f)));
				}
			}
		}
		else if(str_comp(pId, "e_floss") == 0)
		{
			const float Swing = std::sin(Time * 6.0f);
			for(int i = 3; i >= 0; i--)
				CCCosmetics::DrawGlowDot(pGraphics, C + vec2(std::sin(Time * 6.0f - i * 0.3f) * S * 0.28f, S * 0.04f), S * (0.5f - i * 0.07f), ColorRGBA(1.0f, 0.5f, 0.85f, Fade * (0.55f - i * 0.12f)));
			CCCosmetics::DrawEllipse(pGraphics, C + vec2(Swing * S * 0.28f, S * 0.04f), vec2(S * 0.09f, S * 0.09f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, Fade));
			CCCosmetics::DrawDiamond(pGraphics, C + vec2(-Swing * S * 0.1f, -S * 0.2f), S * 0.18f, S * 0.34f, Swing * 0.3f, ColorRGBA(1.0f, 0.82f, 0.4f, Fade));
		}
		else if(str_comp(pId, "e_shuffle") == 0)
		{
			const float Wave = std::sin(Time * 6.0f);
			for(int Side = -1; Side <= 1; Side += 2)
				CCCosmetics::DrawEllipse(pGraphics, C + vec2(Side * S * (0.12f + 0.12f * std::fabs(Wave)), S * 0.2f), vec2(S * 0.1f, S * 0.06f), 0.0f, ColorRGBA(1.0f, 0.82f, 0.4f, Fade));
			CCCosmetics::DrawEmoticon(pGameClient, EMOTICON_MUSIC, C + vec2(Wave * S * 0.06f, -S * 0.1f), S * 0.46f, Fade);
		}
		else if(str_comp(pId, "e_angel") == 0)
		{
			const float A = 0.5f - 0.5f * std::cos(Time * 3.0f);
			CCCosmetics::DrawGlowDot(pGraphics, C, S * 0.9f, ColorRGBA(0.7f, 0.9f, 1.0f, 0.4f * Fade));
			for(int Side = -1; Side <= 1; Side += 2)
				CCCosmetics::DrawDiamond(pGraphics, C + vec2(Side * S * (0.2f + 0.04f * A), S * 0.04f), S * 0.14f, S * (0.42f + 0.1f * A), Side * (0.9f - 0.5f * A), ColorRGBA(0.9f, 0.97f, 1.0f, Fade));
			CCCosmetics::DrawEllipse(pGraphics, C + vec2(0.0f, -S * 0.2f), vec2(S * 0.1f, S * 0.1f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, Fade));
		}
		break;
	case CCSeason::CAT_PAD:
	{
		const CCCosmetics::SPadStyle Pad = CCCosmetics::PadStyle(pId);
		const vec2 Radius = Pad.m_Tiered ? vec2(S * 0.34f, S * 0.14f) : vec2(S * 0.42f, S * 0.17f);
		const vec2 PadC = C + vec2(0.0f, Pad.m_Tiered ? 0.0f : S * 0.06f);
		if(Pad.m_Tiered)
		{
			// the lower step of a podium
			const vec2 LowC = PadC + vec2(0.0f, S * 0.11f);
			const vec2 LowR = Radius * 1.25f;
			CCCosmetics::DrawEllipse(pGraphics, LowC + vec2(0.0f, S * 0.05f), LowR, 0.0f, CCNeon::Rgb(0x0C0911).WithAlpha(Fade));
			CCCosmetics::DrawEllipse(pGraphics, LowC, LowR, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Pad.m_Fill, 0.6f).WithAlpha(Fade));
			CCCosmetics::DrawEllipseRing(pGraphics, LowC, LowR, 0.8f, Pad.m_Rune.WithAlpha(0.8f * Fade));
			for(int i = 0; i < 7; i++)
			{
				const float A = pi * (0.15f + 0.7f * i / 6.0f);
				const float Blink = 0.5f + 0.5f * std::sin(Time * 3.0f + i * 1.3f);
				CCCosmetics::DrawGlowDot(pGraphics, LowC + vec2(std::cos(A) * LowR.x * 0.98f, std::sin(A) * LowR.y + S * 0.025f), S * 0.018f, Pad.m_Rune.WithAlpha((0.4f + 0.6f * Blink) * Fade));
			}
		}
		CCCosmetics::DrawEllipseGlow(pGraphics, PadC, Radius, Pad.m_Edge.WithAlpha(Fade), 1.0f);
		CCCosmetics::DrawEllipse(pGraphics, PadC + vec2(0.0f, S * 0.06f), Radius, 0.0f, CCNeon::Rgb(0x0C0911));
		CCCosmetics::DrawEllipse(pGraphics, PadC, Radius, 0.0f, CCNeon::Lerp(CCNeon::Rgb(0x1A1322), Pad.m_Fill, 1.0f).WithAlpha(Fade));
		CCCosmetics::DrawEllipseRing(pGraphics, PadC, Radius, 1.0f, Pad.m_Edge.WithAlpha(Fade));
		CCCosmetics::DrawPadDecor(pGraphics, Pad, PadC, Radius, Time, false);
		if(g_Config.m_CcPreviewTees)
		{
			const float Size = S * 0.4f;
			CcDrawPreviewTee(pGraphics, pGameClient, vec2(PadC.x, PadC.y - Size * 0.5f + Radius.y * 0.15f), Size, "e_none", -1.0f, CCCosmetics::SDress(), Time, Fade, vec2(1.0f, 0.12f));
		}
		CCCosmetics::DrawPadDecor(pGraphics, Pad, PadC, Radius, Time, true);
		break;
	}
	case CCSeason::CAT_PLATE:
	{
		const CCCosmetics::SPlateStyle Plate = CCCosmetics::PlateStyle(pId);
		CUIRect Rect;
		Rect.w = std::min(Area.w - 8.0f, S * 1.15f);
		Rect.h = std::min(14.0f, S * 0.30f);
		Rect.x = C.x - Rect.w / 2.0f;
		Rect.y = C.y - Rect.h / 2.0f;
		if(Plate.m_Glow > 0.0f)
			CCNeon::Glow(Rect, Rect.h / 2.0f, Plate.m_Edge.WithAlpha(Fade), Plate.m_Glow, IGraphics::CORNER_ALL, 1.0f, 3);
		const float R = Rect.h / 2.0f;
		if(Plate.m_Gradient)
		{
			CUIRect Outer = Rect;
			Outer.x -= 0.5f;
			Outer.y -= 0.5f;
			Outer.w += 1.0f;
			Outer.h += 1.0f;
			Outer.Draw(Plate.m_Edge.WithAlpha(Plate.m_Edge.a * Fade), IGraphics::CORNER_ALL, R + 0.5f);
			Rect.Draw4(Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Fill2.WithAlpha(Plate.m_Fill2.a * Fade), Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Fill2.WithAlpha(Plate.m_Fill2.a * Fade), IGraphics::CORNER_ALL, R);
		}
		else
			CCNeon::DrawFramed(Rect, Plate.m_Fill.WithAlpha(Plate.m_Fill.a * Fade), Plate.m_Edge.WithAlpha(Plate.m_Edge.a * Fade), R);
		H.Label(Rect, g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name", 7.0f, TEXTALIGN_MC, Plate.m_Text.WithAlpha(Fade));
		break;
	}
	case CCSeason::CAT_HAT:
	case CCSeason::CAT_FACE:
	case CCSeason::CAT_ACC:
	{
		const bool None = str_endswith(pId, "_none") != nullptr;
		if(g_Config.m_CcPreviewTees && !None)
		{
			// your tee wears the item
			CCCosmetics::SDress Dress;
			if(Item.m_Cat == CCSeason::CAT_HAT)
				Dress.m_pHat = pId;
			else if(Item.m_Cat == CCSeason::CAT_FACE)
				Dress.m_pFace = pId;
			else
				Dress.m_pAcc = pId;
			const float HatH = Item.m_Cat == CCSeason::CAT_HAT ? CCCosmetics::HatHeight(pId) : 0.0f;
			const float Size = std::min(S * 0.62f, S * 0.8f / (0.95f + HatH));
			const vec2 Mid(C.x, C.y + Size * (HatH * 0.5f) + S * 0.02f);
			CcDrawPreviewFloor(pGraphics, vec2(C.x, Mid.y + Size * 0.52f), Size, Rare, Fade);
			CcDrawPreviewTee(pGraphics, pGameClient, Mid, Size, "e_none", -1.0f, Dress, Time, Fade, vec2(1.0f, 0.12f));
			break;
		}
		CCCosmetics::DrawDressIcon(pGraphics, pId, C, S * 0.86f, Time, None ? Fade * 0.6f : Fade);
		if(None)
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.05f, S * 0.7f, pi / 4.0f, CCNeon::TEXT_DIM.WithAlpha(Fade));
		break;
	}
	case CCSeason::CAT_FRAME:
	{
		// a round picture with the frame around it
		const bool None = str_comp(pId, "fr_none") == 0;
		const float Reach = CCProfileArt::FrameReach(pId);
		const float R = S * 0.48f / Reach;
		CCCosmetics::DrawEllipse(pGraphics, C, vec2(R, R), 0.0f, ColorRGBA(0.17f, 0.12f, 0.27f, Fade));
		CCCosmetics::DrawEllipse(pGraphics, C + vec2(0.0f, R * 0.42f), vec2(R * 0.62f, R * 0.5f), 0.0f, ColorRGBA(0.3f, 0.23f, 0.43f, Fade));
		CCCosmetics::DrawEllipse(pGraphics, C + vec2(0.0f, -R * 0.2f), vec2(R * 0.3f, R * 0.3f), 0.0f, ColorRGBA(0.42f, 0.34f, 0.58f, Fade));
		if(None)
		{
			CCCosmetics::DrawEllipseRing(pGraphics, C, vec2(R, R), 1.0f, CCNeon::TEXT_DIM.WithAlpha(Fade));
			CCCosmetics::DrawDiamond(pGraphics, C, S * 0.05f, S * 0.58f, pi / 4.0f, CCNeon::TEXT_DIM.WithAlpha(Fade));
		}
		else
			CCProfileArt::DrawFrame(pGraphics, C, R, pId, Time, Fade);
		break;
	}
	case CCSeason::CAT_BANNER:
	{
		CUIRect Banner;
		Banner.w = std::max(8.0f, Area.w - 2.0f);
		Banner.h = std::min(Area.h - 2.0f, Banner.w * 0.62f);
		Banner.x = C.x - Banner.w / 2.0f;
		Banner.y = C.y - Banner.h / 2.0f;
		CCProfileArt::DrawBanner(pGraphics, H.m_pUi, Banner, pId, Time, CCNeon::Scaled(4.0f, Banner), Fade);
		break;
	}
	case CCSeason::CAT_CLAN_AVATAR:
	case CCSeason::CAT_CLAN_BANNER:
	{
		// the preset picture of a clan: ca_<number> and cb_<number>
		CCClan::SClan Tmp;
		const int Preset = str_toint(pId + 3);
		const bool Avatar = Item.m_Cat == CCSeason::CAT_CLAN_AVATAR;
		IGraphics::CTextureHandle Texture;
		if(Avatar)
		{
			Tmp.m_AvatarMode = CCClan::AVATAR_PRESET;
			Tmp.m_AvatarPreset = Preset;
			Texture = pGameClient->m_CClan.AvatarTexture(Tmp);
		}
		else
		{
			Tmp.m_BannerMode = CCClan::BANNER_PRESET;
			Tmp.m_BannerPreset = Preset;
			Texture = pGameClient->m_CClan.BannerTexture(Tmp);
		}
		if(Texture.IsValid() && !Texture.IsNullTexture())
		{
			float W = S * 0.8f, Hh = S * 0.8f;
			if(!Avatar)
			{
				W = std::max(8.0f, Area.w - 2.0f);
				Hh = W * 0.25f;
			}
			CCCosmetics::DrawGlowDot(pGraphics, C, std::max(W, Hh) * 1.3f, Rare.WithAlpha(0.25f * Fade));
			pGraphics->TextureSet(Texture);
			pGraphics->QuadsBegin();
			pGraphics->SetColor(1.0f, 1.0f, 1.0f, Fade);
			const IGraphics::CQuadItem Quad(C.x - W / 2.0f, C.y - Hh / 2.0f, W, Hh);
			pGraphics->QuadsDrawTL(&Quad, 1);
			pGraphics->QuadsEnd();
		}
		break;
	}
	default:
	{
		if(str_comp(pId, "t_none") == 0)
			H.Label(Area, "-", 12.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM.WithAlpha(Fade));
		else
		{
			CUIRect Text = Area;
			Text.VMargin(3.0f, &Text);
			H.Wrapped(Text, Localize(Item.m_pName), 8.0f, TEXTALIGN_MC, Rare.WithAlpha(Fade));
		}
		break;
	}
	}
}

// the icon of a category in the list on the right
static const char *CcCategoryIcon(int Cat)
{
	switch(Cat)
	{
	case CCSeason::CAT_EMOTE: return FontIcon::COMMENT;
	case CCSeason::CAT_PAD: return FontIcon::LAYER_GROUP;
	case CCSeason::CAT_PLATE: return FontIcon::PEN_TO_SQUARE;
	case CCSeason::CAT_TITLE: return FontIcon::BOOKMARK;
	case CCSeason::CAT_HAT: return FontIcon::STAR;
	case CCSeason::CAT_FACE: return FontIcon::EYE;
	case CCSeason::CAT_ACC: return FontIcon::HEART;
	case CCSeason::CAT_FRAME: return FontIcon::CIRCLE;
	case CCSeason::CAT_BANNER: return FontIcon::FLAG_CHECKERED;
	}
	return FontIcon::STAR;
}

void CMenus::RenderCcLocker(CUIRect View)
{
	CCSeason &Season = GameClient()->m_CSeason;
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float Time = CcMenuTime();
	const ColorRGBA Gold = CCNeon::Rgb(0xFFC83D);

	static int s_Cat = CCSeason::CAT_EMOTE;
	static int s_Filter = 0; // 0 all, 1 unlocked, 2 locked
	static char s_aaPreview[CCSeason::NUM_CATS][24];
	static float s_EmoteStart = -100.0f;
	static CButtonContainer s_TeeButton, s_EquipButton, s_PadPrev, s_PadNext, s_FrameButton;
	static CButtonContainer s_aFilterButtons[3];
	static CButtonContainer s_aCatButtons[CCSeason::NUM_CATS];
	static std::vector<CButtonContainer> s_vItemButtons;
	static CScrollRegion s_Scroll;
	s_vItemButtons.resize(std::max<size_t>(s_vItemButtons.size(), CCSeason::NumItems()));

	// the item that is shown in a category: the one the player picked to look at, else the worn one
	const auto Shown = [&](int Cat) -> const char * {
		if(s_aaPreview[Cat][0] && CCSeason::Find(s_aaPreview[Cat]))
			return s_aaPreview[Cat];
		return Season.Equipped(Cat);
	};
	const auto Count = [&](int Cat, int *pOwned) {
		int Total = 0, Owned = 0;
		for(int i = 0; i < CCSeason::NumItems(); i++)
		{
			const CCSeason::SItem &Item = CCSeason::ItemAt(i);
			if(Item.m_Cat != Cat)
				continue;
			Total++;
			Owned += Season.Owned(Item) ? 1 : 0;
		}
		*pOwned = Owned;
		return Total;
	};
	const auto SelectCat = [&](int Cat) {
		if(Cat == s_Cat)
			return;
		// what you only looked at goes back to what you wear
		s_aaPreview[s_Cat][0] = '\0';
		s_Cat = Cat;
	};
	const auto Pick = [&](const CCSeason::SItem &Item, bool Equip) {
		str_copy(s_aaPreview[Item.m_Cat], Item.m_pId);
		if(Equip && Season.Owned(Item))
			Season.Equip(Item.m_Cat, Item.m_pId);
		if(Item.m_Cat == CCSeason::CAT_EMOTE)
			s_EmoteStart = Time;
	};

	CUIRect Left, Middle, Cats;
	View.VSplitLeft(std::clamp(View.w * 0.3f, 165.0f, 220.0f), &Left, &Middle);
	Middle.VSplitLeft(8.0f, nullptr, &Middle);
	Middle.VSplitRight(std::clamp(View.w * 0.17f, 92.0f, 124.0f), &Middle, &Cats);
	Middle.VSplitRight(8.0f, &Middle, nullptr);

	// =====================================================================
	// your tee on its pad, and the card of what you look at
	// =====================================================================
	{
		CUIRect Body = H.Card(Left, CCStyle::Upper(Localize("Locker")).c_str());
		CUIRect Stage, Info;
		Body.HSplitBottom(84.0f, &Stage, &Info);
		Stage.HSplitBottom(4.0f, &Stage, nullptr);
		CCNeon::DrawFramed(Stage, CCNeon::INPUT.WithAlpha(0.55f), CCNeon::LINE, CCNeon::Scaled(6.0f, Stage));

		const bool ProfileView = s_Cat == CCSeason::CAT_FRAME || s_Cat == CCSeason::CAT_BANNER;
		if(ProfileView)
		{
			// the profile as it will look: the banner, the picture in its frame and the name
			CUIRect Card = Stage;
			Card.Margin(3.0f, &Card);
			CUIRect BannerRect;
			Card.HSplitTop(Card.h * 0.48f, &BannerRect, nullptr);
			CCProfileArt::DrawBanner(Graphics(), Ui(), BannerRect, Shown(CCSeason::CAT_BANNER), Time, 6.0f);
			CCNeon::DrawTube(BannerRect, 6.0f, CCNeon::PRIMARY_EDGE.WithAlpha(0.4f), 0.6f);
			const char *pFrame = Shown(CCSeason::CAT_FRAME);
			const float Reach = CCProfileArt::FrameReach(pFrame);
			const float R = std::clamp(std::min(Card.w * 0.5f, Card.h * 0.5f) * 0.44f / std::max(1.0f, Reach * 0.78f), 12.0f, 40.0f);
			const vec2 Mid(Card.x + Card.w / 2.0f, BannerRect.y + BannerRect.h + R * 0.35f);
			Ui()->ClipEnable(&Stage);
			CCCosmetics::DrawEllipse(Graphics(), Mid, vec2(R + 2.0f, R + 2.0f), 0.0f, CCNeon::Rgb(0x0C0911));
			CCCosmetics::DrawEllipse(Graphics(), Mid, vec2(R, R), 0.0f, ColorRGBA(0.2f, 0.14f, 0.3f, 1.0f));
			if(g_Config.m_CcPreviewTees)
				CcDrawPreviewTee(Graphics(), GameClient(), vec2(Mid.x, Mid.y - R * 0.05f), R * 1.25f, "e_none", -1.0f, CCCosmetics::SDress(), Time, 1.0f, vec2(1.0f, 0.12f));
			CCProfileArt::DrawFrame(Graphics(), Mid, R, pFrame, Time);
			Ui()->ClipDisable();
			CUIRect NameRect = Card;
			NameRect.y = Mid.y + R * std::max(1.25f, Reach * 0.9f);
			NameRect.h = std::max(0.0f, Card.y + Card.h - NameRect.y);
			if(NameRect.h > 8.0f)
				H.Label(NameRect, g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name", 10.0f, TEXTALIGN_MC, CCNeon::TEXT);
		}
		else
		{
			// the pad switch sits at the bottom of the stage
			CUIRect PadBar;
			Stage.HSplitBottom(18.0f, &Stage, &PadBar);
			PadBar.VMargin(4.0f, &PadBar);
			PadBar.HSplitBottom(2.0f, &PadBar, nullptr);

			CCCosmetics::SStand Stand;
			// a tall hat must still fit into the picture
			const float HatH = CCCosmetics::HatHeight(Shown(CCSeason::CAT_HAT));
			const float Rx = std::clamp(std::min({Stage.w * 0.30f, Stage.h * 0.30f, (Stage.h * 0.60f - 3.0f) / (1.35f * (0.93f + HatH))}), 18.0f, 50.0f);
			Stand.m_Radius = Rx;
			Stand.m_Center = vec2(Stage.x + Stage.w / 2.0f, Stage.y + Stage.h * 0.6f);
			Stand.m_pSkin = g_Config.m_ClPlayerSkin;
			Stand.m_Custom = g_Config.m_ClPlayerUseCustomColor != 0;
			Stand.m_Body = g_Config.m_ClPlayerColorBody;
			Stand.m_Feet = g_Config.m_ClPlayerColorFeet;
			Stand.m_pName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Name";
			Stand.m_pPad = Shown(CCSeason::CAT_PAD);
			Stand.m_pPlate = Shown(CCSeason::CAT_PLATE);
			Stand.m_pTitle = Shown(CCSeason::CAT_TITLE);
			Stand.m_pEmote = Shown(CCSeason::CAT_EMOTE);
			Stand.m_pHat = Shown(CCSeason::CAT_HAT);
			Stand.m_pFace = Shown(CCSeason::CAT_FACE);
			Stand.m_pAcc = Shown(CCSeason::CAT_ACC);
			Stand.m_Self = true;
			Stand.m_Look = Ui()->MousePos();

			// the emote plays again and again, a click on the tee plays it now
			const float Length = CCCosmetics::EmoteLength(Stand.m_pEmote);
			float T = Time - s_EmoteStart;
			if(T < 0.0f || T > Length + 2.2f)
			{
				s_EmoteStart = Time;
				T = 0.0f;
			}
			Stand.m_EmoteT = T;
			Ui()->ClipEnable(&Stage);
			RenderCcStand(Stand);
			Ui()->ClipDisable();

			CUIRect TeeHit;
			TeeHit.x = Stand.m_Center.x - Rx;
			TeeHit.y = Stand.m_Center.y - Rx * 1.8f;
			TeeHit.w = Rx * 2.0f;
			TeeHit.h = Rx * 1.8f;
			if(Ui()->DoButtonLogic(&s_TeeButton, 0, &TeeHit, BUTTONFLAG_LEFT))
				s_EmoteStart = Time;

			// the worn frame in a small circle in the corner, a click opens the frames
			{
				CUIRect FrameRect;
				FrameRect.w = 26.0f;
				FrameRect.h = 26.0f;
				FrameRect.x = Stage.x + Stage.w - FrameRect.w - 5.0f;
				FrameRect.y = Stage.y + 5.0f;
				const char *pFrame = Season.Equipped(CCSeason::CAT_FRAME);
				const float Reach = CCProfileArt::FrameReach(pFrame);
				const float R = FrameRect.w * 0.5f / std::max(1.0f, Reach);
				const vec2 Mid(FrameRect.x + FrameRect.w / 2.0f, FrameRect.y + FrameRect.h / 2.0f);
				const float Hover = Ui()->HoverAnim(&s_FrameButton);
				CCCosmetics::DrawEllipse(Graphics(), Mid, vec2(R, R), 0.0f, CCNeon::Lerp(ColorRGBA(0.2f, 0.14f, 0.3f, 1.0f), CCNeon::HOVER, Hover));
				if(str_comp(pFrame, "fr_none") == 0 || !pFrame[0])
					CCCosmetics::DrawEllipseRing(Graphics(), Mid, vec2(R, R), 0.8f, CCNeon::TEXT_DIM);
				else
					CCProfileArt::DrawFrame(Graphics(), Mid, R, pFrame, Time);
				if(Ui()->DoButtonLogic(&s_FrameButton, 0, &FrameRect, BUTTONFLAG_LEFT))
					SelectCat(CCSeason::CAT_FRAME);
			}

			// ◂ podium ▸ goes through the pads: the ones you have are put on, the others are only shown
			{
				std::vector<int> vPads;
				int Current = 0;
				for(int i = 0; i < CCSeason::NumItems(); i++)
				{
					const CCSeason::SItem &Item = CCSeason::ItemAt(i);
					if(Item.m_Cat != CCSeason::CAT_PAD)
						continue;
					if(str_comp(Item.m_pId, Shown(CCSeason::CAT_PAD)) == 0)
						Current = (int)vPads.size();
					vPads.push_back(i);
				}
				CUIRect PrevRect, NextRect, NameRect;
				PadBar.VSplitLeft(PadBar.h, &PrevRect, &NameRect);
				NameRect.VSplitRight(PadBar.h, &NameRect, &NextRect);
				int Step = 0;
				if(H.Button(&s_PadPrev, PrevRect, false, !vPads.empty()))
					Step = -1;
				if(H.Button(&s_PadNext, NextRect, false, !vPads.empty()))
					Step = 1;
				H.Icon(PrevRect, FontIcon::CHEVRON_LEFT, 7.0f, CCNeon::TEXT_SUB);
				H.Icon(NextRect, FontIcon::CHEVRON_RIGHT, 7.0f, CCNeon::TEXT_SUB);
				const CCSeason::SItem *pPad = CCSeason::Find(Shown(CCSeason::CAT_PAD));
				char aPad[96];
				str_format(aPad, sizeof(aPad), "%s: %s", Localize("Podium"), pPad ? Localize(pPad->m_pName) : "-");
				H.Label(NameRect, aPad, 7.5f, TEXTALIGN_MC, pPad && !Season.Owned(*pPad) ? CCNeon::TEXT_DIM : CCNeon::TEXT_SUB);
				if(Step != 0 && !vPads.empty())
				{
					const int Size = (int)vPads.size();
					Pick(CCSeason::ItemAt(vPads[((Current + Step) % Size + Size) % Size]), true);
				}
			}
		}

		// what you look at: its name, its rarity, how it is unlocked and the button to put it on
		const CCSeason::SItem *pItem = CCSeason::Find(Shown(s_Cat));
		CCNeon::DrawFramed(Info, CCNeon::ELEVATED.WithAlpha(0.55f), pItem ? CCSeason::RarityColor(pItem->m_Rarity).WithAlpha(0.35f) : CCNeon::LINE, CCNeon::Scaled(6.0f, Info));
		CUIRect Inner;
		Info.Margin(5.0f, &Inner);
		if(pItem)
		{
			const ColorRGBA Rare = CCSeason::RarityColor(pItem->m_Rarity);
			const bool Owned = Season.Owned(*pItem);
			const bool Worn = str_comp(Season.Equipped(pItem->m_Cat), pItem->m_pId) == 0;
			CUIRect Line, ButtonRect;
			Inner.HSplitBottom(18.0f, &Inner, &ButtonRect);
			Inner.HSplitTop(13.0f, &Line, &Inner);
			H.Label(Line, Localize(pItem->m_pName), 11.0f, TEXTALIGN_MC, Rare);
			Inner.HSplitTop(10.0f, &Line, &Inner);
			char aBuf[96];
			str_format(aBuf, sizeof(aBuf), "%s · %s", Localize(CCSeason::RarityName(pItem->m_Rarity)), Localize(CCSeason::CategoryName(pItem->m_Cat), "Locker"));
			H.Label(Line, aBuf, 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
			Inner.HSplitTop(3.0f, nullptr, &Inner);
			Inner.HSplitTop(12.0f, &Line, &Inner);
			if(Owned)
			{
				CUIRect Chip = Line;
				Chip.w = std::min(Line.w, 76.0f);
				Chip.x = Line.x + (Line.w - Chip.w) / 2.0f;
				H.Pill(Chip, Worn ? Localize("Equipped") : Localize("Unlocked"), 7.5f, Worn ? Gold : CCNeon::TEXT_SUB);
			}
			else
			{
				char aUnlock[96];
				Season.UnlockText(*pItem, aUnlock, sizeof(aUnlock));
				CUIRect IconRect, TextRect;
				const float TextW = std::min(TextRender()->TextWidth(8.0f, aUnlock), Line.w - 14.0f);
				TextRect = Line;
				TextRect.w = TextW + 4.0f;
				TextRect.x = Line.x + (Line.w - TextRect.w) / 2.0f + 6.0f;
				IconRect = TextRect;
				IconRect.w = 10.0f;
				IconRect.x = TextRect.x - 11.0f;
				H.Icon(IconRect, FontIcon::LOCK, 7.0f, CCNeon::TEXT_SUB);
				H.Label(TextRect, aUnlock, 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
			}

			const bool CanEquip = Owned && !Worn;
			if(H.Button(&s_EquipButton, ButtonRect, true, CanEquip))
				Pick(*pItem, true);
			const char *pButton = Worn ? Localize("Equipped") : Owned ? Localize("Equip") :
										    Localize("Locked");
			H.Label(ButtonRect, CCStyle::Upper(pButton).c_str(), 8.0f, TEXTALIGN_MC, CanEquip ? CCNeon::TEXT : CCNeon::TEXT_DIM);
		}
		else
			H.Label(Inner, Localize("Pick something on the right"), 8.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}

	// =====================================================================
	// the categories, one under the other
	// =====================================================================
	{
		CUIRect Body = H.Card(Cats, CCStyle::Upper(Localize("Category")).c_str());
		const float RowH = std::clamp((Body.h - 3.0f * (CCSeason::NUM_CATS - 1)) / CCSeason::NUM_CATS, 14.0f, 24.0f);
		for(int Cat = 0; Cat < CCSeason::NUM_CATS; Cat++)
		{
			CUIRect Row;
			Body.HSplitTop(RowH, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			int Owned = 0;
			const int Total = Count(Cat, &Owned);
			const bool Selected = s_Cat == Cat;
			if(Selected)
				CCNeon::DrawSelected(Row, 5.0f);
			else
				CCNeon::DrawSecondary(Row, Ui()->HotItem() == &s_aCatButtons[Cat], Ui()->CheckActiveItem(&s_aCatButtons[Cat]), IGraphics::CORNER_ALL, 5.0f);
			CUIRect IconRect, Label, Counter;
			Row.VMargin(5.0f, &Label);
			Label.VSplitLeft(12.0f, &IconRect, &Label);
			Label.VSplitLeft(4.0f, nullptr, &Label);
			Label.VSplitRight(28.0f, &Label, &Counter);
			const ColorRGBA Color = Selected ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB;
			H.Icon(IconRect, CcCategoryIcon(Cat), 7.5f, Color);
			H.Label(Label, Localize(CCSeason::CategoryName(Cat), "Locker"), 8.0f, TEXTALIGN_ML, Selected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			char aCount[24];
			str_format(aCount, sizeof(aCount), "%d/%d", Owned, Total);
			H.Label(Counter, aCount, 7.0f, TEXTALIGN_MR, Owned == Total ? Gold : CCNeon::TEXT_DIM);
			if(Ui()->DoButtonLogic(&s_aCatButtons[Cat], 0, &Row, BUTTONFLAG_LEFT))
				SelectCat(Cat);
		}
	}

	// =====================================================================
	// the things you can wear
	// =====================================================================
	CCNeon::DrawGlass(Middle, CCNeon::Scaled(8.0f, Middle), CCNeon::NEON, 0.5f, 0.74f);
	CUIRect Body, Header;
	Middle.Margin(9.0f, &Body);
	Body.HSplitTop(16.0f, &Header, &Body);
	Body.HSplitTop(7.0f, nullptr, &Body);
	{
		// the name of the category, how much of it you have and the filter
		int Owned = 0;
		const int Total = Count(s_Cat, &Owned);
		CUIRect Title, Filters;
		Header.VSplitRight(std::min(Header.w * 0.55f, 170.0f), &Title, &Filters);
		CUIRect Name, Counter;
		const char *pName = Localize(CCSeason::CategoryName(s_Cat), "Locker");
		const std::string Upper = CCStyle::Upper(pName);
		Title.VSplitLeft(std::min(Title.w * 0.7f, TextRender()->TextWidth(11.0f, Upper.c_str()) + 6.0f), &Name, &Counter);
		H.Label(Name, Upper.c_str(), 11.0f, TEXTALIGN_ML, CCNeon::TEXT);
		char aCount[32];
		str_format(aCount, sizeof(aCount), "%d / %d", Owned, Total);
		H.Label(Counter, aCount, 8.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);

		const char *apFilters[3] = {Localize("All"), Localize("Unlocked"), Localize("Locked")};
		for(int i = 0; i < 3; i++)
		{
			CUIRect Seg;
			Filters.VSplitLeft((Filters.w - 3.0f * (2 - i)) / (3 - i), &Seg, &Filters);
			Filters.VSplitLeft(3.0f, nullptr, &Filters);
			const bool Selected = s_Filter == i;
			if(Selected)
				CCNeon::DrawSelected(Seg, 5.0f);
			else
				CCNeon::DrawSecondary(Seg, Ui()->HotItem() == &s_aFilterButtons[i], Ui()->CheckActiveItem(&s_aFilterButtons[i]), IGraphics::CORNER_ALL, 5.0f);
			H.Label(Seg, apFilters[i], 7.5f, TEXTALIGN_MC, Selected ? CCNeon::ACCENT_TEXT : CCNeon::TEXT_SUB);
			if(Ui()->DoButtonLogic(&s_aFilterButtons[i], 0, &Seg, BUTTONFLAG_LEFT))
				s_Filter = i;
		}
	}

	// the grid
	const int Cols = std::clamp((int)((Body.w + 4.0f) / 84.0f), 3, 7);
	const float Gap = 6.0f;
	const float CardW = (Body.w - 8.0f - Gap * (Cols - 1)) / Cols;
	const float CardH = std::min(CardW * 1.02f, 90.0f);
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = CardH + Gap;
	s_Scroll.Begin(&Body, &ScrollParams);

	std::vector<int> vItems;
	for(int i = 0; i < CCSeason::NumItems(); i++)
	{
		const CCSeason::SItem &Item = CCSeason::ItemAt(i);
		if(Item.m_Cat != s_Cat)
			continue;
		const bool Owned = Season.Owned(Item);
		if((s_Filter == 1 && !Owned) || (s_Filter == 2 && Owned))
			continue;
		vItems.push_back(i);
	}
	if(vItems.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(40.0f, &Empty, &Body);
		s_Scroll.AddRect(Empty);
		H.Label(Empty, s_Filter == 2 ? Localize("You have everything here") : Localize("Nothing here yet"), 9.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}

	int Clicked = -1;
	bool DoubleClicked = false;
	for(size_t Index = 0; Index < vItems.size(); Index += Cols)
	{
		CUIRect Row;
		Body.HSplitTop(CardH, &Row, &Body);
		Body.HSplitTop(Gap, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		for(int Col = 0; Col < Cols && Index + Col < vItems.size(); Col++)
		{
			const int ItemIndex = vItems[Index + Col];
			const CCSeason::SItem &Item = CCSeason::ItemAt(ItemIndex);
			CUIRect Card;
			Card.x = Row.x + Col * (CardW + Gap);
			Card.y = Row.y;
			Card.w = CardW;
			Card.h = CardH;

			const bool Owned = Season.Owned(Item);
			const bool Worn = str_comp(Season.Equipped(Item.m_Cat), Item.m_pId) == 0;
			const bool Looked = str_comp(Shown(Item.m_Cat), Item.m_pId) == 0;
			const ColorRGBA Rare = CCSeason::RarityColor(Item.m_Rarity);
			const float Hover = Ui()->HoverAnim(&s_vItemButtons[ItemIndex]);
			const float R = CCNeon::Scaled(7.0f, Card);

			// the picked card shines gold, the worn one in its rarity
			if(Looked)
				CCNeon::Glow(Card, R, Gold, 0.65f + 0.2f * std::sin(Time * 3.0f), IGraphics::CORNER_ALL, 1.0f, 3);
			else if(Worn)
				CCNeon::Glow(Card, R, Rare, 0.5f, IGraphics::CORNER_ALL, 1.0f, 2);
			const ColorRGBA Edge = Looked ? Gold : Worn ? Rare.WithAlpha(0.8f) :
								      Rare.WithAlpha(0.2f + 0.35f * Hover);
			CCNeon::DrawFramed(Card, CCNeon::Lerp(CCNeon::ELEVATED, CCNeon::HOVER, Hover), Edge, R, IGraphics::CORNER_ALL, Looked ? 1.0f : 0.5f);

			CUIRect IconArea, NameArea, Bar;
			Card.HSplitBottom(3.0f, &IconArea, &Bar);
			IconArea.HSplitBottom(12.0f, &IconArea, &NameArea);
			IconArea.Margin(4.0f, &IconArea);
			Ui()->ClipEnable(&Card);
			CcDrawItemIcon(Graphics(), GameClient(), H, Item, IconArea, Time, !Owned);
			Ui()->ClipDisable();
			if(Item.m_Cat != CCSeason::CAT_TITLE)
			{
				NameArea.VMargin(4.0f, &NameArea);
				H.Label(NameArea, Localize(Item.m_pName), 7.5f, TEXTALIGN_MC, Owned ? CCNeon::TEXT : CCNeon::TEXT_DIM);
			}
			// the rarity as a thin bar at the bottom
			Bar.VMargin(R * 0.6f, &Bar);
			Bar.HSplitTop(1.5f, &Bar, nullptr);
			Bar.Draw(Rare.WithAlpha(Owned ? 0.9f : 0.4f), IGraphics::CORNER_ALL, 0.75f);

			if(!Owned)
			{
				Card.Draw(ColorRGBA(0.03f, 0.02f, 0.05f, 0.38f), IGraphics::CORNER_ALL, R);
				CUIRect LockRect;
				LockRect.w = 13.0f;
				LockRect.h = 13.0f;
				LockRect.x = Card.x + Card.w - LockRect.w - 3.0f;
				LockRect.y = Card.y + 3.0f;
				LockRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.45f), IGraphics::CORNER_ALL, 6.5f);
				H.Icon(LockRect, FontIcon::LOCK, 6.5f, CCNeon::TEXT_SUB);
				if(Item.m_Level > 0)
				{
					char aLevel[16];
					str_format(aLevel, sizeof(aLevel), "%s %d", Localize("Lv."), Item.m_Level);
					CUIRect LevelRect;
					LevelRect.x = Card.x + 3.0f;
					LevelRect.y = Card.y + 3.0f;
					LevelRect.h = 11.0f;
					LevelRect.w = TextRender()->TextWidth(6.5f, aLevel) + 8.0f;
					H.Pill(LevelRect, aLevel, 6.5f, CCNeon::TEXT_SUB);
				}
			}
			else if(Worn)
			{
				CUIRect Chip;
				const char *pWorn = Localize("Equipped");
				Chip.x = Card.x + 3.0f;
				Chip.y = Card.y + 3.0f;
				Chip.h = 11.0f;
				Chip.w = std::min(Card.w - 6.0f, TextRender()->TextWidth(6.5f, pWorn) + 10.0f);
				H.Pill(Chip, pWorn, 6.5f, Gold);
			}

			if(Ui()->DoButtonLogic(&s_vItemButtons[ItemIndex], 0, &Card, BUTTONFLAG_LEFT))
			{
				Clicked = ItemIndex;
				DoubleClicked = Ui()->DoDoubleClickLogic(&s_vItemButtons[ItemIndex]);
			}
		}
	}
	s_Scroll.End();

	// a click looks at a thing, a double click (or the button) puts it on
	if(Clicked >= 0)
		Pick(CCSeason::ItemAt(Clicked), DoubleClicked);
}
