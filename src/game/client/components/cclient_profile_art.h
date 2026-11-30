/* Cr1stal Client: frames and banners of the profile. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_PROFILE_ART_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_PROFILE_ART_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>

class CUi;
class CUIRect;

// The picture of a profile has a frame around it and a banner behind it. Both are made of shapes and move,
// like the frames and banners of a chat program. They are only decoration, they never change the game.
namespace CCProfileArt
{
// A frame around a round picture. Center and Radius are those of the picture, the frame is drawn outside of it.
// Time in seconds, Alpha 0..1.
void DrawFrame(IGraphics *pGraphics, vec2 Center, float Radius, const char *pId, float Time, float Alpha = 1.0f);
// How far the frame reaches from the middle, in radii of the picture (1 for "no frame"). The crown above a picture reaches further than a ring.
float FrameReach(const char *pId);
// The main colour of a frame or of a banner (the glow of a card, the colour of a pill)
ColorRGBA FrameColor(const char *pId);
ColorRGBA BannerColor(const char *pId);
// A banner in a rectangle. Rounding is the radius of the corners.
void DrawBanner(IGraphics *pGraphics, CUi *pUi, const CUIRect &Rect, const char *pId, float Time, float Rounding, float Alpha = 1.0f);
} // namespace CCProfileArt

#endif
