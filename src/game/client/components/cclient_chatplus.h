/* Cr1stal Client: more for the chat (wrong keyboard layout, links, emoji, stickers). Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_CHATPLUS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_CHATPLUS_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>
#include <engine/input.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <string>
#include <vector>

class CChat;
class CTextCursor;

// Everything here only changes how the chat looks and what you send. A sticker is sent as the plain text
// "[sticker:id]": players of other clients read that text, Cr1stal Client players see the picture.
class CCChatPlus : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;

	// ----- keyboard layout -----
	// Writes the message as it was meant when it was typed with the wrong keyboard layout ("ghbdsn" -> "привіт",
	// "руддщ" -> "hello"). False when the message looks right or the fix is switched off.
	bool FixLayout(const char *pLine, char *pOut, int OutSize) const;

	// ----- lines of the chat -----
	static int StickerCount();
	static const char *StickerId(int Index);
	// the sticker in the message, -1 when there is none
	static int FindSticker(const char *pText);
	// the message without the sticker text
	static std::string StripSticker(const char *pText);
	// the first link in the message, false when there is none
	static bool FirstLink(const char *pText, char *pUrl, int UrlSize);
	// colours the emoji (in the colour of the client) and the links of a message that is about to be written
	void AddMessageColors(CTextCursor &Cursor, const char *pText, ColorRGBA BaseColor) const;

	// the height a sticker needs under a message, 0 when the message has none
	float StickerHeight(int Sticker, float FontSize) const;
	void RenderSticker(int Sticker, float X, float Y, float FontSize, float Alpha);

	// ----- chat input (called by the chat while it is open) -----
	bool OnChatInput(CChat &Chat, const IInput::CEvent &Event);
	// draws the emoji and sticker buttons right of X (in the space of the chat), the open panel and the hint of the
	// layout fix; returns the width the buttons need
	float RenderInputExtras(CChat &Chat, float X, float Y, float ButtonH, float InputX, float InputY, float FontSize);
	// remembers where the lines with links are drawn this frame, for clicks and the hover hint
	void NoteLine(CChat &Chat, const char *pText, float X, float Y, float W, float H, float Alpha);
	void RenderLinkHover(CChat &Chat, float Width, float Height);
	void OnChatClosed();
	bool PanelOpen() const { return m_Panel != PANEL_NONE; }

private:
	enum
	{
		PANEL_NONE = 0,
		PANEL_EMOJI,
		PANEL_STICKERS,
	};

	struct SEmoji
	{
		char m_aText[24];
		int m_Category;
	};

	struct SCell
	{
		CUIRect m_Rect;
		int m_Index;
	};

	struct SLinkLine
	{
		CUIRect m_Rect;
		std::string m_Url;
	};

	void LoadEmoji();
	void UnloadAll();
	void InsertEmoji(CChat &Chat, int Index);
	void SendSticker(CChat &Chat, int Index);
	void RememberEmoji(int Index);
	void RecentEmoji(std::vector<int> &vOut) const;
	vec2 MousePos(const CChat &Chat) const;
	void DrawPanel(CChat &Chat, const CUIRect &Panel, float FontSize);
	void DrawIconButton(const CUIRect &Rect, const char *pIcon, bool Active, bool Hovered);
	static bool Inside(const CUIRect &Rect, vec2 Pos);

	IGraphics::CTextureHandle m_EmojiAtlas;
	int m_AtlasColumns = 16;
	int m_AtlasRows = 1;
	std::vector<SEmoji> m_vEmoji;
	std::vector<IGraphics::CTextureHandle> m_vStickerTextures;

	int m_Panel = PANEL_NONE;
	int m_Category = 0; // 0 = recent, then the categories of the emoji file
	float m_aScroll[3] = {0.0f, 0.0f, 0.0f};
	float m_PanelOpenTime = 0.0f;

	// filled while drawing, read by the input of the next frame
	bool m_RectsValid = false;
	CUIRect m_EmojiButton;
	CUIRect m_StickerButton;
	CUIRect m_PanelRect;
	CUIRect m_GridRect;
	std::vector<CUIRect> m_vTabRects;
	std::vector<SCell> m_vCells;
	std::vector<SLinkLine> m_vLinkLines;
	int m_HoverLink = -1;

	// the hint of the layout fix
	char m_aLayoutInput[256] = "";
	char m_aLayoutFixed[256] = "";
	bool m_LayoutHint = false;
};

#endif
