/* Cr1stal Client: hats, face items and accessories of the tee. Based on DDNet, see licence.txt. */
#include "cclient_dress.h"

#include "cclient_cosmetics.h"

#include <base/math.h>
#include <base/str.h>

#include <algorithm>
#include <cmath>

namespace CCCosmetics
{

	namespace
	{

		// Everything is placed in "tee sizes" from the middle of the body: x to the right, y down.
		// The head is a circle of about 0.43 around (0, 0), its top is at y = -0.43, its eyes are at y = -0.05.
		struct SCtx
		{
			IGraphics *m_pG = nullptr;
			vec2 m_B = vec2(0.0f, 0.0f);
			float m_S = 64.0f;
			float m_Cos = 1.0f;
			float m_Sin = 0.0f;
			vec2 m_Sc = vec2(1.0f, 1.0f);
			float m_T = 0.0f;
			float m_A = 1.0f;
			vec2 m_Dir = vec2(1.0f, 0.1f);
			float m_Angle = 0.0f;

			vec2 P(float X, float Y) const
			{
				X *= m_Sc.x;
				Y *= m_Sc.y;
				return m_B + vec2(X * m_Cos - Y * m_Sin, X * m_Sin + Y * m_Cos) * m_S;
			}
			vec2 P(vec2 V) const { return P(V.x, V.y); }
			ColorRGBA Col(ColorRGBA Color) const { return Color.WithAlpha(Color.a * m_A); }
			float Sep() const { return 0.075f - 0.010f * std::fabs(m_Dir.x); }
			vec2 EyeMid() const { return vec2(m_Dir.x * 0.125f, -0.05f + m_Dir.y * 0.10f); }
			vec2 EyeL() const { return vec2(EyeMid().x - Sep(), EyeMid().y); }
			vec2 EyeR() const { return vec2(EyeMid().x + Sep(), EyeMid().y); }
		};

		constexpr float s_Pi = 3.14159265358979f;

		float Pulse(const SCtx &C, float Speed, float Phase = 0.0f)
		{
			return 0.5f + 0.5f * std::sin(C.m_T * Speed + Phase);
		}

		// ---- primitives, all with local coordinates ----

		void Tri(const SCtx &C, vec2 A, vec2 B, vec2 D, ColorRGBA Color)
		{
			Color = C.Col(Color);
			if(Color.a <= 0.0f)
				return;
			const IGraphics::CFreeformItem Item(C.P(A), C.P(B), C.P(D), C.P(D));
			C.m_pG->TextureClear();
			C.m_pG->QuadsBegin();
			C.m_pG->SetColor(Color);
			C.m_pG->QuadsDrawFreeform(&Item, 1);
			C.m_pG->QuadsEnd();
		}

		// four corners in the order around the shape
		void Quad4(const SCtx &C, vec2 A, vec2 B, vec2 D, vec2 E, ColorRGBA Color)
		{
			Color = C.Col(Color);
			if(Color.a <= 0.0f)
				return;
			const IGraphics::CFreeformItem Item(C.P(A), C.P(B), C.P(E), C.P(D));
			C.m_pG->TextureClear();
			C.m_pG->QuadsBegin();
			C.m_pG->SetColor(Color);
			C.m_pG->QuadsDrawFreeform(&Item, 1);
			C.m_pG->QuadsEnd();
		}

		// the same with a colour in each corner
		void QuadGrad(const SCtx &C, vec2 A, vec2 B, vec2 D, vec2 E, ColorRGBA ColA, ColorRGBA ColB, ColorRGBA ColD, ColorRGBA ColE)
		{
			const IGraphics::CFreeformItem Item(C.P(A), C.P(B), C.P(E), C.P(D));
			C.m_pG->TextureClear();
			C.m_pG->QuadsBegin();
			C.m_pG->SetColor4(C.Col(ColA), C.Col(ColB), C.Col(ColE), C.Col(ColD));
			C.m_pG->QuadsDrawFreeform(&Item, 1);
			C.m_pG->QuadsEnd();
		}

		void Ell(const SCtx &C, vec2 Center, vec2 Radius, ColorRGBA Color)
		{
			DrawEllipse(C.m_pG, C.P(Center), vec2(Radius.x * C.m_S * C.m_Sc.x, Radius.y * C.m_S * C.m_Sc.y), 0.0f, C.Col(Color));
		}

		void Dot(const SCtx &C, vec2 Center, float Radius, ColorRGBA Color)
		{
			Ell(C, Center, vec2(Radius, Radius), Color);
		}

		void EllRing(const SCtx &C, vec2 Center, vec2 Radius, float Thick, ColorRGBA Color)
		{
			DrawEllipseRing(C.m_pG, C.P(Center), vec2(Radius.x * C.m_S * C.m_Sc.x, Radius.y * C.m_S * C.m_Sc.y), Thick * C.m_S, C.Col(Color));
		}

		void Arc(const SCtx &C, vec2 Center, vec2 Radius, float Thick, float From, float To, ColorRGBA Color)
		{
			DrawEllipseArc(C.m_pG, C.P(Center), vec2(Radius.x * C.m_S * C.m_Sc.x, Radius.y * C.m_S * C.m_Sc.y), Thick * C.m_S, From + C.m_Angle, To + C.m_Angle, C.Col(Color));
		}

		// a filled part of an ellipse
		void Sector(const SCtx &C, vec2 Center, vec2 Radius, float From, float To, ColorRGBA Color)
		{
			Arc(C, Center, Radius, std::max(Radius.x, Radius.y) * 1.6f, From, To, Color);
		}

		void Bar(const SCtx &C, vec2 P0, vec2 P1, float Thick, ColorRGBA Color, bool Round = true)
		{
			Color = C.Col(Color);
			if(Color.a <= 0.0f)
				return;
			const vec2 A = C.P(P0), B = C.P(P1);
			vec2 Dir = B - A;
			const float Length = length(Dir);
			if(Length < 0.0001f)
				return;
			Dir = Dir / Length;
			const vec2 Normal(-Dir.y, Dir.x);
			const float Half = Thick * C.m_S * 0.5f;
			const IGraphics::CFreeformItem Item(A - Normal * Half, A + Normal * Half, B - Normal * Half, B + Normal * Half);
			C.m_pG->TextureClear();
			C.m_pG->QuadsBegin();
			C.m_pG->SetColor(Color);
			C.m_pG->QuadsDrawFreeform(&Item, 1);
			C.m_pG->QuadsEnd();
			if(Round && Half > 0.4f)
			{
				DrawEllipse(C.m_pG, A, vec2(Half, Half), 0.0f, Color);
				DrawEllipse(C.m_pG, B, vec2(Half, Half), 0.0f, Color);
			}
		}

		void Glow(const SCtx &C, vec2 Center, float Size, ColorRGBA Color)
		{
			DrawGlowDot(C.m_pG, C.P(Center), Size * C.m_S, C.Col(Color));
		}

		void Dia(const SCtx &C, vec2 Center, float Width, float Height, float Rotation, ColorRGBA Color)
		{
			DrawDiamond(C.m_pG, C.P(Center), Width * C.m_S, Height * C.m_S, Rotation + C.m_Angle, C.Col(Color));
		}

		// a four-pointed twinkle
		void Spark(const SCtx &C, vec2 Center, float Size, ColorRGBA Color)
		{
			Dia(C, Center, Size * 0.28f, Size, 0.0f, Color);
			Dia(C, Center, Size * 0.28f, Size, s_Pi / 2.0f, Color);
		}

