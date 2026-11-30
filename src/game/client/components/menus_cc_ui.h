/* Cr1stal Client: small drawing helpers for the pages of the new main menu. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_MENUS_CC_UI_H
#define GAME_CLIENT_COMPONENTS_MENUS_CC_UI_H

#include "cclient_neon.h"
#include "cclient_season.h"

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/textrender.h>

#include <game/client/ui.h>

// The getters of the components are protected, so the pages build this once and use it for their labels.
struct CCHubUi
{
	CUi *m_pUi;
	ITextRender *m_pText;
	IGraphics *m_pGfx;

	CCHubUi(CUi *pUi, ITextRender *pText, IGraphics *pGfx) :
		m_pUi(pUi), m_pText(pText), m_pGfx(pGfx) {}

	// one line, cut with ... when it is too long
	void Label(const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color) const
	{
		SLabelProperties Props;
		Props.SetColor(Color);
		Props.m_MaxWidth = Rect.w;
		Props.m_EllipsisAtEnd = true;
		m_pUi->DoLabel(&Rect, pText, Size, Align, Props);
	}
	// text that breaks into lines
	void Wrapped(const CUIRect &Rect, const char *pText, float Size, int Align, ColorRGBA Color) const
	{
		SLabelProperties Props;
		Props.SetColor(Color);
		Props.m_MaxWidth = Rect.w;
		m_pUi->DoLabel(&Rect, pText, Size, Align, Props);
	}
	void Icon(const CUIRect &Rect, const char *pIcon, float Size, ColorRGBA Color) const
	{
		m_pText->SetFontPreset(EFontPreset::ICON_FONT);
		m_pText->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		m_pText->TextColor(Color);
		m_pUi->DoLabel(&Rect, pIcon, Size, TEXTALIGN_MC);
		m_pText->TextColor(m_pText->DefaultTextColor());
		m_pText->SetRenderFlags(0);
		m_pText->SetFontPreset(EFontPreset::DEFAULT_FONT);
	}
	void Pill(const CUIRect &Rect, const char *pText, float Size, ColorRGBA Color) const
	{
		CCNeon::DrawFramed(Rect, Color.WithAlpha(0.16f), Color.WithAlpha(0.55f), Rect.h / 2.0f);
		Label(Rect, pText, Size, TEXTALIGN_MC, Color);
	}
	// a button of the new design, true when it was clicked
	bool Button(CButtonContainer *pId, const CUIRect &Rect, bool Primary, bool Active = true) const
	{
		const bool Hot = Active && m_pUi->HotItem() == pId;
		const bool Pressed = Active && m_pUi->CheckActiveItem(pId);
		if(!Active)
			CCNeon::DrawFramed(Rect, CCNeon::INPUT, CCNeon::LINE, CCNeon::Scaled(5.0f, Rect));
		else if(Primary)
			CCNeon::DrawPrimary(Rect, Hot, Pressed, IGraphics::CORNER_ALL, 5.0f);
		else
			CCNeon::DrawSecondary(Rect, Hot, Pressed, IGraphics::CORNER_ALL, 5.0f);
		return Active && m_pUi->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
	}
	// a framed card with a small title in the accent colour, the rest of the card is returned
	CUIRect Card(const CUIRect &Rect, const char *pTitle, float Radius = 8.0f) const
	{
		CCNeon::DrawGlass(Rect, CCNeon::Scaled(Radius, Rect), CCNeon::NEON, 0.5f, 0.74f);
		CUIRect Body, Line;
		Rect.Margin(9.0f, &Body);
		if(pTitle && pTitle[0])
		{
			Body.HSplitTop(11.0f, &Line, &Body);
			Body.HSplitTop(4.0f, nullptr, &Body);
			Label(Line, pTitle, 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		}
		return Body;
	}
};

// a round picture with the first letter of a name and a status dot: 0 offline, 1 online, 2 AFK (defined with the friends page)
void CcDrawAvatar(IGraphics *pGraphics, const CCHubUi &H, const CUIRect &Rect, const char *pName, int Status, bool Unknown);

// a small picture of what a cosmetic is (defined with the locker)
void CcDrawItemIcon(IGraphics *pGraphics, CGameClient *pGameClient, const CCHubUi &H, const CCSeason::SItem &Item, const CUIRect &Area, float Time, bool Dim);

#endif
