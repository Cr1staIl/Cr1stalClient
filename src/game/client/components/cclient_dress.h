/* Cr1stal Client: hats, face items and accessories of the tee. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_DRESS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_DRESS_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>

// What a tee wears is only a picture over the tee, made of shapes. It changes nothing in the game.
namespace CCCosmetics
{

struct SDress
{
	const char *m_pHat = "h_none";
	const char *m_pFace = "f_none";
	const char *m_pAcc = "a_none";
};

// Where the tee is and how it looks right now. The coordinates of the items are in "tee sizes" from the middle of the body.
struct SDressView
{
	vec2 m_Body = vec2(0.0f, 0.0f); // the middle of the body picture
	float m_Size = 64.0f; // the size the tee is drawn with
	vec2 m_Dir = vec2(1.0f, 0.1f); // where the eyes look
	float m_Angle = 0.0f; // how far the body is turned, in radians
	vec2 m_Scale = vec2(1.0f, 1.0f); // how much the body is squashed
	float m_Time = 0.0f; // seconds, for things that move
	float m_Alpha = 1.0f;
};

// how far a hat reaches over the top of the head, in tee sizes (the name plate floats above it)
float HatHeight(const char *pHat);

// the parts that are behind the tee (wings, cape, the back of an aura) and the parts in front of it
void DrawDressBack(IGraphics *pGraphics, const SDress &Dress, const SDressView &View);
void DrawDressFront(IGraphics *pGraphics, const SDress &Dress, const SDressView &View);

// one item of the locker on a plain round head, Size is the width of the picture
void DrawDressIcon(IGraphics *pGraphics, const char *pId, vec2 Center, float Size, float Time, float Fade);

// a plain round tee head (eyes included) for the pictures of the locker; Radius is the radius of the head
void DrawPlainHead(IGraphics *pGraphics, vec2 Center, float Radius, ColorRGBA Body, vec2 Look, float Fade);

} // namespace CCCosmetics

#endif