		vec2 Lerp(vec2 A, vec2 B, float T)
		{
			return A + (B - A) * T;
		}

		// ---------------------------------------------------------------------------
		// hats
		// ---------------------------------------------------------------------------

		void HatCap(const SCtx &C)
		{
			const ColorRGBA Cloth(0.20f, 0.45f, 0.95f, 1.0f), Dark(0.12f, 0.28f, 0.66f, 1.0f);
			const float Side = C.m_Dir.x >= 0.0f ? 1.0f : -1.0f;
			Sector(C, vec2(0.0f, -0.15f), vec2(0.45f, 0.38f), s_Pi, 2.0f * s_Pi, Cloth);
			Bar(C, vec2(-0.44f * Side, -0.16f), vec2(0.44f * Side, -0.16f), 0.06f, Dark);
			Bar(C, vec2(0.10f * Side, -0.15f), vec2(0.60f * Side, -0.12f), 0.075f, Dark);
			Dot(C, vec2(0.0f, -0.53f), 0.035f, Dark);
			Bar(C, vec2(0.0f, -0.52f), vec2(0.0f, -0.16f), 0.012f, Dark.WithAlpha(0.6f), false);
		}

		void HatBeanie(const SCtx &C)
		{
			const ColorRGBA Knit(0.86f, 0.14f, 0.30f, 1.0f), Rib(0.62f, 0.07f, 0.20f, 1.0f), White(0.97f, 0.97f, 1.0f, 1.0f);
			Sector(C, vec2(0.0f, -0.17f), vec2(0.45f, 0.40f), s_Pi, 2.0f * s_Pi, Knit);
			for(int i = -2; i <= 2; i++)
				Bar(C, vec2(i * 0.17f, -0.2f), vec2(i * 0.095f, -0.52f), 0.016f, Rib.WithAlpha(0.8f), false);
			Bar(C, vec2(-0.43f, -0.15f), vec2(0.43f, -0.15f), 0.12f, White);
			for(int i = 0; i < 5; i++)
				Bar(C, vec2(-0.40f + i * 0.2f, -0.19f), vec2(-0.40f + i * 0.2f, -0.11f), 0.014f, ColorRGBA(0.8f, 0.82f, 0.92f, 1.0f), false);
			Dot(C, vec2(0.0f, -0.60f), 0.085f, White);
			Dot(C, vec2(-0.02f, -0.62f), 0.04f, ColorRGBA(0.8f, 0.85f, 1.0f, 0.8f));
		}

		void HatParty(const SCtx &C)
		{
			const vec2 L(-0.21f, -0.34f), R(0.23f, -0.40f), A(0.12f, -0.98f);
			Tri(C, L, R, A, ColorRGBA(0.62f, 0.34f, 1.0f, 1.0f));
			static const float s_aBands[3][2] = {{0.18f, 0.32f}, {0.46f, 0.58f}, {0.72f, 0.82f}};
			for(const auto &Band : s_aBands)
				Quad4(C, Lerp(L, A, Band[0]), Lerp(R, A, Band[0]), Lerp(R, A, Band[1]), Lerp(L, A, Band[1]), ColorRGBA(1.0f, 0.82f, 0.30f, 1.0f));
			Bar(C, L, R, 0.03f, ColorRGBA(0.95f, 0.5f, 0.9f, 1.0f), false);
			const float Twinkle = 0.7f + 0.3f * std::sin(C.m_T * 6.0f);
			Glow(C, A, 0.4f * Twinkle, ColorRGBA(1.0f, 0.9f, 0.5f, 0.6f));
			Dot(C, A, 0.065f, ColorRGBA(1.0f, 0.88f, 0.4f, 1.0f));
		}

		void HatSanta(const SCtx &C)
		{
			const ColorRGBA Red(0.88f, 0.10f, 0.16f, 1.0f), Shade(0.66f, 0.05f, 0.12f, 1.0f), White(0.98f, 0.98f, 1.0f, 1.0f);
			const float Sway = std::sin(C.m_T * 2.0f) * 0.02f;
			Tri(C, vec2(-0.43f, -0.30f), vec2(0.43f, -0.30f), vec2(0.0f, -0.80f), Red);
			Tri(C, vec2(-0.30f, -0.60f), vec2(0.22f, -0.66f), vec2(0.46f + Sway, -0.46f), Red);
			Tri(C, vec2(0.05f, -0.30f), vec2(0.43f, -0.30f), vec2(0.0f, -0.80f), Shade.WithAlpha(0.55f));
			Bar(C, vec2(-0.43f, -0.30f), vec2(0.43f, -0.30f), 0.13f, White);
			for(int i = 0; i < 7; i++)
				Dot(C, vec2(-0.42f + i * 0.14f, -0.30f + (i % 2 ? 0.045f : -0.045f)), 0.06f, White);
			Dot(C, vec2(0.47f + Sway, -0.43f), 0.08f, White);
			Dot(C, vec2(0.45f + Sway, -0.45f), 0.04f, ColorRGBA(0.82f, 0.86f, 1.0f, 0.8f));
		}

		void HatAntlers(const SCtx &C)
		{
			const ColorRGBA Wood(0.58f, 0.36f, 0.20f, 1.0f), Light(0.78f, 0.55f, 0.34f, 1.0f);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const float S = (float)Side;
				const auto Branch = [&](vec2 P0, vec2 P1, float Thick) {
					Bar(C, vec2(P0.x * S, P0.y), vec2(P1.x * S, P1.y), Thick, Wood);
					Bar(C, vec2(P0.x * S - 0.008f * S, P0.y), vec2(P1.x * S - 0.008f * S, P1.y), Thick * 0.35f, Light, false);
				};
				Branch(vec2(0.20f, -0.38f), vec2(0.30f, -0.66f), 0.05f);
				Branch(vec2(0.30f, -0.66f), vec2(0.27f, -0.88f), 0.04f);
				Branch(vec2(0.26f, -0.53f), vec2(0.46f, -0.62f), 0.04f);
				Branch(vec2(0.30f, -0.66f), vec2(0.42f, -0.80f), 0.035f);
			}
			// a small red bauble on one of them
			Dot(C, vec2(0.46f, -0.60f), 0.045f, ColorRGBA(0.95f, 0.15f, 0.2f, 1.0f));
			Dot(C, vec2(-0.27f, -0.88f), 0.04f, ColorRGBA(1.0f, 0.85f, 0.3f, 1.0f));
		}

