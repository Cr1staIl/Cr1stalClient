/* Cr1stal Client: how the cosmetics of the lobby are drawn. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_COSMETICS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_COSMETICS_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>

class CGameClient;

// Everything here is made of quads (ellipses, diamonds, thin bars), so it is sharp at any resolution.
namespace CCCosmetics
{

	// ---- shapes ----
	// A filled ellipse, or a ring when InnerScale > 0 (the inner edge is the outer one times InnerScale).
	void DrawEllipse(IGraphics *pGraphics, vec2 Center, vec2 Radius, float InnerScale, ColorRGBA Color);
	void DrawEllipseRing(IGraphics *pGraphics, vec2 Center, vec2 Radius, float Thickness, ColorRGBA Color);
	// A part of a ring, angles in radians
	void DrawEllipseArc(IGraphics *pGraphics, vec2 Center, vec2 Radius, float Thickness, float From, float To, ColorRGBA Color);
	// A soft neon glow around an ellipse (one baked picture when SetGlowTexture was called, else faint copies)
	void SetGlowTexture(IGraphics::CTextureHandle Texture);
	void DrawEllipseGlow(IGraphics *pGraphics, vec2 Center, vec2 Radius, ColorRGBA Color, float Strength);
	// A soft round light, Size is its diameter
	void DrawGlowDot(IGraphics *pGraphics, vec2 Center, float Size, ColorRGBA Color);
	// A column of light that fades out towards the top; Base is the middle of its bottom edge
	void DrawBeam(IGraphics *pGraphics, vec2 Base, float WidthBottom, float WidthTop, float Height, ColorRGBA Color);
	// A small crown, Size is its width
	void DrawCrown(IGraphics *pGraphics, vec2 Center, float Size, ColorRGBA Color);
	void DrawDiamond(IGraphics *pGraphics, vec2 Center, float Width, float Height, float Rotation, ColorRGBA Color);
	void DrawSnowflake(IGraphics *pGraphics, vec2 Center, float Size, float Rotation, ColorRGBA Color);
	// Cr1stal Client: one soft tongue of glowing fire. Base is where it starts, Angle where it points (0 = right,
	// -pi/2 = up), Sway bends the tip sideways. The colours go from Hot at the base over Mid to Cool at the tip.
	// It is drawn with additive light, so many tongues together glow like fire.
	void DrawFireTongue(IGraphics *pGraphics, vec2 Base, float Angle, float Length, float Width, float Sway, ColorRGBA Hot, ColorRGBA Mid, ColorRGBA Cool, float Alpha);
	// A check mark made of two bars
	void DrawCheck(IGraphics *pGraphics, vec2 Center, float Size, ColorRGBA Color);
	// A sprite of the emoticon texture (EMOTICON_HEARTS ...)
	void DrawEmoticon(CGameClient *pGameClient, int Emoticon, vec2 Center, float Size, float Alpha);

	// ---- pads ----
	enum
	{
		PAD_DECOR_NONE = 0,
		PAD_DECOR_EMBERS,
		PAD_DECOR_CRYSTALS,
		PAD_DECOR_STRIPES,
		PAD_DECOR_STARS,
		PAD_DECOR_AURORA,
		PAD_DECOR_SNOW,
		PAD_DECOR_CROWN,
		PAD_DECOR_FIRE, // Cr1stal Client: tongues of fire round the edge
		PAD_DECOR_LAVA, // bubbles and glowing cracks
		PAD_DECOR_VOID, // a swirl of arcs on the top
		PAD_DECOR_DUST, // stars that rise
		PAD_DECOR_GEMS, // big crystals round the lower step
	};
	struct SPadStyle
	{
		ColorRGBA m_Edge;
		ColorRGBA m_Fill;
		int m_Decor = PAD_DECOR_NONE;
		bool m_Tiered = false; // Cr1stal Client: a podium of two steps with a turning ring of runes on top
		ColorRGBA m_Rune = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f); // the colour of the runes and the small lights
	};
	SPadStyle PadStyle(const char *pId);
	// Decoration of a pad. Back is drawn before the tee, front after it. Time in seconds.
	void DrawPadDecor(IGraphics *pGraphics, const SPadStyle &Style, vec2 Center, vec2 Radius, float Time, bool Front);
	// The life of a pad that every pad has: waves that spread over the floor, light that runs along the rim,
	// a column of light and sparks that rise. Energy 0..1 (an empty pad is quiet), Seed makes pads differ.
	void DrawPadLife(IGraphics *pGraphics, vec2 Center, vec2 Radius, ColorRGBA Edge, float Time, float Energy, int Seed, bool Front);

	// ---- name plates ----
	struct SPlateStyle
	{
		ColorRGBA m_Fill;
		ColorRGBA m_Fill2; // right side when Gradient
		ColorRGBA m_Edge;
		ColorRGBA m_Text;
		float m_Glow = 0.0f;
		bool m_Gradient = false;
	};
	SPlateStyle PlateStyle(const char *pId);

	// ---- emotes ----
	struct SPose
	{
		vec2 m_Offset = vec2(0.0f, 0.0f);
		float m_BodyAngle = 0.0f;
		float m_FeetAngle = 0.0f;
		vec2 m_BodyScale = vec2(1.0f, 1.0f);
		vec2 m_FeetScale = vec2(1.0f, 1.0f);
		int m_Eye = 0; // EMOTE_NORMAL
		// Hands are only drawn while an emote asks for them: small balls like the hands of a tee, they flap with the dance
		// and never reach far from the body. They are in tee sizes from the middle of the body (turned with it), x to the right and y down.
		bool m_Arms = false;
		bool m_ArmsFront = false; // in front of the body instead of behind it
		float m_ArmsAlpha = 1.0f;
		vec2 m_HandL = vec2(-0.52f, 0.36f);
		vec2 m_HandR = vec2(0.52f, 0.36f);
		float m_Time = 0.0f; // seconds since the emote began, the hands flap with it
	};
	// seconds an emote plays, 0 for "no emote"
	float EmoteLength(const char *pId);
	// the pose of the tee T seconds after the emote began (the neutral pose after its end)
	SPose EmotePose(const char *pId, float T, float TeeSize);
	// particles around the tee (snow, hearts, sparks); Mid is the middle of the tee, Feet the middle of its pad
	void DrawEmoteFx(CGameClient *pGameClient, const char *pId, float T, vec2 Mid, vec2 Feet, float TeeSize);
	// The hands of a pose. BodyMid is the middle of the body picture (the pose offset is already in it), Color the colour of the skin.
	void DrawArms(IGraphics *pGraphics, const SPose &Pose, vec2 BodyMid, float TeeSize, ColorRGBA Color, float Alpha);

	// ---- a tee standing on its pad (lobby and locker) ----
	struct SStand
	{
		vec2 m_Center = vec2(0.0f, 0.0f); // the middle of the pad
		float m_Radius = 30.0f; // horizontal radius of the pad
		const char *m_pSkin = "default";
		bool m_Custom = false;
		int m_Body = 0;
		int m_Feet = 0;
		const char *m_pName = "";
		const char *m_pPad = "p_neon";
		const char *m_pPlate = "n_classic";
		const char *m_pTitle = "t_none";
		const char *m_pEmote = "e_none";
		const char *m_pHat = "h_none";
		const char *m_pFace = "f_none";
		const char *m_pAcc = "a_none";
		float m_EmoteT = -1.0f; // seconds since the emote began, below 0 for none
		bool m_Self = false;
		bool m_Leader = false;
		bool m_Happy = false; // happy eyes outside of an emote
		bool m_NoPlate = false;
		vec2 m_Look = vec2(1.0f, 0.1f); // a point on the screen the tee looks at
		float m_Depth = 0.0f; // 0 in front, 1 and 2 further back (only for the text size)
		bool m_PlateAbove = false; // the name plate floats over the head instead of lying under the pad
		int m_Number = 0; // the place on the stage, shown in a small badge next to the name (0 for none)
		const char *m_pStatus = ""; // a short line under the plate ("Ready", "Leader")
		ColorRGBA m_StatusColor = ColorRGBA(0.45f, 1.0f, 0.55f, 1.0f);
		float m_Energy = 1.0f; // how lively the pad is, 0..1
		int m_Seed = 0;
	};

	// snow falling over a rectangle (the menu while a winter season runs)
	void DrawSnow(IGraphics *pGraphics, float X, float Y, float W, float H, float Time, float Alpha);

} // namespace CCCosmetics

#endif
