/* Cr1stal Client: how the cosmetics of the lobby are drawn. Based on DDNet, see licence.txt. */
#include "cclient_cosmetics.h"

#include <base/math.h>
#include <base/str.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace CCCosmetics
{

	static float Smooth(float X)
	{
		X = std::clamp(X, 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}

	static float Fract(float X)
	{
		return X - std::floor(X);
	}

	// a number from 0 to 1 that is always the same for the same two inputs
	static float Hash01(int A, int B)
	{
		uint32_t X = (uint32_t)A * 374761393u + (uint32_t)B * 668265263u;
		X = (X ^ (X >> 13)) * 1274126177u;
		X ^= X >> 16;
		return (float)(X & 0xFFFFFF) / (float)0xFFFFFF;
	}

	// ---------------------------------------------------------------------------
	// shapes
	// ---------------------------------------------------------------------------

	static void DrawArcInternal(IGraphics *pGraphics, vec2 Center, vec2 Radius, float InnerScale, float From, float To, ColorRGBA Color)
	{
		if(Color.a <= 0.0f || Radius.x <= 0.0f || Radius.y <= 0.0f || To <= From)
			return;
		constexpr int MAX_SEGMENTS = 96;
		const float Part = std::min(1.0f, (To - From) / (2.0f * pi));
		const int Segments = std::clamp((int)(std::max(Radius.x, 4.0f) * 3.0f * Part), 4, MAX_SEGMENTS);
		IGraphics::CFreeformItem aItems[MAX_SEGMENTS];
		for(int i = 0; i < Segments; i++)
		{
			const float A0 = From + (To - From) * i / Segments;
			const float A1 = From + (To - From) * (i + 1) / Segments;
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

	void DrawEllipse(IGraphics *pGraphics, vec2 Center, vec2 Radius, float InnerScale, ColorRGBA Color)
	{
		// a full circle needs more segments than an arc of the same radius
		if(Color.a <= 0.0f || Radius.x <= 0.0f || Radius.y <= 0.0f)
			return;
		constexpr int MAX_SEGMENTS = 96;
		const int Segments = std::clamp((int)(Radius.x * 3.0f), 40, MAX_SEGMENTS);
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
		DrawEllipse(pGraphics, Center, Radius, std::clamp(1.0f - Thickness / std::max(Radius.x, 0.01f), 0.0f, 0.99f), Color);
	}

	void DrawEllipseArc(IGraphics *pGraphics, vec2 Center, vec2 Radius, float Thickness, float From, float To, ColorRGBA Color)
	{
		DrawArcInternal(pGraphics, Center, Radius, std::clamp(1.0f - Thickness / std::max(Radius.x, 0.01f), 0.0f, 0.99f), From, To, Color);
	}

	static IGraphics::CTextureHandle s_GlowTexture;

	void SetGlowTexture(IGraphics::CTextureHandle Texture)
	{
		s_GlowTexture = Texture;
	}

	void DrawGlowDot(IGraphics *pGraphics, vec2 Center, float Size, ColorRGBA Color)
	{
		if(Color.a <= 0.0f || Size <= 0.0f || !s_GlowTexture.IsValid() || s_GlowTexture.IsNullTexture())
			return;
		pGraphics->TextureSet(s_GlowTexture);
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		const IGraphics::CQuadItem Quad(Center.x - Size / 2.0f, Center.y - Size / 2.0f, Size, Size);
		pGraphics->QuadsDrawTL(&Quad, 1);
		pGraphics->QuadsEnd();
	}

	void DrawEllipseGlow(IGraphics *pGraphics, vec2 Center, vec2 Radius, ColorRGBA Color, float Strength)
	{
		if(Strength <= 0.0f)
			return;
		if(s_GlowTexture.IsValid() && !s_GlowTexture.IsNullTexture())
		{
			// the picture is brightest in the middle and fades to nothing at its edge
			pGraphics->TextureSet(s_GlowTexture);
			pGraphics->QuadsBegin();
			pGraphics->SetColor(Color.r, Color.g, Color.b, std::min(0.9f, Color.a * Strength * 0.42f));
			const vec2 Half(Radius.x * 1.75f, Radius.y * 2.5f + Radius.x * 0.06f);
			const IGraphics::CQuadItem Quad(Center.x - Half.x, Center.y - Half.y, Half.x * 2.0f, Half.y * 2.0f);
			pGraphics->QuadsDrawTL(&Quad, 1);
			pGraphics->QuadsEnd();
			return;
		}
		for(int i = 7; i >= 1; i--)
		{
			const float Grow = i * 1.5f;
			DrawEllipse(pGraphics, Center, vec2(Radius.x + Grow, Radius.y + Grow * 0.45f), 0.0f, Color.WithAlpha(Color.a * Strength * 0.04f));
		}
	}

	void DrawBeam(IGraphics *pGraphics, vec2 Base, float WidthBottom, float WidthTop, float Height, ColorRGBA Color)
	{
		if(Color.a <= 0.0f || Height <= 0.0f)
			return;
		const IGraphics::CFreeformItem Item(
			vec2(Base.x - WidthTop / 2.0f, Base.y - Height), vec2(Base.x + WidthTop / 2.0f, Base.y - Height),
			vec2(Base.x - WidthBottom / 2.0f, Base.y), vec2(Base.x + WidthBottom / 2.0f, Base.y));
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor4(Color.WithAlpha(0.0f), Color.WithAlpha(0.0f), Color, Color);
		pGraphics->QuadsDrawFreeform(&Item, 1);
		pGraphics->QuadsEnd();
	}

	void DrawCrown(IGraphics *pGraphics, vec2 C, float Size, ColorRGBA Color)
	{
		if(Color.a <= 0.0f || Size <= 0.0f)
			return;
		// a band with three points on top
		const float W = Size, H = Size * 0.62f;
		const float Left = C.x - W / 2.0f, Right = C.x + W / 2.0f;
		const float Bottom = C.y + H / 2.0f, Rim = C.y + H * 0.15f, Tip = C.y - H / 2.0f;
		const IGraphics::CFreeformItem aItems[4] = {
			IGraphics::CFreeformItem(vec2(Left, Rim), vec2(Right, Rim), vec2(Left, Bottom), vec2(Right, Bottom)),
			IGraphics::CFreeformItem(vec2(Left, Tip), vec2(Left + W * 0.22f, Rim), vec2(Left, Rim), vec2(Left + W * 0.40f, Rim)),
			IGraphics::CFreeformItem(vec2(C.x, Tip - H * 0.12f), vec2(C.x + W * 0.24f, Rim), vec2(C.x - W * 0.24f, Rim), vec2(C.x, Rim)),
			IGraphics::CFreeformItem(vec2(Right, Tip), vec2(Right, Rim), vec2(Right - W * 0.22f, Rim), vec2(Right - W * 0.40f, Rim))};
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(aItems, 4);
		pGraphics->QuadsEnd();
	}

	void DrawFireTongue(IGraphics *pGraphics, vec2 Base, float Angle, float Length, float Width, float Sway, ColorRGBA Hot, ColorRGBA Mid, ColorRGBA Cool, float Alpha)
	{
		if(Alpha <= 0.0f || Length <= 0.5f || Width <= 0.1f)
			return;
		constexpr int SEGMENTS = 7;
		const vec2 Dir(std::cos(Angle), std::sin(Angle));
		const vec2 Side(-Dir.y, Dir.x);
		const auto ColorAt = [&](float K) {
			ColorRGBA Color;
			if(K < 0.3f)
			{
				const float T = K / 0.3f;
				Color = ColorRGBA(Hot.r + (Mid.r - Hot.r) * T, Hot.g + (Mid.g - Hot.g) * T, Hot.b + (Mid.b - Hot.b) * T, 0.95f);
			}
			else
			{
				const float T = std::min(1.0f, (K - 0.3f) / 0.45f);
				Color = ColorRGBA(Mid.r + (Cool.r - Mid.r) * T, Mid.g + (Cool.g - Mid.g) * T, Mid.b + (Cool.b - Mid.b) * T, 0.8f - 0.45f * T);
			}
			if(K > 0.75f)
				Color.a *= 1.0f - (K - 0.75f) / 0.25f;
			Color.a *= Alpha;
			return Color;
		};
		// the middle line bends with the sway, the width is round at the base and sharp at the tip
		const auto Point = [&](float K, float SideSign) {
			const float Half = Width * std::pow(1.0f - K, 0.85f) * (0.75f + 0.35f * std::sin(std::min(1.0f, K * 2.4f) * pi * 0.5f));
			return Base + Dir * (Length * K) + Side * (Sway * K * K + SideSign * Half);
		};
		pGraphics->TextureClear();
		pGraphics->BlendAdditive();
		pGraphics->QuadsBegin();
		for(int i = 0; i < SEGMENTS; i++)
		{
			const float K0 = (float)i / SEGMENTS, K1 = (float)(i + 1) / SEGMENTS;
			const ColorRGBA C0 = ColorAt(K0), C1 = ColorAt(K1);
			pGraphics->SetColor4(C1, C1, C0, C0);
			const IGraphics::CFreeformItem Item(Point(K1, -1.0f), Point(K1, 1.0f), Point(K0, -1.0f), Point(K0, 1.0f));
			pGraphics->QuadsDrawFreeform(&Item, 1);
		}
		pGraphics->QuadsEnd();
		pGraphics->BlendNormal();
	}

	void DrawDiamond(IGraphics *pGraphics, vec2 Center, float Width, float Height, float Rotation, ColorRGBA Color)
	{
		if(Color.a <= 0.0f)
			return;
		const float Cos = std::cos(Rotation), Sin = std::sin(Rotation);
		const auto Point = [&](float X, float Y) { return Center + vec2(X * Cos - Y * Sin, X * Sin + Y * Cos); };
		const IGraphics::CFreeformItem Item(Point(0.0f, -Height / 2.0f), Point(Width / 2.0f, 0.0f), Point(-Width / 2.0f, 0.0f), Point(0.0f, Height / 2.0f));
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(&Item, 1);
		pGraphics->QuadsEnd();
	}

	void DrawSnowflake(IGraphics *pGraphics, vec2 Center, float Size, float Rotation, ColorRGBA Color)
	{
		if(Color.a <= 0.0f || Size <= 0.0f)
			return;
		const float Half = Size / 2.0f;
		const float Width = std::max(Size * 0.05f, 0.18f);
		IGraphics::CFreeformItem aItems[9];
		for(int i = 0; i < 3; i++)
		{
			const float A = Rotation + i * pi / 3.0f;
			const vec2 Dir(std::cos(A), std::sin(A));
			const vec2 Perp(-Dir.y, Dir.x);
			aItems[i] = IGraphics::CFreeformItem(Center - Dir * Half - Perp * Width, Center - Dir * Half + Perp * Width, Center + Dir * Half - Perp * Width, Center + Dir * Half + Perp * Width);
			// the little branches near the tips of two opposite arms
			for(int Side = 0; Side < 2; Side++)
			{
				const float Sign = Side ? 1.0f : -1.0f;
				const vec2 Base = Center + Dir * Half * 0.55f * Sign;
				const vec2 BranchA = Dir * Sign * Half * 0.28f + Perp * Half * 0.28f;
				const vec2 BranchB = Dir * Sign * Half * 0.28f - Perp * Half * 0.28f;
				aItems[3 + i * 2 + Side] = IGraphics::CFreeformItem(Base - Perp * Width * 0.8f, Base + Perp * Width * 0.8f, Base + BranchA - Perp * Width * 0.8f, Base + BranchA + Perp * Width * 0.8f);
				(void)BranchB;
			}
		}
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(aItems, 9);
		pGraphics->QuadsEnd();
	}

	void DrawCheck(IGraphics *pGraphics, vec2 Center, float Size, ColorRGBA Color)
	{
		if(Color.a <= 0.0f)
			return;
		const float W = std::max(Size * 0.12f, 0.3f);
		const vec2 A = Center + vec2(-Size * 0.40f, Size * 0.02f);
		const vec2 B = Center + vec2(-Size * 0.10f, Size * 0.32f);
		const vec2 C = Center + vec2(Size * 0.42f, -Size * 0.30f);
		const auto Bar = [&](vec2 P, vec2 Q) {
			const vec2 Dir = normalize(Q - P);
			const vec2 Perp(-Dir.y * W, Dir.x * W);
			return IGraphics::CFreeformItem(P - Perp - Dir * W, P + Perp - Dir * W, Q - Perp + Dir * W, Q + Perp + Dir * W);
		};
		const IGraphics::CFreeformItem aItems[2] = {Bar(A, B), Bar(B, C)};
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(aItems, 2);
		pGraphics->QuadsEnd();
	}

	void DrawEmoticon(CGameClient *pGameClient, int Emoticon, vec2 Center, float Size, float Alpha)
	{
		if(Alpha <= 0.0f || Emoticon < 0 || Emoticon >= NUM_EMOTICONS)
			return;
		IGraphics *pGraphics = pGameClient->Graphics();
		pGraphics->TextureSet(pGameClient->m_EmoticonsSkin.m_aSpriteEmoticons[Emoticon]);
		pGraphics->QuadsSetSubset(0, 0, 1, 1);
		pGraphics->QuadsBegin();
		pGraphics->SetColor(1.0f, 1.0f, 1.0f, Alpha);
		const IGraphics::CQuadItem Quad(Center.x - Size / 2.0f, Center.y - Size / 2.0f, Size, Size);
		pGraphics->QuadsDrawTL(&Quad, 1);
		pGraphics->QuadsEnd();
	}

	// ---------------------------------------------------------------------------
	// pads
	// ---------------------------------------------------------------------------

	SPadStyle PadStyle(const char *pId)
	{
		SPadStyle Style;
		Style.m_Edge = ColorRGBA(1.0f, 0.157f, 0.353f, 1.0f);
		Style.m_Fill = ColorRGBA(0.30f, 0.07f, 0.12f, 1.0f);
		if(str_comp(pId, "p_ember") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.52f, 0.16f, 1.0f);
			Style.m_Fill = ColorRGBA(0.28f, 0.09f, 0.03f, 1.0f);
			Style.m_Decor = PAD_DECOR_EMBERS;
		}
		else if(str_comp(pId, "p_frost") == 0)
		{
			Style.m_Edge = ColorRGBA(0.55f, 0.86f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.08f, 0.17f, 0.25f, 1.0f);
			Style.m_Decor = PAD_DECOR_CRYSTALS;
		}
		else if(str_comp(pId, "p_candy") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.25f, 0.30f, 1.0f);
			Style.m_Fill = ColorRGBA(0.20f, 0.06f, 0.09f, 1.0f);
			Style.m_Decor = PAD_DECOR_STRIPES;
		}
		else if(str_comp(pId, "p_gold") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.78f, 0.32f, 1.0f);
			Style.m_Fill = ColorRGBA(0.24f, 0.17f, 0.05f, 1.0f);
			Style.m_Decor = PAD_DECOR_STARS;
		}
		else if(str_comp(pId, "p_aurora") == 0)
		{
			Style.m_Edge = ColorRGBA(0.35f, 1.0f, 0.75f, 1.0f);
			Style.m_Fill = ColorRGBA(0.06f, 0.14f, 0.18f, 1.0f);
			Style.m_Decor = PAD_DECOR_AURORA;
		}
		else if(str_comp(pId, "p_snowglobe") == 0)
		{
			Style.m_Edge = ColorRGBA(0.75f, 0.88f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.09f, 0.13f, 0.26f, 1.0f);
			Style.m_Decor = PAD_DECOR_SNOW;
		}
		else if(str_comp(pId, "p_crown") == 0)
		{
			Style.m_Edge = ColorRGBA(0.92f, 0.86f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.16f, 0.12f, 0.26f, 1.0f);
			Style.m_Decor = PAD_DECOR_CROWN;
		}
		// Cr1stal Client: podiums of two steps
		else if(str_comp(pId, "p_t_crystal") == 0)
		{
			Style.m_Edge = ColorRGBA(0.80f, 0.72f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.24f, 0.15f, 0.55f, 1.0f);
			Style.m_Rune = ColorRGBA(0.50f, 0.89f, 1.0f, 1.0f);
			Style.m_Decor = PAD_DECOR_GEMS;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_fire") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.62f, 0.22f, 1.0f);
			Style.m_Fill = ColorRGBA(0.42f, 0.10f, 0.04f, 1.0f);
			Style.m_Rune = ColorRGBA(1.0f, 0.82f, 0.40f, 1.0f);
			Style.m_Decor = PAD_DECOR_FIRE;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_lava") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.82f, 0.48f, 1.0f);
			Style.m_Fill = ColorRGBA(0.62f, 0.14f, 0.04f, 1.0f);
			Style.m_Rune = ColorRGBA(1.0f, 0.42f, 0.16f, 1.0f);
			Style.m_Decor = PAD_DECOR_LAVA;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_ice") == 0)
		{
			Style.m_Edge = ColorRGBA(0.90f, 0.98f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.34f, 0.62f, 0.86f, 1.0f);
			Style.m_Rune = ColorRGBA(0.74f, 0.95f, 1.0f, 1.0f);
			Style.m_Decor = PAD_DECOR_CRYSTALS;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_void") == 0)
		{
			Style.m_Edge = ColorRGBA(0.69f, 0.42f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.05f, 0.02f, 0.12f, 1.0f);
			Style.m_Rune = ColorRGBA(0.31f, 0.71f, 1.0f, 1.0f);
			Style.m_Decor = PAD_DECOR_VOID;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_stars") == 0)
		{
			Style.m_Edge = ColorRGBA(0.88f, 0.83f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.20f, 0.14f, 0.48f, 1.0f);
			Style.m_Rune = ColorRGBA(1.0f, 0.82f, 0.40f, 1.0f);
			Style.m_Decor = PAD_DECOR_DUST;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_t_gold") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.97f, 0.82f, 1.0f);
			Style.m_Fill = ColorRGBA(0.70f, 0.46f, 0.08f, 1.0f);
			Style.m_Rune = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Decor = PAD_DECOR_STARS;
			Style.m_Tiered = true;
		}
		else if(str_comp(pId, "p_clan_bronze") == 0)
		{
			Style.m_Edge = ColorRGBA(0.86f, 0.54f, 0.28f, 1.0f);
			Style.m_Fill = ColorRGBA(0.22f, 0.11f, 0.05f, 1.0f);
			Style.m_Decor = PAD_DECOR_STRIPES;
		}
		else if(str_comp(pId, "p_clan_silver") == 0)
		{
			Style.m_Edge = ColorRGBA(0.80f, 0.85f, 0.95f, 1.0f);
			Style.m_Fill = ColorRGBA(0.13f, 0.15f, 0.21f, 1.0f);
			Style.m_Decor = PAD_DECOR_CRYSTALS;
		}
		else if(str_comp(pId, "p_clan_gold") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.80f, 0.30f, 1.0f);
			Style.m_Fill = ColorRGBA(0.26f, 0.18f, 0.04f, 1.0f);
			Style.m_Decor = PAD_DECOR_STARS;
		}
		else if(str_comp(pId, "p_clan_diamond") == 0)
		{
			Style.m_Edge = ColorRGBA(0.55f, 0.95f, 1.0f, 1.0f);
			Style.m_Fill = ColorRGBA(0.05f, 0.17f, 0.24f, 1.0f);
			Style.m_Decor = PAD_DECOR_CROWN;
		}
		else if(str_comp(pId, "p_clan_champion") == 0)
		{
			Style.m_Edge = ColorRGBA(1.0f, 0.55f, 0.85f, 1.0f);
			Style.m_Fill = ColorRGBA(0.22f, 0.07f, 0.20f, 1.0f);
			Style.m_Decor = PAD_DECOR_AURORA;
		}
		return Style;
	}

	void DrawPadDecor(IGraphics *pGraphics, const SPadStyle &Style, vec2 C, vec2 R, float Time, bool Front)
	{
		switch(Style.m_Decor)
		{
		case PAD_DECOR_EMBERS:
			if(!Front)
				break;
			for(int i = 0; i < 9; i++)
			{
				const float Phase = Fract(Time * 0.32f + Hash01(i, 1));
				const float X = C.x + (Hash01(i, 2) * 2.0f - 1.0f) * R.x * 0.85f + std::sin(Time * 2.0f + i) * R.x * 0.05f;
				const float Y = C.y - Phase * R.x * 1.25f;
				const float Size = R.x * (0.035f + 0.03f * Hash01(i, 3));
				DrawEllipse(pGraphics, vec2(X, Y), vec2(Size, Size), 0.0f, ColorRGBA(1.0f, 0.55f + 0.35f * (1.0f - Phase), 0.2f, (1.0f - Phase) * 0.9f));
			}
			break;
		case PAD_DECOR_CRYSTALS:
			for(int i = 0; i < 8; i++)
			{
				const float A = 2.0f * pi * i / 8.0f + 0.2f;
				const bool FrontPart = std::sin(A) >= 0.0f;
				if(FrontPart != Front)
					continue;
				const float H = R.x * (0.17f + 0.07f * Hash01(i, 4));
				const vec2 Base = C + vec2(std::cos(A) * R.x, std::sin(A) * R.y);
				DrawDiamond(pGraphics, Base - vec2(0.0f, H * 0.5f), H * 0.5f, H, 0.0f, ColorRGBA(0.8f, 0.95f, 1.0f, 0.9f));
			}
			break;
		case PAD_DECOR_STRIPES:
			if(Front)
				break;
			for(int i = 0; i < 24; i++)
			{
				const float A0 = 2.0f * pi * i / 24.0f;
				const float A1 = 2.0f * pi * (i + 1) / 24.0f;
				DrawEllipseArc(pGraphics, C, R, std::max(1.6f, R.x * 0.07f), A0, A1, i % 2 ? ColorRGBA(1.0f, 0.95f, 0.95f, 0.95f) : ColorRGBA(1.0f, 0.18f, 0.24f, 0.95f));
			}
			break;
		case PAD_DECOR_STARS:
			for(int i = 0; i < 5; i++)
			{
				const float A = 2.0f * pi * i / 5.0f - pi / 2.0f + Time * 0.3f;
				const bool FrontPart = std::sin(A) >= 0.0f;
				if(FrontPart != Front)
					continue;
				const float Twinkle = 0.55f + 0.45f * std::sin(Time * 3.0f + i * 1.7f);
				const vec2 P = C + vec2(std::cos(A) * R.x * 0.98f, std::sin(A) * R.y * 0.98f - R.x * 0.08f);
				const float S = R.x * (0.12f + 0.06f * Twinkle);
				DrawDiamond(pGraphics, P, S * 0.45f, S * 1.8f, 0.0f, ColorRGBA(1.0f, 0.85f, 0.4f, 0.9f));
				DrawDiamond(pGraphics, P, S * 0.45f, S * 1.8f, pi / 2.0f, ColorRGBA(1.0f, 0.85f, 0.4f, 0.9f));
			}
			break;
		case PAD_DECOR_AURORA:
			if(Front)
				break;
			for(int i = 0; i < 3; i++)
			{
				const float Scale = 0.86f - i * 0.15f;
				const float Pulse = 0.5f + 0.5f * std::sin(Time * 1.6f + i * 1.3f);
				const ColorRGBA Colors[3] = {ColorRGBA(0.3f, 1.0f, 0.7f, 1.0f), ColorRGBA(0.2f, 0.85f, 1.0f, 1.0f), ColorRGBA(0.75f, 0.4f, 1.0f, 1.0f)};
				DrawEllipseRing(pGraphics, C, vec2(R.x * Scale, R.y * Scale), std::max(0.9f, R.x * 0.04f), Colors[i].WithAlpha(0.25f + 0.4f * Pulse));
			}
			break;
		case PAD_DECOR_SNOW:
			DrawEllipseRing(pGraphics, C, vec2(R.x * 1.07f, R.y * 1.07f), 0.5f, ColorRGBA(0.85f, 0.93f, 1.0f, Front ? 0.0f : 0.35f));
			if(Front)
				break;
			for(int i = 0; i < 10; i++)
			{
				const float Phase = Fract(Time * 0.22f + Hash01(i, 5));
				const float X = C.x + (Hash01(i, 6) * 2.0f - 1.0f) * R.x * 0.8f;
				const float Y = C.y - R.y + Phase * R.y * 2.0f;
				DrawEllipse(pGraphics, vec2(X, Y), vec2(R.x * 0.03f, R.x * 0.03f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.85f * std::sin(pi * Phase)));
			}
			break;
		case PAD_DECOR_FIRE:
		{
			// flames round the front of the edge, they lean up like real fire
			const ColorRGBA Hot(1.0f, 0.96f, 0.75f, 1.0f), Mid(1.0f, 0.55f, 0.16f, 1.0f), Cool(1.0f, 0.16f, 0.12f, 1.0f);
			constexpr int FLAMES = 14;
			for(int i = 0; i < FLAMES; i++)
			{
				const float A = 2.0f * pi * i / FLAMES + 0.1f;
				if((std::sin(A) >= 0.0f) != Front)
					continue;
				const float Flick = 0.72f + 0.28f * std::sin(Time * (6.0f + Hash01(i, 7) * 3.0f) + i * 1.7f);
				const vec2 Base = C + vec2(std::cos(A) * R.x * 0.97f, std::sin(A) * R.y * 0.97f);
				DrawFireTongue(pGraphics, Base, -pi / 2.0f + std::cos(A) * 0.25f, R.x * (0.26f + 0.12f * Hash01(i, 8)) * Flick, R.x * 0.075f,
					std::sin(Time * 4.0f + i * 2.3f) * R.x * 0.05f, Hot, Mid, Cool, 0.9f);
			}
			if(Front)
			{
				for(int i = 0; i < 8; i++)
				{
					const float Phase = Fract(Time * (0.45f + 0.3f * Hash01(i, 9)) + Hash01(i, 10));
					const vec2 P(C.x + (Hash01(i, 11) * 2.0f - 1.0f) * R.x * 0.9f, C.y - Phase * R.x * 1.1f);
					DrawEllipse(pGraphics, P, vec2(R.x * 0.02f, R.x * 0.02f) * (1.0f - Phase) + vec2(0.4f, 0.4f), 0.0f, ColorRGBA(1.0f, 0.8f, 0.4f, 1.0f - Phase));
				}
			}
			break;
		}
		case PAD_DECOR_LAVA:
			if(Front)
			{
				for(int i = 0; i < 9; i++)
				{
					const float Phase = Fract(Time * 0.5f + Hash01(i, 12));
					const vec2 P(C.x + (Hash01(i, 13) * 2.0f - 1.0f) * R.x * 0.7f, C.y - Phase * R.x * 0.45f);
					DrawEllipse(pGraphics, P, vec2(R.x, R.x) * (0.03f * (1.0f - Phase)) + vec2(0.5f, 0.5f), 0.0f, ColorRGBA(1.0f, 0.55f + 0.35f * (1.0f - Phase), 0.2f, 1.0f - Phase));
				}
			}
			else
			{
				// glowing cracks on the top
				for(int i = 0; i < 6; i++)
				{
					const float A = 2.0f * pi * i / 6.0f + 0.4f;
					const float Glow = 0.5f + 0.5f * std::sin(Time * 2.0f + i);
					DrawEllipseArc(pGraphics, C, vec2(R.x * (0.35f + 0.1f * (i % 3)), R.y * (0.35f + 0.1f * (i % 3))), std::max(0.8f, R.x * 0.02f), A, A + 0.7f, ColorRGBA(1.0f, 0.7f, 0.3f, 0.35f + 0.5f * Glow));
				}
			}
			break;
		case PAD_DECOR_VOID:
			if(Front)
				break;
			for(int i = 0; i < 4; i++)
			{
				const ColorRGBA Colors[4] = {ColorRGBA(0.69f, 0.42f, 1.0f, 1.0f), ColorRGBA(0.31f, 0.71f, 1.0f, 1.0f), ColorRGBA(1.0f, 0.31f, 0.48f, 1.0f), ColorRGBA(0.79f, 0.65f, 1.0f, 1.0f)};
				const float From = Time * (1.5f - i * 0.2f) + i;
				const float Scale = 0.22f + i * 0.15f;
				DrawEllipseArc(pGraphics, C, vec2(R.x * Scale, R.y * Scale), std::max(0.9f, R.x * 0.035f), From, From + pi * 1.3f, Colors[i]);
			}
			break;
		case PAD_DECOR_DUST:
			if(!Front)
				break;
			for(int i = 0; i < 10; i++)
			{
				const float Phase = Fract(Time * 0.25f + Hash01(i, 14));
				const vec2 P(C.x + (Hash01(i, 15) * 2.0f - 1.0f) * R.x * 1.1f, C.y - Phase * R.x * 1.2f);
				const float S = R.x * 0.07f * std::sin(pi * Phase);
				const ColorRGBA Color = i % 3 ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.9f) : ColorRGBA(1.0f, 0.82f, 0.4f, 0.9f);
				DrawDiamond(pGraphics, P, S * 0.4f, S * 1.6f, 0.0f, Color);
				DrawDiamond(pGraphics, P, S * 0.4f, S * 1.6f, pi / 2.0f, Color);
			}
			break;
		case PAD_DECOR_GEMS:
			for(int i = 0; i < 8; i++)
			{
				const float A = 2.0f * pi * i / 8.0f + Time * 0.15f;
				if((std::sin(A) >= 0.0f) != Front)
					continue;
				// they stand on the lower step, which is wider and lower than the top
				const vec2 Base = C + vec2(std::cos(A) * R.x * 1.12f, std::sin(A) * R.y * 1.12f + R.y * 0.6f);
				const float H = R.x * (0.2f + 0.06f * std::sin(Time * 2.0f + i));
				DrawGlowDot(pGraphics, Base - vec2(0.0f, H * 0.5f), H * 2.0f, (i % 2 ? ColorRGBA(0.5f, 0.89f, 1.0f, 0.5f) : ColorRGBA(0.69f, 0.42f, 1.0f, 0.5f)));
				DrawDiamond(pGraphics, Base - vec2(0.0f, H * 0.5f), H * 0.45f, H, 0.0f, i % 2 ? ColorRGBA(0.75f, 0.95f, 1.0f, 0.95f) : ColorRGBA(0.80f, 0.62f, 1.0f, 0.95f));
			}
			break;
		case PAD_DECOR_CROWN:
			if(Front)
				break;
			for(int i = 0; i < 7; i++)
			{
				const float A = pi + pi * (i + 0.5f) / 7.0f;
				const vec2 Base = C + vec2(std::cos(A) * R.x * 1.02f, std::sin(A) * R.y * 1.02f);
				const float H = R.x * (i % 2 ? 0.30f : 0.42f);
				DrawDiamond(pGraphics, Base - vec2(0.0f, H * 0.5f), R.x * 0.11f, H, 0.0f, ColorRGBA(0.95f, 0.9f, 1.0f, 0.8f));
			}
			break;
		default:
			break;
		}
	}

	void DrawPadLife(IGraphics *pGraphics, vec2 C, vec2 R, ColorRGBA Edge, float Time, float Energy, int Seed, bool Front)
	{
		if(Energy <= 0.0f)
			return;
		const float Offset = Hash01(Seed, 40) * 10.0f;
		const float T = Time + Offset;
		if(!Front)
		{
			// a column of light over the pad, it breathes
			const float Breath = 0.75f + 0.25f * std::sin(T * 1.9f);
			DrawBeam(pGraphics, C + vec2(0.0f, -R.y * 0.1f), R.x * 1.55f, R.x * 0.9f, R.x * 2.5f, Edge.WithAlpha(0.20f * Energy * Breath));
			// waves that spread over the floor
			for(int i = 0; i < 2; i++)
			{
				const float Phase = Fract(T * 0.42f + i * 0.5f);
				const float Scale = 0.5f + 0.75f * Phase;
				const float Fade = std::pow(1.0f - Phase, 1.6f);
				DrawEllipseRing(pGraphics, C, vec2(R.x * Scale, R.y * Scale), std::max(0.5f, R.x * 0.022f), Edge.WithAlpha(0.55f * Energy * Fade));
			}
			return;
		}
		// light that runs along the rim
		for(int i = 0; i < 3; i++)
		{
			const float A = T * (0.9f + 0.15f * i) + i * 2.0f * pi / 3.0f;
			const float Len = 0.5f + 0.25f * std::sin(T * 1.3f + i);
			DrawEllipseArc(pGraphics, C, vec2(R.x * 1.03f, R.y * 1.03f), std::max(1.2f, R.x * 0.045f), A, A + Len, ColorRGBA(1.0f, 1.0f, 1.0f, 0.85f * Energy).WithAlpha(0.85f * Energy));
			DrawEllipseArc(pGraphics, C, vec2(R.x * 1.03f, R.y * 1.03f), std::max(2.4f, R.x * 0.09f), A, A + Len, Edge.WithAlpha(0.35f * Energy));
		}
		// sparks rise from the pad
		constexpr int NUM_SPARKS = 11;
		for(int i = 0; i < NUM_SPARKS; i++)
		{
			const float Phase = Fract(T * (0.16f + 0.14f * Hash01(i, Seed + 41)) + Hash01(i, Seed + 42));
			const float X = C.x + (Hash01(i, Seed + 43) * 2.0f - 1.0f) * R.x * 0.85f + std::sin(T * 1.4f + i * 1.7f) * R.x * 0.05f;
			const float Y = C.y - Phase * R.x * 1.9f;
			const float Size = R.x * (0.03f + 0.035f * Hash01(i, Seed + 44));
			const float Fade = std::sin(pi * Phase) * Energy;
			DrawGlowDot(pGraphics, vec2(X, Y), Size * 6.0f, Edge.WithAlpha(0.35f * Fade));
			DrawDiamond(pGraphics, vec2(X, Y), Size, Size * 2.6f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.9f * Fade));
		}
	}

	// ---------------------------------------------------------------------------
	// name plates
	// ---------------------------------------------------------------------------

	SPlateStyle PlateStyle(const char *pId)
	{
		SPlateStyle Style;
		Style.m_Fill = ColorRGBA(0.153f, 0.122f, 0.192f, 1.0f);
		Style.m_Fill2 = Style.m_Fill;
		Style.m_Edge = ColorRGBA(1.0f, 1.0f, 1.0f, 0.10f);
		Style.m_Text = ColorRGBA(0.97f, 0.95f, 0.97f, 1.0f);
		if(str_comp(pId, "n_frost") == 0)
		{
			Style.m_Fill = Style.m_Fill2 = ColorRGBA(0.10f, 0.24f, 0.36f, 1.0f);
			Style.m_Edge = ColorRGBA(0.6f, 0.88f, 1.0f, 0.85f);
			Style.m_Text = ColorRGBA(0.88f, 0.97f, 1.0f, 1.0f);
			Style.m_Glow = 0.35f;
		}
		else if(str_comp(pId, "n_candy") == 0)
		{
			Style.m_Fill = Style.m_Fill2 = ColorRGBA(0.62f, 0.07f, 0.14f, 1.0f);
			Style.m_Edge = ColorRGBA(1.0f, 0.95f, 0.95f, 0.85f);
			Style.m_Text = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Glow = 0.3f;
		}
		else if(str_comp(pId, "n_gold") == 0)
		{
			Style.m_Fill = ColorRGBA(0.40f, 0.28f, 0.06f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.26f, 0.17f, 0.04f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 0.78f, 0.32f, 0.95f);
			Style.m_Text = ColorRGBA(1.0f, 0.9f, 0.62f, 1.0f);
			Style.m_Glow = 0.5f;
		}
		else if(str_comp(pId, "n_aurora") == 0)
		{
			Style.m_Fill = ColorRGBA(0.08f, 0.45f, 0.38f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.42f, 0.18f, 0.62f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(0.5f, 1.0f, 0.85f, 0.9f);
			Style.m_Text = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Glow = 0.6f;
		}
		else if(str_comp(pId, "n_ember") == 0)
		{
			Style.m_Fill = ColorRGBA(0.50f, 0.12f, 0.03f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.30f, 0.06f, 0.05f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 0.52f, 0.16f, 0.95f);
			Style.m_Text = ColorRGBA(1.0f, 0.84f, 0.55f, 1.0f);
			Style.m_Glow = 0.6f;
		}
		else if(str_comp(pId, "n_crystal") == 0)
		{
			Style.m_Fill = ColorRGBA(0.62f, 0.58f, 0.85f, 0.45f);
			Style.m_Fill2 = ColorRGBA(0.80f, 0.85f, 1.0f, 0.45f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f);
			Style.m_Text = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Glow = 0.9f;
		}
		else if(str_comp(pId, "n_clan_bronze") == 0)
		{
			Style.m_Fill = ColorRGBA(0.32f, 0.17f, 0.07f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.22f, 0.11f, 0.05f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(0.86f, 0.54f, 0.28f, 0.95f);
			Style.m_Text = ColorRGBA(1.0f, 0.86f, 0.70f, 1.0f);
			Style.m_Glow = 0.3f;
		}
		else if(str_comp(pId, "n_clan_silver") == 0)
		{
			Style.m_Fill = ColorRGBA(0.25f, 0.28f, 0.36f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.14f, 0.16f, 0.22f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(0.85f, 0.90f, 1.0f, 0.95f);
			Style.m_Text = ColorRGBA(0.96f, 0.98f, 1.0f, 1.0f);
			Style.m_Glow = 0.45f;
		}
		else if(str_comp(pId, "n_clan_gold") == 0)
		{
			Style.m_Fill = ColorRGBA(0.46f, 0.32f, 0.05f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.28f, 0.18f, 0.03f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 0.82f, 0.32f, 1.0f);
			Style.m_Text = ColorRGBA(1.0f, 0.93f, 0.66f, 1.0f);
			Style.m_Glow = 0.65f;
		}
		else if(str_comp(pId, "n_clan_royal") == 0)
		{
			Style.m_Fill = ColorRGBA(0.34f, 0.12f, 0.58f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.62f, 0.42f, 0.10f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 0.88f, 0.55f, 1.0f);
			Style.m_Text = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Glow = 0.85f;
		}
		else if(str_comp(pId, "n_clan_champion") == 0)
		{
			Style.m_Fill = ColorRGBA(0.62f, 0.10f, 0.36f, 1.0f);
			Style.m_Fill2 = ColorRGBA(0.90f, 0.60f, 0.12f, 1.0f);
			Style.m_Gradient = true;
			Style.m_Edge = ColorRGBA(1.0f, 0.95f, 0.75f, 1.0f);
			Style.m_Text = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
			Style.m_Glow = 1.0f;
		}
		return Style;
	}

	// ---------------------------------------------------------------------------
	// emotes
	// ---------------------------------------------------------------------------

	float EmoteLength(const char *pId)
	{
		static const struct
		{
			const char *m_pId;
			float m_Length;
		} s_aLengths[] = {
			{"e_wave", 2.4f},
			{"e_spin", 1.5f},
			{"e_snowflake", 3.4f},
			{"e_hop", 2.6f},
			{"e_shiver", 2.8f},
			{"e_heart", 3.0f},
			{"e_salute", 3.6f},
			{"e_crystal", 3.8f},
			{"e_clap", 2.4f},
			{"e_cheer", 2.8f},
			{"e_disco", 3.6f},
			{"e_robot", 3.6f},
			{"e_floss", 3.4f},
			{"e_shuffle", 3.2f},
			{"e_angel", 3.8f},
		};
		for(const auto &Entry : s_aLengths)
		{
			if(str_comp(pId, Entry.m_pId) == 0)
				return Entry.m_Length;
		}
		return 0.0f;
	}

	static ColorRGBA HueColor(float Hue, float Alpha)
	{
		Hue = Fract(Hue) * 6.0f;
		const float X = 1.0f - std::fabs(std::fmod(Hue, 2.0f) - 1.0f);
		float R = 0.0f, G = 0.0f, B = 0.0f;
		if(Hue < 1.0f)
			R = 1.0f, G = X;
		else if(Hue < 2.0f)
			R = X, G = 1.0f;
		else if(Hue < 3.0f)
			G = 1.0f, B = X;
		else if(Hue < 4.0f)
			G = X, B = 1.0f;
		else if(Hue < 5.0f)
			R = X, B = 1.0f;
		else
			R = 1.0f, B = X;
		// a bit lighter, so it reads as light and not as paint
		return ColorRGBA(0.25f + R * 0.75f, 0.25f + G * 0.75f, 0.25f + B * 0.75f, Alpha);
	}

	SPose EmotePose(const char *pId, float T, float S)
	{
		SPose Pose;
		const float Length = EmoteLength(pId);
		if(Length <= 0.0f || T < 0.0f || T >= Length)
			return Pose;
		const float U = T / Length;
		const float Envelope = std::sin(pi * U);
		// the arms come out of the body at the start and go back in at the end
		const float Raise = Smooth(T / 0.25f) * Smooth((Length - T) / 0.25f);
		const vec2 RestL(-0.30f, 0.22f), RestR(0.30f, 0.22f);
		const auto Hands = [&](vec2 L, vec2 R, bool Front = false) {
			Pose.m_Arms = true;
			Pose.m_ArmsFront = Front;
			Pose.m_ArmsAlpha = Front ? Raise : 1.0f;
			Pose.m_HandL = Front ? L : RestL + (L - RestL) * Raise;
			Pose.m_HandR = Front ? R : RestR + (R - RestR) * Raise;
		};

		if(str_comp(pId, "e_wave") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			Pose.m_BodyAngle = std::sin(T * 9.0f) * 0.20f * Envelope;
			Pose.m_Offset.y = -std::fabs(std::sin(T * 9.0f)) * S * 0.04f * Envelope;
			Hands(vec2(-0.56f, 0.38f), vec2(0.66f + std::sin(T * 11.0f) * 0.11f, -0.52f));
		}
		else if(str_comp(pId, "e_spin") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Turn = std::min(1.0f, T / 1.1f);
			Pose.m_BodyAngle = Pose.m_FeetAngle = Smooth(Turn) * 2.0f * pi;
			Pose.m_Offset.y = -std::sin(pi * Turn) * S * 0.22f;
			Hands(vec2(-0.76f, -0.04f), vec2(0.76f, -0.04f));
		}
		else if(str_comp(pId, "e_snowflake") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			Pose.m_BodyAngle = std::sin(T * 3.0f) * 0.09f * Envelope;
			Hands(vec2(-0.64f, -0.30f + std::sin(T * 3.0f) * 0.12f), vec2(0.64f, -0.30f - std::sin(T * 3.0f) * 0.12f));
		}
		else if(str_comp(pId, "e_hop") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Height = std::fabs(std::sin(T * pi / 0.65f));
			Pose.m_Offset.y = -Height * S * 0.30f;
			const float Squash = 1.0f - 0.16f * std::pow(1.0f - Height, 4.0f);
			Pose.m_BodyScale = vec2(1.0f / std::sqrt(Squash), Squash);
			Hands(vec2(-0.60f, 0.10f - Height * 0.72f), vec2(0.60f, 0.10f - Height * 0.72f));
		}
		else if(str_comp(pId, "e_shiver") == 0)
		{
			Pose.m_Eye = EMOTE_PAIN;
			Pose.m_BodyAngle = std::sin(T * 61.0f) * 0.05f * Envelope;
			Pose.m_Offset.x = std::sin(T * 47.0f) * S * 0.018f * Envelope;
			Hands(vec2(0.20f, 0.30f), vec2(-0.20f, 0.34f), true);
		}
		else if(str_comp(pId, "e_heart") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Pulse = 1.0f + 0.08f * std::sin(T * 9.0f) * Envelope;
			Pose.m_BodyScale = vec2(Pulse, Pulse);
			Pose.m_Offset.y = -std::fabs(std::sin(T * 4.5f)) * S * 0.05f * Envelope;
			const float Bob = std::sin(T * 4.5f) * 0.03f;
			Hands(vec2(-0.12f, -0.80f + Bob), vec2(0.12f, -0.80f + Bob));
		}
		else if(str_comp(pId, "e_salute") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			Pose.m_BodyAngle = -0.14f * Smooth(std::min(1.0f, T / 0.4f)) * (1.0f - Smooth((T - 3.1f) / 0.5f));
			Hands(vec2(-0.56f, 0.38f), vec2(0.34f, -0.50f), true);
		}
		else if(str_comp(pId, "e_crystal") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Turn = std::min(1.0f, T / 3.0f);
			Pose.m_BodyAngle = Pose.m_FeetAngle = Smooth(Turn) * 4.0f * pi;
			Pose.m_Offset.y = -std::sin(pi * Turn) * S * 0.28f;
			Hands(vec2(-0.80f, -0.36f + std::sin(T * 5.0f) * 0.14f), vec2(0.80f, -0.36f - std::sin(T * 5.0f) * 0.14f));
		}
		else if(str_comp(pId, "e_clap") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Apart = 0.5f + 0.5f * std::cos(T * 13.0f);
			Pose.m_Offset.y = -std::fabs(std::sin(T * 6.5f)) * S * 0.035f * Envelope;
			Pose.m_BodyAngle = std::sin(T * 6.5f) * 0.05f * Envelope;
			Hands(vec2(-0.09f - Apart * 0.40f, 0.12f - Apart * 0.08f), vec2(0.09f + Apart * 0.40f, 0.12f - Apart * 0.08f), true);
		}
		else if(str_comp(pId, "e_cheer") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Height = std::fabs(std::sin(T * pi / 0.7f));
			Pose.m_Offset.y = -Height * S * 0.24f * Smooth(T / 0.3f);
			const float Squash = 1.0f - 0.12f * std::pow(1.0f - Height, 4.0f);
			Pose.m_BodyScale = vec2(1.0f / std::sqrt(Squash), Squash);
			Hands(vec2(-0.68f, -0.64f - Height * 0.14f), vec2(0.68f, -0.64f - Height * 0.14f));
		}
		else if(str_comp(pId, "e_disco") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Beats = T / 0.45f;
			const int Step = (int)Beats;
			const float Phase = Beats - Step;
			const float Blend = Smooth(Phase * 3.0f);
			const auto Side = [](int Index) { return Index % 2 == 0 ? 1.0f : -1.0f; };
			const float Now = Side(Step), Before = Side(Step - 1);
			const auto Point = [&](float SideNow, vec2 &Left, vec2 &Right) {
				const vec2 Up(SideNow * 0.64f, -0.74f), Down(-SideNow * 0.50f, 0.52f);
				Left = SideNow < 0.0f ? Up : Down;
				Right = SideNow < 0.0f ? Down : Up;
			};
			vec2 L0, R0, L1, R1;
			Point(Before, L0, R0);
			Point(Now, L1, R1);
			Hands(L0 + (L1 - L0) * Blend, R0 + (R1 - R0) * Blend);
			Pose.m_BodyAngle = (Before + (Now - Before) * Blend) * 0.15f * Envelope;
			Pose.m_Offset.y = -std::sin(pi * Phase) * S * 0.05f * Envelope;
			Pose.m_Offset.x = (Before + (Now - Before) * Blend) * S * 0.05f * Envelope;
		}
		else if(str_comp(pId, "e_robot") == 0)
		{
			const int Step = (int)(T / 0.4f);
			const float Phase = T / 0.4f - Step;
			static const vec2 s_aPoses[6][2] = {
				{vec2(-0.64f, -0.12f), vec2(0.64f, -0.12f)},
				{vec2(-0.52f, -0.68f), vec2(0.64f, -0.12f)},
				{vec2(-0.52f, -0.68f), vec2(0.52f, -0.68f)},
				{vec2(-0.64f, -0.12f), vec2(0.52f, -0.68f)},
				{vec2(-0.34f, 0.04f), vec2(0.34f, 0.04f)},
				{vec2(-0.64f, 0.42f), vec2(0.64f, 0.42f)}};
			static const float s_aTilt[6] = {0.0f, 0.17f, 0.0f, -0.17f, 0.12f, -0.12f};
			const int Current = Step % 6, Previous = (Step + 5) % 6;
			const float Snap = Smooth(Phase * 8.0f);
			Hands(s_aPoses[Previous][0] + (s_aPoses[Current][0] - s_aPoses[Previous][0]) * Snap,
				s_aPoses[Previous][1] + (s_aPoses[Current][1] - s_aPoses[Previous][1]) * Snap);
			Pose.m_BodyAngle = (s_aTilt[Previous] + (s_aTilt[Current] - s_aTilt[Previous]) * Snap) * Envelope;
			Pose.m_Offset.y = (Step % 2 ? -1.0f : 0.0f) * S * 0.018f;
			Pose.m_Offset.x = (Step % 3 - 1) * S * 0.012f;
		}
		else if(str_comp(pId, "e_floss") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Swing = std::sin(T * 9.5f);
			Pose.m_Offset.x = -Swing * S * 0.10f * Envelope;
			Pose.m_BodyAngle = -Swing * 0.12f * Envelope;
			Hands(vec2(Swing * 0.56f - 0.10f, 0.34f), vec2(Swing * 0.56f + 0.10f, 0.28f), true);
		}
		else if(str_comp(pId, "e_shuffle") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float Wave = std::sin(T * pi / 0.5f);
			const float A = 0.5f + 0.5f * Wave;
			Pose.m_Offset.x = Wave * S * 0.06f * Envelope;
			Pose.m_Offset.y = -std::fabs(std::sin(T * pi / 0.25f)) * S * 0.02f;
			Pose.m_BodyAngle = Wave * 0.10f * Envelope;
			Pose.m_FeetScale = vec2(1.0f + 0.40f * std::fabs(Wave) * Envelope, 1.0f);
			Pose.m_FeetAngle = Wave * 0.12f * Envelope;
			Hands(vec2(-0.58f, 0.10f - 0.60f * A), vec2(0.58f, 0.10f - 0.60f * (1.0f - A)));
		}
		else if(str_comp(pId, "e_angel") == 0)
		{
			Pose.m_Eye = EMOTE_HAPPY;
			const float A = 0.5f - 0.5f * std::cos(T * 2.0f * pi / 1.2f);
			const float Phi = 0.6f + 2.4f * A;
			const float X = 0.30f + 0.42f * std::sin(Phi), Y = 0.60f * std::cos(Phi);
			Pose.m_FeetScale = vec2(1.0f + 0.38f * A * Envelope, 1.0f);
			Pose.m_Offset.y = -A * S * 0.04f * Envelope;
			Pose.m_BodyAngle = std::sin(T * 2.0f) * 0.04f * Envelope;
			Hands(vec2(-X, Y), vec2(X, Y));
		}
		Pose.m_Time = T;
		return Pose;
	}

	void DrawArms(IGraphics *pGraphics, const SPose &Pose, vec2 BodyMid, float S, ColorRGBA Color, float Alpha)
	{
		Alpha *= Pose.m_ArmsAlpha;
		if(!Pose.m_Arms || Alpha <= 0.0f)
			return;
		const float Cos = std::cos(Pose.m_BodyAngle), Sin = std::sin(Pose.m_BodyAngle);
		const auto Place = [&](vec2 Local) {
			Local.x *= Pose.m_BodyScale.x;
			Local.y *= Pose.m_BodyScale.y;
			return BodyMid + vec2(Local.x * Cos - Local.y * Sin, Local.x * Sin + Local.y * Cos) * S;
		};
		// the hands of a tee are small balls with a dark edge, like its feet; there are no arms
		const ColorRGBA Outline(0.07f, 0.05f, 0.10f, Alpha);
		const ColorRGBA Fill(std::min(1.0f, Color.r + 0.04f), std::min(1.0f, Color.g + 0.04f), std::min(1.0f, Color.b + 0.04f), Alpha);
		for(int Side = -1; Side <= 1; Side += 2)
		{
			vec2 Hand = Side < 0 ? Pose.m_HandL : Pose.m_HandR;
			// they stay close to the body
			constexpr float MaxReach = 0.66f;
			const float Reach = length(Hand);
			if(Reach > MaxReach)
				Hand = Hand / Reach * MaxReach;
			// and they flap to the beat of the dance
			const float Phase = Pose.m_Time * 12.0f + Side * 1.9f;
			Hand += vec2(std::sin(Phase), std::cos(Phase * 0.83f + 1.1f)) * 0.06f;
			const vec2 P = Place(Hand);
			DrawEllipse(pGraphics, P, vec2(S * 0.118f, S * 0.118f), 0.0f, Outline);
			DrawEllipse(pGraphics, P, vec2(S * 0.094f, S * 0.094f), 0.0f, Fill);
		}
	}

	void DrawEmoteFx(CGameClient *pGameClient, const char *pId, float T, vec2 Mid, vec2 Feet, float S)
	{
		IGraphics *pGraphics = pGameClient->Graphics();
		const float Length = EmoteLength(pId);
		if(Length <= 0.0f || T < 0.0f || T >= Length)
			return;
		const float Envelope = std::sin(pi * T / Length);

		if(str_comp(pId, "e_snowflake") == 0)
		{
			for(int i = 0; i < 8; i++)
			{
				const float Age = T - i * 0.33f;
				if(Age < 0.0f || Age > 2.0f)
					continue;
				const float X = Mid.x + std::sin(i * 2.3f + Age * 2.0f) * S * 0.55f;
				const float Y = Mid.y - S * 0.95f + Age * S * 0.95f;
				DrawSnowflake(pGraphics, vec2(X, Y), S * (0.13f + 0.05f * Hash01(i, 7)), Age * 1.5f + i, ColorRGBA(0.85f, 0.95f, 1.0f, std::sin(pi * Age / 2.0f)));
			}
		}
		else if(str_comp(pId, "e_hop") == 0)
		{
			for(int i = 0; i < 3; i++)
			{
				const float Age = T - 0.2f - i * 0.65f;
				if(Age < 0.0f || Age > 1.4f)
					continue;
				DrawEmoticon(pGameClient, EMOTICON_MUSIC, Mid + vec2((i - 1) * S * 0.45f, -S * 0.75f - Age * S * 0.35f), S * 0.40f, std::sin(pi * Age / 1.4f));
			}
		}
		else if(str_comp(pId, "e_shiver") == 0)
		{
			DrawEllipseRing(pGraphics, Feet, vec2(S * 0.55f, S * 0.22f), 0.8f, ColorRGBA(0.6f, 0.9f, 1.0f, 0.55f * Envelope));
			for(int i = 0; i < 6; i++)
			{
				const float A = i * pi / 3.0f + 0.3f;
				const float Pulse = 0.6f + 0.4f * std::sin(T * 6.0f + i);
				DrawDiamond(pGraphics, Mid + vec2(std::cos(A) * S * 0.62f, std::sin(A) * S * 0.5f), S * 0.07f, S * 0.2f, A + pi / 2.0f, ColorRGBA(0.75f, 0.95f, 1.0f, 0.8f * Envelope * Pulse));
			}
		}
		else if(str_comp(pId, "e_heart") == 0)
		{
			for(int i = 0; i < 6; i++)
			{
				const float Age = T - i * 0.38f;
				if(Age < 0.0f || Age > 1.7f)
					continue;
				DrawEmoticon(pGameClient, EMOTICON_HEARTS, Mid + vec2(std::sin(i * 2.7f + Age * 2.5f) * S * 0.4f, -S * 0.55f - Age * S * 0.5f), S * (0.26f + 0.12f * Hash01(i, 8)), std::sin(pi * Age / 1.7f));
			}
		}
		else if(str_comp(pId, "e_salute") == 0)
		{
			static const ColorRGBA s_aColors[3] = {ColorRGBA(1.0f, 0.82f, 0.38f, 1.0f), ColorRGBA(1.0f, 0.4f, 0.62f, 1.0f), ColorRGBA(0.45f, 0.9f, 1.0f, 1.0f)};
			const vec2 aSpots[3] = {Mid + vec2(-S * 0.95f, -S * 1.05f), Mid + vec2(S * 0.95f, -S * 1.35f), Mid + vec2(0.0f, -S * 1.7f)};
			for(int Burst = 0; Burst < 3; Burst++)
			{
				const float Age = T - 0.2f - Burst * 0.9f;
				if(Age < -0.35f || Age > 1.4f)
					continue;
				if(Age < 0.0f)
				{
					// the rocket going up
					const float Up = (Age + 0.35f) / 0.35f;
					DrawEllipse(pGraphics, Mid + (aSpots[Burst] - Mid) * Smooth(Up), vec2(S * 0.025f, S * 0.025f), 0.0f, ColorRGBA(1.0f, 0.95f, 0.8f, 0.9f));
					continue;
				}
				const float Out = 1.0f - std::pow(1.0f - std::min(1.0f, Age / 1.2f), 3.0f);
				for(int Spark = 0; Spark < 14; Spark++)
				{
					const float A = 2.0f * pi * Spark / 14.0f + Burst;
					const vec2 P = aSpots[Burst] + vec2(std::cos(A), std::sin(A)) * S * 0.55f * Out + vec2(0.0f, Age * Age * S * 0.12f);
					DrawEllipse(pGraphics, P, vec2(S * 0.032f, S * 0.032f), 0.0f, s_aColors[Burst].WithAlpha(std::max(0.0f, 1.0f - Age / 1.4f)));
				}
			}
		}
		else if(str_comp(pId, "e_crystal") == 0)
		{
			DrawEllipseRing(pGraphics, Feet, vec2(S * (0.5f + 0.15f * Envelope), S * (0.2f + 0.06f * Envelope)), 0.9f, ColorRGBA(0.85f, 0.9f, 1.0f, 0.7f * Envelope));
			for(int i = 0; i < 6; i++)
			{
				const float A = T * 3.0f + i * pi / 3.0f;
				DrawDiamond(pGraphics, Mid + vec2(std::cos(A) * S * 0.72f, std::sin(A) * S * 0.30f), S * 0.12f, S * 0.26f, 0.0f, ColorRGBA(0.82f + 0.1f * std::sin(A), 0.92f, 1.0f, 0.85f * Envelope * (0.6f + 0.4f * std::sin(A + 1.0f))));
			}
		}
		else if(str_comp(pId, "e_clap") == 0)
		{
			// a small burst every time the hands meet
			const float Cycle = T * 13.0f / (2.0f * pi);
			const float Since = Fract(Cycle + 0.5f) * (2.0f * pi / 13.0f);
			if(Since < 0.16f)
			{
				const float Fade = 1.0f - Since / 0.16f;
				const vec2 Spot = Mid + vec2(0.0f, S * 0.14f);
				for(int i = 0; i < 7; i++)
				{
					const float A = -pi / 2.0f + (i - 3) * 0.42f;
					const vec2 Dir(std::cos(A), std::sin(A));
					DrawDiamond(pGraphics, Spot + Dir * S * (0.16f + 0.14f * (1.0f - Fade)), S * 0.035f, S * 0.14f, A + pi / 2.0f, ColorRGBA(1.0f, 0.95f, 0.65f, Fade * Envelope));
				}
			}
		}
		else if(str_comp(pId, "e_cheer") == 0)
		{
			for(int i = 0; i < 26; i++)
			{
				const float Start = Hash01(i, 21) * 1.6f;
				const float Age = T - Start;
				if(Age < 0.0f || Age > 1.5f)
					continue;
				const float X = Mid.x + (Hash01(i, 22) - 0.5f) * S * 2.0f + std::sin(Age * 4.0f + i) * S * 0.08f;
				const float Y = Mid.y - S * 1.35f + Age * S * 1.7f;
				DrawDiamond(pGraphics, vec2(X, Y), S * 0.07f, S * 0.15f, Age * 5.0f + i, HueColor(Hash01(i, 23), std::sin(pi * Age / 1.5f)));
			}
		}
		else if(str_comp(pId, "e_disco") == 0)
		{
			const float Hue = T * 0.5f;
			DrawEllipseRing(pGraphics, Feet, vec2(S * (0.55f + 0.1f * Envelope), S * 0.22f), 1.0f, HueColor(Hue, 0.7f * Envelope));
			// the mirror ball
			const vec2 Ball = Mid + vec2(0.0f, -S * 1.12f);
			pGraphics->TextureClear();
			pGraphics->QuadsBegin();
			pGraphics->SetColor(0.8f, 0.85f, 1.0f, 0.6f * Envelope);
			const IGraphics::CQuadItem String(Ball.x - 0.4f, Ball.y - S * 0.8f, 0.8f, S * 0.8f);
			pGraphics->QuadsDrawTL(&String, 1);
			pGraphics->QuadsEnd();
			DrawGlowDot(pGraphics, Ball, S * 1.0f, HueColor(Hue + 0.3f, 0.5f * Envelope));
			DrawEllipse(pGraphics, Ball, vec2(S * 0.15f, S * 0.15f), 0.0f, ColorRGBA(0.78f, 0.82f, 0.95f, Envelope));
			DrawEllipse(pGraphics, Ball + vec2(-S * 0.04f, -S * 0.04f), vec2(S * 0.08f, S * 0.06f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f * Envelope));
			for(int i = 0; i < 6; i++)
			{
				const float A = T * 4.0f + i * pi / 3.0f;
				const float Tw = 0.5f + 0.5f * std::sin(T * 9.0f + i * 1.7f);
				DrawDiamond(pGraphics, Ball + vec2(std::cos(A) * S * 0.27f, std::sin(A) * S * 0.27f), S * 0.04f, S * 0.15f * Tw, A, ColorRGBA(1.0f, 1.0f, 1.0f, Tw * Envelope));
			}
			// coloured light that swings over the floor
			for(int i = 0; i < 3; i++)
			{
				const float X = std::sin(T * 2.2f + i * 2.1f) * S * 0.9f;
				DrawBeam(pGraphics, Feet + vec2(X, 0.0f), S * 0.5f, S * 0.18f, S * 1.5f, HueColor(Hue + i * 0.33f, 0.22f * Envelope));
			}
		}
		else if(str_comp(pId, "e_robot") == 0)
		{
			const int Step = (int)(T / 0.4f);
			const ColorRGBA Cyan(0.3f, 0.95f, 1.0f, 1.0f);
			// a scan line over the tee
			const float Scan = Fract(T * 0.9f);
			pGraphics->TextureClear();
			pGraphics->QuadsBegin();
			pGraphics->SetColor4(Cyan.WithAlpha(0.0f), Cyan.WithAlpha(0.0f), Cyan.WithAlpha(0.5f * Envelope), Cyan.WithAlpha(0.5f * Envelope));
			const IGraphics::CQuadItem Line(Mid.x - S * 0.7f, Mid.y - S * 0.6f + Scan * S * 1.3f - S * 0.12f, S * 1.4f, S * 0.12f);
			pGraphics->QuadsDrawTL(&Line, 1);
			pGraphics->QuadsEnd();
			// pixels pop out at every move
			pGraphics->TextureClear();
			pGraphics->QuadsBegin();
			for(int Back = 0; Back < 2; Back++)
			{
				const int K = Step - Back;
				const float Age = T - K * 0.4f;
				if(K < 0 || Age > 0.45f)
					continue;
				const float Fade = 1.0f - Age / 0.45f;
				for(int i = 0; i < 6; i++)
				{
					const float A = Hash01(K, i) * 2.0f * pi;
					const float R = S * (0.55f + 0.25f * Hash01(K, i + 9) + Age * 0.5f);
					const float Size = S * (0.045f + 0.03f * Hash01(K, i + 4));
					pGraphics->SetColor(Cyan.r, Cyan.g, Cyan.b, Fade * Envelope);
					const IGraphics::CQuadItem Pixel(Mid.x + std::cos(A) * R - Size / 2.0f, Mid.y + std::sin(A) * R * 0.8f - Size / 2.0f, Size, Size);
					pGraphics->QuadsDrawTL(&Pixel, 1);
				}
			}
			pGraphics->QuadsEnd();
			DrawEllipseRing(pGraphics, Feet, vec2(S * 0.55f, S * 0.22f), 0.8f, Cyan.WithAlpha(0.5f * Envelope));
		}
		else if(str_comp(pId, "e_floss") == 0)
		{
			const float Swing = std::sin(T * 9.5f);
			const ColorRGBA Pink(1.0f, 0.5f, 0.85f, 1.0f);
			DrawEllipseRing(pGraphics, Feet, vec2(S * 0.55f, S * 0.22f), 0.9f, Pink.WithAlpha(0.45f * Envelope));
			// the light that follows the swing
			for(int i = 1; i <= 4; i++)
			{
				const float Past = std::sin((T - i * 0.045f) * 9.5f);
				DrawGlowDot(pGraphics, Mid + vec2(Past * S * 0.62f, S * 0.34f), S * (0.5f - i * 0.06f), HueColor(T * 0.4f + i * 0.04f, 0.28f * Envelope * (1.0f - i * 0.18f)));
			}
			DrawGlowDot(pGraphics, Mid + vec2(Swing * S * 0.62f, S * 0.34f), S * 0.5f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.2f * Envelope));
		}
		else if(str_comp(pId, "e_shuffle") == 0)
		{
			const float Wave = std::sin(T * pi / 0.5f);
			const ColorRGBA Gold(1.0f, 0.82f, 0.35f, 1.0f);
			const float Pulse = Fract(T / 0.5f);
			DrawEllipseRing(pGraphics, Feet, vec2(S * (0.4f + 0.55f * Pulse), S * (0.16f + 0.2f * Pulse)), 0.9f, Gold.WithAlpha((1.0f - Pulse) * 0.65f * Envelope));
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const float Slide = std::fabs(Wave);
				DrawDiamond(pGraphics, Feet + vec2(Side * S * (0.38f + 0.2f * Slide), -S * 0.04f), S * 0.05f, S * (0.12f + 0.2f * Slide), Side * (pi / 2.0f - 0.2f), Gold.WithAlpha(0.7f * Slide * Envelope));
			}
			for(int i = 0; i < 2; i++)
			{
				const float Age = Fract(T / 1.2f + i * 0.5f) * 1.2f;
				DrawEmoticon(pGameClient, EMOTICON_MUSIC, Mid + vec2((i ? 1.0f : -1.0f) * S * 0.62f, -S * 0.2f - Age * S * 0.4f), S * 0.3f, std::sin(pi * Age / 1.2f) * Envelope);
			}
		}
		else if(str_comp(pId, "e_angel") == 0)
		{
			const float A = 0.5f - 0.5f * std::cos(T * 2.0f * pi / 1.2f);
			DrawGlowDot(pGraphics, Feet, S * (1.6f + 0.4f * A), ColorRGBA(0.7f, 0.9f, 1.0f, 0.28f * Envelope));
			// what the arms and legs leave in the snow
			for(int Side = -1; Side <= 1; Side += 2)
			{
				DrawDiamond(pGraphics, Feet + vec2(Side * S * (0.5f + 0.2f * A), S * 0.02f), S * 0.13f, S * (0.5f + 0.2f * A), Side * (0.9f - 0.5f * A), ColorRGBA(0.9f, 0.97f, 1.0f, 0.45f * Envelope));
			}
			for(int i = 0; i < 6; i++)
			{
				const float Age = T - i * 0.5f;
				if(Age < 0.0f || Age > 2.0f)
					continue;
				const float X = Mid.x + std::sin(i * 2.9f + Age * 1.7f) * S * 0.6f;
				const float Y = Mid.y - S * 1.0f + Age * S * 0.9f;
				DrawSnowflake(pGraphics, vec2(X, Y), S * (0.12f + 0.05f * Hash01(i, 31)), Age * 1.3f + i, ColorRGBA(0.88f, 0.96f, 1.0f, std::sin(pi * Age / 2.0f)));
			}
		}
	}

	// ---------------------------------------------------------------------------
	// snow
	// ---------------------------------------------------------------------------

	void DrawSnow(IGraphics *pGraphics, float X, float Y, float W, float H, float Time, float Alpha)
	{
		if(Alpha <= 0.0f)
			return;
		constexpr int NUM_FLAKES = 90;
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		for(int i = 0; i < NUM_FLAKES; i++)
		{
			const float Depth = 0.35f + 0.65f * Hash01(i, 10);
			const float Speed = 0.035f + 0.07f * Depth;
			const float Sway = std::sin(Time * (0.4f + Hash01(i, 11)) + i) * 0.012f;
			const float Px = X + (Fract(Hash01(i, 12) + Sway)) * W;
			const float Py = Y + Fract(Hash01(i, 13) + Time * Speed) * H;
			const float Size = 0.45f + 1.35f * Depth;
			pGraphics->SetColor(0.92f, 0.96f, 1.0f, Alpha * (0.25f + 0.55f * Depth));
			const IGraphics::CQuadItem Quad(Px, Py, Size, Size);
			pGraphics->QuadsDrawTL(&Quad, 1);
		}
		pGraphics->QuadsEnd();
	}

} // namespace CCCosmetics