		void HatTop(const SCtx &C)
		{
			const ColorRGBA Black(0.09f, 0.07f, 0.12f, 1.0f), Gray(0.2f, 0.17f, 0.25f, 1.0f);
			Ell(C, vec2(0.0f, -0.37f), vec2(0.47f, 0.07f), Black);
			Quad4(C, vec2(-0.25f, -0.38f), vec2(0.25f, -0.38f), vec2(0.23f, -0.93f), vec2(-0.23f, -0.93f), Black);
			Quad4(C, vec2(-0.245f, -0.43f), vec2(0.245f, -0.43f), vec2(0.242f, -0.52f), vec2(-0.242f, -0.52f), ColorRGBA(0.8f, 0.12f, 0.22f, 1.0f));
			Quad4(C, vec2(-0.03f, -0.44f), vec2(0.06f, -0.44f), vec2(0.06f, -0.51f), vec2(-0.03f, -0.51f), ColorRGBA(1.0f, 0.82f, 0.3f, 1.0f));
			Ell(C, vec2(0.0f, -0.93f), vec2(0.23f, 0.045f), Gray);
			Bar(C, vec2(-0.17f, -0.55f), vec2(-0.16f, -0.88f), 0.025f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.14f), false);
		}

		void HatWizard(const SCtx &C)
		{
			const ColorRGBA Indigo(0.24f, 0.17f, 0.62f, 1.0f), Light(0.36f, 0.27f, 0.82f, 1.0f), Gold(1.0f, 0.82f, 0.32f, 1.0f);
			Ell(C, vec2(0.0f, -0.34f), vec2(0.64f, 0.09f), Indigo.WithAlpha(1.0f));
			Tri(C, vec2(-0.45f, -0.36f), vec2(0.45f, -0.36f), vec2(0.18f, -1.20f), Indigo);
			Tri(C, vec2(-0.45f, -0.36f), vec2(0.06f, -0.36f), vec2(0.18f, -1.20f), Light.WithAlpha(0.55f));
			Tri(C, vec2(0.14f, -1.14f), vec2(0.20f, -1.18f), vec2(0.42f, -1.02f), Indigo);
			Bar(C, vec2(-0.44f, -0.42f), vec2(0.44f, -0.42f), 0.07f, Gold);
			for(int i = 0; i < 3; i++)
			{
				const vec2 Pos(-0.12f + i * 0.17f, -0.62f - i * 0.17f + (i == 1 ? 0.05f : 0.0f));
				const float Tw = 0.6f + 0.4f * std::sin(C.m_T * 4.0f + i * 2.0f);
				Spark(C, Pos, 0.12f * Tw + 0.04f, Gold);
			}
			Dot(C, vec2(0.18f, -0.85f), 0.055f, ColorRGBA(1.0f, 0.95f, 0.75f, 1.0f));
			Dot(C, vec2(0.205f, -0.86f), 0.05f, Indigo);
		}

		void HatIceCrown(const SCtx &C)
		{
			const ColorRGBA Ice(0.62f, 0.88f, 1.0f, 1.0f), Pale(0.9f, 0.97f, 1.0f, 1.0f);
			Glow(C, vec2(0.0f, -0.55f), 1.0f, ColorRGBA(0.5f, 0.85f, 1.0f, 0.35f + 0.1f * std::sin(C.m_T * 2.0f)));
			static const float s_aHeight[5] = {0.20f, 0.30f, 0.40f, 0.30f, 0.20f};
			for(int i = 0; i < 5; i++)
			{
				const float X = -0.30f + i * 0.15f;
				Tri(C, vec2(X - 0.085f, -0.44f), vec2(X + 0.085f, -0.44f), vec2(X, -0.44f - s_aHeight[i]), Ice);
				Tri(C, vec2(X - 0.02f, -0.44f), vec2(X + 0.085f, -0.44f), vec2(X, -0.44f - s_aHeight[i]), Pale.WithAlpha(0.7f));
			}
			Quad4(C, vec2(-0.37f, -0.36f), vec2(0.37f, -0.36f), vec2(0.37f, -0.46f), vec2(-0.37f, -0.46f), ColorRGBA(0.45f, 0.78f, 0.98f, 1.0f));
			Quad4(C, vec2(-0.37f, -0.36f), vec2(0.37f, -0.36f), vec2(0.37f, -0.39f), vec2(-0.37f, -0.39f), Pale.WithAlpha(0.8f));
			Dia(C, vec2(0.0f, -0.41f), 0.07f, 0.1f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
			Spark(C, vec2(0.0f, -0.86f), 0.16f * (0.6f + 0.4f * std::sin(C.m_T * 5.0f)), ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
		}

		void HatHalo(const SCtx &C)
		{
			const float Y = -0.70f + std::sin(C.m_T * 2.0f) * 0.022f;
			const ColorRGBA Gold(1.0f, 0.82f, 0.34f, 1.0f);
			Glow(C, vec2(0.0f, Y), 0.95f, ColorRGBA(1.0f, 0.8f, 0.3f, 0.35f + 0.1f * std::sin(C.m_T * 3.0f)));
			Ell(C, vec2(0.0f, Y), vec2(0.31f, 0.09f), ColorRGBA(1.0f, 0.9f, 0.5f, 0.16f));
			EllRing(C, vec2(0.0f, Y), vec2(0.31f, 0.09f), 0.045f, Gold);
			EllRing(C, vec2(0.0f, Y), vec2(0.31f, 0.09f), 0.015f, ColorRGBA(1.0f, 0.98f, 0.8f, 0.9f));
			Spark(C, vec2(0.31f, Y), 0.1f * (0.5f + 0.5f * std::sin(C.m_T * 4.0f)), ColorRGBA(1.0f, 1.0f, 0.9f, 1.0f));
		}

		void HatTiara(const SCtx &C)
		{
			const ColorRGBA Silver(0.86f, 0.88f, 1.0f, 1.0f), Gem(0.55f, 0.92f, 1.0f, 1.0f);
			Glow(C, vec2(0.0f, -0.47f), 0.9f, ColorRGBA(0.6f, 0.8f, 1.0f, 0.28f + 0.1f * std::sin(C.m_T * 2.5f)));
			Arc(C, vec2(0.0f, -0.02f), vec2(0.44f, 0.46f), 0.05f, s_Pi * 1.14f, s_Pi * 1.86f, Silver);
			Arc(C, vec2(0.0f, -0.02f), vec2(0.44f, 0.46f), 0.016f, s_Pi * 1.14f, s_Pi * 1.86f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.9f));
			Dia(C, vec2(0.0f, -0.55f), 0.13f, 0.24f, 0.0f, Gem);
			Dia(C, vec2(0.0f, -0.55f), 0.05f, 0.24f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.75f));
			for(int Side = -1; Side <= 1; Side += 2)
			{
				Dia(C, vec2(Side * 0.27f, -0.40f), 0.07f, 0.13f, Side * 0.5f, Gem.WithAlpha(0.95f));
				Dia(C, vec2(Side * 0.14f, -0.49f), 0.05f, 0.1f, Side * 0.2f, Silver);
			}
			Spark(C, vec2(0.12f, -0.72f), 0.15f * (0.5f + 0.5f * std::sin(C.m_T * 4.0f)), ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
			Spark(C, vec2(-0.2f, -0.62f), 0.12f * (0.5f + 0.5f * std::sin(C.m_T * 3.0f + 2.0f)), ColorRGBA(0.8f, 0.95f, 1.0f, 0.95f));
		}

		// ---------------------------------------------------------------------------
		// face items
		// ---------------------------------------------------------------------------

		void FaceBlush(const SCtx &C)
		{
			const ColorRGBA Pink(1.0f, 0.42f, 0.58f, 0.62f);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 Pos(Side * 0.235f + C.m_Dir.x * 0.04f, 0.10f + C.m_Dir.y * 0.04f);
				Glow(C, Pos, 0.30f, Pink.WithAlpha(0.22f));
				Ell(C, Pos, vec2(0.07f, 0.045f), Pink);
				for(int i = -1; i <= 1; i++)
					Bar(C, vec2(Pos.x + i * 0.03f - 0.012f, Pos.y + 0.012f), vec2(Pos.x + i * 0.03f + 0.012f, Pos.y - 0.012f), 0.01f, ColorRGBA(1.0f, 0.75f, 0.82f, 0.8f), false);
			}
		}

		void FaceShades(const SCtx &C)
		{
			const ColorRGBA Lens(0.05f, 0.05f, 0.09f, 0.96f), Frame(0.16f, 0.15f, 0.22f, 1.0f);
			const vec2 L = C.EyeL(), R = C.EyeR();
			Bar(C, vec2(L.x, L.y - 0.045f), vec2(R.x, R.y - 0.045f), 0.028f, Frame, false);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 E = Side < 0 ? L : R;
				Bar(C, vec2(E.x + Side * 0.09f, E.y - 0.03f), vec2(Side * 0.43f, -0.07f), 0.02f, Frame, false);
				Ell(C, E, vec2(0.105f, 0.08f), Frame);
				Ell(C, E, vec2(0.092f, 0.068f), Lens);
				Bar(C, vec2(E.x - 0.055f, E.y - 0.03f), vec2(E.x - 0.015f, E.y - 0.05f), 0.016f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f), false);
				Bar(C, vec2(E.x - 0.03f, E.y + 0.0f), vec2(E.x + 0.02f, E.y - 0.03f), 0.01f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.28f), false);
			}
		}

		void FaceMonocle(const SCtx &C)
		{
			const ColorRGBA Gold(1.0f, 0.78f, 0.28f, 1.0f);
			const vec2 E = C.EyeR();
			const vec2 Chain0(E.x + 0.08f, E.y + 0.09f), Chain1(0.30f, 0.46f + std::sin(C.m_T * 2.0f) * 0.01f);
			Bar(C, Chain0, vec2(0.34f, 0.28f), 0.012f, Gold.WithAlpha(0.9f), false);
			Bar(C, vec2(0.34f, 0.28f), Chain1, 0.012f, Gold.WithAlpha(0.9f), false);
			Ell(C, E, vec2(0.105f, 0.105f), ColorRGBA(0.8f, 0.92f, 1.0f, 0.14f));
			EllRing(C, E, vec2(0.105f, 0.105f), 0.024f, Gold);
			Bar(C, vec2(E.x - 0.06f, E.y - 0.03f), vec2(E.x - 0.025f, E.y - 0.065f), 0.014f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f), false);
			Dot(C, Chain1, 0.025f, Gold);
		}

		void FaceMask(const SCtx &C)
		{
			const ColorRGBA Ice(0.66f, 0.86f, 1.0f, 0.97f), IceDark(0.42f, 0.68f, 0.95f, 0.97f);
			QuadGrad(C, vec2(-0.40f, -0.17f), vec2(0.40f, -0.17f), vec2(0.37f, 0.05f), vec2(-0.37f, 0.05f), Ice, Ice, IceDark, IceDark);
			Bar(C, vec2(-0.40f, -0.17f), vec2(0.40f, -0.17f), 0.014f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.8f), false);
			Dia(C, vec2(0.0f, -0.07f), 0.06f, 0.12f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 E = Side < 0 ? C.EyeL() : C.EyeR();
				Ell(C, E, vec2(0.088f, 0.072f), ColorRGBA(0.97f, 0.99f, 1.0f, 1.0f));
				Ell(C, vec2(E.x + C.m_Dir.x * 0.025f, E.y + C.m_Dir.y * 0.02f), vec2(0.036f, 0.05f), ColorRGBA(0.08f, 0.1f, 0.2f, 1.0f));
				Dot(C, vec2(E.x + C.m_Dir.x * 0.025f - 0.01f, E.y + C.m_Dir.y * 0.02f - 0.015f), 0.012f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
			}
			Spark(C, vec2(0.30f, -0.12f), 0.1f * (0.5f + 0.5f * std::sin(C.m_T * 4.0f)), ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
		}

		void FaceBeard(const SCtx &C)
		{
			const ColorRGBA White(0.98f, 0.98f, 1.0f, 1.0f), Shade(0.80f, 0.84f, 0.94f, 1.0f);
			static const float s_aPuffs[8][4] = {
				{-0.32f, 0.16f, 0.15f, 0.13f}, {-0.2f, 0.30f, 0.16f, 0.14f}, {0.0f, 0.38f, 0.17f, 0.14f}, {0.2f, 0.30f, 0.16f, 0.14f},
				{0.32f, 0.16f, 0.15f, 0.13f}, {-0.12f, 0.20f, 0.19f, 0.15f}, {0.12f, 0.20f, 0.19f, 0.15f}, {0.0f, 0.12f, 0.21f, 0.12f}};
			for(const auto &Puff : s_aPuffs)
				Ell(C, vec2(Puff[0], Puff[1] + 0.02f), vec2(Puff[2], Puff[3]), Shade);
			for(const auto &Puff : s_aPuffs)
				Ell(C, vec2(Puff[0], Puff[1]), vec2(Puff[2] * 0.95f, Puff[3] * 0.95f), White);
			// the moustache over it
			Ell(C, vec2(-0.1f, 0.095f), vec2(0.125f, 0.055f), White);
			Ell(C, vec2(0.1f, 0.095f), vec2(0.125f, 0.055f), White);
			Bar(C, vec2(-0.2f, 0.11f), vec2(-0.02f, 0.085f), 0.012f, Shade, false);
			Bar(C, vec2(0.2f, 0.11f), vec2(0.02f, 0.085f), 0.012f, Shade, false);
		}

		void FaceStars(const SCtx &C)
		{
			const ColorRGBA Gold(1.0f, 0.84f, 0.32f, 1.0f);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 E = Side < 0 ? C.EyeL() : C.EyeR();
				const float Beat = 0.85f + 0.15f * std::sin(C.m_T * 5.0f + Side);
				Glow(C, E, 0.34f * Beat, Gold.WithAlpha(0.4f));
				Ell(C, E, vec2(0.075f, 0.075f), ColorRGBA(0.12f, 0.08f, 0.2f, 0.9f));
				Spark(C, E, 0.2f * Beat, Gold);
				Dia(C, E, 0.05f, 0.14f * Beat, s_Pi / 4.0f, Gold.WithAlpha(0.85f));
				Dia(C, E, 0.05f, 0.14f * Beat, -s_Pi / 4.0f, Gold.WithAlpha(0.85f));
				Dot(C, E, 0.022f, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f));
			}
		}

		void FaceCyber(const SCtx &C)
		{
			const ColorRGBA Cyan(0.2f, 0.95f, 1.0f, 1.0f);
			Glow(C, vec2(0.0f, -0.06f), 1.1f, Cyan.WithAlpha(0.22f + 0.08f * std::sin(C.m_T * 3.0f)));
			QuadGrad(C, vec2(-0.43f, -0.15f), vec2(0.43f, -0.15f), vec2(0.40f, 0.03f), vec2(-0.40f, 0.03f),
				ColorRGBA(0.06f, 0.12f, 0.2f, 0.96f), ColorRGBA(0.06f, 0.12f, 0.2f, 0.96f), ColorRGBA(0.02f, 0.04f, 0.1f, 0.96f), ColorRGBA(0.02f, 0.04f, 0.1f, 0.96f));
			Bar(C, vec2(-0.43f, -0.15f), vec2(0.43f, -0.15f), 0.018f, Cyan, false);
			Bar(C, vec2(-0.40f, 0.03f), vec2(0.40f, 0.03f), 0.014f, Cyan.WithAlpha(0.7f), false);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 E = Side < 0 ? C.EyeL() : C.EyeR();
				Bar(C, vec2(E.x - 0.07f, E.y), vec2(E.x + 0.07f, E.y), 0.04f, Cyan);
				Bar(C, vec2(E.x - 0.05f, E.y), vec2(E.x + 0.05f, E.y), 0.016f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f), false);
			}
			// a line of light runs over the glass
			const float X = std::sin(C.m_T * 1.6f) * 0.34f;
			QuadGrad(C, vec2(X - 0.07f, -0.15f), vec2(X + 0.07f, -0.15f), vec2(X + 0.04f, 0.03f), vec2(X - 0.10f, 0.03f),
				Cyan.WithAlpha(0.0f), Cyan.WithAlpha(0.5f), Cyan.WithAlpha(0.5f), Cyan.WithAlpha(0.0f));
		}

		// ---------------------------------------------------------------------------
		// accessories
		// ---------------------------------------------------------------------------

		void AccScarf(const SCtx &C)
		{
			const ColorRGBA Red(0.86f, 0.12f, 0.22f, 1.0f), Stripe(1.0f, 1.0f, 1.0f, 0.9f);
			const float Flutter = std::sin(C.m_T * 2.6f) * 0.03f;
			Quad4(C, vec2(0.14f, 0.40f), vec2(0.33f, 0.36f), vec2(0.40f + Flutter, 0.80f), vec2(0.22f + Flutter, 0.84f), Red);
			Bar(C, vec2(0.185f + Flutter * 0.2f, 0.60f), vec2(0.355f + Flutter * 0.8f, 0.57f), 0.03f, Stripe, false);
			Arc(C, vec2(0.0f, 0.13f), vec2(0.41f, 0.34f), 0.11f, s_Pi * 0.10f, s_Pi * 0.90f, Red);
			Arc(C, vec2(0.0f, 0.13f), vec2(0.35f, 0.30f), 0.03f, s_Pi * 0.14f, s_Pi * 0.86f, Stripe);
			for(int i = 0; i < 4; i++)
				Bar(C, vec2(-0.30f + i * 0.2f, 0.37f), vec2(-0.29f + i * 0.2f, 0.47f), 0.02f, Stripe.WithAlpha(0.55f), false);
		}

		void AccBow(const SCtx &C)
		{
			const ColorRGBA Red(0.85f, 0.10f, 0.25f, 1.0f), Dark(0.55f, 0.04f, 0.15f, 1.0f);
			const vec2 K(0.0f, 0.42f);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				Tri(C, K, vec2(Side * 0.24f, K.y - 0.12f), vec2(Side * 0.24f, K.y + 0.12f), Red);
				Tri(C, K, vec2(Side * 0.24f, K.y), vec2(Side * 0.24f, K.y + 0.12f), Dark.WithAlpha(0.6f));
			}
			Ell(C, K, vec2(0.05f, 0.06f), Dark);
			Dot(C, vec2(K.x - 0.012f, K.y - 0.015f), 0.015f, ColorRGBA(1.0f, 0.85f, 0.4f, 1.0f));
		}

		void AccHeadphones(const SCtx &C)
		{
			const ColorRGBA Band(0.14f, 0.11f, 0.2f, 1.0f);
			const float Beat = 0.5f + 0.5f * std::sin(C.m_T * 7.0f);
			const ColorRGBA Neon = ColorRGBA(1.0f, 0.2f + 0.2f * Beat, 0.5f, 1.0f);
			Arc(C, vec2(0.0f, -0.02f), vec2(0.455f, 0.47f), 0.055f, s_Pi * 1.03f, s_Pi * 1.97f, Band);
			Arc(C, vec2(0.0f, -0.02f), vec2(0.455f, 0.47f), 0.014f, s_Pi * 1.05f, s_Pi * 1.95f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.16f));
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 Pos(Side * 0.47f, 0.0f);
				Glow(C, Pos, 0.42f, Neon.WithAlpha(0.18f + 0.22f * Beat));
				Ell(C, Pos, vec2(0.095f, 0.16f), Band);
				Ell(C, Pos, vec2(0.062f, 0.12f), Neon.WithAlpha(0.75f));
				Ell(C, Pos, vec2(0.03f, 0.065f), ColorRGBA(0.1f, 0.06f, 0.14f, 1.0f));
			}
		}

		void AccCapeBack(const SCtx &C)
		{
			const ColorRGBA Red(0.72f, 0.07f, 0.16f, 1.0f), DeepRed(0.45f, 0.03f, 0.1f, 1.0f), Fur(0.97f, 0.97f, 1.0f, 1.0f);
			const float W1 = std::sin(C.m_T * 2.2f) * 0.035f, W2 = std::sin(C.m_T * 2.2f + 1.4f) * 0.035f;
			QuadGrad(C, vec2(-0.30f, 0.20f), vec2(0.30f, 0.20f), vec2(0.56f, 0.94f + W2), vec2(-0.56f, 0.94f + W1), DeepRed, DeepRed, Red, Red);
			Quad4(C, vec2(-0.545f, 0.88f + W1), vec2(0.545f, 0.88f + W2), vec2(0.56f, 0.95f + W2), vec2(-0.56f, 0.95f + W1), Fur);
			Bar(C, vec2(-0.12f, 0.30f), vec2(-0.2f, 0.82f + W1), 0.02f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.1f), false);
			Bar(C, vec2(0.12f, 0.30f), vec2(0.2f, 0.82f + W2), 0.02f, ColorRGBA(0.0f, 0.0f, 0.0f, 0.12f), false);
		}

		void AccWingsBack(const SCtx &C)
		{
			const float Flap = std::sin(C.m_T * 2.4f) * 0.11f;
			Glow(C, vec2(0.0f, -0.05f), 2.0f, ColorRGBA(0.6f, 0.85f, 1.0f, 0.16f + 0.05f * std::sin(C.m_T * 2.0f)));
			static const float s_aAngle[5] = {0.10f, 0.40f, 0.72f, 1.04f, 1.36f};
			static const float s_aLength[5] = {0.74f, 0.90f, 0.95f, 0.82f, 0.62f};
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 Root(Side * 0.30f, 0.0f);
				for(int i = 0; i < 5; i++)
				{
					const float A = s_aAngle[i] + Flap;
					const vec2 Dir(Side * std::cos(A), -std::sin(A));
					const float Length = s_aLength[i];
					const vec2 Mid = Root + Dir * (Length * 0.5f);
					const float Rot = std::atan2(Dir.x, -Dir.y);
					Dia(C, Mid, 0.15f, Length, Rot, ColorRGBA(0.78f, 0.92f, 1.0f, 0.9f));
					Dia(C, Mid, 0.06f, Length * 0.9f, Rot, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
				}
			}
		}

		void AccOrbit(const SCtx &C, bool Front)
		{
			for(int i = 0; i < 3; i++)
			{
				const float A = C.m_T * 1.5f + i * 2.0f * s_Pi / 3.0f;
				const bool InFront = std::sin(A) > 0.0f;
				if(InFront != Front)
					continue;
				const vec2 Pos(std::cos(A) * 0.66f, std::sin(A) * 0.2f - 0.10f);
				const ColorRGBA Color = i == 0 ? ColorRGBA(0.5f, 0.95f, 1.0f, 1.0f) : (i == 1 ? ColorRGBA(0.85f, 0.55f, 1.0f, 1.0f) : ColorRGBA(1.0f, 0.6f, 0.8f, 1.0f));
				Glow(C, Pos, 0.34f, Color.WithAlpha(0.45f));
				Dia(C, Pos, 0.11f, 0.22f, 0.0f, Color);
				Dia(C, Pos, 0.04f, 0.22f, 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.8f));
			}
		}

		void AccSprite(const SCtx &C)
		{
			const vec2 Pos(0.80f + std::sin(C.m_T * 1.3f) * 0.05f, -0.34f + std::sin(C.m_T * 2.1f) * 0.06f);
			const float Flap = std::sin(C.m_T * 18.0f) * 0.4f;
			for(int i = 3; i >= 1; i--)
				Dot(C, vec2(Pos.x + i * 0.07f, Pos.y + i * 0.03f + std::sin(C.m_T * 3.0f + i) * 0.01f), 0.025f - i * 0.004f, ColorRGBA(0.8f, 0.95f, 1.0f, 0.5f - i * 0.12f));
			Glow(C, Pos, 0.46f, ColorRGBA(0.7f, 0.9f, 1.0f, 0.5f));
			for(int Side = -1; Side <= 1; Side += 2)
				Dia(C, vec2(Pos.x + Side * 0.07f, Pos.y - 0.05f), 0.07f, 0.16f, Side * (0.6f + Flap), ColorRGBA(0.9f, 0.97f, 1.0f, 0.85f));
			Dot(C, Pos, 0.055f, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f));
			Dot(C, vec2(Pos.x - 0.02f, Pos.y - 0.005f), 0.01f, ColorRGBA(0.2f, 0.25f, 0.4f, 1.0f));
			Dot(C, vec2(Pos.x + 0.02f, Pos.y - 0.005f), 0.01f, ColorRGBA(0.2f, 0.25f, 0.4f, 1.0f));
		}

		void AccAuraBack(const SCtx &C)
		{
			const ColorRGBA Gold(1.0f, 0.8f, 0.3f, 1.0f);
			Glow(C, vec2(0.0f, 0.02f), 2.1f, Gold.WithAlpha(0.18f + 0.07f * std::sin(C.m_T * 2.0f)));
			for(int i = 0; i < 6; i++)
			{
				const float A = C.m_T * 0.9f + i * s_Pi / 3.0f;
				Arc(C, vec2(0.0f, 0.02f), vec2(0.80f, 0.84f), 0.03f, A, A + 0.55f, Gold.WithAlpha(0.85f));
			}
			for(int i = 0; i < 4; i++)
			{
				const float A = -C.m_T * 0.6f + i * s_Pi / 2.0f;
				Arc(C, vec2(0.0f, 0.02f), vec2(0.70f, 0.74f), 0.015f, A, A + 0.8f, ColorRGBA(1.0f, 0.95f, 0.8f, 0.6f));
			}
			for(int i = 0; i < 5; i++)
			{
				const float Rise = std::fmod(C.m_T * 0.4f + i * 0.2f, 1.0f);
				Spark(C, vec2(-0.5f + i * 0.25f, 0.7f - Rise * 1.5f), 0.1f * std::sin(s_Pi * Rise), Gold);
			}
		}

		// ---------------------------------------------------------------------------
		// Cr1stal Client: the new things of the locker
		// ---------------------------------------------------------------------------

		void Heart(const SCtx &C, vec2 Center, float Size, ColorRGBA Color)
		{
			Dot(C, Center + vec2(-Size * 0.5f, -Size * 0.2f), Size * 0.55f, Color);
			Dot(C, Center + vec2(Size * 0.5f, -Size * 0.2f), Size * 0.55f, Color);
			Tri(C, Center + vec2(-Size * 1.02f, -Size * 0.05f), Center + vec2(Size * 1.02f, -Size * 0.05f), Center + vec2(0.0f, Size * 1.05f), Color);
		}

		void HatCrown(const SCtx &C)
		{
			const ColorRGBA Gold(1.0f, 0.78f, 0.24f, 1.0f), Light(1.0f, 0.95f, 0.65f, 1.0f), Dark(0.72f, 0.45f, 0.06f, 1.0f);
			Glow(C, vec2(0.0f, -0.55f), 1.1f, ColorRGBA(1.0f, 0.75f, 0.25f, 0.3f + 0.1f * std::sin(C.m_T * 2.0f)));
			static const float s_aX[5] = {-0.34f, -0.17f, 0.0f, 0.17f, 0.34f};
			static const float s_aH[5] = {0.30f, 0.20f, 0.38f, 0.20f, 0.30f};
			for(int i = 0; i < 5; i++)
			{
				Tri(C, vec2(s_aX[i] - 0.11f, -0.42f), vec2(s_aX[i] + 0.11f, -0.42f), vec2(s_aX[i], -0.42f - s_aH[i]), Gold);
				Tri(C, vec2(s_aX[i] - 0.03f, -0.42f), vec2(s_aX[i] + 0.11f, -0.42f), vec2(s_aX[i], -0.42f - s_aH[i]), Light.WithAlpha(0.55f));
				Dot(C, vec2(s_aX[i], -0.44f - s_aH[i]), 0.035f, Light);
			}
			Quad4(C, vec2(-0.40f, -0.33f), vec2(0.40f, -0.33f), vec2(0.40f, -0.46f), vec2(-0.40f, -0.46f), Gold);
			Quad4(C, vec2(-0.40f, -0.33f), vec2(0.40f, -0.33f), vec2(0.40f, -0.36f), vec2(-0.40f, -0.36f), Dark);
			const ColorRGBA aGems[3] = {ColorRGBA(1.0f, 0.23f, 0.36f, 1.0f), ColorRGBA(0.31f, 0.71f, 1.0f, 1.0f), ColorRGBA(1.0f, 0.23f, 0.36f, 1.0f)};
			for(int i = 0; i < 3; i++)
				Dia(C, vec2(-0.22f + i * 0.22f, -0.395f), 0.07f, 0.09f, 0.0f, aGems[i]);
			// a light that runs over the crown
			const float Run = std::fmod(C.m_T * 0.7f, 1.0f);
			Spark(C, vec2(-0.40f + Run * 0.8f, -0.52f), 0.16f * std::sin(s_Pi * Run), ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
		}

		void HatHorns(const SCtx &C)
		{
			const ColorRGBA Red(1.0f, 0.31f, 0.42f, 1.0f), Deep(0.48f, 0.05f, 0.15f, 1.0f);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const float S = (float)Side;
				// a horn of three parts that bends out and up
				const vec2 P0(0.20f * S, -0.36f), P1(0.36f * S, -0.52f), P2(0.40f * S, -0.70f), P3(0.32f * S, -0.86f);
				Quad4(C, P0 - vec2(0.08f, 0.0f), P0 + vec2(0.08f, 0.0f), P1 + vec2(0.06f, 0.0f), P1 - vec2(0.06f, 0.0f), Deep);
				Quad4(C, P1 - vec2(0.06f, 0.0f), P1 + vec2(0.06f, 0.0f), P2 + vec2(0.04f, 0.0f), P2 - vec2(0.04f, 0.0f), Red);
				Tri(C, P2 - vec2(0.04f, 0.0f), P2 + vec2(0.04f, 0.0f), P3, Red);
				Bar(C, P1 + vec2(-0.02f * S, 0.0f), P2 + vec2(-0.015f * S, 0.0f), 0.02f, ColorRGBA(1.0f, 0.7f, 0.75f, 0.6f), false);
			}
		}

		void HatCatEars(const SCtx &C)
		{
			const ColorRGBA Dark(0.10f, 0.08f, 0.19f, 1.0f), Neon(0.69f, 0.42f, 1.0f, 1.0f), Pink(1.0f, 0.56f, 0.73f, 1.0f);
			Arc(C, vec2(0.0f, -0.02f), vec2(0.45f, 0.47f), 0.045f, s_Pi * 1.18f, s_Pi * 1.82f, Dark);
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const float S = (float)Side;
				const vec2 A(0.12f * S, -0.40f), B(0.42f * S, -0.30f), Tip(0.33f * S, -0.76f + std::sin(C.m_T * 3.0f + S) * 0.015f);
				Glow(C, Tip, 0.4f, Neon.WithAlpha(0.35f + 0.15f * std::sin(C.m_T * 4.0f)));
				Tri(C, A, B, Tip, Dark);
				Tri(C, Lerp(A, Tip, 0.2f) + vec2(0.04f * S, 0.03f), Lerp(B, Tip, 0.2f) - vec2(0.03f * S, -0.01f), Lerp(A, Tip, 0.75f) + vec2(0.07f * S, 0.0f), Pink.WithAlpha(0.85f));
				Bar(C, A, Tip, 0.018f, Neon);
				Bar(C, B, Tip, 0.018f, Neon);
			}
		}

		void HatPropeller(const SCtx &C)
		{
			const ColorRGBA Yellow(1.0f, 0.82f, 0.40f, 1.0f), Stripe(1.0f, 0.42f, 0.29f, 1.0f);
			Sector(C, vec2(0.0f, -0.16f), vec2(0.43f, 0.36f), s_Pi, 2.0f * s_Pi, Yellow);
			Bar(C, vec2(-0.43f, -0.17f), vec2(0.43f, -0.17f), 0.05f, Stripe);
			Bar(C, vec2(0.0f, -0.52f), vec2(0.0f, -0.66f), 0.035f, ColorRGBA(0.35f, 0.35f, 0.4f, 1.0f));
			const float Spin = std::cos(C.m_T * 18.0f);
			const ColorRGBA Blade = Spin > 0.0f ? ColorRGBA(1.0f, 0.23f, 0.36f, 1.0f) : ColorRGBA(0.31f, 0.71f, 1.0f, 1.0f);
			Ell(C, vec2(0.0f, -0.67f), vec2(0.05f + 0.38f * std::fabs(Spin), 0.045f), Blade);
			Dot(C, vec2(0.0f, -0.67f), 0.04f, ColorRGBA(0.9f, 0.9f, 0.95f, 1.0f));
		}

		void FaceHearts(const SCtx &C)
		{
			const float Beat = 1.0f + 0.15f * std::max(0.0f, std::sin(C.m_T * 6.0f));
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 Eye = Side < 0 ? C.EyeL() : C.EyeR();
				Heart(C, Eye + vec2(0.0f, 0.005f), 0.075f * Beat, ColorRGBA(0.35f, 0.03f, 0.12f, 1.0f));
				Heart(C, Eye, 0.062f * Beat, ColorRGBA(1.0f, 0.23f, 0.36f, 1.0f));
				Dot(C, Eye + vec2(-0.025f, -0.03f), 0.014f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.8f));
			}
		}

		void AccMedal(const SCtx &C)
		{
			const float Swing = std::sin(C.m_T * 2.5f) * 0.05f;
			const ColorRGBA Ribbon(0.31f, 0.71f, 1.0f, 1.0f), Gold(1.0f, 0.82f, 0.4f, 1.0f);
			const vec2 Disc(0.06f + Swing, 0.48f);
			Bar(C, vec2(-0.12f, 0.28f), Disc - vec2(0.02f, 0.04f), 0.06f, Ribbon, false);
			Bar(C, vec2(0.22f, 0.28f), Disc + vec2(0.02f, -0.04f), 0.06f, Ribbon.WithAlpha(0.85f), false);
			Glow(C, Disc, 0.45f, Gold.WithAlpha(0.35f + 0.15f * std::sin(C.m_T * 3.0f)));
			Dot(C, Disc, 0.095f, Gold);
			EllRing(C, Disc, vec2(0.095f, 0.095f), 0.015f, ColorRGBA(0.72f, 0.45f, 0.06f, 1.0f));
			Spark(C, Disc, 0.13f, ColorRGBA(0.72f, 0.45f, 0.06f, 1.0f));
		}

		void AccCrystalWingsBack(const SCtx &C)
		{
			const float Flap = std::sin(C.m_T * 2.6f) * 0.12f;
			Glow(C, vec2(0.0f, -0.05f), 2.2f, ColorRGBA(0.5f, 0.89f, 1.0f, 0.18f + 0.06f * std::sin(C.m_T * 2.0f)));
			static const float s_aAngle[5] = {0.10f, 0.40f, 0.72f, 1.04f, 1.36f};
			static const float s_aLength[5] = {0.80f, 0.98f, 1.02f, 0.86f, 0.64f};
			for(int Side = -1; Side <= 1; Side += 2)
			{
				const vec2 Root(Side * 0.30f, 0.0f);
				for(int i = 0; i < 5; i++)
				{
					const float A = s_aAngle[i] + Flap;
					const vec2 Dir(Side * std::cos(A), -std::sin(A));
					const vec2 Mid = Root + Dir * (s_aLength[i] * 0.5f);
					const float Rot = std::atan2(Dir.x, -Dir.y);
					const ColorRGBA Color = i % 2 ? ColorRGBA(0.69f, 0.42f, 1.0f, 0.85f) : ColorRGBA(0.5f, 0.89f, 1.0f, 0.85f);
					Glow(C, Root + Dir * s_aLength[i] * 0.85f, 0.3f, Color.WithAlpha(0.4f));
					Dia(C, Mid, 0.17f, s_aLength[i], Rot, Color);
					Dia(C, Mid, 0.05f, s_aLength[i] * 0.9f, Rot, ColorRGBA(1.0f, 1.0f, 1.0f, 0.75f));
				}
			}
			const float Tw = std::fmod(C.m_T * 0.8f, 1.0f);
			Spark(C, vec2(-0.9f + Tw * 1.8f, -0.55f), 0.18f * std::sin(s_Pi * Tw), ColorRGBA(1.0f, 1.0f, 1.0f, 0.9f));
		}

		void AccFlameAuraBack(const SCtx &C)
		{
			// tongues of fire round the tee, high over the head
			const ColorRGBA Hot(1.0f, 0.96f, 0.75f, 1.0f), Mid(1.0f, 0.55f, 0.16f, 1.0f), Cool(1.0f, 0.16f, 0.12f, 1.0f);
			Glow(C, vec2(0.0f, -0.1f), 2.4f, ColorRGBA(1.0f, 0.4f, 0.15f, 0.22f + 0.08f * std::sin(C.m_T * 3.0f)));
			constexpr int FLAMES = 18;
			for(int i = 0; i < FLAMES; i++)
			{
				const float A = 2.0f * s_Pi * i / FLAMES;
				const float Up = (1.0f - std::sin(A)) * 0.5f;
				const float Flick = 0.7f + 0.3f * std::sin(C.m_T * (6.0f + (i % 4)) + i * 1.7f);
				const vec2 Base(std::cos(A) * 0.46f, std::sin(A) * 0.46f);
				const vec2 Out = vec2(std::cos(A), std::sin(A)) * 0.5f + vec2(0.0f, -0.6f);
				DrawFireTongue(C.m_pG, C.P(Base), std::atan2(Out.y, Out.x) + C.m_Angle, C.m_S * (0.18f + 0.45f * Up * Up) * Flick, C.m_S * 0.08f,
					std::sin(C.m_T * 4.0f + i * 2.3f) * C.m_S * 0.05f, Hot, Mid, Cool, 0.75f * C.m_A);
			}
		}

		bool Is(const char *pA, const char *pB)
		{
			return str_comp(pA, pB) == 0;
		}

		SCtx MakeContext(IGraphics *pGraphics, const SDressView &View)
		{
			SCtx C;
			C.m_pG = pGraphics;
			C.m_B = View.m_Body;
			C.m_S = View.m_Size;
			C.m_Cos = std::cos(View.m_Angle);
			C.m_Sin = std::sin(View.m_Angle);
			C.m_Sc = View.m_Scale;
			C.m_T = View.m_Time;
			C.m_A = View.m_Alpha;
			C.m_Angle = View.m_Angle;
			C.m_Dir = length(View.m_Dir) < 0.001f ? vec2(1.0f, 0.0f) : normalize(View.m_Dir);
			return C;
		}

	} // namespace

	float HatHeight(const char *pHat)
	{
		static const struct
		{
			const char *m_pId;
			float m_Height;
		} s_aHeights[] = {
			{"h_cap", 0.12f}, {"h_beanie", 0.22f}, {"h_party", 0.50f}, {"h_santa", 0.35f}, {"h_antlers", 0.45f},
			{"h_tophat", 0.50f}, {"h_wizard", 0.77f}, {"h_icecrown", 0.45f}, {"h_halo", 0.28f}, {"h_tiara", 0.30f},
			{"h_crown", 0.42f}, {"h_horns", 0.45f}, {"h_catears", 0.35f}, {"h_propeller", 0.28f}};
		for(const auto &Entry : s_aHeights)
		{
			if(str_comp(pHat, Entry.m_pId) == 0)
				return Entry.m_Height;
		}
		return 0.0f;
	}

	void DrawDressBack(IGraphics *pGraphics, const SDress &Dress, const SDressView &View)
	{
		if(View.m_Alpha <= 0.0f || View.m_Size <= 0.0f)
			return;
		const SCtx C = MakeContext(pGraphics, View);
		if(Is(Dress.m_pAcc, "a_aura"))
			AccAuraBack(C);
		else if(Is(Dress.m_pAcc, "a_crystalwings"))
			AccCrystalWingsBack(C);
		else if(Is(Dress.m_pAcc, "a_flameaura"))
			AccFlameAuraBack(C);
		else if(Is(Dress.m_pAcc, "a_cape"))
			AccCapeBack(C);
		else if(Is(Dress.m_pAcc, "a_wings"))
			AccWingsBack(C);
		else if(Is(Dress.m_pAcc, "a_orbit"))
			AccOrbit(C, false);
	}

	void DrawDressFront(IGraphics *pGraphics, const SDress &Dress, const SDressView &View)
	{
		if(View.m_Alpha <= 0.0f || View.m_Size <= 0.0f)
			return;
		const SCtx C = MakeContext(pGraphics, View);

		if(Is(Dress.m_pAcc, "a_scarf"))
			AccScarf(C);
		else if(Is(Dress.m_pAcc, "a_bow"))
			AccBow(C);
		else if(Is(Dress.m_pAcc, "a_headphones"))
			AccHeadphones(C);
		else if(Is(Dress.m_pAcc, "a_orbit"))
			AccOrbit(C, true);
		else if(Is(Dress.m_pAcc, "a_sprite"))
			AccSprite(C);
		else if(Is(Dress.m_pAcc, "a_medal"))
			AccMedal(C);

		if(Is(Dress.m_pFace, "f_blush"))
			FaceBlush(C);
		else if(Is(Dress.m_pFace, "f_shades"))
			FaceShades(C);
		else if(Is(Dress.m_pFace, "f_mono"))
			FaceMonocle(C);
		else if(Is(Dress.m_pFace, "f_mask"))
			FaceMask(C);
		else if(Is(Dress.m_pFace, "f_beard"))
			FaceBeard(C);
		else if(Is(Dress.m_pFace, "f_stars"))
			FaceStars(C);
		else if(Is(Dress.m_pFace, "f_cyber"))
			FaceCyber(C);
		else if(Is(Dress.m_pFace, "f_hearts"))
			FaceHearts(C);

		if(Is(Dress.m_pHat, "h_cap"))
			HatCap(C);
		else if(Is(Dress.m_pHat, "h_beanie"))
			HatBeanie(C);
		else if(Is(Dress.m_pHat, "h_party"))
			HatParty(C);
		else if(Is(Dress.m_pHat, "h_santa"))
			HatSanta(C);
		else if(Is(Dress.m_pHat, "h_antlers"))
			HatAntlers(C);
		else if(Is(Dress.m_pHat, "h_tophat"))
			HatTop(C);
		else if(Is(Dress.m_pHat, "h_wizard"))
			HatWizard(C);
		else if(Is(Dress.m_pHat, "h_icecrown"))
			HatIceCrown(C);
		else if(Is(Dress.m_pHat, "h_halo"))
			HatHalo(C);
		else if(Is(Dress.m_pHat, "h_tiara"))
			HatTiara(C);
		else if(Is(Dress.m_pHat, "h_crown"))
			HatCrown(C);
		else if(Is(Dress.m_pHat, "h_horns"))
			HatHorns(C);
		else if(Is(Dress.m_pHat, "h_catears"))
			HatCatEars(C);
		else if(Is(Dress.m_pHat, "h_propeller"))
			HatPropeller(C);
	}

	void DrawPlainHead(IGraphics *pGraphics, vec2 Center, float Radius, ColorRGBA Body, vec2 Look, float Fade)
	{
		const float S = Radius / 0.43f;
		if(Fade <= 0.0f)
			return;
		DrawEllipse(pGraphics, Center, vec2(Radius * 1.07f, Radius * 1.07f), 0.0f, ColorRGBA(0.07f, 0.05f, 0.1f, Fade));
		DrawEllipse(pGraphics, Center, vec2(Radius, Radius), 0.0f, Body.WithAlpha(Body.a * Fade));
		DrawEllipse(pGraphics, Center + vec2(-Radius * 0.22f, -Radius * 0.28f), vec2(Radius * 0.55f, Radius * 0.40f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.13f * Fade));
		const vec2 Dir = length(Look) < 0.001f ? vec2(1.0f, 0.0f) : normalize(Look);
		const float Sep = 0.075f - 0.010f * std::fabs(Dir.x);
		const vec2 Mid(Dir.x * 0.125f, -0.05f + Dir.y * 0.10f);
		for(int Side = -1; Side <= 1; Side += 2)
		{
			const vec2 E = Center + vec2(Mid.x + Side * Sep, Mid.y) * S;
			DrawEllipse(pGraphics, E, vec2(S * 0.052f, S * 0.075f), 0.0f, ColorRGBA(1.0f, 1.0f, 1.0f, Fade));
			DrawEllipse(pGraphics, E + vec2(Dir.x * S * 0.016f, Dir.y * S * 0.02f), vec2(S * 0.03f, S * 0.045f), 0.0f, ColorRGBA(0.06f, 0.05f, 0.1f, Fade));
		}
	}

	void DrawDressIcon(IGraphics *pGraphics, const char *pId, vec2 Center, float Size, float Time, float Fade)
	{
		const float S = Size * 0.5f;
		SDressView View;
		View.m_Size = S;
		View.m_Body = Center + vec2(0.0f, Size * 0.1f);
		View.m_Dir = vec2(0.8f, 0.15f);
		View.m_Time = Time;
		View.m_Alpha = Fade;
		SDress Dress;
		switch(pId[0])
		{
		case 'h': Dress.m_pHat = pId; break;
		case 'f': Dress.m_pFace = pId; break;
		default: Dress.m_pAcc = pId; break;
		}
		DrawDressBack(pGraphics, Dress, View);
		DrawPlainHead(pGraphics, View.m_Body, S * 0.43f, ColorRGBA(0.90f, 0.74f, 0.60f, 1.0f), View.m_Dir, Fade);
		DrawDressFront(pGraphics, Dress, View);
	}

} // namespace CCCosmetics
