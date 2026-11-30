/* Cr1stal Client: the clan pages of the main menu. Based on DDNet, see licence.txt. */
#include "cclient_clan.h"
#include "cclient_cosmetics.h"
#include "cclient_lobby.h"
#include "cclient_neon.h"
#include "cclient_playtime.h"
#include "cclient_season.h"
#include "cclient_style.h"
#include "menus.h"
#include "menus_cc_ui.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

namespace
{

using SClan = CCClan::SClan;

enum
{
	SEC_MINE = 0,
	SEC_CREATE,
	SEC_FIND,
	SEC_TOP,
	NUM_SECS,
};
enum
{
	TAB_OVERVIEW = 0,
	TAB_MEMBERS,
	TAB_ROLES,
	TAB_BANNER,
	TAB_SETTINGS,
	TAB_WARDROBE,
	NUM_TABS,
};
enum
{
	TOP_POINTS = 0,
	TOP_TIME,
	TOP_LEVEL,
	NUM_TOPS,
};

// everything a page needs to draw, built once per frame by CMenus
struct SCtx
{
	CUi *m_pUi;
	IGraphics *m_pGfx;
	ITextRender *m_pText;
	CGameClient *m_pGame;
	CCHubUi H;
	float m_Time;
	CCClan &Clan() const { return m_pGame->m_CClan; }
};

// ---- what the pages remember between frames ----
int s_Section = SEC_MINE;
int s_Tab = TAB_OVERVIEW;
int s_Top = TOP_POINTS;
SClan s_Draft; // the clan that is being made
SClan s_Edit; // the look of your clan while you change it
std::string s_EditFor;
bool s_EditDirty = false;
bool s_DisbandAsked = false;
int64_t s_DisbandTime = 0;
int s_ImageTarget = 0; // 0 avatar, 1 banner
int s_UploadSelected = -1;
char s_aUploadError[160] = "";
std::vector<std::string> s_vUploads;
int64_t s_UploadsListed = 0;
CLineInputBuffered<64, CCClan::NAME_MAX_CHARS> s_NameInput;
CLineInputBuffered<32, CCClan::TAG_MAX_CHARS> s_TagInput;
CLineInputBuffered<256, CCClan::DESC_MAX_CHARS> s_DescInput;
CLineInputBuffered<64, 16> s_InviteInput;
CLineInputBuffered<64, 20> s_SearchInput;
CLineInputBuffered<32, CCClan::ROLE_NAME_MAX_CHARS> s_aRoleInputs[CCClan::NUM_RANKS];
std::string s_RolesFor;
CLineInputBuffered<64, CCClan::TAG_MAX_CHARS> s_EditTagInput;
CLineInputBuffered<256, CCClan::DESC_MAX_CHARS> s_EditDescInput;

const unsigned s_aPalette[] = {
	0xE8194C, 0xFF7A3D, 0xFFC247, 0x3DDC84, 0x2FD6C9, 0x4DA3FF, 0x7B6CFF, 0xB05CFF, 0xFF5CB8, 0xF2F2F5, 0x8A8494, 0x23202B};
constexpr int NUM_PALETTE = (int)(sizeof(s_aPalette) / sizeof(s_aPalette[0]));

// "5 d 3 h", "3 h 20 min", "12 min"
void FormatSpan(int64_t Seconds, char *pBuf, int BufSize)
{
	Seconds = std::max<int64_t>(0, Seconds);
	const int Days = (int)(Seconds / 86400);
	const int Hours = (int)((Seconds / 3600) % 24);
	const int Minutes = (int)((Seconds / 60) % 60);
	if(Days > 0)
		str_format(pBuf, BufSize, Localize("%d d %d h"), Days, Hours);
	else if(Hours > 0)
		str_format(pBuf, BufSize, Localize("%d h %d min"), Hours, Minutes);
	else
		str_format(pBuf, BufSize, Localize("%d min"), std::max(1, Minutes));
}

// "1 234"
void FormatNumber(int64_t Value, char *pBuf, int BufSize)
{
	if(Value >= 1000000)
		str_format(pBuf, BufSize, "%.1fM", Value / 1000000.0);
	else if(Value >= 10000)
		str_format(pBuf, BufSize, "%.1fk", Value / 1000.0);
	else
		str_format(pBuf, BufSize, "%d", (int)Value);
}

bool Toggle(const SCtx &C, CButtonContainer *pId, const CUIRect &Rect, bool On, bool Active = true)
{
	const float Hover = C.m_pUi->HoverAnim(pId);
	const ColorRGBA Track = Active ? CCNeon::Lerp(On ? CCNeon::ACCENT : CCNeon::OFF, On ? CCNeon::ACCENT_HI : CCNeon::HOVER, Hover * 0.6f) : CCNeon::OFF.WithAlpha(0.5f);
	CCNeon::DrawFramed(Rect, Track, CCNeon::LINE, Rect.h / 2.0f);
	const float Knob = Rect.h * 0.72f;
	const vec2 Center(On ? Rect.x + Rect.w - Rect.h / 2.0f : Rect.x + Rect.h / 2.0f, Rect.y + Rect.h / 2.0f);
	CCCosmetics::DrawEllipse(C.m_pGfx, Center, vec2(Knob / 2.0f, Knob / 2.0f), 0.0f, ColorRGBA(1, 1, 1, Active ? 1.0f : 0.6f));
	return Active && C.m_pUi->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
}

// a switch with a title and a line of help under it
bool ToggleRow(const SCtx &C, CButtonContainer *pId, const CUIRect &Row, const char *pTitle, const char *pHelp, bool On, bool Active = true)
{
	CUIRect Text, Switch;
	Row.VSplitRight(26.0f, &Text, &Switch);
	Switch.HMargin((Switch.h - 13.0f) / 2.0f, &Switch);
	CUIRect Line1, Line2;
	Text.HSplitTop(Text.h * 0.55f, &Line1, &Line2);
	C.H.Label(Line1, pTitle, 8.5f, TEXTALIGN_BL, Active ? CCNeon::TEXT : CCNeon::TEXT_DIM);
	C.H.Label(Line2, pHelp, 6.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
	return Toggle(C, pId, Switch, On, Active);
}

// ---- pictures ----

// a picture that is not yours yet: dark, with a lock
void DrawLockedCell(const SCtx &C, const CUIRect &Cell, float Rounding)
{
	Cell.Draw(ColorRGBA(0.03f, 0.02f, 0.05f, 0.62f), IGraphics::CORNER_ALL, Rounding);
	CUIRect Lock;
	Lock.w = std::min(11.0f, Cell.h * 0.6f);
	Lock.h = Lock.w;
	Lock.x = Cell.x + (Cell.w - Lock.w) / 2.0f;
	Lock.y = Cell.y + (Cell.h - Lock.h) / 2.0f;
	C.H.Icon(Lock, FontIcon::LOCK, 7.0f, CCNeon::TEXT_SUB);
}

void DrawTextured(IGraphics *pGfx, IGraphics::CTextureHandle Texture, const CUIRect &Rect)
{
	pGfx->TextureSet(Texture);
	pGfx->QuadsBegin();
	pGfx->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	pGfx->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
	const IGraphics::CQuadItem Quad(Rect.x, Rect.y, Rect.w, Rect.h);
	pGfx->QuadsDrawTL(&Quad, 1);
	pGfx->QuadsEnd();
}

void DrawAvatar(const SCtx &C, const SClan &Clan, const CUIRect &Rect)
{
	const IGraphics::CTextureHandle Texture = C.Clan().AvatarTexture(Clan);
	if(Texture.IsValid() && !Texture.IsNullTexture())
	{
		CCNeon::DrawFramed(Rect, CCNeon::INPUT, CCNeon::PRIMARY_EDGE.WithAlpha(0.5f), CCNeon::Scaled(7.0f, Rect));
		CUIRect Inner;
		Rect.Margin(1.0f, &Inner);
		DrawTextured(C.m_pGfx, Texture, Inner);
	}
	else
	{
		CCCosmetics::DrawEllipseGlow(C.m_pGfx, vec2(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f), vec2(Rect.w * 0.5f, Rect.h * 0.5f), CCClan::ColorOf(Clan.m_ColorA), 0.5f);
		CCClan::DrawDrawnAvatar(C.m_pGfx, Rect, Clan, C.m_Time);
	}
}

void DrawBanner(const SCtx &C, const SClan &Clan, const CUIRect &Rect, float Rounding)
{
	const IGraphics::CTextureHandle Texture = C.Clan().BannerTexture(Clan);
	if(Texture.IsValid() && !Texture.IsNullTexture())
	{
		DrawTextured(C.m_pGfx, Texture, Rect);
		return;
	}
	const ColorRGBA A = CCClan::ColorOf(Clan.m_ColorA);
	const ColorRGBA B = CCClan::ColorOf(Clan.m_ColorB);
	const ColorRGBA Dark(0.04f, 0.03f, 0.07f, 1.0f);
	const auto Mix = [](ColorRGBA X, ColorRGBA Y, float T) { return ColorRGBA(X.r + (Y.r - X.r) * T, X.g + (Y.g - X.g) * T, X.b + (Y.b - X.b) * T, 1.0f); };
	const ColorRGBA Left = Mix(A, Dark, 0.45f), Right = Mix(B, Dark, 0.6f);
	Rect.Draw4(Left, Right, Mix(Left, Dark, 0.6f), Mix(Right, Dark, 0.6f), IGraphics::CORNER_ALL, Rounding);
	// slow light that glides over it
	const float Phase = std::fmod(C.m_Time * 0.08f, 1.0f);
	CUIRect Shine = Rect;
	Shine.w = Rect.w * 0.22f;
	Shine.x = Rect.x + (Rect.w + Shine.w) * Phase - Shine.w;
	if(Shine.x < Rect.x)
	{
		Shine.w -= Rect.x - Shine.x;
		Shine.x = Rect.x;
	}
	if(Shine.x + Shine.w > Rect.x + Rect.w)
		Shine.w = Rect.x + Rect.w - Shine.x;
	if(Shine.w > 1.0f)
		Shine.Draw(ColorRGBA(1, 1, 1, 0.07f), IGraphics::CORNER_NONE, 0.0f);
}

// a clan avatar, a name and a tag in one line
void ClanChip(const SCtx &C, const SClan &Clan, const CUIRect &Row, float Size, ColorRGBA NameColor)
{
	CUIRect Avatar, Text;
	Row.VSplitLeft(Row.h, &Avatar, &Text);
	Text.VSplitLeft(5.0f, nullptr, &Text);
	DrawAvatar(C, Clan, Avatar);
	char aBuf[96];
	str_format(aBuf, sizeof(aBuf), "[%s] %s", Clan.m_Tag.c_str(), Clan.m_Name.c_str());
	C.H.Label(Text, aBuf, Size, TEXTALIGN_ML, NameColor);
}

// ---- small widgets ----

bool Pill(const SCtx &C, CButtonContainer *pId, const CUIRect &Rect, const char *pText, bool Selected, float Size = 8.5f)
{
	const float Hover = C.m_pUi->HoverAnim(pId);
	if(Selected)
		CCNeon::DrawPrimary(Rect, Hover > 0.01f, C.m_pUi->CheckActiveItem(pId), IGraphics::CORNER_ALL, Rect.h / 2.0f);
	else
		CCNeon::DrawFramed(Rect, CCNeon::Lerp(CCNeon::INPUT, CCNeon::HOVER, Hover), CCNeon::LINE, Rect.h / 2.0f);
	C.H.Label(Rect, pText, Size, TEXTALIGN_MC, Selected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
	return C.m_pUi->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
}

// a small round icon button
bool IconButton(const SCtx &C, CButtonContainer *pId, const CUIRect &Rect, const char *pIcon, ColorRGBA Color, bool Active = true)
{
	const float Hover = Active ? C.m_pUi->HoverAnim(pId) : 0.0f;
	const vec2 Center(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f);
	const vec2 Radius(Rect.w / 2.0f, Rect.h / 2.0f);
	CCCosmetics::DrawEllipse(C.m_pGfx, Center, Radius, 0.0f, CCNeon::Lerp(CCNeon::ELEVATED, Color, Active ? 0.25f + 0.55f * Hover : 0.0f));
	CCCosmetics::DrawEllipseRing(C.m_pGfx, Center, Radius, 0.6f, ColorRGBA(1, 1, 1, Active ? 0.15f + 0.3f * Hover : 0.06f));
	C.H.Icon(Rect, pIcon, Rect.h * 0.46f, Active ? CCNeon::TEXT : CCNeon::TEXT_DIM);
	return Active && C.m_pUi->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
}

bool TextButton(const SCtx &C, CButtonContainer *pId, const CUIRect &Rect, const char *pText, bool Primary, bool Active = true, float Size = 8.5f)
{
	const bool Clicked = C.H.Button(pId, Rect, Primary, Active);
	C.H.Label(Rect, pText, Size, TEXTALIGN_MC, Active ? CCNeon::TEXT : CCNeon::TEXT_DIM);
	return Clicked;
}

CUIRect GlassCard(const SCtx &C, const CUIRect &Rect, const char *pTitle, float Glow = 0.5f)
{
	CCNeon::DrawGlass(Rect, CCNeon::Scaled(8.0f, Rect), CCNeon::NEON, Glow, 0.74f);
	CUIRect Body, Line;
	Rect.Margin(9.0f, &Body);
	if(pTitle && pTitle[0])
	{
		Body.HSplitTop(11.0f, &Line, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		C.H.Label(Line, CCStyle::Upper(pTitle).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
	}
	return Body;
}

void InputBox(const SCtx &C, CLineInput &Input, const CUIRect &Rect, const char *pHint)
{
	Input.SetEmptyText(pHint);
	CUIRect Box = Rect;
	C.m_pUi->DoClearableEditBox(&Input, &Box, 9.0f);
}

void DrawCrownMark(const SCtx &C, const CUIRect &Rect, ColorRGBA Color)
{
	CCCosmetics::DrawCrown(C.m_pGfx, vec2(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f), std::min(Rect.w, Rect.h), Color);
}

ColorRGBA RankColor(int Rank)
{
	switch(Rank)
	{
	case CCClan::RANK_LEADER: return ColorRGBA(1.0f, 0.78f, 0.32f, 1.0f);
	case CCClan::RANK_DEPUTY: return ColorRGBA(0.80f, 0.45f, 1.0f, 1.0f);
	case CCClan::RANK_OFFICER: return ColorRGBA(0.42f, 0.74f, 1.0f, 1.0f);
	}
	return CCNeon::TEXT_SUB;
}

void CopyLook(SClan &To, const SClan &From)
{
	To.m_AvatarMode = From.m_AvatarMode;
	To.m_AvatarPreset = From.m_AvatarPreset;
	To.m_AvatarHash = From.m_AvatarHash;
	To.m_Pattern = From.m_Pattern;
	To.m_Symbol = From.m_Symbol;
	To.m_ColorA = From.m_ColorA;
	To.m_ColorB = From.m_ColorB;
	To.m_BannerMode = From.m_BannerMode;
	To.m_BannerPreset = From.m_BannerPreset;
	To.m_BannerHash = From.m_BannerHash;
}

// ---------------------------------------------------------------------------
// the editor of the look: avatar (drawn / picture of the client / own picture) and banner
// ---------------------------------------------------------------------------

void LookEditor(const SCtx &C, const CUIRect &View, SClan &Edit, bool &Dirty, bool AllowUpload)
{
	CCClan &Clan = C.Clan();
	CUIRect Left, Right;
	View.VSplitMid(&Left, &Right, 10.0f);

	// ---- the avatar ----
	{
		CUIRect Body = GlassCard(C, Left, Localize("Avatar"));
		CUIRect Preview, Modes;
		Body.HSplitTop(std::clamp(Body.h * 0.40f, 50.0f, 78.0f), &Preview, &Body);
		Body.HSplitTop(5.0f, nullptr, &Body);
		Preview.VSplitLeft(Preview.h, &Preview, &Modes);
		DrawAvatar(C, Edit, Preview);
		Modes.VSplitLeft(8.0f, nullptr, &Modes);
		static CButtonContainer s_aModes[3];
		const char *apModes[3] = {Localize("Draw it"), Localize("Pictures"), Localize("Own picture")};
		for(int i = 0; i < (AllowUpload ? 3 : 2); i++)
		{
			CUIRect Pill_;
			Modes.HSplitTop(14.0f, &Pill_, &Modes);
			Modes.HSplitTop(3.0f, nullptr, &Modes);
			if(Pill(C, &s_aModes[i], Pill_, apModes[i], Edit.m_AvatarMode == i, 8.0f))
			{
				Edit.m_AvatarMode = i;
				if(i == CCClan::AVATAR_UPLOAD)
					s_ImageTarget = 0;
				Dirty = true;
			}
		}
		if(Edit.m_AvatarMode == CCClan::AVATAR_DRAWN)
		{
			// pattern, symbol and the two colours
			CUIRect Row;
			Body.HSplitTop(13.0f, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			C.H.Label(Row, Localize("Pattern and symbol"), 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
			static CButtonContainer s_aPattern[CCClan::NUM_PATTERNS], s_aSymbol[CCClan::NUM_SYMBOLS];
			Body.HSplitTop(14.0f, &Row, &Body);
			Body.HSplitTop(3.0f, nullptr, &Body);
			const float Cell = Row.w / CCClan::NUM_PATTERNS;
			for(int i = 0; i < CCClan::NUM_PATTERNS; i++)
			{
				CUIRect Button = Row;
				Button.x = Row.x + Cell * i;
				Button.w = Cell - 3.0f;
				char aNum[8];
				str_format(aNum, sizeof(aNum), "%d", i + 1);
				if(Pill(C, &s_aPattern[i], Button, aNum, Edit.m_Pattern == i, 7.5f))
				{
					Edit.m_Pattern = i;
					Dirty = true;
				}
			}
			const int PerRow = 6;
			for(int Line = 0; Line < 2; Line++)
			{
				Body.HSplitTop(14.0f, &Row, &Body);
				Body.HSplitTop(3.0f, nullptr, &Body);
				const float Cell2 = Row.w / PerRow;
				for(int i = 0; i < PerRow; i++)
				{
					const int Index = Line * PerRow + i;
					CUIRect Button = Row;
					Button.x = Row.x + Cell2 * i;
					Button.w = Cell2 - 3.0f;
					SClan Mini = Edit;
					Mini.m_Symbol = Index;
					Mini.m_Pattern = 0;
					const bool Selected = Edit.m_Symbol == Index;
					const float Hover = C.m_pUi->HoverAnim(&s_aSymbol[Index]);
					CCNeon::DrawFramed(Button, Selected ? CCNeon::ACCENT.WithAlpha(0.5f) : CCNeon::Lerp(CCNeon::INPUT, CCNeon::HOVER, Hover), CCNeon::LINE, 5.0f);
					CUIRect Face;
					Button.Margin(1.5f, &Face);
					CCClan::DrawDrawnAvatar(C.m_pGfx, Face, Mini, C.m_Time);
					if(C.m_pUi->DoButtonLogic(&s_aSymbol[Index], 0, &Button, BUTTONFLAG_LEFT))
					{
						Edit.m_Symbol = Index;
						Dirty = true;
					}
				}
			}
		}
		else if(Edit.m_AvatarMode == CCClan::AVATAR_PRESET)
		{
			static CButtonContainer s_aPreset[CCClan::NUM_AVATARS];
			const int PerRow = 6;
			for(int Line = 0; Line < 2; Line++)
			{
				CUIRect Row;
				Body.HSplitTop(std::min(30.0f, Body.h / 2.0f - 2.0f), &Row, &Body);
				Body.HSplitTop(3.0f, nullptr, &Body);
				const float Cell = Row.w / PerRow;
				for(int i = 0; i < PerRow; i++)
				{
					const int Index = Line * PerRow + i;
					CUIRect Button = Row;
					Button.x = Row.x + Cell * i;
					Button.w = Cell - 3.0f;
					Button.w = std::min(Button.w, Button.h);
					const bool Selected = Edit.m_AvatarPreset == Index;
					const IGraphics::CTextureHandle Texture = Clan.AvatarTexture([&] {
						SClan Tmp;
						Tmp.m_AvatarMode = CCClan::AVATAR_PRESET;
						Tmp.m_AvatarPreset = Index;
						return Tmp;
					}());
					const float Hover = C.m_pUi->HoverAnim(&s_aPreset[Index]);
					if(Selected || Hover > 0.01f)
						CCNeon::Glow(Button, 6.0f, CCNeon::NEON, Selected ? 0.9f : 0.4f * Hover, IGraphics::CORNER_ALL, 1.25f, 3);
					if(Texture.IsValid() && !Texture.IsNullTexture())
						DrawTextured(C.m_pGfx, Texture, Button);
					// the last six pictures are rewards of the battle pass
					const bool Locked = !C.m_pGame->m_CSeason.ClanAvatarOwned(Index);
					if(Locked)
						DrawLockedCell(C, Button, 6.0f);
					if(Selected)
						CCNeon::DrawTube(Button, 6.0f, CCNeon::ACCENT_HI, 1.0f);
					if(C.m_pUi->DoButtonLogic(&s_aPreset[Index], 0, &Button, BUTTONFLAG_LEFT) && !Locked)
					{
						Edit.m_AvatarPreset = Index;
						Dirty = true;
					}
					if(Locked)
					{
						char aId[16], aUnlock[96];
						str_format(aId, sizeof(aId), "ca_%d", Index);
						if(const CCSeason::SItem *pItem = CCSeason::Find(aId))
						{
							C.m_pGame->m_CSeason.UnlockText(*pItem, aUnlock, sizeof(aUnlock));
							C.m_pGame->m_Tooltips.DoToolTip(&s_aPreset[Index], &Button, aUnlock);
						}
					}
				}
			}
		}
		else
		{
			C.H.Wrapped(Body, Localize("Choose a PNG below. It is shown to everybody."), 7.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		}
	}

	// ---- the banner ----
	{
		CUIRect Body = GlassCard(C, Right, Localize("Banner"));
		CUIRect Preview;
		Body.HSplitTop(std::clamp(Body.h * 0.33f, 36.0f, 64.0f), &Preview, &Body);
		Body.HSplitTop(5.0f, nullptr, &Body);
		DrawBanner(C, Edit, Preview, 6.0f);
		CCNeon::DrawTube(Preview, 6.0f, CCNeon::PRIMARY_EDGE.WithAlpha(0.45f), 0.6f);
		CUIRect Row;
		Body.HSplitTop(14.0f, &Row, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		static CButtonContainer s_aModes[3];
		const char *apModes[3] = {Localize("Colours"), Localize("Pictures"), Localize("Own picture")};
		const int NumModes = AllowUpload ? 3 : 2;
		const float Cell = Row.w / NumModes;
		for(int i = 0; i < NumModes; i++)
		{
			CUIRect Button = Row;
			Button.x = Row.x + Cell * i;
			Button.w = Cell - 3.0f;
			if(Pill(C, &s_aModes[i], Button, apModes[i], Edit.m_BannerMode == i, 7.5f))
			{
				Edit.m_BannerMode = i;
				if(i == CCClan::BANNER_UPLOAD)
					s_ImageTarget = 1;
				Dirty = true;
			}
		}
		if(Edit.m_BannerMode == CCClan::BANNER_PRESET)
		{
			static CButtonContainer s_aPreset[CCClan::NUM_BANNERS];
			for(int Line = 0; Line < 2; Line++)
			{
				CUIRect Cells;
				Body.HSplitTop(std::min(22.0f, std::max(10.0f, Body.h / 2.0f - 2.0f)), &Cells, &Body);
				Body.HSplitTop(3.0f, nullptr, &Body);
				const float CellW = Cells.w / 3.0f;
				for(int i = 0; i < 3; i++)
				{
					const int Index = Line * 3 + i;
					CUIRect Button = Cells;
					Button.x = Cells.x + CellW * i;
					Button.w = CellW - 3.0f;
					SClan Tmp;
					Tmp.m_BannerMode = CCClan::BANNER_PRESET;
					Tmp.m_BannerPreset = Index;
					const IGraphics::CTextureHandle Texture = Clan.BannerTexture(Tmp);
					const bool Selected = Edit.m_BannerPreset == Index;
					const float Hover = C.m_pUi->HoverAnim(&s_aPreset[Index]);
					if(Selected || Hover > 0.01f)
						CCNeon::Glow(Button, 5.0f, CCNeon::NEON, Selected ? 0.9f : 0.4f * Hover, IGraphics::CORNER_ALL, 1.25f, 3);
					if(Texture.IsValid() && !Texture.IsNullTexture())
						DrawTextured(C.m_pGfx, Texture, Button);
					// the last three banners are rewards of the battle pass
					const bool Locked = !C.m_pGame->m_CSeason.ClanBannerOwned(Index);
					if(Locked)
						DrawLockedCell(C, Button, 5.0f);
					if(Selected)
						CCNeon::DrawTube(Button, 5.0f, CCNeon::ACCENT_HI, 1.0f);
					if(C.m_pUi->DoButtonLogic(&s_aPreset[Index], 0, &Button, BUTTONFLAG_LEFT) && !Locked)
					{
						Edit.m_BannerPreset = Index;
						Dirty = true;
					}
					if(Locked)
					{
						char aId[16], aUnlock[96];
						str_format(aId, sizeof(aId), "cb_%d", Index);
						if(const CCSeason::SItem *pItem = CCSeason::Find(aId))
						{
							C.m_pGame->m_CSeason.UnlockText(*pItem, aUnlock, sizeof(aUnlock));
							C.m_pGame->m_Tooltips.DoToolTip(&s_aPreset[Index], &Button, aUnlock);
						}
					}
				}
			}
		}
		else if(Edit.m_BannerMode == CCClan::BANNER_COLORS || Edit.m_AvatarMode == CCClan::AVATAR_DRAWN)
		{
			// the two colours are used by the banner and by the drawn avatar
			static CButtonContainer s_aColorA[NUM_PALETTE], s_aColorB[NUM_PALETTE];
			for(int Which = 0; Which < 2; Which++)
			{
				CUIRect Label;
				Body.HSplitTop(9.0f, &Label, &Body);
				C.H.Label(Label, Which == 0 ? Localize("First colour") : Localize("Second colour"), 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
				CUIRect Swatches;
				Body.HSplitTop(12.0f, &Swatches, &Body);
				Body.HSplitTop(3.0f, nullptr, &Body);
				const float CellW = Swatches.w / NUM_PALETTE;
				for(int i = 0; i < NUM_PALETTE; i++)
				{
					CUIRect Swatch = Swatches;
					Swatch.x = Swatches.x + CellW * i;
					Swatch.w = CellW - 2.0f;
					CButtonContainer *pId = Which == 0 ? &s_aColorA[i] : &s_aColorB[i];
					const int Current = Which == 0 ? Edit.m_ColorA : Edit.m_ColorB;
					const bool Selected = (unsigned)Current == s_aPalette[i];
					const float Hover = C.m_pUi->HoverAnim(pId);
					CCNeon::DrawFramed(Swatch, CCClan::ColorOf(s_aPalette[i]), Selected ? ColorRGBA(1, 1, 1, 0.95f) : ColorRGBA(1, 1, 1, 0.12f + 0.3f * Hover), 3.0f, IGraphics::CORNER_ALL, Selected ? 1.0f : 0.5f);
					if(C.m_pUi->DoButtonLogic(pId, 0, &Swatch, BUTTONFLAG_LEFT))
					{
						(Which == 0 ? Edit.m_ColorA : Edit.m_ColorB) = (int)s_aPalette[i];
						Dirty = true;
					}
				}
			}
		}
		else
		{
			C.H.Wrapped(Body, Localize("Choose a PNG below. It is shown to everybody."), 7.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		}
	}
}

// the files of the upload folder, to take one as the avatar or the banner
void UploadPicker(const SCtx &C, const CUIRect &View, SClan &Edit, bool &Dirty)
{
	CCClan &Clan = C.Clan();
	if(time_get() - s_UploadsListed > time_freq() * 2)
	{
		Clan.ListUploads(s_vUploads);
		s_UploadsListed = time_get();
	}
	CUIRect Body = GlassCard(C, View, Localize("Your own pictures"));
	CUIRect Top, Hint;
	Body.HSplitTop(14.0f, &Top, &Body);
	Body.HSplitTop(3.0f, nullptr, &Body);
	CUIRect OpenButton, Target;
	Top.VSplitRight(96.0f, &Top, &OpenButton);
	Top.VSplitRight(4.0f, &Top, nullptr);
	static CButtonContainer s_OpenButton, s_aTarget[2], s_UseButton;
	if(TextButton(C, &s_OpenButton, OpenButton, Localize("Open the folder"), false, true, 7.5f))
		Clan.OpenUploadFolder();
	CUIRect AvatarPill, BannerPill;
	Top.VSplitMid(&AvatarPill, &BannerPill, 4.0f);
	if(Pill(C, &s_aTarget[0], AvatarPill, Localize("As avatar"), s_ImageTarget == 0, 7.5f))
		s_ImageTarget = 0;
	if(Pill(C, &s_aTarget[1], BannerPill, Localize("As banner"), s_ImageTarget == 1, 7.5f))
		s_ImageTarget = 1;
	Body.HSplitBottom(14.0f, &Body, &Hint);
	Body.HSplitBottom(3.0f, &Body, nullptr);
	{
		CUIRect Use, Error;
		Hint.VSplitRight(84.0f, &Error, &Use);
		Error.VSplitRight(4.0f, &Error, nullptr);
		const bool CanUse = s_UploadSelected >= 0 && s_UploadSelected < (int)s_vUploads.size();
		if(TextButton(C, &s_UseButton, Use, Localize("Use it"), true, CanUse, 8.0f))
		{
			std::string Hash;
			if(Clan.UploadImage(s_vUploads[s_UploadSelected].c_str(), s_ImageTarget == 1, Hash, s_aUploadError, sizeof(s_aUploadError)))
			{
				if(s_ImageTarget == 1)
				{
					Edit.m_BannerHash = Hash;
					Edit.m_BannerMode = CCClan::BANNER_UPLOAD;
				}
				else
				{
					Edit.m_AvatarHash = Hash;
					Edit.m_AvatarMode = CCClan::AVATAR_UPLOAD;
				}
				Dirty = true;
			}
		}
		if(s_aUploadError[0])
			C.H.Label(Error, s_aUploadError, 6.5f, TEXTALIGN_ML, ColorRGBA(1.0f, 0.45f, 0.45f, 1.0f));
		else
			C.H.Label(Error, s_ImageTarget == 1 ? Localize("Banner: PNG, 1024x256 is best, up to 900 KB") : Localize("Avatar: square PNG, 256x256 is best, up to 350 KB"), 6.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
	}
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 24.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aFiles[48];
	for(int i = 0; i < (int)s_vUploads.size() && i < 48; i++)
	{
		CUIRect Row;
		Body.HSplitTop(14.0f, &Row, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		const bool Selected = i == s_UploadSelected;
		const float Hover = C.m_pUi->HoverAnim(&s_aFiles[i]);
		Row.Draw(Selected ? CCNeon::ACCENT.WithAlpha(0.35f) : ColorRGBA(1, 1, 1, 0.03f + 0.05f * Hover), IGraphics::CORNER_ALL, 5.0f);
		CUIRect Icon, Name;
		Row.VSplitLeft(14.0f, &Icon, &Name);
		C.H.Icon(Icon, FontIcon::IMAGE, 7.0f, CCNeon::TEXT_SUB);
		C.H.Label(Name, s_vUploads[i].c_str(), 8.0f, TEXTALIGN_ML, CCNeon::TEXT);
		if(C.m_pUi->DoButtonLogic(&s_aFiles[i], 0, &Row, BUTTONFLAG_LEFT))
		{
			s_UploadSelected = i;
			s_aUploadError[0] = '\0';
		}
	}
	if(s_vUploads.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(40.0f, &Empty, &Body);
		C.H.Wrapped(Empty, Localize("Put PNG pictures into the folder and they appear here."), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	s_Scroll.End();
}

// ---------------------------------------------------------------------------
// no clan yet
// ---------------------------------------------------------------------------

void RenderInvites(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Invitations"), Clan.Invites().empty() ? 0.4f : 0.9f + 0.4f * std::sin(C.m_Time * 3.0f));
	if(Clan.Invites().empty())
	{
		C.H.Wrapped(Body, Localize("Nobody has invited you yet. Ask a clan leader, or look for a clan that takes everybody."), 8.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 30.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aAccept[8], s_aDecline[8];
	for(int i = 0; i < (int)Clan.Invites().size() && i < 8; i++)
	{
		const CCClan::SInvite &Invite = Clan.Invites()[i];
		CUIRect Row;
		Body.HSplitTop(28.0f, &Row, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		Row.Draw(ColorRGBA(1, 1, 1, 0.04f), IGraphics::CORNER_ALL, 6.0f);
		Row.Margin(3.0f, &Row);
		CUIRect Text, Buttons, Accept, Decline;
		Row.VSplitRight(52.0f, &Text, &Buttons);
		Buttons.VSplitMid(&Accept, &Decline, 4.0f);
		Accept.HMargin((Accept.h - 17.0f) / 2.0f, &Accept);
		Decline.HMargin((Decline.h - 17.0f) / 2.0f, &Decline);
		CUIRect Line1, Line2;
		Text.HSplitTop(Text.h * 0.55f, &Line1, &Line2);
		char aBuf[96];
		str_format(aBuf, sizeof(aBuf), "[%s] %s", Invite.m_Tag.c_str(), Invite.m_ClanName.c_str());
		C.H.Label(Line1, aBuf, 9.5f, TEXTALIGN_BL, CCNeon::TEXT);
		str_format(aBuf, sizeof(aBuf), Localize("invited by %s"), Invite.m_By.c_str());
		C.H.Label(Line2, aBuf, 7.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		Accept.w = Accept.h = 17.0f;
		Decline.w = Decline.h = 17.0f;
		Decline.x = Buttons.x + Buttons.w - 17.0f;
		Accept.x = Decline.x - 22.0f;
		if(IconButton(C, &s_aAccept[i], Accept, FontIcon::PLUS, ColorRGBA(0.3f, 0.85f, 0.45f, 1.0f)))
		{
			Clan.AcceptInvite(i);
			s_Section = SEC_MINE;
			break;
		}
		if(IconButton(C, &s_aDecline[i], Decline, FontIcon::XMARK, ColorRGBA(0.9f, 0.3f, 0.35f, 1.0f)))
		{
			Clan.DeclineInvite(i);
			break;
		}
	}
	s_Scroll.End();
}

void RenderNoClan(const SCtx &C, const CUIRect &View, int *pSection)
{
	CUIRect Left, Right;
	View.VSplitMid(&Left, &Right, 10.0f);
	{
		CUIRect Body = GlassCard(C, Left, Localize("Clans"));
		C.H.Wrapped(Body, Localize("A clan is a team of players. Everybody who plays adds experience to the clan, the clan grows in level and opens its own wardrobe, and every week the clans race for the most KoG points and the most time played."), 8.5f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
		CUIRect Buttons, Create, Find;
		Body.HSplitBottom(22.0f, &Body, &Buttons);
		Buttons.VSplitMid(&Create, &Find, 6.0f);
		static CButtonContainer s_Create, s_Find;
		if(TextButton(C, &s_Create, Create, Localize("Create a clan"), true))
			*pSection = SEC_CREATE;
		if(TextButton(C, &s_Find, Find, Localize("Find a clan"), false))
			*pSection = SEC_FIND;
	}
	RenderInvites(C, Right);
}

// ---------------------------------------------------------------------------
// the header of your clan
// ---------------------------------------------------------------------------

int RankInTop(const SCtx &C)
{
	const CCClan &Clan = C.Clan();
	int Rank = 1;
	for(const SClan &Other : Clan.Clans())
	{
		if(Other.m_Id == Clan.Own().m_Id)
			return Rank;
		Rank++;
	}
	return 0;
}

void RenderHeader(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	const SClan &Own = Clan.Own();
	CCNeon::DrawGlass(View, CCNeon::Scaled(8.0f, View), CCNeon::NEON, 0.7f, 0.74f);
	// the banner behind the card, soft
	{
		CUIRect BannerRect = View;
		BannerRect.Margin(1.0f, &BannerRect);
		SClan Soft = Own;
		DrawBanner(C, Soft, BannerRect, CCNeon::Scaled(7.0f, BannerRect));
		const ColorRGBA Veil(0.04f, 0.02f, 0.07f, 0.72f);
		BannerRect.Draw4(Veil, ColorRGBA(Veil.r, Veil.g, Veil.b, 0.35f), Veil, ColorRGBA(Veil.r, Veil.g, Veil.b, 0.35f), IGraphics::CORNER_ALL, CCNeon::Scaled(7.0f, BannerRect));
	}
	CUIRect Body, Avatar, Text, Leave;
	View.Margin(9.0f, &Body);
	Body.VSplitLeft(Body.h, &Avatar, &Text);
	Text.VSplitLeft(10.0f, nullptr, &Text);
	DrawAvatar(C, Own, Avatar);
	Text.VSplitRight(88.0f, &Text, &Leave);
	{
		CUIRect Button = Leave;
		Button.h = 18.0f;
		static CButtonContainer s_LeaveButton;
		if(TextButton(C, &s_LeaveButton, Button, Localize("Leave the clan"), false, true, 8.0f))
			Clan.Leave();
	}
	CUIRect Line;
	Text.HSplitTop(Text.h * 0.34f, &Line, &Text);
	{
		char aBuf[96];
		str_format(aBuf, sizeof(aBuf), "[%s] %s", Own.m_Tag.c_str(), Own.m_Name.c_str());
		CUIRect NameRect = Line, Crown;
		NameRect.VSplitRight(14.0f, &NameRect, &Crown);
		// the width of the name decides where the crown goes
		const float NameW = std::min(NameRect.w, C.m_pText->TextWidth(15.0f, aBuf, -1, -1.0f));
		C.H.Label(Line, aBuf, 15.0f, TEXTALIGN_BL, CCNeon::TEXT);
		CUIRect CrownRect = Line;
		CrownRect.x = Line.x + NameW + 6.0f;
		CrownRect.w = 12.0f;
		CrownRect.y = Line.y + Line.h - 14.0f;
		CrownRect.h = 12.0f;
		DrawCrownMark(C, CrownRect, RankColor(CCClan::RANK_LEADER));
	}
	Text.HSplitTop(Text.h * 0.30f, &Line, &Text);
	C.H.Label(Line, Own.m_Desc.empty() ? Localize("No description yet") : Own.m_Desc.c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
	// the numbers
	{
		const int TopRank = RankInTop(C);
		char aMembers[48], aLevel[48], aTrophy[48], aRank[48];
		str_format(aMembers, sizeof(aMembers), "%d / %d", (int)std::max<size_t>(Clan.Members().size(), (size_t)Own.m_Members), CCClan::MAX_MEMBERS);
		str_format(aLevel, sizeof(aLevel), "%d", Clan.Level());
		str_format(aTrophy, sizeof(aTrophy), "%d", Own.m_Trophies);
		if(TopRank > 0)
			str_format(aRank, sizeof(aRank), "#%d", TopRank);
		else
			str_copy(aRank, "-");
		const char *apValues[4] = {aMembers, aLevel, aTrophy, aRank};
		const char *apLabels[4] = {Localize("Members"), Localize("Level"), Localize("Trophies"), Localize("Rating")};
		const float Cell = std::min(Text.w / 4.0f, 90.0f);
		for(int i = 0; i < 4; i++)
		{
			CUIRect Stat = Text;
			Stat.x = Text.x + Cell * i;
			Stat.w = Cell;
			CUIRect Value, Label;
			Stat.HSplitTop(Stat.h * 0.55f, &Value, &Label);
			C.H.Label(Value, apValues[i], 12.0f, TEXTALIGN_BL, i == 1 ? CCNeon::ACCENT_TEXT : CCNeon::TEXT);
			C.H.Label(Label, apLabels[i], 7.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		}
	}
}

// ---------------------------------------------------------------------------
// the tabs of your clan
// ---------------------------------------------------------------------------

void RenderStatsCard(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clan statistics"));
	// the level and the way to the next
	CUIRect LevelLine, Bar, Tiles;
	Body.HSplitTop(14.0f, &LevelLine, &Body);
	char aBuf[128];
	const int Level = Clan.Level();
	str_format(aBuf, sizeof(aBuf), Localize("Level %d"), Level);
	CUIRect LevelText, XpText;
	LevelLine.VSplitMid(&LevelText, &XpText);
	C.H.Label(LevelText, aBuf, 11.0f, TEXTALIGN_ML, CCNeon::TEXT);
	char aXp[32], aNext[32];
	FormatNumber(Clan.Own().m_Xp, aXp, sizeof(aXp));
	if(Level < CCClan::MAX_LEVEL)
	{
		FormatNumber(CCClan::XpOfLevel(Level + 1), aNext, sizeof(aNext));
		str_format(aBuf, sizeof(aBuf), "%s / %s XP", aXp, aNext);
	}
	else
		str_format(aBuf, sizeof(aBuf), Localize("%s XP, top level"), aXp);
	C.H.Label(XpText, aBuf, 7.5f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	Body.HSplitTop(4.0f, nullptr, &Body);
	Body.HSplitTop(5.0f, &Bar, &Body);
	CCNeon::DrawFramed(Bar, CCNeon::TRACK, ColorRGBA(0, 0, 0, 0), Bar.h / 2.0f);
	CUIRect Fill = Bar;
	Fill.w = std::max(Bar.h, Bar.w * Clan.LevelProgress());
	CCNeon::Glow(Fill, Fill.h / 2.0f, CCNeon::NEON, 0.9f, IGraphics::CORNER_ALL, 1.0f, 3);
	CCNeon::DrawFramed(Fill, CCNeon::ACCENT_HI, ColorRGBA(0, 0, 0, 0), Fill.h / 2.0f);
	Body.HSplitTop(8.0f, nullptr, &Body);

	int64_t WeekPoints = 0, WeekSeconds = 0;
	int Online = 0;
	for(const CCClan::SMember &Member : Clan.Members())
	{
		WeekPoints += Member.m_WeekPoints;
		WeekSeconds += Member.m_WeekSeconds;
		Online += Clan.IsOnline(Member) ? 1 : 0;
	}
	Body.HSplitTop(std::min(Body.h, 34.0f), &Tiles, &Body);
	char aTime[32], aPoints[32], aOnline[16];
	CCPlaytime::FormatTime(WeekSeconds, aTime, sizeof(aTime));
	FormatNumber(WeekPoints, aPoints, sizeof(aPoints));
	str_format(aOnline, sizeof(aOnline), "%d", Online);
	const char *apValues[3] = {aPoints, aTime, aOnline};
	const char *apLabels[3] = {Localize("Points this week"), Localize("Time this week"), Localize("Online now")};
	const float Cell = Tiles.w / 3.0f;
	for(int i = 0; i < 3; i++)
	{
		CUIRect Tile = Tiles;
		Tile.x = Tiles.x + Cell * i;
		Tile.w = Cell - 4.0f;
		CCNeon::DrawFramed(Tile, CCNeon::INPUT, CCNeon::LINE, 6.0f);
		CUIRect Value, Label;
		Tile.Margin(4.0f, &Tile);
		Tile.HSplitTop(Tile.h * 0.55f, &Value, &Label);
		C.H.Label(Value, apValues[i], 11.0f, TEXTALIGN_BL, i == 2 ? ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f) : CCNeon::TEXT);
		C.H.Label(Label, apLabels[i], 6.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
	}
}

void RenderInfoCard(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clan information"));
	const bool CanEdit = Clan.CanEditLook();
	CUIRect Row, Label, Field;
	const auto Line = [&](const char *pLabel, CLineInput &Input, const char *pHint, float Height) {
		Body.HSplitTop(Height, &Row, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		Row.VSplitLeft(Row.w * 0.30f, &Label, &Field);
		C.H.Label(Label, pLabel, 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
		InputBox(C, Input, Field, pHint);
	};
	Body.HSplitTop(14.0f, &Row, &Body);
	Body.HSplitTop(4.0f, nullptr, &Body);
	Row.VSplitLeft(Row.w * 0.30f, &Label, &Field);
	C.H.Label(Label, Localize("Name"), 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
	C.H.Label(Field, Clan.Own().m_Name.c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
	if(CanEdit)
	{
		Line(Localize("Tag"), s_EditTagInput, Localize("Tag"), 14.0f);
		Line(Localize("Description"), s_EditDescInput, Localize("What is your clan about?"), 14.0f);
		CUIRect Save;
		Body.HSplitBottom(16.0f, &Body, &Save);
		Save.VSplitRight(110.0f, nullptr, &Save);
		static CButtonContainer s_Save;
		if(TextButton(C, &s_Save, Save, Localize("Save changes"), true))
		{
			s_Edit.m_Tag = s_EditTagInput.GetString();
			s_Edit.m_Desc = s_EditDescInput.GetString();
			Clan.Edit(s_Edit);
		}
	}
	else
	{
		Body.HSplitTop(14.0f, &Row, &Body);
		Row.VSplitLeft(Row.w * 0.30f, &Label, &Field);
		C.H.Label(Label, Localize("Tag"), 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
		C.H.Label(Field, Clan.Own().m_Tag.c_str(), 9.0f, TEXTALIGN_ML, CCNeon::TEXT);
		C.H.Wrapped(Body, Clan.Own().m_Desc.c_str(), 8.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
	}
}

void RenderRolesList(const SCtx &C, const CUIRect &View, bool Editable)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clan roles"));
	const char *apHelp[CCClan::NUM_RANKS] = {
		Localize("Plays for the clan and wears its wardrobe"),
		Localize("Invites, takes applications, removes members"),
		Localize("Also changes ranks and the look of the clan"),
		Localize("Everything, including the rules and the end of the clan")};
	const float RowH = std::min(26.0f, Body.h / CCClan::NUM_RANKS - 3.0f);
	for(int Rank = CCClan::RANK_LEADER; Rank >= CCClan::RANK_MEMBER; Rank--)
	{
		CUIRect Row;
		Body.HSplitTop(RowH, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		Row.Draw(ColorRGBA(1, 1, 1, 0.035f), IGraphics::CORNER_ALL, 6.0f);
		CUIRect Mark, Text;
		Row.VSplitLeft(Row.h, &Mark, &Text);
		Text.VSplitLeft(2.0f, nullptr, &Text);
		if(Rank == CCClan::RANK_LEADER || Rank == CCClan::RANK_DEPUTY)
			DrawCrownMark(C, Mark, RankColor(Rank));
		else if(Rank == CCClan::RANK_OFFICER)
			C.H.Icon(Mark, FontIcon::STAR, 8.0f, RankColor(Rank));
		else
			C.H.Icon(Mark, FontIcon::USER, 8.0f, RankColor(Rank));
		CUIRect Line1, Line2;
		Text.HSplitTop(Text.h * 0.52f, &Line1, &Line2);
		C.H.Label(Line1, Clan.RankName(Rank), 9.0f, TEXTALIGN_BL, RankColor(Rank));
		C.H.Label(Line2, apHelp[Rank], 6.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
	}
	(void)Editable;
}

void RenderMiniBanner(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clan banner"));
	CUIRect Preview, Hint;
	Body.HSplitBottom(10.0f, &Body, &Hint);
	Body.HSplitBottom(3.0f, &Body, nullptr);
	Preview = Body;
	const float Wanted = Preview.w / 4.0f;
	if(Preview.h > Wanted)
	{
		Preview.y += (Preview.h - Wanted) / 2.0f;
		Preview.h = Wanted;
	}
	DrawBanner(C, Clan.Own(), Preview, 6.0f);
	CCNeon::DrawTube(Preview, 6.0f, CCNeon::PRIMARY_EDGE.WithAlpha(0.45f), 0.6f);
	CUIRect Tag = Preview;
	char aTag[16];
	str_copy(aTag, Clan.Own().m_Tag.c_str());
	if(Clan.Own().m_BannerMode == CCClan::BANNER_COLORS)
		C.H.Label(Tag, aTag, std::clamp(Preview.h * 0.55f, 10.0f, 30.0f), TEXTALIGN_MC, ColorRGBA(1, 1, 1, 0.92f));
	C.H.Label(Hint, Localize("Change it in the tab Banner"), 6.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
}

void RenderSettingsCard(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clan settings"));
	const bool CanEdit = Clan.CanEditRules();
	const float RowH = std::min(26.0f, Body.h / 3.0f - 3.0f);
	static CButtonContainer s_Open, s_Auto, s_Tag;
	CUIRect Row;
	Body.HSplitTop(RowH, &Row, &Body);
	Body.HSplitTop(3.0f, nullptr, &Body);
	if(ToggleRow(C, &s_Open, Row, Localize("Open clan"), Localize("Players can apply"), Clan.Own().m_Open, CanEdit))
	{
		s_Edit.m_Open = !Clan.Own().m_Open;
		SClan Changed = Clan.Own();
		Changed.m_Open = s_Edit.m_Open;
		Clan.Edit(Changed);
	}
	Body.HSplitTop(RowH, &Row, &Body);
	Body.HSplitTop(3.0f, nullptr, &Body);
	if(ToggleRow(C, &s_Auto, Row, Localize("Accept applications at once"), Localize("Players join without waiting"), Clan.Own().m_AutoAccept, CanEdit && Clan.Own().m_Open))
	{
		SClan Changed = Clan.Own();
		Changed.m_AutoAccept = !Clan.Own().m_AutoAccept;
		Clan.Edit(Changed);
	}
	Body.HSplitTop(RowH, &Row, &Body);
	if(ToggleRow(C, &s_Tag, Row, Localize("Clan tag in the game"), Localize("Others see the tag as your clan name"), g_Config.m_CcClanTag != 0))
		g_Config.m_CcClanTag = g_Config.m_CcClanTag ? 0 : 1;
}

void RenderOverview(const SCtx &C, const CUIRect &View)
{
	CUIRect Top, Bottom;
	const float RowGap = 8.0f;
	View.HSplitTop((View.h - RowGap) * 0.5f, &Top, &Bottom);
	Bottom.HSplitTop(RowGap, nullptr, &Bottom);
	CUIRect A, B, D;
	const float Col = (Top.w - 16.0f) / 3.0f;
	Top.VSplitLeft(Col, &A, &Top);
	Top.VSplitLeft(8.0f, nullptr, &Top);
	Top.VSplitLeft(Col, &B, &D);
	D.VSplitLeft(8.0f, nullptr, &D);
	RenderMiniBanner(C, A);
	RenderInfoCard(C, B);
	RenderRolesList(C, D, false);
	CUIRect E, F;
	Bottom.VSplitLeft(Col, &E, &F);
	F.VSplitLeft(8.0f, nullptr, &F);
	RenderSettingsCard(C, E);
	RenderStatsCard(C, F);
}

// ---- members ----

void RenderFriendsInvite(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CCLobby &Lobby = C.m_pGame->m_CLobby;
	CUIRect Body = GlassCard(C, View, Localize("Invite a player"));
	const bool Can = Clan.CanInvite();
	CUIRect InputRow, Input, Send;
	Body.HSplitTop(16.0f, &InputRow, &Body);
	Body.HSplitTop(5.0f, nullptr, &Body);
	InputRow.VSplitRight(46.0f, &Input, &Send);
	Input.VSplitRight(4.0f, &Input, nullptr);
	InputBox(C, s_InviteInput, Input, Localize("Nickname"));
	static CButtonContainer s_InviteButton;
	const bool Typed = s_InviteInput.GetString()[0] != '\0';
	bool Go = TextButton(C, &s_InviteButton, Send, Localize("Invite"), true, Can && Typed, 8.0f);
	if(Can && Typed && s_InviteInput.IsActive() && C.m_pUi->ConsumeHotkey(CUi::HOTKEY_ENTER))
		Go = true;
	if(Go)
	{
		Clan.InviteName(s_InviteInput.GetString());
		s_InviteInput.Clear();
	}
	CUIRect Label;
	Body.HSplitTop(10.0f, &Label, &Body);
	C.H.Label(Label, Localize("Or pick a friend"), 7.0f, TEXTALIGN_ML, CCNeon::TEXT_DIM);

	// friends first (online ones on top), then the other players who are online
	struct SRow
	{
		std::string m_Name;
		bool m_Online;
		bool m_Friend;
	};
	std::vector<SRow> vRows;
	IFriends *pFriends = C.m_pGame->Friends();
	for(int i = 0; i < pFriends->NumFriends(); i++)
	{
		const CFriendInfo *pFriend = pFriends->GetFriend(i);
		if(pFriend->m_aName[0])
			vRows.push_back({pFriend->m_aName, Lobby.IsOnline(pFriend->m_aName), true});
	}
	for(const std::string &Name : Lobby.OnlineNames())
	{
		const bool Known = std::any_of(vRows.begin(), vRows.end(), [&](const SRow &Row) { return Row.m_Name == Name; });
		if(!Known)
			vRows.push_back({Name, true, false});
	}
	std::stable_sort(vRows.begin(), vRows.end(), [](const SRow &A, const SRow &B) {
		const int RankA = A.m_Online ? (A.m_Friend ? 0 : 1) : 2;
		const int RankB = B.m_Online ? (B.m_Friend ? 0 : 1) : 2;
		return RankA < RankB;
	});
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 28.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aButtons[96];
	for(size_t i = 0; i < vRows.size() && i < 96; i++)
	{
		const SRow &Entry = vRows[i];
		CUIRect Row;
		Body.HSplitTop(17.0f, &Row, &Body);
		Body.HSplitTop(2.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		const bool InClanAlready = std::any_of(Clan.Members().begin(), Clan.Members().end(), [&](const CCClan::SMember &Member) { return Member.m_Name == Entry.m_Name; });
		const bool Invited = Clan.InvitedRecently(Entry.m_Name.c_str());
		const bool Possible = Can && !InClanAlready && !Invited;
		const float Hover = C.m_pUi->HoverAnim(&s_aButtons[i]);
		Row.Draw(ColorRGBA(1, 1, 1, 0.03f + 0.04f * Hover), IGraphics::CORNER_ALL, 5.0f);
		CUIRect Dot, Name, Action;
		Row.VSplitLeft(12.0f, &Dot, &Name);
		Name.VSplitRight(44.0f, &Name, &Action);
		const vec2 DotCenter(Dot.x + 6.0f, Dot.y + Dot.h / 2.0f);
		CCCosmetics::DrawEllipse(C.m_pGfx, DotCenter, vec2(2.4f, 2.4f), 0.0f, Entry.m_Online ? ColorRGBA(0.32f, 0.92f, 0.45f, 1.0f) : ColorRGBA(0.5f, 0.46f, 0.55f, 1.0f));
		C.H.Label(Name, Entry.m_Name.c_str(), 8.5f, TEXTALIGN_ML, Entry.m_Online ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		const char *pText = InClanAlready ? Localize("In the clan") : (Invited ? Localize("Invited") : Localize("Invite"));
		if(Possible)
		{
			if(TextButton(C, &s_aButtons[i], Action, pText, false, true, 7.0f))
				Clan.InviteName(Entry.m_Name.c_str());
		}
		else
			C.H.Label(Action, pText, 7.0f, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}
	s_Scroll.End();
}

void RenderApplications(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	char aTitle[64];
	str_format(aTitle, sizeof(aTitle), "%s (%d)", Localize("Applications"), (int)Clan.Applications().size());
	CUIRect Body = GlassCard(C, View, aTitle, Clan.Applications().empty() ? 0.4f : 1.0f);
	if(!Clan.CanInvite())
	{
		C.H.Wrapped(Body, Localize("Officers and higher take applications."), 7.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	if(Clan.Applications().empty())
	{
		C.H.Wrapped(Body, Clan.Own().m_Open ? Localize("No applications right now.") : Localize("The clan is closed, nobody can apply."), 7.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 28.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aAccept[30], s_aReject[30];
	for(int i = 0; i < (int)Clan.Applications().size() && i < 30; i++)
	{
		const CCClan::SApplication &App = Clan.Applications()[i];
		CUIRect Row;
		Body.HSplitTop(20.0f, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		Row.Draw(ColorRGBA(1, 1, 1, 0.04f), IGraphics::CORNER_ALL, 5.0f);
		Row.VMargin(4.0f, &Row);
		CUIRect Name, Buttons, Accept, Reject;
		Row.VSplitRight(44.0f, &Name, &Buttons);
		Buttons.VSplitMid(&Accept, &Reject, 4.0f);
		Accept.HMargin((Accept.h - 15.0f) / 2.0f, &Accept);
		Reject.HMargin((Reject.h - 15.0f) / 2.0f, &Reject);
		Accept.w = Accept.h = 15.0f;
		Reject.w = Reject.h = 15.0f;
		Reject.x = Buttons.x + Buttons.w - 15.0f;
		Accept.x = Reject.x - 19.0f;
		C.H.Label(Name, App.m_Name.c_str(), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
		if(IconButton(C, &s_aAccept[i], Accept, FontIcon::PLUS, ColorRGBA(0.3f, 0.85f, 0.45f, 1.0f)))
		{
			Clan.AcceptApplication(i);
			break;
		}
		if(IconButton(C, &s_aReject[i], Reject, FontIcon::XMARK, ColorRGBA(0.9f, 0.3f, 0.35f, 1.0f)))
		{
			Clan.RejectApplication(i);
			break;
		}
	}
	s_Scroll.End();
}

void RenderMembers(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Left, Right;
	View.VSplitRight(std::clamp(View.w * 0.34f, 170.0f, 250.0f), &Left, &Right);
	Left.VSplitRight(8.0f, &Left, nullptr);
	{
		CUIRect Top, Bottom;
		Right.HSplitMid(&Top, &Bottom, 8.0f);
		RenderFriendsInvite(C, Top);
		RenderApplications(C, Bottom);
	}
	char aTitle[64];
	str_format(aTitle, sizeof(aTitle), "%s (%d)", Localize("Members"), (int)Clan.Members().size());
	CUIRect Body = GlassCard(C, Left, aTitle);
	// the head of the table
	CUIRect Head;
	Body.HSplitTop(10.0f, &Head, &Body);
	const float ColW = 52.0f;
	{
		CUIRect Actions, Xp, Time, Points;
		Head.VSplitRight(66.0f, &Head, &Actions);
		Head.VSplitRight(ColW, &Head, &Xp);
		Head.VSplitRight(ColW, &Head, &Time);
		Head.VSplitRight(ColW - 14.0f, &Head, &Points);
		C.H.Label(Head, Localize("Player"), 6.5f, TEXTALIGN_ML, CCNeon::TEXT_DIM);
		C.H.Label(Points, Localize("Points"), 6.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		C.H.Label(Time, Localize("Time"), 6.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		C.H.Label(Xp, Localize("Given XP"), 6.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	Body.HSplitTop(2.0f, nullptr, &Body);
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 30.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aUp[CCClan::MAX_MEMBERS], s_aDown[CCClan::MAX_MEMBERS], s_aKick[CCClan::MAX_MEMBERS], s_aLead[CCClan::MAX_MEMBERS], s_aRow[CCClan::MAX_MEMBERS];
	// copies, because a click changes the list
	const std::vector<CCClan::SMember> vMembers = Clan.Members();
	for(int i = 0; i < (int)vMembers.size() && i < CCClan::MAX_MEMBERS; i++)
	{
		const CCClan::SMember &Member = vMembers[i];
		CUIRect Row;
		Body.HSplitTop(24.0f, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		const bool Me = Member.m_Name == std::string(g_Config.m_PlayerName);
		const float Hover = C.m_pUi->HoverAnim(&s_aRow[i]);
		Row.Draw(Me ? CCNeon::ACCENT.WithAlpha(0.14f) : ColorRGBA(1, 1, 1, 0.035f + 0.04f * Hover), IGraphics::CORNER_ALL, 6.0f);
		Row.VMargin(4.0f, &Row);
		CUIRect Actions, Xp, Time, Points, Info;
		Row.VSplitRight(66.0f, &Row, &Actions);
		Row.VSplitRight(ColW, &Row, &Xp);
		Row.VSplitRight(ColW, &Row, &Time);
		Row.VSplitRight(ColW - 14.0f, &Row, &Points);
		// who: a dot for the online state, the name, the rank under it
		CUIRect Dot;
		Row.VSplitLeft(10.0f, &Dot, &Info);
		const bool Online = Clan.IsOnline(Member);
		CCCosmetics::DrawEllipse(C.m_pGfx, vec2(Dot.x + 5.0f, Dot.y + Dot.h / 2.0f), vec2(2.6f, 2.6f), 0.0f, Online ? ColorRGBA(0.32f, 0.92f, 0.45f, 1.0f) : ColorRGBA(0.5f, 0.46f, 0.55f, 1.0f));
		CUIRect Line1, Line2;
		Info.HSplitTop(Info.h * 0.55f, &Line1, &Line2);
		C.H.Label(Line1, Member.m_Name.c_str(), 9.0f, TEXTALIGN_BL, CCNeon::TEXT);
		C.H.Label(Line2, Clan.RankName(Member.m_Rank), 6.5f, TEXTALIGN_TL, RankColor(Member.m_Rank));
		char aBuf[32];
		FormatNumber(Member.m_WeekPoints, aBuf, sizeof(aBuf));
		C.H.Label(Points, aBuf, 8.0f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
		CCPlaytime::FormatTime(Member.m_WeekSeconds, aBuf, sizeof(aBuf));
		C.H.Label(Time, aBuf, 8.0f, TEXTALIGN_MC, CCNeon::TEXT_SUB);
		FormatNumber(Member.m_Xp, aBuf, sizeof(aBuf));
		C.H.Label(Xp, aBuf, 8.0f, TEXTALIGN_MC, CCNeon::TEXT_SUB);

		// up, down, remove, make leader
		const float Size = 12.0f;
		CUIRect Button = Actions;
		Button.w = Size;
		Button.h = Size;
		Button.y = Actions.y + (Actions.h - Size) / 2.0f;
		Button.x = Actions.x + Actions.w - Size;
		const int Up = Clan.NextRankUp(Member), Down = Clan.NextRankDown(Member);
		if(Clan.CanKick(Member))
		{
			if(IconButton(C, &s_aKick[i], Button, FontIcon::XMARK, ColorRGBA(0.9f, 0.3f, 0.35f, 1.0f)))
			{
				Clan.Kick(Member);
				break;
			}
			Button.x -= Size + 3.0f;
		}
		else
			Button.x -= 0.0f;
		if(Up >= 0)
		{
			if(IconButton(C, &s_aUp[i], Button, FontIcon::CHEVRON_UP, ColorRGBA(0.3f, 0.85f, 0.45f, 1.0f)))
			{
				Clan.SetRank(Member, Up);
				break;
			}
			Button.x -= Size + 3.0f;
		}
		if(Down >= 0)
		{
			if(IconButton(C, &s_aDown[i], Button, FontIcon::CHEVRON_DOWN, ColorRGBA(0.95f, 0.65f, 0.25f, 1.0f)))
			{
				Clan.SetRank(Member, Down);
				break;
			}
			Button.x -= Size + 3.0f;
		}
		if(Clan.OwnRank() >= CCClan::RANK_LEADER && Member.m_Rank == CCClan::RANK_DEPUTY)
		{
			if(IconButton(C, &s_aLead[i], Button, FontIcon::STAR, ColorRGBA(1.0f, 0.78f, 0.32f, 1.0f)))
			{
				Clan.TransferLeader(Member);
				break;
			}
		}
	}
	s_Scroll.End();
}

// ---- roles ----

void RenderRoles(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Left, Right;
	View.VSplitMid(&Left, &Right, 8.0f);
	RenderRolesList(C, Left, false);
	CUIRect Body = GlassCard(C, Right, Localize("Rename the roles"));
	const bool CanEdit = Clan.CanEditRules();
	if(s_RolesFor != Clan.Own().m_Id + "|" + Clan.Own().m_RoleNames)
	{
		for(int Rank = 0; Rank < CCClan::NUM_RANKS; Rank++)
			s_aRoleInputs[Rank].Set(Clan.RankName(Rank));
		s_RolesFor = Clan.Own().m_Id + "|" + Clan.Own().m_RoleNames;
	}
	for(int Rank = CCClan::RANK_LEADER; Rank >= CCClan::RANK_MEMBER; Rank--)
	{
		CUIRect Row, Label, Field;
		Body.HSplitTop(15.0f, &Row, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		Row.VSplitLeft(Row.w * 0.34f, &Label, &Field);
		C.H.Label(Label, CCClan::DefaultRankName(Rank), 8.0f, TEXTALIGN_ML, RankColor(Rank));
		if(CanEdit)
			InputBox(C, s_aRoleInputs[Rank], Field, CCClan::DefaultRankName(Rank));
		else
			C.H.Label(Field, Clan.RankName(Rank), 8.5f, TEXTALIGN_ML, CCNeon::TEXT);
	}
	if(!CanEdit)
	{
		C.H.Wrapped(Body, Localize("Only the leader can rename the roles."), 7.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	CUIRect Buttons, Save, Reset;
	Body.HSplitTop(4.0f, nullptr, &Body);
	Body.HSplitTop(16.0f, &Buttons, &Body);
	Buttons.VSplitMid(&Reset, &Save, 6.0f);
	static CButtonContainer s_Save, s_Reset;
	if(TextButton(C, &s_Save, Save, Localize("Save names"), true))
	{
		std::string Names;
		bool Valid = true;
		for(int Rank = CCClan::RANK_LEADER; Rank >= CCClan::RANK_MEMBER; Rank--)
		{
			std::string Part = s_aRoleInputs[Rank].GetString();
			if(Part.empty() || Part.find('|') != std::string::npos || Part.find('"') != std::string::npos || Part.find('\\') != std::string::npos)
				Valid = false;
			Names += (Names.empty() ? "" : "|") + Part;
		}
		if(Valid)
		{
			SClan Changed = Clan.Own();
			Changed.m_RoleNames = Names;
			Clan.Edit(Changed);
		}
	}
	if(TextButton(C, &s_Reset, Reset, Localize("Default names"), false))
	{
		std::string Names;
		for(int Rank = CCClan::RANK_LEADER; Rank >= CCClan::RANK_MEMBER; Rank--)
			Names += (Names.empty() ? "" : "|") + std::string(CCClan::DefaultRankName(Rank));
		SClan Changed = Clan.Own();
		Changed.m_RoleNames = Names;
		Clan.Edit(Changed);
	}
}

// ---- banner and avatar of your clan ----

void RenderBannerTab(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	if(!Clan.CanEditLook())
	{
		CUIRect Body = GlassCard(C, View, Localize("Banner and avatar"));
		C.H.Wrapped(Body, Localize("Deputies and the leader change the look of the clan."), 8.5f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	CUIRect Top, Bottom, SaveRow;
	View.HSplitBottom(18.0f, &Top, &SaveRow);
	Top.HSplitBottom(6.0f, &Top, nullptr);
	Top.HSplitTop(Top.h * 0.60f, &Top, &Bottom);
	Bottom.HSplitTop(6.0f, nullptr, &Bottom);
	LookEditor(C, Top, s_Edit, s_EditDirty, true);
	UploadPicker(C, Bottom, s_Edit, s_EditDirty);
	CUIRect Save;
	SaveRow.VSplitRight(120.0f, &SaveRow, &Save);
	static CButtonContainer s_Save, s_Undo;
	CUIRect Undo;
	SaveRow.VSplitRight(110.0f, nullptr, &Undo);
	if(TextButton(C, &s_Save, Save, Localize("Save the look"), true, s_EditDirty))
	{
		if(s_Edit.m_AvatarMode == CCClan::AVATAR_UPLOAD && s_Edit.m_AvatarHash.empty())
			s_Edit.m_AvatarMode = CCClan::AVATAR_DRAWN;
		if(s_Edit.m_BannerMode == CCClan::BANNER_UPLOAD && s_Edit.m_BannerHash.empty())
			s_Edit.m_BannerMode = CCClan::BANNER_COLORS;
		s_Edit.m_Tag = Clan.Own().m_Tag;
		s_Edit.m_Desc = Clan.Own().m_Desc;
		Clan.Edit(s_Edit);
		s_EditDirty = false;
	}
	if(TextButton(C, &s_Undo, Undo, Localize("Undo"), false, s_EditDirty))
	{
		CopyLook(s_Edit, Clan.Own());
		s_EditDirty = false;
	}
}

// ---- settings ----

void RenderSettingsTab(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Left, Right;
	View.VSplitMid(&Left, &Right, 8.0f);
	RenderSettingsCard(C, Left);
	CUIRect Body = GlassCard(C, Right, Localize("Danger zone"));
	const bool Leader = Clan.OwnRank() >= CCClan::RANK_LEADER;
	C.H.Wrapped(Body, Leader ? Localize("The leader can end the clan. Everybody is removed and the clan disappears from the list. To keep the clan, give the leadership to somebody in the tab Members first.") : Localize("You can leave the clan with the button at the top. Your experience stays with the clan."), 8.0f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
	if(Leader)
	{
		CUIRect Button;
		Body.HSplitBottom(18.0f, &Body, &Button);
		static CButtonContainer s_Disband;
		if(s_DisbandAsked && time_get() - s_DisbandTime > time_freq() * 6)
			s_DisbandAsked = false;
		if(TextButton(C, &s_Disband, Button, s_DisbandAsked ? Localize("Really end the clan? Click again") : Localize("End the clan"), s_DisbandAsked, true, 8.5f))
		{
			if(s_DisbandAsked)
			{
				Clan.Disband();
				s_DisbandAsked = false;
				s_Section = SEC_MINE;
			}
			else
			{
				s_DisbandAsked = true;
				s_DisbandTime = time_get();
			}
		}
	}
}

// ---- wardrobe ----

void RenderWardrobe(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CCSeason &Season = C.m_pGame->m_CSeason;
	CUIRect Body = GlassCard(C, View, Localize("Clan wardrobe"));
	// the way to the next piece
	{
		CUIRect Line;
		Body.HSplitTop(12.0f, &Line, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		const CCSeason::SItem *pNext = nullptr;
		for(int i = 0; i < CCSeason::NumItems(); i++)
		{
			const CCSeason::SItem &Item = CCSeason::ItemAt(i);
			if(Item.m_ClanLevel > Clan.Level() && (!pNext || Item.m_ClanLevel < pNext->m_ClanLevel))
				pNext = &Item;
		}
		char aBuf[160];
		if(pNext)
			str_format(aBuf, sizeof(aBuf), Localize("Clan level %d. The next piece, %s, opens at level %d."), Clan.Level(), Localize(pNext->m_pName), pNext->m_ClanLevel);
		else
			str_format(aBuf, sizeof(aBuf), Localize("Clan level %d. Win tournaments for the trophy pieces."), Clan.Level());
		C.H.Label(Line, aBuf, 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
	}
	std::vector<const CCSeason::SItem *> vItems;
	for(int i = 0; i < CCSeason::NumItems(); i++)
		if(CCSeason::IsClanItem(CCSeason::ItemAt(i)))
			vItems.push_back(&CCSeason::ItemAt(i));
	std::stable_sort(vItems.begin(), vItems.end(), [](const CCSeason::SItem *A, const CCSeason::SItem *B) {
		if(A->m_Cat != B->m_Cat)
			return A->m_Cat < B->m_Cat;
		return A->m_ClanLevel + A->m_ClanTrophies * 100 < B->m_ClanLevel + B->m_ClanTrophies * 100;
	});
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 60.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aTiles[40];
	const float TileW = std::clamp(Body.w / 6.0f - 6.0f, 74.0f, 120.0f);
	const float TileH = TileW * 1.15f;
	const int PerRow = std::max(1, (int)((Body.w + 6.0f) / (TileW + 6.0f)));
	for(size_t Start = 0; Start < vItems.size(); Start += PerRow)
	{
		CUIRect Row;
		Body.HSplitTop(TileH, &Row, &Body);
		Body.HSplitTop(6.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		for(int k = 0; k < PerRow && Start + k < vItems.size(); k++)
		{
			const CCSeason::SItem &Item = *vItems[Start + k];
			const size_t Index = Start + k;
			CUIRect Tile = Row;
			Tile.x = Row.x + (TileW + 6.0f) * k;
			Tile.w = TileW;
			const bool Owned = Season.Owned(Item);
			const bool Worn = str_comp(Season.Equipped(Item.m_Cat), Item.m_pId) == 0;
			const float Hover = Index < 40 ? C.m_pUi->HoverAnim(&s_aTiles[Index]) : 0.0f;
			const ColorRGBA Rarity = CCSeason::RarityColor(Item.m_Rarity);
			CCNeon::DrawGlass(Tile, CCNeon::Scaled(7.0f, Tile), Worn ? CCNeon::NEON : Rarity, (Worn ? 1.0f : 0.25f) + 0.8f * Hover, Owned ? 0.78f : 0.6f);
			CUIRect Inner, Icon, Name, Req;
			Tile.Margin(5.0f, &Inner);
			Inner.HSplitBottom(9.0f, &Inner, &Req);
			Inner.HSplitBottom(11.0f, &Inner, &Name);
			Icon = Inner;
			CcDrawItemIcon(C.m_pGfx, C.m_pGame, C.H, Item, Icon, C.m_Time, !Owned);
			C.H.Label(Name, Localize(Item.m_pName), 7.5f, TEXTALIGN_MC, Owned ? CCNeon::TEXT : CCNeon::TEXT_SUB);
			char aReq[64];
			if(Worn)
				str_copy(aReq, Localize("Worn"));
			else if(Owned)
				str_copy(aReq, Localize("Click to wear"));
			else
				Season.UnlockText(Item, aReq, sizeof(aReq));
			C.H.Label(Req, aReq, 6.0f, TEXTALIGN_MC, Worn ? CCNeon::ACCENT_TEXT : (Owned ? ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f) : CCNeon::TEXT_DIM));
			if(Index < 40 && C.m_pUi->DoButtonLogic(&s_aTiles[Index], 0, &Tile, BUTTONFLAG_LEFT) && Owned)
				Season.Equip(Item.m_Cat, Worn ? CCSeason::DefaultItem(Item.m_Cat) : Item.m_pId);
		}
	}
	s_Scroll.End();
}

// ---------------------------------------------------------------------------
// my clan: header, tabs and the page of the tab
// ---------------------------------------------------------------------------

void RenderMine(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	if(!Clan.InClan())
	{
		RenderNoClan(C, View, &s_Section);
		return;
	}
	if(!Clan.HaveCard())
	{
		CUIRect Body = GlassCard(C, View, Localize("Clan"));
		C.H.Label(Body, Localize("Loading the clan..."), 10.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		return;
	}
	// what is edited belongs to the clan that is open
	if(s_EditFor != Clan.Own().m_Id)
	{
		s_Edit = Clan.Own();
		s_EditFor = Clan.Own().m_Id;
		s_EditDirty = false;
		s_EditTagInput.Set(Clan.Own().m_Tag.c_str());
		s_EditDescInput.Set(Clan.Own().m_Desc.c_str());
		s_Tab = TAB_OVERVIEW;
		s_RolesFor.clear();
	}
	else if(!s_EditDirty)
	{
		// the card changed from outside (somebody else edited it)
		CopyLook(s_Edit, Clan.Own());
	}

	CUIRect Header, Rest, Tabs, Page;
	View.HSplitTop(std::clamp(View.h * 0.25f, 74.0f, 96.0f), &Header, &Rest);
	Rest.HSplitTop(8.0f, nullptr, &Rest);
	Rest.HSplitTop(18.0f, &Tabs, &Page);
	Page.HSplitTop(8.0f, nullptr, &Page);
	RenderHeader(C, Header);

	// the tabs
	{
		const char *apTabs[NUM_TABS] = {Localize("Overview"), Localize("Members"), Localize("Roles"), Localize("Banner"), Localize("Settings"), Localize("Wardrobe")};
		static CButtonContainer s_aTabs[NUM_TABS];
		const float TabW = std::min(86.0f, Tabs.w / NUM_TABS - 4.0f);
		for(int i = 0; i < NUM_TABS; i++)
		{
			CUIRect Tab = Tabs;
			Tab.x = Tabs.x + (TabW + 4.0f) * i;
			Tab.w = TabW;
			char aLabel[48];
			if(i == TAB_MEMBERS && Clan.CanInvite() && !Clan.Applications().empty())
				str_format(aLabel, sizeof(aLabel), "%s (%d)", apTabs[i], (int)Clan.Applications().size());
			else
				str_copy(aLabel, apTabs[i]);
			if(Pill(C, &s_aTabs[i], Tab, aLabel, s_Tab == i))
				s_Tab = i;
		}
	}
	switch(s_Tab)
	{
	case TAB_MEMBERS: RenderMembers(C, Page); break;
	case TAB_ROLES: RenderRoles(C, Page); break;
	case TAB_BANNER: RenderBannerTab(C, Page); break;
	case TAB_SETTINGS: RenderSettingsTab(C, Page); break;
	case TAB_WARDROBE: RenderWardrobe(C, Page); break;
	default: RenderOverview(C, Page); break;
	}
}

// ---------------------------------------------------------------------------
// create
// ---------------------------------------------------------------------------

void RenderCreate(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	if(Clan.InClan())
	{
		CUIRect Body = GlassCard(C, View, Localize("Create a clan"));
		C.H.Wrapped(Body, Localize("You are in a clan already. Leave it first to start another."), 9.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		return;
	}
	CUIRect Left, Right;
	View.VSplitLeft(std::clamp(View.w * 0.36f, 190.0f, 280.0f), &Left, &Right);
	Right.VSplitLeft(8.0f, nullptr, &Right);
	{
		CUIRect Body = GlassCard(C, Left, Localize("New clan"));
		CUIRect Row, Label, Field;
		const auto Line = [&](const char *pLabel, CLineInput &Input, const char *pHint, float Height) {
			Body.HSplitTop(Height, &Row, &Body);
			Body.HSplitTop(5.0f, nullptr, &Body);
			Row.VSplitLeft(Row.w * 0.30f, &Label, &Field);
			C.H.Label(Label, pLabel, 8.0f, TEXTALIGN_ML, CCNeon::TEXT_SUB);
			InputBox(C, Input, Field, pHint);
		};
		Line(Localize("Name"), s_NameInput, Localize("Clan name"), 15.0f);
		Line(Localize("Tag"), s_TagInput, Localize("2 to 5 letters"), 15.0f);
		Line(Localize("Description"), s_DescInput, Localize("What is your clan about?"), 15.0f);
		static CButtonContainer s_Open, s_Auto;
		Body.HSplitTop(24.0f, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		if(ToggleRow(C, &s_Open, Row, Localize("Open clan"), Localize("Players can apply"), s_Draft.m_Open))
			s_Draft.m_Open = !s_Draft.m_Open;
		Body.HSplitTop(24.0f, &Row, &Body);
		if(ToggleRow(C, &s_Auto, Row, Localize("Accept applications at once"), Localize("Players join without waiting"), s_Draft.m_AutoAccept, s_Draft.m_Open))
			s_Draft.m_AutoAccept = !s_Draft.m_AutoAccept;
		CUIRect Create, Hint;
		Body.HSplitBottom(18.0f, &Body, &Create);
		Body.HSplitBottom(3.0f, &Body, &Hint);
		static CButtonContainer s_Create;
		const bool Valid = s_NameInput.GetString()[0] && s_TagInput.GetString()[0];
		if(TextButton(C, &s_Create, Create, Localize("Create the clan"), true, Valid && Clan.Ready(), 9.0f))
		{
			s_Draft.m_Name = s_NameInput.GetString();
			s_Draft.m_Tag = s_TagInput.GetString();
			s_Draft.m_Desc = s_DescInput.GetString();
			Clan.Create(s_Draft);
		}
		C.H.Wrapped(Body, Localize("The name cannot be changed later. Everybody can find the clan by it."), 7.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
	}
	{
		// the live preview on the top, the editor below
		CUIRect Top, Bottom;
		Right.HSplitTop(Right.h * 0.26f, &Top, &Bottom);
		Bottom.HSplitTop(8.0f, nullptr, &Bottom);
		CCNeon::DrawGlass(Top, CCNeon::Scaled(8.0f, Top), CCNeon::NEON, 0.6f, 0.74f);
		CUIRect Inner;
		Top.Margin(1.0f, &Inner);
		DrawBanner(C, s_Draft, Inner, CCNeon::Scaled(7.0f, Inner));
		const ColorRGBA Veil(0.04f, 0.02f, 0.07f, 0.55f);
		Inner.Draw(Veil, IGraphics::CORNER_ALL, CCNeon::Scaled(7.0f, Inner));
		CUIRect Body, Avatar, Text;
		Top.Margin(9.0f, &Body);
		Body.VSplitLeft(Body.h, &Avatar, &Text);
		Text.VSplitLeft(10.0f, nullptr, &Text);
		DrawAvatar(C, s_Draft, Avatar);
		char aBuf[96];
		str_format(aBuf, sizeof(aBuf), "[%s] %s", s_TagInput.GetString()[0] ? s_TagInput.GetString() : "TAG", s_NameInput.GetString()[0] ? s_NameInput.GetString() : Localize("Your clan"));
		CUIRect Line1, Line2;
		Text.HSplitTop(Text.h * 0.5f, &Line1, &Line2);
		C.H.Label(Line1, aBuf, 14.0f, TEXTALIGN_BL, CCNeon::TEXT);
		C.H.Label(Line2, s_DescInput.GetString()[0] ? s_DescInput.GetString() : Localize("This is how your clan looks in the list"), 8.0f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
		bool Dirty = false;
		LookEditor(C, Bottom, s_Draft, Dirty, false);
		// own pictures are chosen after the clan exists (the picker is in the tab Banner)
		if(s_Draft.m_AvatarMode == CCClan::AVATAR_UPLOAD)
			s_Draft.m_AvatarMode = CCClan::AVATAR_DRAWN;
		if(s_Draft.m_BannerMode == CCClan::BANNER_UPLOAD)
			s_Draft.m_BannerMode = CCClan::BANNER_COLORS;
	}
}

// ---------------------------------------------------------------------------
// find
// ---------------------------------------------------------------------------

void RenderFind(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Find a clan"));
	CUIRect SearchRow;
	Body.HSplitTop(16.0f, &SearchRow, &Body);
	Body.HSplitTop(6.0f, nullptr, &Body);
	InputBox(C, s_SearchInput, SearchRow, Localize("Search by name or tag"));
	if(!Clan.ClansLoaded())
	{
		C.H.Label(Body, Localize("Loading the clans..."), 10.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		return;
	}
	std::vector<const SClan *> vClans;
	for(const SClan &Other : Clan.Clans())
		if(!s_SearchInput.GetString()[0] || str_find_nocase(Other.m_Name.c_str(), s_SearchInput.GetString()) || str_find_nocase(Other.m_Tag.c_str(), s_SearchInput.GetString()))
			vClans.push_back(&Other);
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 36.0f;
	s_Scroll.Begin(&Body, &Params);
	static CButtonContainer s_aApply[200];
	for(size_t i = 0; i < vClans.size() && i < 200; i++)
	{
		const SClan &Other = *vClans[i];
		CUIRect Row;
		Body.HSplitTop(32.0f, &Row, &Body);
		Body.HSplitTop(4.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		const bool Mine = Clan.InClan() && Clan.Own().m_Id == Other.m_Id;
		Row.Draw(Mine ? CCNeon::ACCENT.WithAlpha(0.14f) : ColorRGBA(1, 1, 1, 0.04f), IGraphics::CORNER_ALL, 7.0f);
		CUIRect Inner;
		Row.Margin(3.0f, &Inner);
		CUIRect Avatar, Text, Action, Stats;
		Inner.VSplitLeft(Inner.h, &Avatar, &Text);
		Text.VSplitLeft(7.0f, nullptr, &Text);
		DrawAvatar(C, Other, Avatar);
		Text.VSplitRight(76.0f, &Text, &Action);
		Text.VSplitRight(std::min(120.0f, Text.w * 0.4f), &Text, &Stats);
		CUIRect Line1, Line2;
		Text.HSplitTop(Text.h * 0.55f, &Line1, &Line2);
		char aBuf[160];
		str_format(aBuf, sizeof(aBuf), "[%s] %s", Other.m_Tag.c_str(), Other.m_Name.c_str());
		C.H.Label(Line1, aBuf, 10.0f, TEXTALIGN_BL, CCNeon::TEXT);
		C.H.Label(Line2, Other.m_Desc.empty() ? Localize("No description") : Other.m_Desc.c_str(), 7.0f, TEXTALIGN_TL, CCNeon::TEXT_DIM);
		str_format(aBuf, sizeof(aBuf), Localize("Level %d"), CCClan::LevelOfXp(Other.m_Xp));
		CUIRect StatLine1, StatLine2;
		Stats.HSplitTop(Stats.h * 0.5f, &StatLine1, &StatLine2);
		C.H.Label(StatLine1, aBuf, 8.5f, TEXTALIGN_MR, CCNeon::ACCENT_TEXT);
		str_format(aBuf, sizeof(aBuf), "%d / %d", Other.m_Members, CCClan::MAX_MEMBERS);
		C.H.Label(StatLine2, aBuf, 7.5f, TEXTALIGN_MR, CCNeon::TEXT_SUB);

		Action.HMargin((Action.h - 16.0f) / 2.0f, &Action);
		if(Mine)
			C.H.Label(Action, Localize("Your clan"), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		else if(Clan.InClan())
			C.H.Label(Action, "", 7.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		else if(Other.m_Members >= CCClan::MAX_MEMBERS)
			C.H.Label(Action, Localize("Full"), 7.5f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		else if(!Other.m_Open)
			C.H.Label(Action, Localize("Invite only"), 7.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		else if(Clan.Applied(Other.m_Id.c_str()))
			C.H.Label(Action, Localize("Applied"), 7.5f, TEXTALIGN_MC, CCNeon::ACCENT_TEXT);
		else if(TextButton(C, &s_aApply[i], Action, Other.m_AutoAccept ? Localize("Join") : Localize("Apply"), true, true, 8.0f))
		{
			Clan.Apply(Other);
			if(Clan.InClan())
				s_Section = SEC_MINE;
		}
	}
	if(vClans.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(40.0f, &Empty, &Body);
		C.H.Label(Empty, Localize("No clans found"), 10.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	s_Scroll.End();
}

// ---------------------------------------------------------------------------
// the top of the clans: the weekly tournament and the levels
// ---------------------------------------------------------------------------

void RenderTop(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Top, Rest;
	View.HSplitTop(52.0f, &Top, &Rest);
	Rest.HSplitTop(8.0f, nullptr, &Rest);
	// the head: the week and last week's winners
	{
		CCNeon::DrawGlass(Top, CCNeon::Scaled(8.0f, Top), CCNeon::NEON, 0.8f, 0.74f);
		CUIRect Body, Left, Right;
		Top.Margin(9.0f, &Body);
		Body.VSplitMid(&Left, &Right);
		CUIRect Line;
		Left.HSplitTop(11.0f, &Line, &Left);
		C.H.Label(Line, CCStyle::Upper(Localize("Weekly tournament")).c_str(), 8.5f, TEXTALIGN_ML, CCNeon::ACCENT_TEXT);
		char aSpan[48], aBuf[160];
		FormatSpan(Clan.SecondsToWeekEnd(), aSpan, sizeof(aSpan));
		str_format(aBuf, sizeof(aBuf), Localize("Ends in %s. The most KoG points and the most time played win a trophy."), aSpan);
		Left.HSplitTop(3.0f, nullptr, &Left);
		C.H.Wrapped(Left, aBuf, 7.5f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
		CUIRect Winner1, Winner2;
		Right.HSplitMid(&Winner1, &Winner2);
		const CCClan::SBoardRow &WinnerPoints = Clan.LastWinner(CCClan::BOARD_POINTS);
		const CCClan::SBoardRow &WinnerTime = Clan.LastWinner(CCClan::BOARD_TIME);
		str_format(aBuf, sizeof(aBuf), Localize("Last week, points: %s"), WinnerPoints.m_Id.empty() ? "-" : WinnerPoints.m_Name.c_str());
		C.H.Label(Winner1, aBuf, 8.0f, TEXTALIGN_MR, CCNeon::TEXT);
		str_format(aBuf, sizeof(aBuf), Localize("Last week, time: %s"), WinnerTime.m_Id.empty() ? "-" : WinnerTime.m_Name.c_str());
		C.H.Label(Winner2, aBuf, 8.0f, TEXTALIGN_MR, CCNeon::TEXT);
	}
	CUIRect Body = GlassCard(C, Rest, "");
	CUIRect Pills;
	Body.HSplitTop(14.0f, &Pills, &Body);
	Body.HSplitTop(6.0f, nullptr, &Body);
	{
		const char *apTops[NUM_TOPS] = {Localize("Points this week"), Localize("Time this week"), Localize("Clan level")};
		static CButtonContainer s_aTops[NUM_TOPS];
		const float W = std::min(110.0f, Pills.w / NUM_TOPS - 4.0f);
		for(int i = 0; i < NUM_TOPS; i++)
		{
			CUIRect Pill_ = Pills;
			Pill_.x = Pills.x + (W + 4.0f) * i;
			Pill_.w = W;
			if(Pill(C, &s_aTops[i], Pill_, apTops[i], s_Top == i, 8.0f))
				s_Top = i;
		}
	}
	struct SRow
	{
		std::string m_Id, m_Name, m_Tag;
		int64_t m_Value;
		char m_aText[40];
		int m_Members;
	};
	std::vector<SRow> vRows;
	if(s_Top == TOP_LEVEL)
	{
		for(const SClan &Other : Clan.Clans())
		{
			SRow Row{Other.m_Id, Other.m_Name, Other.m_Tag, Other.m_Xp, "", Other.m_Members};
			str_format(Row.m_aText, sizeof(Row.m_aText), Localize("Level %d"), CCClan::LevelOfXp(Other.m_Xp));
			vRows.push_back(Row);
		}
	}
	else
	{
		for(const CCClan::SBoardRow &Entry : Clan.Board(s_Top == TOP_POINTS ? CCClan::BOARD_POINTS : CCClan::BOARD_TIME))
		{
			SRow Row{Entry.m_Id, Entry.m_Name, Entry.m_Tag, s_Top == TOP_POINTS ? Entry.m_Points : Entry.m_Seconds, "", Entry.m_Members};
			if(s_Top == TOP_POINTS)
				FormatNumber(Entry.m_Points, Row.m_aText, sizeof(Row.m_aText));
			else
				CCPlaytime::FormatTime(Entry.m_Seconds, Row.m_aText, sizeof(Row.m_aText));
			vRows.push_back(Row);
		}
	}
	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 36.0f;
	s_Scroll.Begin(&Body, &Params);
	for(size_t i = 0; i < vRows.size(); i++)
	{
		const SRow &Entry = vRows[i];
		CUIRect Row;
		Body.HSplitTop(24.0f, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		if(!s_Scroll.AddRect(Row))
			continue;
		const bool Mine = Clan.InClan() && Clan.Own().m_Id == Entry.m_Id;
		Row.Draw(Mine ? CCNeon::ACCENT.WithAlpha(0.16f) : ColorRGBA(1, 1, 1, 0.035f), IGraphics::CORNER_ALL, 6.0f);
		CUIRect Inner, Rank, Chip, Value;
		Row.Margin(2.0f, &Inner);
		Inner.VSplitLeft(24.0f, &Rank, &Inner);
		Inner.VSplitRight(76.0f, &Inner, &Value);
		char aBuf[32];
		str_format(aBuf, sizeof(aBuf), "%d", (int)i + 1);
		C.H.Label(Rank, aBuf, 10.0f, TEXTALIGN_MC, i < 3 ? ColorRGBA(1.0f, 0.78f, 0.32f, 1.0f) : CCNeon::TEXT_DIM);
		SClan Shown;
		if(const SClan *pKnown = Clan.FindClan(Entry.m_Id.c_str()))
			Shown = *pKnown;
		else
		{
			Shown.m_Name = Entry.m_Name;
			Shown.m_Tag = Entry.m_Tag;
		}
		ClanChip(C, Shown, Inner, 9.5f, CCNeon::TEXT);
		C.H.Label(Value, Entry.m_aText, 9.0f, TEXTALIGN_MR, CCNeon::ACCENT_TEXT);
	}
	if(vRows.empty())
	{
		CUIRect Empty;
		Body.HSplitTop(40.0f, &Empty, &Body);
		C.H.Wrapped(Empty, s_Top == TOP_LEVEL ? Localize("No clans yet. Be the first!") : Localize("Nobody has played for a clan this week yet."), 9.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
	}
	s_Scroll.End();
}

// ---------------------------------------------------------------------------
// the side bar and the page
// ---------------------------------------------------------------------------

void RenderSidebar(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	CUIRect Body = GlassCard(C, View, Localize("Clans"));
	const char *apNames[NUM_SECS] = {Clan.InClan() ? Localize("My clan") : Localize("Invitations"), Localize("Create a clan"), Localize("Find a clan"), Localize("Top of the clans")};
	const char *apIcons[NUM_SECS] = {FontIcon::HOUSE, FontIcon::PLUS, FontIcon::MAGNIFYING_GLASS, FontIcon::STAR};
	static CButtonContainer s_aButtons[NUM_SECS];
	for(int i = 0; i < NUM_SECS; i++)
	{
		CUIRect Row;
		Body.HSplitTop(24.0f, &Row, &Body);
		Body.HSplitTop(3.0f, nullptr, &Body);
		const bool Selected = s_Section == i;
		const float Hover = C.m_pUi->HoverAnim(&s_aButtons[i]);
		if(Selected)
			CCNeon::DrawPrimary(Row, Hover > 0.01f, C.m_pUi->CheckActiveItem(&s_aButtons[i]), IGraphics::CORNER_ALL, 6.0f);
		else if(Hover > 0.01f)
			Row.Draw(ColorRGBA(1, 1, 1, 0.06f * Hover), IGraphics::CORNER_ALL, 6.0f);
		CUIRect Icon, Name;
		Row.VSplitLeft(22.0f, &Icon, &Name);
		C.H.Icon(Icon, apIcons[i], 8.5f, Selected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		C.H.Label(Name, apNames[i], 8.5f, TEXTALIGN_ML, Selected ? CCNeon::TEXT : CCNeon::TEXT_SUB);
		if(i == SEC_MINE && !Clan.InClan() && !Clan.Invites().empty())
		{
			CUIRect Badge = Row;
			Badge.VSplitRight(14.0f, nullptr, &Badge);
			Badge.HMargin((Badge.h - 12.0f) / 2.0f, &Badge);
			Badge.w = 12.0f;
			CCCosmetics::DrawEllipse(C.m_pGfx, vec2(Badge.x + 6.0f, Badge.y + 6.0f), vec2(6.0f, 6.0f), 0.0f, CCNeon::ACCENT);
			char aNum[8];
			str_format(aNum, sizeof(aNum), "%d", (int)Clan.Invites().size());
			C.H.Label(Badge, aNum, 7.0f, TEXTALIGN_MC, CCNeon::TEXT);
		}
		if(C.m_pUi->DoButtonLogic(&s_aButtons[i], 0, &Row, BUTTONFLAG_LEFT))
			s_Section = i;
	}
}

void RenderClansPage(const SCtx &C, const CUIRect &View)
{
	CCClan &Clan = C.Clan();
	Clan.PageIsOpen();
	C.m_pGame->m_CLobby.PageIsOpen();

	if(!Clan.Enabled())
	{
		CUIRect Body = GlassCard(C, View, Localize("Clans"));
		C.H.Wrapped(Body, Localize("Clans need the lobby and the sharing of your presence. Turn them on to see and join clans."), 9.5f, TEXTALIGN_TL, CCNeon::TEXT_SUB);
		CUIRect Button;
		Body.HSplitBottom(20.0f, &Body, &Button);
		Button.VSplitLeft(150.0f, &Button, nullptr);
		static CButtonContainer s_Enable;
		if(TextButton(C, &s_Enable, Button, Localize("Turn on clans"), true))
		{
			g_Config.m_CcClans = 1;
			g_Config.m_CcLobby = 1;
			g_Config.m_CcSharePresence = 1;
		}
		return;
	}

	CUIRect Side, Main;
	View.VSplitLeft(std::clamp(View.w * 0.19f, 112.0f, 150.0f), &Side, &Main);
	Main.VSplitLeft(10.0f, nullptr, &Main);
	RenderSidebar(C, Side);

	if(!Clan.Ready())
	{
		CUIRect Body = GlassCard(C, Main, Localize("Clans"));
		C.H.Label(Body, Localize("Connecting to the clan service..."), 10.0f, TEXTALIGN_MC, CCNeon::TEXT_DIM);
		return;
	}
	switch(s_Section)
	{
	case SEC_CREATE: RenderCreate(C, Main); break;
	case SEC_FIND: RenderFind(C, Main); break;
	case SEC_TOP: RenderTop(C, Main); break;
	default: RenderMine(C, Main); break;
	}

	// what just happened, on the top of the page
	const float Alpha = Clan.StatusAlpha();
	if(Alpha > 0.0f)
	{
		const ColorRGBA Color = Clan.StatusIsError() ? ColorRGBA(1.0f, 0.4f, 0.45f, 1.0f) : ColorRGBA(0.38f, 0.92f, 0.5f, 1.0f);
		const float W = std::min(Main.w - 20.0f, C.m_pText->TextWidth(9.0f, Clan.Status(), -1, -1.0f) + 28.0f);
		CUIRect Toast;
		Toast.w = W;
		Toast.h = 18.0f;
		Toast.x = Main.x + (Main.w - W) / 2.0f;
		Toast.y = Main.y + Main.h - 26.0f;
		CCNeon::DrawFramed(Toast, ColorRGBA(0.06f, 0.035f, 0.09f, 0.95f * Alpha), Color.WithAlpha(0.7f * Alpha), 9.0f);
		C.H.Label(Toast, Clan.Status(), 9.0f, TEXTALIGN_MC, Color.WithAlpha(Alpha));
	}
}

} // namespace

void CMenus::RenderCcClans(CUIRect View)
{
	const SCtx Context{Ui(), Graphics(), TextRender(), GameClient(), CCHubUi(Ui(), TextRender(), Graphics()), CcMenuTime()};
	RenderClansPage(Context, View);
}
