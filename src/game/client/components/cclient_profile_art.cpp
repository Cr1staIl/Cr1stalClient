/* Cr1stal Client: frames and banners of the profile. Based on DDNet, see licence.txt. */
#include "cclient_profile_art.h"

#include "cclient_cosmetics.h"

#include <base/math.h>
#include <base/str.h>

#include <game/client/ui.h>
#include <game/client/ui_rect.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace CCProfileArt
{

	// ---------------------------------------------------------------------------
	// small helpers
	// ---------------------------------------------------------------------------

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

	static ColorRGBA Hex(uint32_t Rgb, float Alpha = 1.0f)
	{
		return ColorRGBA(((Rgb >> 16) & 0xFF) / 255.0f, ((Rgb >> 8) & 0xFF) / 255.0f, (Rgb & 0xFF) / 255.0f, Alpha);
	}

	static ColorRGBA Mix(ColorRGBA A, ColorRGBA B, float T)
	{
		T = std::clamp(T, 0.0f, 1.0f);
		return ColorRGBA(A.r + (B.r - A.r) * T, A.g + (B.g - A.g) * T, A.b + (B.b - A.b) * T, A.a + (B.a - A.a) * T);
	}

	static ColorRGBA Hue(float H, float Alpha)
	{
		H = Fract(H) * 6.0f;
		const float X = 1.0f - std::fabs(std::fmod(H, 2.0f) - 1.0f);
		float R = 0.0f, G = 0.0f, B = 0.0f;
		if(H < 1.0f)
			R = 1.0f, G = X;
		else if(H < 2.0f)
			R = X, G = 1.0f;
		else if(H < 3.0f)
			G = 1.0f, B = X;
		else if(H < 4.0f)
			G = X, B = 1.0f;
		else if(H < 5.0f)
			R = X, B = 1.0f;
		else
			R = 1.0f, B = X;
		// a little lighter than the pure colour so it glows on a dark card
		return ColorRGBA(0.25f + 0.75f * R, 0.25f + 0.75f * G, 0.25f + 0.75f * B, Alpha);
	}

	static vec2 Dir(float Angle)
	{
		return vec2(std::cos(Angle), std::sin(Angle));
	}

	static void Dot(IGraphics *pGraphics, vec2 Center, float Radius, ColorRGBA Color)
	{
		CCCosmetics::DrawEllipse(pGraphics, Center, vec2(Radius, Radius), 0.0f, Color);
	}

	// a thin bar from one point to another
	static void Bar(IGraphics *pGraphics, vec2 From, vec2 To, float Width, ColorRGBA Color)
	{
		if(Color.a <= 0.0f)
			return;
		const vec2 Delta = To - From;
		const float Length = length(Delta);
		if(Length < 0.01f)
			return;
		const vec2 Side = vec2(-Delta.y, Delta.x) / Length * (Width * 0.5f);
		const IGraphics::CFreeformItem Item(From - Side, From + Side, To - Side, To + Side);
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(&Item, 1);
		pGraphics->QuadsEnd();
	}

	// ---------------------------------------------------------------------------
	// frames
	// ---------------------------------------------------------------------------

	enum
	{
		RING_NONE = 0,
		RING_SOLID, // one colour, breathes
		RING_DOUBLE, // a thick ring and a thin one outside of it
		RING_SPIN, // the colour runs round, from A to B
		RING_RAINBOW, // all colours run round
		RING_DASH, // dashes that turn
		RING_CANDY, // stripes that turn
	};

	enum
	{
		DECOR_NONE = 0,
		DECOR_SPARKS = 1 << 0, // lights that fly round the ring
		DECOR_SNOW = 1 << 1, // snow flakes around the ring
		DECOR_LAUREL = 1 << 2, // leaves round the lower half
		DECOR_CROWN = 1 << 3, // a crown on top
		DECOR_FLAME = 1 << 4, // flames that flicker outwards
		DECOR_PRISM = 1 << 5, // crystals that fly round
		DECOR_HALO = 1 << 6, // a ring of light above the head
		DECOR_NOVA = 1 << 7, // rays like a star
	};

	struct SFrame
	{
		const char *m_pId;
		int m_Ring;
		int m_Decor;
		ColorRGBA m_A;
		ColorRGBA m_B;
		float m_Glow; // 0..1
		float m_Pulse; // how fast the ring breathes (radians per second), 0 for none
		float m_Reach; // how far the frame reaches from the middle, in radii of the picture
	};

	static const SFrame *Frames(int *pNum)
	{
		static const SFrame s_aFrames[] = {
			{"fr_none", RING_NONE, DECOR_NONE, Hex(0xFFFFFF), Hex(0xFFFFFF), 0.0f, 0.0f, 1.0f},
			{"fr_ring", RING_SOLID, DECOR_NONE, Hex(0xD9CCFF), Hex(0xFFFFFF), 0.25f, 0.0f, 1.2f},
			{"fr_neon", RING_SOLID, DECOR_NONE, Hex(0xB06BFF), Hex(0x4FE3FF), 1.0f, 2.6f, 1.3f},
			{"fr_spark", RING_DASH, DECOR_SPARKS, Hex(0x58E6FF), Hex(0x2A7CFF), 0.7f, 0.0f, 1.4f},
			{"fr_ember", RING_SPIN, DECOR_FLAME, Hex(0xFF6A1F), Hex(0xFFC83C), 0.8f, 0.0f, 1.5f},
			{"fr_snowfall", RING_SOLID, DECOR_SNOW, Hex(0xBFE6FF), Hex(0xFFFFFF), 0.6f, 1.4f, 1.45f},
			{"fr_candy", RING_CANDY, DECOR_NONE, Hex(0xFF3B5C), Hex(0xFFFFFF), 0.5f, 0.0f, 1.25f},
			{"fr_aurora", RING_SPIN, DECOR_NONE, Hex(0x3CFFA8), Hex(0xB46BFF), 1.0f, 0.0f, 1.3f},
			{"fr_laurel", RING_SOLID, DECOR_LAUREL, Hex(0xFFC857), Hex(0xFFE9A8), 0.7f, 1.2f, 1.4f},
			{"fr_frostfire", RING_SPIN, DECOR_FLAME, Hex(0x58C8FF), Hex(0xC59BFF), 1.0f, 0.0f, 1.55f},
			{"fr_prism", RING_RAINBOW, DECOR_PRISM, Hex(0xFFFFFF), Hex(0xFFFFFF), 0.9f, 0.0f, 1.45f},
			{"fr_nova", RING_DOUBLE, DECOR_NOVA, Hex(0xC24DFF), Hex(0xFF7AC8), 1.0f, 2.0f, 1.6f},
			{"fr_halo", RING_SOLID, DECOR_HALO | DECOR_SPARKS, Hex(0xBFF4FF), Hex(0xFFE9A8), 0.9f, 1.6f, 1.6f},
			{"fr_royal", RING_SPIN, DECOR_CROWN, Hex(0xFFC857), Hex(0xA85CFF), 1.0f, 0.0f, 1.75f},
			{"fr_champion", RING_RAINBOW, DECOR_CROWN | DECOR_SPARKS | DECOR_NOVA, Hex(0xFFFFFF), Hex(0xFFFFFF), 1.0f, 0.0f, 1.85f},
		};
		*pNum = (int)(sizeof(s_aFrames) / sizeof(s_aFrames[0]));
		return s_aFrames;
	}

	// a ring of many pieces, every piece has its own colour
	template<typename TColor>
	static void DrawPieces(IGraphics *pGraphics, vec2 Center, float Radius, float Thickness, int Pieces, float Phase, float Alpha, TColor ColorOf)
	{
		constexpr int MAX_PIECES = 64;
		Pieces = std::clamp(Pieces, 3, MAX_PIECES);
		const float Step = 2.0f * pi / Pieces;
		const float Inner = Radius - Thickness * 0.5f;
		const float Outer = Radius + Thickness * 0.5f;
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		for(int i = 0; i < Pieces; i++)
		{
			const float A0 = Phase + Step * i;
			const float A1 = A0 + Step * 1.04f; // a little longer, so no seam shows
			const vec2 D0 = Dir(A0), D1 = Dir(A1);
			const IGraphics::CFreeformItem Item(Center + D0 * Inner, Center + D0 * Outer, Center + D1 * Inner, Center + D1 * Outer);
			ColorRGBA Color = ColorOf(i, Pieces, A0 + Step * 0.5f);
			Color.a *= Alpha;
			pGraphics->SetColor(Color);
			pGraphics->QuadsDrawFreeform(&Item, 1);
		}
		pGraphics->QuadsEnd();
	}

	// ---------------------------------------------------------------------------
	// Cr1stal Client: frames of glowing fire (the style of the profile picture)
	// ---------------------------------------------------------------------------

	struct SGlowFrame
	{
		const char *m_pId;
		ColorRGBA m_Hot, m_Mid, m_Cool; // the fire from its base to its tip
		ColorRGBA m_Ring1, m_Ring2; // the hot ring, top and bottom
		ColorRGBA m_Spark;
		float m_Fire; // how high the flames are, 0 = no flames
		bool m_Dust; // a ring of glowing dust instead of fire
		const char *m_pSecond; // a second fire behind (the hell fire), nullptr for none
	};

	static const SGlowFrame *GlowFrames(int *pNum)
	{
		static const SGlowFrame s_aFrames[] = {
			{"fr_blaze", Hex(0xFFF4BE), Hex(0xFF8C28), Hex(0xFF281E), Hex(0xFFD27A), Hex(0xFF2E2E), Hex(0xFFCF6A), 1.0f, false, nullptr},
			{"fr_crimson", Hex(0xFFE1E8), Hex(0xFF466E), Hex(0xC80F3C), Hex(0xFF9AB0), Hex(0xE8194C), Hex(0xFF7C9E), 1.0f, false, nullptr},
			{"fr_bluefire", Hex(0xEBFCFF), Hex(0x50B9FF), Hex(0x2846FF), Hex(0xC8F6FF), Hex(0x2E6BFF), Hex(0x9DF0FF), 1.0f, false, nullptr},
			{"fr_goldfire", Hex(0xFFFCE1), Hex(0xFFCD46), Hex(0xFF6E00), Hex(0xFFF3B8), Hex(0xFF9D00), Hex(0xFFE08A), 1.25f, false, nullptr},
			{"fr_violetfire", Hex(0xFAEBFF), Hex(0xBE6EFF), Hex(0x6E1EFF), Hex(0xECC8FF), Hex(0x8A2EFF), Hex(0xD4A8FF), 1.0f, false, nullptr},
			{"fr_toxicfire", Hex(0xF5FFDC), Hex(0x82FF50), Hex(0x14AA3C), Hex(0xE2FFB0), Hex(0x1FBF3A), Hex(0xC8FF7A), 1.0f, false, nullptr},
			{"fr_hellfire", Hex(0xFFF4BE), Hex(0xFF8C28), Hex(0xFF281E), Hex(0xFFD27A), Hex(0xFF2E2E), Hex(0xFFCF6A), 1.15f, false, "fr_violetfire"},
			{"fr_hotring", Hex(0xFFE1E8), Hex(0xFF466E), Hex(0xC80F3C), Hex(0xFF9AB0), Hex(0xE8194C), Hex(0xFF7C9E), 0.0f, false, nullptr},
			{"fr_sparkring", Hex(0xFFE1E8), Hex(0xFF466E), Hex(0xC80F3C), Hex(0xFF9AB0), Hex(0xE8194C), Hex(0xFF7C9E), 0.0f, true, nullptr},
			{"fr_golddust", Hex(0xFFFCE1), Hex(0xFFCD46), Hex(0xFF6E00), Hex(0xFFF3B8), Hex(0xFF9D00), Hex(0xFFE08A), 0.0f, true, nullptr},
		};
		*pNum = (int)(sizeof(s_aFrames) / sizeof(s_aFrames[0]));
		return s_aFrames;
	}

	static const SGlowFrame *FindGlowFrame(const char *pId)
	{
		int Num = 0;
		const SGlowFrame *pFrames = GlowFrames(&Num);
		for(int i = 0; i < Num; i++)
			if(str_comp(pFrames[i].m_pId, pId) == 0)
				return &pFrames[i];
		return nullptr;
	}

	// the flames round the ring: high on the top, small on the bottom, all of them lean up
	static void DrawGlowFlames(IGraphics *pGraphics, const SGlowFrame &F, vec2 Center, float Radius, float Time, float Alpha, float Scale)
	{
		constexpr int FLAMES = 30;
		for(int Pass = 0; Pass < 2; Pass++)
		{
			for(int i = 0; i < FLAMES; i++)
			{
				const float A = 2.0f * pi * i / FLAMES + Pass * 0.1f;
				const float Up = (1.0f - std::sin(A)) * 0.5f; // 1 on the top
				const float Flick = 0.7f + 0.3f * std::sin(Time * (6.0f + Hash01(i, 40) * 3.0f) + i * 1.7f) + 0.12f * std::sin(Time * 15.0f + i * 3.0f);
				const float Length = Radius * (0.1f + 0.55f * std::pow(Up, 1.6f)) * Flick * F.m_Fire * Scale * (Pass ? 0.7f : 1.0f);
				const float Width = Radius * (0.07f + 0.03f * Up) * (Pass ? 0.7f : 1.0f);
				// the way of a flame: out of the ring and up
				const vec2 Out = Dir(A) * 0.6f + vec2(0.0f, -0.55f);
				CCCosmetics::DrawFireTongue(pGraphics, Center + Dir(A) * Radius * 1.03f, std::atan2(Out.y, Out.x), Length, Width,
					std::sin(Time * 4.0f + i * 2.3f) * Width * 1.4f, F.m_Hot, F.m_Mid, F.m_Cool, Alpha * (Pass ? 0.8f : 0.65f));
			}
		}
		// flames that come loose on the top and fly away
		for(int i = 0; i < 9; i++)
		{
			const float K = Fract(Time * (0.6f + 0.5f * Hash01(i, 41)) + Hash01(i, 42));
			const float A = -pi / 2.0f + (Hash01(i, 43) - 0.5f) * 2.0f;
			const vec2 P = Center + Dir(A) * Radius * 1.1f + vec2(std::sin(Time * 3.0f + i) * Radius * 0.05f, -K * Radius * 0.9f);
			CCCosmetics::DrawGlowDot(pGraphics, P, Radius * 0.36f * (1.0f - K), F.m_Mid.WithAlpha(0.8f * (1.0f - K) * Alpha));
		}
	}

	static void DrawGlowFrame(IGraphics *pGraphics, const SGlowFrame &F, vec2 Center, float Radius, float Time, float Alpha)
	{
		// the soft light around the picture
		for(int i = 0; i < 6; i++)
		{
			const float Grow = 1.06f + i * 0.11f;
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Radius * Grow, Radius * Grow), Radius * 0.12f, F.m_Ring2.WithAlpha(0.11f * (1.0f - i / 6.0f) * Alpha));
		}
		if(F.m_pSecond)
		{
			if(const SGlowFrame *pSecond = FindGlowFrame(F.m_pSecond))
				DrawGlowFlames(pGraphics, *pSecond, Center, Radius * 1.04f, Time + 2.0f, Alpha, 1.25f);
		}
		if(F.m_Fire > 0.0f)
			DrawGlowFlames(pGraphics, F, Center, Radius, Time, Alpha, 1.0f);

		if(F.m_Dust)
		{
			// a ring of glowing dust in three layers that turn
			for(int Ring = 0; Ring < 3; Ring++)
			{
				const int Num = 60 + Ring * 18;
				for(int i = 0; i < Num; i++)
				{
					const float A = 2.0f * pi * i / Num + Time * (0.25f - Ring * 0.12f) * (Ring % 2 ? -1.0f : 1.0f);
					const float Jitter = (Hash01(i * 7 + Ring, 44) - 0.5f) * Radius * 0.07f;
					const float R = Radius * (0.98f + Ring * 0.1f) + Jitter;
					const float Light = (0.35f + 0.65f * Hash01(i + Ring * 100, 45)) * (0.6f + 0.4f * std::sin(Time * 4.0f + i * 0.7f));
					const float Size = Radius * (0.012f + 0.016f * Hash01(i, 46));
					Dot(pGraphics, Center + Dir(A) * R, Size, (Ring == 1 ? F.m_Ring1 : F.m_Spark).WithAlpha(Light * Alpha));
				}
			}
			for(int i = 0; i < 2; i++)
			{
				const float From = Time * (i ? -1.1f : 0.8f) + i * 2.0f;
				const float R = Radius * (1.03f + i * 0.1f);
				CCCosmetics::DrawEllipseArc(pGraphics, Center, vec2(R, R), Radius * 0.07f, From, From + 1.6f, (i ? F.m_Ring1 : F.m_Ring2).WithAlpha(0.3f * Alpha));
				CCCosmetics::DrawEllipseArc(pGraphics, Center, vec2(R, R), Radius * 0.03f, From, From + 1.6f, (i ? F.m_Ring1 : F.m_Ring2).WithAlpha(Alpha));
			}
			return;
		}

		// the hot ring: a wide glow, the ring itself (lighter on the top) and a bright line on its top
		const float R = Radius * 1.04f;
		CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(R + Radius * 0.06f, R + Radius * 0.06f), Radius * 0.2f, F.m_Mid.WithAlpha(0.3f * Alpha));
		DrawPieces(pGraphics, Center, R, Radius * 0.075f, 40, 0.0f, Alpha, [&](int, int, float Angle) {
			return Mix(F.m_Ring2, F.m_Ring1, (1.0f - std::sin(Angle)) * 0.5f);
		});
		CCCosmetics::DrawEllipseArc(pGraphics, Center, vec2(R - Radius * 0.02f, R - Radius * 0.02f), Radius * 0.02f, pi * 1.05f, pi * 1.95f, F.m_Hot.WithAlpha(0.9f * Alpha));
		// a bright spot that runs round
		const vec2 Spot = Center + Dir(Time * 1.4f) * R;
		CCCosmetics::DrawGlowDot(pGraphics, Spot, Radius * 0.6f, F.m_Hot.WithAlpha(0.8f * Alpha));
		// sparks that fly off
		for(int i = 0; i < 20; i++)
		{
			const float K = Fract(Time * (0.35f + 0.35f * Hash01(i, 47)) + Hash01(i, 48));
			const float A = Hash01(i, 49) * 2.0f * pi + K * 0.6f;
			const vec2 P = Center + Dir(A) * Radius * (1.08f + K * 0.55f) + vec2(0.0f, -K * Radius * 0.35f);
			Dot(pGraphics, P, Radius * 0.018f + 0.5f, F.m_Spark.WithAlpha(std::sin(pi * K) * Alpha));
		}
	}

	static const SFrame *FindFrame(const char *pId)
	{
		int Num = 0;
		const SFrame *pFrames = Frames(&Num);
		for(int i = 0; i < Num; i++)
			if(str_comp(pFrames[i].m_pId, pId) == 0)
				return &pFrames[i];
		return nullptr;
	}

	float FrameReach(const char *pId)
	{
		if(const SGlowFrame *pGlow = FindGlowFrame(pId))
			return pGlow->m_Fire > 0.0f ? 1.6f + 0.25f * pGlow->m_Fire : 1.4f;
		const SFrame *pFrame = FindFrame(pId);
		return pFrame ? pFrame->m_Reach : 1.0f;
	}

	ColorRGBA FrameColor(const char *pId)
	{
		if(const SGlowFrame *pGlow = FindGlowFrame(pId))
			return pGlow->m_Ring1;
		const SFrame *pFrame = FindFrame(pId);
		if(!pFrame || pFrame->m_Ring == RING_NONE)
			return Hex(0xB9AEDB);
		if(pFrame->m_Ring == RING_RAINBOW)
			return Hex(0xFF9AE6);
		return pFrame->m_A;
	}

	void DrawFrame(IGraphics *pGraphics, vec2 Center, float Radius, const char *pId, float Time, float Alpha)
	{
		if(const SGlowFrame *pGlow = FindGlowFrame(pId))
		{
			if(Radius > 1.0f && Alpha > 0.0f)
				DrawGlowFrame(pGraphics, *pGlow, Center, Radius, Time, Alpha);
			return;
		}
		const SFrame *pFrame = FindFrame(pId);
		if(!pFrame || pFrame->m_Ring == RING_NONE || Radius <= 1.0f || Alpha <= 0.0f)
			return;

		const float Th = std::max(1.6f, Radius * 0.11f);
		const float Rm = Radius + Radius * 0.04f + Th * 0.5f; // middle of the ring
		const float Pulse = pFrame->m_Pulse > 0.0f ? 0.5f + 0.5f * std::sin(Time * pFrame->m_Pulse) : 1.0f;
		const ColorRGBA A = pFrame->m_A, B = pFrame->m_B;

		// the glow behind the ring
		CCCosmetics::DrawEllipseGlow(pGraphics, Center, vec2(Rm + Th * 0.5f, Rm + Th * 0.5f), (pFrame->m_Ring == RING_RAINBOW ? Hue(Time * 0.15f, 1.0f) : A).WithMultipliedAlpha(Alpha), pFrame->m_Glow * (0.55f + 0.45f * Pulse));

		switch(pFrame->m_Ring)
		{
		case RING_SOLID:
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Rm + Th * 0.5f, Rm + Th * 0.5f), Th, A.WithMultipliedAlpha(Alpha * (0.72f + 0.28f * Pulse)));
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Rm + Th * 0.5f, Rm + Th * 0.5f), Th * 0.28f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.4f * Alpha));
			break;
		case RING_DOUBLE:
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Rm + Th * 0.2f, Rm + Th * 0.2f), Th * 0.75f, A.WithMultipliedAlpha(Alpha * (0.75f + 0.25f * Pulse)));
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Rm + Th * 1.45f, Rm + Th * 1.45f), Th * 0.3f, B.WithMultipliedAlpha(Alpha * (0.4f + 0.6f * (1.0f - Pulse))));
			break;
		case RING_SPIN:
			DrawPieces(pGraphics, Center, Rm, Th, 40, 0.0f, Alpha, [&](int, int, float Angle) {
				const float W = 0.5f + 0.5f * std::cos(Angle - Time * 1.5f);
				return Mix(A, B, W);
			});
			break;
		case RING_RAINBOW:
			DrawPieces(pGraphics, Center, Rm, Th, 48, 0.0f, Alpha, [&](int, int, float Angle) {
				return Hue(Angle / (2.0f * pi) + Time * 0.12f, 1.0f);
			});
			break;
		case RING_DASH:
		{
			CCCosmetics::DrawEllipseRing(pGraphics, Center, vec2(Rm + Th * 0.5f, Rm + Th * 0.5f), Th * 0.3f, B.WithMultipliedAlpha(0.3f * Alpha));
			constexpr int DASHES = 10;
			for(int i = 0; i < DASHES; i++)
			{
				const float From = Time * 1.2f + i * 2.0f * pi / DASHES;
				CCCosmetics::DrawEllipseArc(pGraphics, Center, vec2(Rm + Th * 0.5f, Rm + Th * 0.5f), Th, From, From + 2.0f * pi / DASHES * 0.55f, A.WithMultipliedAlpha(Alpha));
			}
			break;
		}
		case RING_CANDY:
		{
			const float Phase = Time * 0.6f;
			DrawPieces(pGraphics, Center, Rm, Th, 24, Phase, Alpha, [&](int Index, int, float) {
				return Index % 2 ? B : A;
			});
			break;
		}
		}

		const int Decor = pFrame->m_Decor;
		const float Out = Rm + Th * 0.5f; // the outer edge of the ring

		if(Decor & DECOR_FLAME)
		{
			constexpr int FLAMES = 16;
			for(int i = 0; i < FLAMES; i++)
			{
				const float Angle = 2.0f * pi * i / FLAMES + Time * 0.2f;
				const float Flicker = 0.5f + 0.5f * std::sin(Time * 6.0f + i * 2.3f);
				const float H = Radius * (0.14f + 0.2f * Flicker);
				const vec2 Pos = Center + Dir(Angle) * (Out + H * 0.45f);
				const ColorRGBA Color = Mix(A, B, Flicker);
				CCCosmetics::DrawDiamond(pGraphics, Pos, Radius * 0.15f, H, Angle - pi / 2.0f, Color.WithMultipliedAlpha(0.9f * Alpha));
			}
		}
		if(Decor & DECOR_NOVA)
		{
			constexpr int RAYS = 14;
			for(int i = 0; i < RAYS; i++)
			{
				const float Angle = 2.0f * pi * i / RAYS + Time * 0.4f;
				const float Len = Radius * (0.2f + 0.22f * (i % 2)) * (0.8f + 0.2f * std::sin(Time * 3.0f + i));
				const vec2 Pos = Center + Dir(Angle) * (Out + Th * 0.6f + Len * 0.5f);
				CCCosmetics::DrawDiamond(pGraphics, Pos, Radius * 0.075f, Len, Angle - pi / 2.0f, (i % 2 ? B : A).WithMultipliedAlpha(0.9f * Alpha));
			}
		}
		if(Decor & DECOR_PRISM)
		{
			constexpr int GEMS = 6;
			for(int i = 0; i < GEMS; i++)
			{
				const float Angle = Time * 0.8f + i * 2.0f * pi / GEMS;
				const vec2 Pos = Center + Dir(Angle) * (Out + Radius * 0.16f);
				const ColorRGBA Color = Hue((float)i / GEMS + Time * 0.2f, 0.95f * Alpha);
				CCCosmetics::DrawGlowDot(pGraphics, Pos, Radius * 0.5f, Color.WithMultipliedAlpha(0.5f));
				CCCosmetics::DrawDiamond(pGraphics, Pos, Radius * 0.13f, Radius * 0.32f, Angle - pi / 2.0f, Color);
			}
		}
		if(Decor & DECOR_SNOW)
		{
			constexpr int FLAKES = 8;
			for(int i = 0; i < FLAKES; i++)
			{
				const float Angle = i * pi / 4.0f + Time * 0.25f;
				const float Rad = Out + Th * 0.8f + Radius * 0.1f * std::sin(Time * 1.6f + i * 1.3f);
				CCCosmetics::DrawSnowflake(pGraphics, Center + Dir(Angle) * Rad, Radius * (0.2f + 0.04f * (i % 3)), Time * 0.7f + i, ColorRGBA(0.88f, 0.96f, 1.0f, 0.95f * Alpha));
			}
		}
		if(Decor & DECOR_LAUREL)
		{
			// leaves climb up both sides from the bottom
			constexpr int LEAVES = 7;
			for(int Side = -1; Side <= 1; Side += 2)
			{
				for(int k = 0; k < LEAVES; k++)
				{
					const float Angle = pi / 2.0f - 0.28f - k * 0.34f; // on the right side, y points down
					const vec2 Normal = Dir(Angle);
					const vec2 Tangent(std::sin(Angle), -std::cos(Angle)); // the way up the ring
					vec2 Axis = Tangent * 0.8f + Normal * 0.55f;
					Axis = normalize(Axis);
					vec2 Pos = Center + Normal * (Out - Th * 0.1f) + Axis * (Radius * 0.12f);
					if(Side < 0)
					{
						Pos.x = 2.0f * Center.x - Pos.x;
						Axis.x = -Axis.x;
					}
					const float Sway = 1.0f + 0.07f * std::sin(Time * 2.0f + k * 0.8f);
					const ColorRGBA Color = Mix(A, B, k / (float)(LEAVES - 1));
					CCCosmetics::DrawDiamond(pGraphics, Pos, Radius * 0.15f * Sway, Radius * 0.36f * Sway, std::atan2(-Axis.x, Axis.y), Color.WithMultipliedAlpha(0.95f * Alpha));
				}
			}
		}
		if(Decor & DECOR_SPARKS)
		{
			for(int k = 0; k < 3; k++)
			{
				const float Angle = Time * (1.3f + 0.5f * k) + k * 2.1f;
				for(int j = 4; j >= 0; j--)
				{
					const vec2 Pos = Center + Dir(Angle - j * 0.12f) * (Rm);
					CCCosmetics::DrawGlowDot(pGraphics, Pos, Radius * (0.36f - 0.045f * j), (k % 2 ? B : A).WithMultipliedAlpha(0.85f * (1.0f - j / 5.0f) * Alpha));
				}
				Dot(pGraphics, Center + Dir(Angle) * Rm, std::max(0.8f, Radius * 0.05f), ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f * Alpha));
			}
		}
		if(Decor & DECOR_HALO)
		{
			const vec2 HaloC = Center + vec2(0.0f, -(Out + Radius * 0.14f) + std::sin(Time * 1.8f) * Radius * 0.03f);
			const vec2 HaloR(Radius * 0.5f, Radius * 0.14f);
			CCCosmetics::DrawEllipseGlow(pGraphics, HaloC, HaloR, B.WithMultipliedAlpha(Alpha), 0.9f);
			CCCosmetics::DrawEllipseRing(pGraphics, HaloC, HaloR, std::max(1.2f, Radius * 0.07f), B.WithMultipliedAlpha(0.95f * Alpha));
			CCCosmetics::DrawEllipseRing(pGraphics, HaloC, HaloR * 0.9f, std::max(0.6f, Radius * 0.025f), ColorRGBA(1.0f, 1.0f, 1.0f, 0.6f * Alpha));
		}
		if(Decor & DECOR_CROWN)
		{
			const float Size = Radius * 0.95f;
			const vec2 CrownC = Center + vec2(0.0f, -(Out + Size * 0.18f) + std::sin(Time * 2.0f) * Radius * 0.02f);
			CCCosmetics::DrawGlowDot(pGraphics, CrownC, Size * 1.4f, Hex(0xFFC857, 0.45f * Alpha));
			CCCosmetics::DrawCrown(pGraphics, CrownC, Size, Hex(0xFFD36B, Alpha));
		}
	}

	// ---------------------------------------------------------------------------
	// banners
	// ---------------------------------------------------------------------------

	struct SBanner
	{
		const char *m_pId;
		uint32_t m_Top;
		uint32_t m_Bottom;
		uint32_t m_Color; // the colour that is shown for it on cards
	};

	static const SBanner *Banners(int *pNum)
	{
		static const SBanner s_aBanners[] = {
			{"bn_dusk", 0x2A1252, 0x6A2A86, 0xB06BFF},
			{"bn_mint", 0x07262A, 0x1E8C78, 0x3CE0B0},
			{"bn_ember", 0x2A0A10, 0xB8481A, 0xFF8A3C},
			{"bn_ocean", 0x05163A, 0x1B62AE, 0x4FA8FF},
			{"bn_snowy", 0x14224A, 0x7BA2D6, 0xBFE6FF},
			{"bn_aurora", 0x030818, 0x0A2230, 0x3CFFA8},
			{"bn_cyber", 0x120435, 0x2E0B58, 0xFF4FD8},
			{"bn_fireworks", 0x04061A, 0x121C3E, 0xFFC857},
			{"bn_galaxy", 0x04010E, 0x1C0A3C, 0xC24DFF},
			{"bn_crystal", 0x041428, 0x136A88, 0x7FE3FF},
			{"bn_champion", 0x24083A, 0xB36B14, 0xFFC857},
		};
		*pNum = (int)(sizeof(s_aBanners) / sizeof(s_aBanners[0]));
		return s_aBanners;
	}

	static const SBanner *FindBanner(const char *pId)
	{
		int Num = 0;
		const SBanner *pBanners = Banners(&Num);
		for(int i = 0; i < Num; i++)
			if(str_comp(pBanners[i].m_pId, pId) == 0)
				return &pBanners[i];
		return &pBanners[0];
	}

	ColorRGBA BannerColor(const char *pId)
	{
		return Hex(FindBanner(pId)->m_Color);
	}

	// a point of the rectangle, X and Y from 0 to 1
	static vec2 At(const CUIRect &Rect, float X, float Y)
	{
		return vec2(Rect.x + Rect.w * X, Rect.y + Rect.h * Y);
	}

	// twinkling stars that drift to the left
	static void Stars(IGraphics *pGraphics, const CUIRect &Rect, float Time, int Count, int Seed, float Speed, ColorRGBA Color, float Size)
	{
		for(int i = 0; i < Count; i++)
		{
			const float Depth = 0.35f + 0.65f * Hash01(i, Seed + 3);
			const float X = Fract(Hash01(i, Seed + 1) - Time * Speed * Depth);
			const float Y = Hash01(i, Seed + 2);
			const float Twinkle = 0.5f + 0.5f * std::sin(Time * (1.0f + 3.0f * Hash01(i, Seed + 4)) + i * 1.7f);
			const vec2 P = At(Rect, X, Y);
			const float R = Size * (0.5f + 0.9f * Depth);
			Dot(pGraphics, P, R, Color.WithMultipliedAlpha(0.25f + 0.75f * Twinkle));
			if(Hash01(i, Seed + 5) > 0.8f)
				CCCosmetics::DrawGlowDot(pGraphics, P, R * 7.0f, Color.WithMultipliedAlpha(0.35f * Twinkle));
		}
	}

	// a curtain or a wave: its upper edge is a wave, the colour fades from Top to Bottom along the height
	static void Ribbon(IGraphics *pGraphics, const CUIRect &Rect, float Base, float Amp, float Cycles, float Speed, float Thick, float Time, float Phase, ColorRGBA Top, ColorRGBA Bottom)
	{
		constexpr int STEP = 4;
		const int Strips = std::max(2, (int)(Rect.w / STEP));
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor4(Top, Top, Bottom, Bottom);
		for(int i = 0; i < Strips; i++)
		{
			const float U0 = (float)i / Strips, U1 = (float)(i + 1) / Strips;
			const auto Y = [&](float U) {
				return Base + Amp * (std::sin(U * Cycles * 2.0f * pi + Time * Speed + Phase) + 0.45f * std::sin(U * Cycles * 4.3f * pi - Time * Speed * 0.7f + Phase * 2.0f));
			};
			const float Y0 = Y(U0), Y1 = Y(U1);
			const IGraphics::CFreeformItem Item(
				At(Rect, U0, Y0), At(Rect, U1, Y1),
				At(Rect, U0, Y0 + Thick), At(Rect, U1, Y1 + Thick));
			pGraphics->QuadsDrawFreeform(&Item, 1);
		}
		pGraphics->QuadsEnd();
	}

	// a slanted column of light
	static void Beam(IGraphics *pGraphics, vec2 TopMid, float TopW, vec2 BottomMid, float BottomW, ColorRGBA Top, ColorRGBA Bottom)
	{
		const IGraphics::CFreeformItem Item(
			TopMid - vec2(TopW * 0.5f, 0.0f), TopMid + vec2(TopW * 0.5f, 0.0f),
			BottomMid - vec2(BottomW * 0.5f, 0.0f), BottomMid + vec2(BottomW * 0.5f, 0.0f));
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor4(Top, Top, Bottom, Bottom);
		pGraphics->QuadsDrawFreeform(&Item, 1);
		pGraphics->QuadsEnd();
	}

	static void Triangle(IGraphics *pGraphics, vec2 Peak, vec2 Left, vec2 Right, ColorRGBA Top, ColorRGBA Bottom)
	{
		const IGraphics::CFreeformItem Item(Peak, Peak, Left, Right);
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor4(Top, Top, Bottom, Bottom);
		pGraphics->QuadsDrawFreeform(&Item, 1);
		pGraphics->QuadsEnd();
	}

	static void DrawBannerArt(IGraphics *pGraphics, const CUIRect &Rect, const char *pId, float Time, float A)
	{
		const float W = Rect.w, H = Rect.h;

		if(str_comp(pId, "bn_dusk") == 0)
		{
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.25f + 0.12f * std::sin(Time * 0.4f), 0.85f), W * 0.6f, Hex(0xFF4FC8, 0.35f * A));
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.75f + 0.1f * std::cos(Time * 0.33f), 0.2f), W * 0.5f, Hex(0x4FE3FF, 0.2f * A));
			Stars(pGraphics, Rect, Time, 16, 11, 0.01f, Hex(0xFFFFFF, A), 0.9f);
		}
		else if(str_comp(pId, "bn_mint") == 0)
		{
			const ColorRGBA Light = Hex(0x9CFFE0);
			for(int i = 0; i < 3; i++)
				Ribbon(pGraphics, Rect, 0.5f + 0.16f * i, 0.05f, 1.4f + 0.3f * i, 0.7f + 0.2f * i, 1.0f, Time, i * 1.7f, Light.WithAlpha(0.28f * A), Light.WithAlpha(0.03f * A));
			Stars(pGraphics, Rect, Time, 10, 21, 0.012f, Hex(0xE8FFF6, A), 0.8f);
		}
		else if(str_comp(pId, "bn_ember") == 0)
		{
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.5f, 1.15f), W * 0.9f, Hex(0xFF8A3C, 0.45f * A));
			for(int i = 0; i < 24; i++)
			{
				const float Speed = 0.12f + 0.18f * Hash01(i, 2);
				const float Phase = Fract(Time * Speed + Hash01(i, 1));
				const float X = Hash01(i, 3) + 0.03f * std::sin(Time * 1.5f + i);
				const vec2 P = At(Rect, X, 1.05f - Phase * 1.15f);
				const float Fade = std::sin(pi * Phase);
				const float S = 0.9f + 1.3f * Hash01(i, 4);
				CCCosmetics::DrawGlowDot(pGraphics, P, S * 7.0f, Hex(0xFF7A2A, 0.5f * Fade * A));
				Dot(pGraphics, P, S * 0.6f, Mix(Hex(0xFF9A3C), Hex(0xFFF0A0), Hash01(i, 5)).WithMultipliedAlpha(Fade * A));
			}
		}
		else if(str_comp(pId, "bn_ocean") == 0)
		{
			for(int i = 0; i < 5; i++)
			{
				const float X = 0.1f + 0.2f * i + 0.04f * std::sin(Time * 0.5f + i * 1.3f);
				Beam(pGraphics, At(Rect, X, 0.0f), W * 0.04f, At(Rect, X + 0.16f, 1.0f), W * 0.1f, Hex(0x9CD8FF, 0.22f * A), Hex(0x9CD8FF, 0.0f));
			}
			for(int i = 0; i < 10; i++)
			{
				const float Phase = Fract(Time * (0.08f + 0.1f * Hash01(i, 2)) + Hash01(i, 1));
				const vec2 P = At(Rect, Hash01(i, 3) + 0.02f * std::sin(Time * 2.0f + i), 1.05f - Phase * 1.1f);
				CCCosmetics::DrawEllipseRing(pGraphics, P, vec2(1.0f + 1.8f * Hash01(i, 4), 1.0f + 1.8f * Hash01(i, 4)), 0.6f, Hex(0xD8F0FF, 0.5f * std::sin(pi * Phase) * A));
			}
		}
		else if(str_comp(pId, "bn_snowy") == 0)
		{
			const float Back[3][2] = {{0.18f, 0.55f}, {0.5f, 0.72f}, {0.82f, 0.5f}};
			for(const auto &Peak : Back)
				Triangle(pGraphics, At(Rect, Peak[0], 1.0f - Peak[1]), At(Rect, Peak[0] - 0.3f, 1.0f), At(Rect, Peak[0] + 0.3f, 1.0f), Hex(0xD8E8FF, 0.85f * A), Hex(0x4E6FA6, 0.9f * A));
			const float Front[4][2] = {{0.05f, 0.35f}, {0.36f, 0.46f}, {0.68f, 0.4f}, {0.98f, 0.32f}};
			for(const auto &Peak : Front)
				Triangle(pGraphics, At(Rect, Peak[0], 1.0f - Peak[1]), At(Rect, Peak[0] - 0.24f, 1.0f), At(Rect, Peak[0] + 0.24f, 1.0f), Hex(0x6F8CC4, 0.95f * A), Hex(0x1C2E5C, 0.95f * A));
			for(int i = 0; i < 34; i++)
			{
				const float Speed = 0.07f + 0.1f * Hash01(i, 2);
				const float Y = Fract(Time * Speed + Hash01(i, 1));
				const float X = Hash01(i, 3) + 0.025f * std::sin(Time * 0.9f + i);
				Dot(pGraphics, At(Rect, X, Y), 0.6f + 1.1f * Hash01(i, 4), Hex(0xFFFFFF, (0.55f + 0.4f * Hash01(i, 5)) * A));
			}
		}
		else if(str_comp(pId, "bn_aurora") == 0)
		{
			Stars(pGraphics, Rect, Time, 26, 31, 0.006f, Hex(0xFFFFFF, A), 0.8f);
			const ColorRGBA aColors[3] = {Hex(0x3CFFA8), Hex(0x3CC8FF), Hex(0xB46BFF)};
			for(int i = 0; i < 3; i++)
				Ribbon(pGraphics, Rect, 0.55f + 0.1f * i - 0.2f * (i == 2), 0.11f, 1.1f + 0.35f * i, 0.5f + 0.15f * i, 0.5f, Time, i * 2.1f, aColors[i].WithAlpha(0.0f), aColors[i].WithAlpha(0.5f * A));
		}
		else if(str_comp(pId, "bn_cyber") == 0)
		{
			const float Horizon = 0.56f;
			CUIRect Floor = Rect;
			Floor.y = Rect.y + Rect.h * Horizon;
			Floor.h = Rect.h * (1.0f - Horizon);
			// the sun
			const vec2 Sun = At(Rect, 0.5f, Horizon - 0.02f);
			CCCosmetics::DrawGlowDot(pGraphics, Sun, H * 1.5f, Hex(0xFF4FD8, 0.45f * A));
			Dot(pGraphics, Sun, H * 0.3f, Mix(Hex(0xFFD84F), Hex(0xFF4FD8), 0.55f).WithMultipliedAlpha(0.95f * A));
			Floor.Draw(Hex(0x0D0224, 0.92f * A), IGraphics::CORNER_NONE, 0.0f);
			// the grid runs towards you
			for(int i = -7; i <= 7; i++)
			{
				const float Xb = 0.5f + i * 0.14f;
				Bar(pGraphics, At(Rect, 0.5f + i * 0.012f, Horizon), At(Rect, Xb, 1.0f), 1.0f, Hex(0x4FE3FF, 0.45f * A));
			}
			for(int k = 0; k < 7; k++)
			{
				const float S = Fract(k / 7.0f + Time * 0.2f);
				const float Y = Horizon + (1.0f - Horizon) * S * S;
				Bar(pGraphics, At(Rect, 0.0f, Y), At(Rect, 1.0f, Y), 1.0f, Hex(0xFF4FD8, (0.15f + 0.6f * S) * A));
			}
			Bar(pGraphics, At(Rect, 0.0f, Horizon), At(Rect, 1.0f, Horizon), 1.4f, Hex(0xFF8AE6, 0.85f * A));
		}
		else if(str_comp(pId, "bn_fireworks") == 0)
		{
			const ColorRGBA aColors[4] = {Hex(0xFFC857), Hex(0xFF5CA8), Hex(0x4FE3FF), Hex(0xB46BFF)};
			constexpr float PERIOD = 3.2f;
			for(int Burst = 0; Burst < 3; Burst++)
			{
				const float T = (Time + Burst * 1.1f) / PERIOD;
				const int Cycle = (int)std::floor(T);
				const float P = Fract(T);
				if(P > 0.75f)
					continue;
				const float Q = P / 0.75f;
				const vec2 Mid = At(Rect, 0.15f + 0.7f * Hash01(Cycle, Burst * 7 + 1), 0.22f + 0.3f * Hash01(Cycle, Burst * 7 + 2));
				const ColorRGBA Color = aColors[(Cycle + Burst) % 4];
				if(Q < 0.2f)
					CCCosmetics::DrawGlowDot(pGraphics, Mid, H * 2.0f * (1.0f - Q / 0.2f), Color.WithMultipliedAlpha(0.7f * A));
				constexpr int PARTICLES = 18;
				for(int j = 0; j < PARTICLES; j++)
				{
					const float Angle = 2.0f * pi * j / PARTICLES + Hash01(Cycle, j) * 0.3f;
					const float Reach = H * 0.62f * (0.7f + 0.3f * Hash01(j, Burst + 9)) * (1.0f - (1.0f - Q) * (1.0f - Q));
					const vec2 Pos = Mid + Dir(Angle) * Reach + vec2(0.0f, H * 0.2f * Q * Q);
					const float Fade = std::pow(1.0f - Q, 1.4f) * A;
					Dot(pGraphics, Mid + Dir(Angle) * Reach * 0.86f + vec2(0.0f, H * 0.17f * Q * Q), 0.7f + 1.4f * (1.0f - Q), Color.WithMultipliedAlpha(0.35f * Fade));
					CCCosmetics::DrawGlowDot(pGraphics, Pos, 9.0f * (1.0f - Q * 0.5f), Color.WithMultipliedAlpha(0.5f * Fade));
					Dot(pGraphics, Pos, 0.8f + 1.6f * (1.0f - Q), Mix(Color, Hex(0xFFFFFF), 0.5f).WithMultipliedAlpha(Fade));
				}
			}
			Stars(pGraphics, Rect, Time, 14, 41, 0.004f, Hex(0xFFFFFF, 0.8f * A), 0.7f);
		}
		else if(str_comp(pId, "bn_galaxy") == 0)
		{
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.3f + 0.05f * std::sin(Time * 0.25f), 0.55f), W * 0.6f, Hex(0xC040FF, 0.32f * A));
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.7f + 0.04f * std::cos(Time * 0.3f), 0.4f), W * 0.5f, Hex(0x3060FF, 0.28f * A));
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.5f + 0.06f * std::sin(Time * 0.2f + 2.0f), 0.95f), W * 0.6f, Hex(0xFF4090, 0.22f * A));
			Stars(pGraphics, Rect, Time, 16, 51, 0.01f, Hex(0xFFFFFF, A), 0.8f);
			Stars(pGraphics, Rect, Time, 22, 61, 0.02f, Hex(0xDCD0FF, A), 0.9f);
			Stars(pGraphics, Rect, Time, 30, 71, 0.04f, Hex(0xBFE0FF, A), 1.0f);
			// a shooting star every few seconds
			const float Cycle = Time / 4.5f;
			const float P = Fract(Cycle);
			if(P < 0.18f)
			{
				const float Q = P / 0.18f;
				const int Index = (int)std::floor(Cycle);
				const vec2 Start = At(Rect, 0.55f + 0.4f * Hash01(Index, 1), 0.05f + 0.25f * Hash01(Index, 2));
				const vec2 Step = vec2(-W * 0.35f, H * 0.5f);
				const vec2 Head = Start + Step * Q;
				Bar(pGraphics, Head - Step * 0.22f, Head, 1.3f, Hex(0xFFFFFF, 0.8f * std::sin(pi * Q) * A));
				CCCosmetics::DrawGlowDot(pGraphics, Head, 9.0f, Hex(0xFFFFFF, 0.8f * std::sin(pi * Q) * A));
			}
		}
		else if(str_comp(pId, "bn_crystal") == 0)
		{
			CCCosmetics::DrawGlowDot(pGraphics, At(Rect, 0.5f, 1.05f), W * 0.9f, Hex(0x4FD8FF, 0.4f * A));
			constexpr int CRYSTALS = 8;
			for(int i = 0; i < CRYSTALS; i++)
			{
				const float X = (i + 0.5f + (Hash01(i, 1) - 0.5f) * 0.6f) / CRYSTALS;
				const float Height = H * (0.5f + 0.5f * Hash01(i, 2));
				const float Width = Height * (0.32f + 0.12f * Hash01(i, 3));
				const float Shimmer = 0.75f + 0.25f * std::sin(Time * 1.5f + i * 1.3f);
				const float Tilt = (Hash01(i, 4) - 0.5f) * 0.5f;
				const vec2 Mid = At(Rect, X, 1.0f) + vec2(0.0f, -Height * 0.3f);
				CCCosmetics::DrawDiamond(pGraphics, Mid, Width, Height, Tilt, Mix(Hex(0x4BB6E8), Hex(0xB8F0FF), Hash01(i, 5)).WithMultipliedAlpha(0.6f * Shimmer * A));
				CCCosmetics::DrawDiamond(pGraphics, Mid, Width * 0.4f, Height, Tilt, Hex(0xFFFFFF, 0.28f * Shimmer * A));
			}
			for(int i = 0; i < 14; i++)
			{
				const float Tw = std::max(0.0f, std::sin(Time * (0.8f + Hash01(i, 6)) + i * 2.0f));
				const vec2 P = At(Rect, Hash01(i, 7), Hash01(i, 8));
				CCCosmetics::DrawDiamond(pGraphics, P, 1.6f, 6.0f * Tw, 0.0f, Hex(0xFFFFFF, 0.9f * Tw * A));
				CCCosmetics::DrawDiamond(pGraphics, P, 1.6f, 6.0f * Tw, pi / 2.0f, Hex(0xFFFFFF, 0.9f * Tw * A));
			}
		}
		else if(str_comp(pId, "bn_champion") == 0)
		{
			const vec2 Mid = At(Rect, 0.5f, 1.05f);
			const float Length = W * 0.9f;
			constexpr int RAYS = 14;
			for(int i = 0; i < RAYS; i++)
			{
				const float Angle = Time * 0.18f + i * 2.0f * pi / RAYS;
				const IGraphics::CFreeformItem Item(Mid, Mid, Mid + Dir(Angle) * Length, Mid + Dir(Angle + 0.11f) * Length);
				pGraphics->TextureClear();
				pGraphics->QuadsBegin();
				const ColorRGBA Near = Hex(0xFFD36B, 0.32f * A), Far = Hex(0xFFD36B, 0.0f);
				pGraphics->SetColor4(Near, Near, Far, Far);
				pGraphics->QuadsDrawFreeform(&Item, 1);
				pGraphics->QuadsEnd();
			}
			CCCosmetics::DrawGlowDot(pGraphics, Mid, H * 2.4f, Hex(0xFFD36B, 0.5f * A));
			for(int i = 0; i < 18; i++)
			{
				const float Tw = std::max(0.0f, std::sin(Time * (0.9f + Hash01(i, 6)) + i * 2.3f));
				const vec2 P = At(Rect, Hash01(i, 7), Hash01(i, 8));
				CCCosmetics::DrawDiamond(pGraphics, P, 1.8f, 7.0f * Tw, 0.0f, Hex(0xFFE9A8, 0.95f * Tw * A));
				CCCosmetics::DrawDiamond(pGraphics, P, 1.8f, 7.0f * Tw, pi / 2.0f, Hex(0xFFE9A8, 0.95f * Tw * A));
			}
		}
	}

	void DrawBanner(IGraphics *pGraphics, CUi *pUi, const CUIRect &Rect, const char *pId, float Time, float Rounding, float Alpha)
	{
		if(Rect.w <= 1.0f || Rect.h <= 1.0f || Alpha <= 0.0f)
			return;
		const SBanner *pBanner = FindBanner(pId);
		const ColorRGBA Top = Hex(pBanner->m_Top, Alpha);
		const ColorRGBA Bottom = Hex(pBanner->m_Bottom, Alpha);
		Rect.Draw4(Top, Top, Bottom, Bottom, IGraphics::CORNER_ALL, Rounding);

		// the art stays inside the banner, a little away from the rounded corners
		CUIRect Inside = Rect;
		Inside.Margin(Rounding * 0.3f, &Inside);
		pUi->ClipEnable(&Inside);
		DrawBannerArt(pGraphics, Rect, pBanner->m_pId, Time, Alpha);
		pUi->ClipDisable();
		pGraphics->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	}

} // namespace CCProfileArt
