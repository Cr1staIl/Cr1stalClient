/* Cr1stal Client: more for the chat (wrong keyboard layout, links, emoji, stickers). Based on DDNet, see licence.txt. */
#include "cclient_chatplus.h"

#include "cclient_neon.h"

#include <base/str.h>

#include <engine/client.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/components/chat.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
	// the stickers that come with the client, the id is the name of the picture in data/cclient/stickers
	const char *const s_apStickers[] = {
		"gg", "ez", "nice", "cool", "lol", "skill_issue", "bruh", "what",
		"freeze", "one_more", "hook_pls", "wait", "lag", "rage", "sad", "f"};
	constexpr int NUM_STICKERS = (int)(sizeof(s_apStickers) / sizeof(s_apStickers[0]));
	constexpr const char *STICKER_PREFIX = "[sticker:";

	// the categories in the order of data/cclient/emoji.txt
	const char *const s_apCategories[] = {"smileys", "hands", "hearts", "game", "animals", "food"};
	constexpr int NUM_CATEGORIES = (int)(sizeof(s_apCategories) / sizeof(s_apCategories[0]));
	constexpr int MAX_RECENT = 20;

	// ----- keyboard layouts -----
	// the keys of a US keyboard and what the same keys write in the Ukrainian and the Russian layout
	// ? stays a question mark: it is the key of the comma in the other layout, but people mean the question
	constexpr const char *KEYS_LATIN = "`qwertyuiop[]asdfghjkl;'zxcvbnm,./~QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>@#$^&";
	const char *const KEYS_UKRAINIAN = "'йцукенгшщзхїфівапролджєячсмитьбю.₴ЙЦУКЕНГШЩЗХЇФІВАПРОЛДЖЄЯЧСМИТЬБЮ\"№;:?";
	const char *const KEYS_RUSSIAN = "ёйцукенгшщзхъфывапролджэячсмитьбю.ЁЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ\"№;:?";

	// short words that are fine with few vowels and must never be "fixed"
	const char *const s_apLatinWords[] = {
		"gg", "ggs", "wp", "gl", "hf", "glhf", "ty", "tyty", "thx", "thnx", "np", "pls", "plz", "brb", "afk", "wtf", "lol", "lmao",
		"xd", "xdd", "kog", "ddnet", "ok", "kk", "k", "gn", "gm", "omg", "idk", "imo", "tbh", "irl", "rn", "nvm", "bb", "cya",
		"fr", "ez", "nt", "gj", "dm", "pm", "tp", "fps", "rcon", "ns", "hm", "hmm", "mm", "sry", "srry", "mb", "my", "by", "why",
		"try", "fly", "cry", "sky", "shy", "dry", "gym", "myth", "rhythm", "lynx", "pfft", "psst", "shh", "brr", "grr", "ffs",
		"smh", "jk", "btw", "bc", "cuz", "pp", "wr", "pb", "tm", "cp", "sv", "rtx", "cfg", "hud", "ui", "dc", "ts", "twitch"};

	int DecodeTable(const char *pTable, std::vector<int> &vOut)
	{
		vOut.clear();
		const char *p = pTable;
		while(*p)
		{
			const int Cp = str_utf8_decode(&p);
			if(Cp <= 0)
				break;
			vOut.push_back(Cp);
		}
		return (int)vOut.size();
	}

	struct SLayoutTables
	{
		std::vector<int> m_vLatin, m_vUkrainian, m_vRussian;
		SLayoutTables()
		{
			DecodeTable(KEYS_LATIN, m_vLatin);
			DecodeTable(KEYS_UKRAINIAN, m_vUkrainian);
			DecodeTable(KEYS_RUSSIAN, m_vRussian);
		}
	};

	const SLayoutTables &Tables()
	{
		static const SLayoutTables s_Tables;
		return s_Tables;
	}

	int LatinToCyrillic(int Cp, bool Russian)
	{
		const SLayoutTables &T = Tables();
		const std::vector<int> &vTo = Russian ? T.m_vRussian : T.m_vUkrainian;
		for(size_t i = 0; i < T.m_vLatin.size() && i < vTo.size(); i++)
			if(T.m_vLatin[i] == Cp)
				return vTo[i];
		return 0;
	}

	int CyrillicToLatin(int Cp)
	{
		if(Cp < 0x400 || Cp > 0x4FF) // only letters, the punctuation stays as it is
			return 0;
		const SLayoutTables &T = Tables();
		for(const std::vector<int> *pFrom : {&T.m_vUkrainian, &T.m_vRussian})
			for(size_t i = 0; i < pFrom->size() && i < T.m_vLatin.size(); i++)
				if((*pFrom)[i] == Cp)
					return T.m_vLatin[i];
		return 0;
	}

	bool IsLatinLetter(int Cp) { return (Cp >= 'a' && Cp <= 'z') || (Cp >= 'A' && Cp <= 'Z'); }
	bool IsCyrillicLetter(int Cp) { return Cp >= 0x400 && Cp <= 0x4FF; }
	bool IsLatinVowel(int Cp)
	{
		const int c = Cp >= 'A' && Cp <= 'Z' ? Cp - 'A' + 'a' : Cp;
		return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u';
	}
	bool IsCyrillicVowel(int Cp)
	{
		const int c = str_utf8_tolower_codepoint(Cp);
		switch(c)
		{
		case 0x430: // а
		case 0x435: // е
		case 0x454: // є
		case 0x438: // и
		case 0x456: // і
		case 0x457: // ї
		case 0x43E: // о
		case 0x443: // у
		case 0x44E: // ю
		case 0x44F: // я
		case 0x44B: // ы
		case 0x44D: // э
		case 0x451: // ё
			return true;
		default:
			return false;
		}
	}

	bool IsEmojiCodepoint(int Cp)
	{
		return (Cp >= 0x1F000 && Cp <= 0x1FAFF) || (Cp >= 0x2600 && Cp <= 0x27BF) || (Cp >= 0x2300 && Cp <= 0x23FF) ||
		       (Cp >= 0x2B00 && Cp <= 0x2BFF) || Cp == 0xFE0F || Cp == 0x200D || (Cp >= 0x1F3FB && Cp <= 0x1F3FF);
	}

	bool IsUrlStart(const char *p)
	{
		return str_startswith_nocase(p, "https://") || str_startswith_nocase(p, "http://") || str_startswith_nocase(p, "www.");
	}

	bool IsUrlEnd(char c)
	{
		return c == '\0' || c == ' ' || c == '\t' || c == '\n' || c == '"' || c == '<' || c == '>';
	}

	// the length of the link that starts at p, without the punctuation that ends a sentence
	int UrlLength(const char *p)
	{
		int Len = 0;
		while(!IsUrlEnd(p[Len]))
			Len++;
		while(Len > 0 && (p[Len - 1] == '.' || p[Len - 1] == ',' || p[Len - 1] == '!' || p[Len - 1] == '?' || p[Len - 1] == ')' || p[Len - 1] == ':' || p[Len - 1] == ';'))
			Len--;
		return Len;
	}

	struct SToken
	{
		std::string m_Text;
		bool m_Skip = false;
		int m_Letters = 0;
		int m_SourceVowels = 0;
		int m_TargetVowels = 0;
		bool m_InnerPunct = false;
		std::string m_Converted;
	};
} // namespace

// ----- setup -----

void CCChatPlus::OnInit()
{
	LoadEmoji();
	m_vStickerTextures.clear();
	for(int i = 0; i < NUM_STICKERS; i++)
	{
		char aPath[128];
		str_format(aPath, sizeof(aPath), "cclient/stickers/%s.png", s_apStickers[i]);
		m_vStickerTextures.push_back(Graphics()->LoadTexture(aPath, IStorage::TYPE_ALL));
	}
}

void CCChatPlus::OnReset()
{
	m_Panel = PANEL_NONE;
	m_RectsValid = false;
	m_vLinkLines.clear();
	m_HoverLink = -1;
}

void CCChatPlus::LoadEmoji()
{
	m_vEmoji.clear();
	m_EmojiAtlas = Graphics()->LoadTexture("cclient/emoji.png", IStorage::TYPE_ALL);
	char *pFile = Storage()->ReadFileStr("cclient/emoji.txt", IStorage::TYPE_ALL);
	if(!pFile)
		return;
	int Columns = 16;
	char *pLine = pFile;
	while(pLine && *pLine)
	{
		char *pNext = const_cast<char *>(str_find(pLine, "\n"));
		if(pNext)
			*pNext++ = '\0';
		const int Len = str_length(pLine);
		if(Len > 0 && pLine[Len - 1] == '\r')
			pLine[Len - 1] = '\0';
		if(pLine[0] == '#')
		{
			const char *pGrid = str_find(pLine, "grid ");
			if(pGrid)
				Columns = std::max(1, str_toint(pGrid + 5));
		}
		else if(pLine[0])
		{
			const char *pSpace = str_find(pLine, " ");
			if(pSpace)
			{
				int Category = -1;
				for(int c = 0; c < NUM_CATEGORIES; c++)
					if(str_comp_num(pLine, s_apCategories[c], pSpace - pLine) == 0 && str_length(s_apCategories[c]) == pSpace - pLine)
						Category = c;
				if(Category >= 0)
				{
					SEmoji Emoji;
					str_copy(Emoji.m_aText, pSpace + 1);
					Emoji.m_Category = Category;
					m_vEmoji.push_back(Emoji);
				}
			}
		}
		pLine = pNext;
	}
	free(pFile);
	m_AtlasColumns = Columns;
	m_AtlasRows = std::max(1, ((int)m_vEmoji.size() + Columns - 1) / Columns);
}

// ----- keyboard layout -----

bool CCChatPlus::FixLayout(const char *pLine, char *pOut, int OutSize) const
{
	if(!g_Config.m_CcChatLayoutFix || !pLine || !pOut || OutSize <= 0)
		return false;
	const char *pStart = str_utf8_skip_whitespaces(pLine);
	// commands and the commands typed in the other layout are left to the chat
	if(pStart[0] == '\0' || pStart[0] == '/' || pStart[0] == '!' || pStart[0] == '.')
		return false;

	bool Russian;
	if(g_Config.m_CcChatLayoutLang == 1)
		Russian = false;
	else if(g_Config.m_CcChatLayoutLang == 2)
		Russian = true;
	else
		Russian = str_find_nocase(g_Config.m_ClLanguagefile, "russian") != nullptr;

	// split into words, keep the spaces
	std::vector<SToken> vTokens;
	std::vector<std::string> vSpaces;
	{
		const char *p = pLine;
		std::string Space;
		while(*p)
		{
			Space.clear();
			while(*p == ' ')
				Space += *p++;
			vSpaces.push_back(Space);
			if(!*p)
				break;
			SToken Token;
			while(*p && *p != ' ')
				Token.m_Text += *p++;
			vTokens.push_back(Token);
		}
	}
	if(vTokens.empty())
		return false;

	// which way: a message has to be all latin or all cyrillic
	int Latin = 0, Cyrillic = 0;
	for(const SToken &Token : vTokens)
	{
		const char *p = Token.m_Text.c_str();
		while(*p)
		{
			const int Cp = str_utf8_decode(&p);
			if(Cp <= 0)
				break;
			Latin += IsLatinLetter(Cp);
			Cyrillic += IsCyrillicLetter(Cp);
		}
	}
	if((Latin > 0) == (Cyrillic > 0))
		return false;
	const bool ToCyrillic = Latin > 0;

	int Suspicious = 0, Total = 0;
	for(SToken &Token : vTokens)
	{
		const std::string &Text = Token.m_Text;
		if(str_find(Text.c_str(), "://") || str_startswith_nocase(Text.c_str(), "www.") || str_find(Text.c_str(), "@"))
		{
			Token.m_Skip = true;
			continue;
		}
		bool HasDigit = false;
		for(char c : Text)
			HasDigit |= c >= '0' && c <= '9';
		if(HasDigit)
		{
			Token.m_Skip = true;
			continue;
		}

		// the word without the punctuation around it, to compare with names and the short words
		char aBare[128];
		{
			int b = 0, e = (int)Text.size();
			while(b < e && (Text[b] == '"' || Text[b] == '(' || Text[b] == '*'))
				b++;
			while(e > b && (Text[e - 1] == '!' || Text[e - 1] == ')' || Text[e - 1] == '*' || (ToCyrillic ? false : (Text[e - 1] == '.' || Text[e - 1] == ',' || Text[e - 1] == '?'))))
				e--;
			str_truncate(aBare, sizeof(aBare), Text.c_str() + b, e - b);
		}
		if(ToCyrillic)
		{
			char aLower[128];
			str_utf8_tolower(aBare, aLower, sizeof(aLower));
			bool Known = false;
			for(const char *pWord : s_apLatinWords)
				Known |= str_comp(aLower, pWord) == 0;
			if(Known)
			{
				Token.m_Skip = true;
				continue;
			}
		}
		bool IsName = false;
		for(const auto &Client : GameClient()->m_aClients)
			if(Client.m_Active && Client.m_aName[0] && str_utf8_comp_nocase(Client.m_aName, aBare) == 0)
				IsName = true;
		if(IsName)
		{
			Token.m_Skip = true;
			continue;
		}

		// convert the word and count its vowels before and after
		const char *p = Text.c_str();
		int Position = 0, LastLetter = -1, FirstLetter = -1;
		std::vector<int> vPunctAt;
		while(*p)
		{
			const int Cp = str_utf8_decode(&p);
			if(Cp <= 0)
				break;
			int To = ToCyrillic ? LatinToCyrillic(Cp, Russian) : CyrillicToLatin(Cp);
			const bool Letter = ToCyrillic ? IsLatinLetter(Cp) : IsCyrillicLetter(Cp);
			if(Letter)
			{
				Token.m_Letters++;
				if(FirstLetter < 0)
					FirstLetter = Position;
				LastLetter = Position;
				Token.m_SourceVowels += ToCyrillic ? IsLatinVowel(Cp) : IsCyrillicVowel(Cp);
			}
			else if(To && ToCyrillic && IsCyrillicLetter(To))
				vPunctAt.push_back(Position);
			if(To)
			{
				if(ToCyrillic ? IsCyrillicLetter(To) : IsLatinLetter(To))
					Token.m_TargetVowels += ToCyrillic ? IsCyrillicVowel(To) : IsLatinVowel(To);
			}
			else
				To = Cp;
			char aEnc[8];
			const int EncLen = str_utf8_encode(aEnc, To);
			Token.m_Converted.append(aEnc, EncLen);
			Position++;
		}
		for(int At : vPunctAt)
			if(At > FirstLetter && At < LastLetter)
				Token.m_InnerPunct = true;
		// keys like ; and , are letters in the other layout, count them too
		const int Letters = Token.m_Letters + (ToCyrillic ? (int)vPunctAt.size() : 0);
		if(Token.m_Letters == 0)
		{
			Token.m_Skip = true;
			continue;
		}
		Total += Letters;
		const float SourceRatio = Token.m_SourceVowels / (float)std::max(1, Token.m_Letters);
		const float TargetRatio = Token.m_TargetVowels / (float)std::max(1, Letters);
		bool Wrong;
		if(ToCyrillic)
			Wrong = (Letters >= 2 && SourceRatio <= 0.25f && TargetRatio >= 0.3f) || (Letters >= 3 && Token.m_InnerPunct && TargetRatio >= 0.25f);
		else
			Wrong = Letters >= 3 && SourceRatio <= 0.2f && TargetRatio >= 0.2f && TargetRatio > SourceRatio;
		if(Wrong)
			Suspicious += Letters;
	}

	if(Total == 0 || Suspicious < 4 || Suspicious < Total * 0.6f)
		return false;

	std::string Result;
	for(size_t i = 0; i < vTokens.size(); i++)
	{
		if(i < vSpaces.size())
			Result += vSpaces[i];
		Result += vTokens[i].m_Skip ? vTokens[i].m_Text : vTokens[i].m_Converted;
	}
	if(vSpaces.size() > vTokens.size())
		Result += vSpaces.back();
	if(str_comp(Result.c_str(), pLine) == 0)
		return false;
	str_copy(pOut, Result.c_str(), OutSize);
	return true;
}

// ----- lines of the chat -----

int CCChatPlus::StickerCount() { return NUM_STICKERS; }

const char *CCChatPlus::StickerId(int Index)
{
	return Index >= 0 && Index < NUM_STICKERS ? s_apStickers[Index] : "";
}

int CCChatPlus::FindSticker(const char *pText)
{
	if(!pText)
		return -1;
	const char *pFound = str_find(pText, STICKER_PREFIX);
	if(!pFound)
		return -1;
	const char *pId = pFound + str_length(STICKER_PREFIX);
	const char *pEnd = str_find(pId, "]");
	if(!pEnd)
		return -1;
	for(int i = 0; i < NUM_STICKERS; i++)
		if(str_length(s_apStickers[i]) == pEnd - pId && str_comp_num(pId, s_apStickers[i], pEnd - pId) == 0)
			return i;
	return -1;
}

std::string CCChatPlus::StripSticker(const char *pText)
{
	std::string Text = pText ? pText : "";
	const size_t Begin = Text.find(STICKER_PREFIX);
	if(Begin == std::string::npos)
		return Text;
	const size_t End = Text.find(']', Begin);
	if(End == std::string::npos)
		return Text;
	Text.erase(Begin, End - Begin + 1);
	// no double space where the sticker was
	while(Begin < Text.size() && Begin > 0 && Text[Begin] == ' ' && Text[Begin - 1] == ' ')
		Text.erase(Begin, 1);
	const size_t First = Text.find_first_not_of(' ');
	if(First == std::string::npos)
		return "";
	const size_t Last = Text.find_last_not_of(' ');
	return Text.substr(First, Last - First + 1);
}

bool CCChatPlus::FirstLink(const char *pText, char *pUrl, int UrlSize)
{
	if(!pText)
		return false;
	for(const char *p = pText; *p; p++)
	{
		if((p == pText || p[-1] == ' ' || p[-1] == '(') && IsUrlStart(p))
		{
			const int Len = UrlLength(p);
			if(Len < 8)
				continue;
			if(str_startswith_nocase(p, "www."))
			{
				char aLink[512];
				str_truncate(aLink, sizeof(aLink), p, Len);
				str_format(pUrl, UrlSize, "https://%s", aLink);
			}
			else
				str_truncate(pUrl, UrlSize, p, Len);
			return true;
		}
	}
	return false;
}

void CCChatPlus::AddMessageColors(CTextCursor &Cursor, const char *pText, ColorRGBA BaseColor) const
{
	if(!pText || (!g_Config.m_CcChatEmojiTint && !g_Config.m_CcChatLinks))
		return;
	struct SRange
	{
		int m_Begin, m_Len;
		ColorRGBA m_Color;
	};
	std::vector<SRange> vRanges;
	const ColorRGBA EmojiColor = CCNeon::ACCENT_HI.WithAlpha(BaseColor.a);
	const ColorRGBA LinkColor = CCNeon::ACCENT_TEXT.WithAlpha(BaseColor.a);
	const char *p = pText;
	while(*p)
	{
		const int Offset = p - pText;
		if(g_Config.m_CcChatLinks && (Offset == 0 || p[-1] == ' ' || p[-1] == '(') && IsUrlStart(p))
		{
			const int Len = UrlLength(p);
			if(Len >= 8)
			{
				vRanges.push_back({Offset, Len, LinkColor});
				p += std::max(1, Len);
				continue;
			}
		}
		const char *pNext = p;
		const int Cp = str_utf8_decode(&pNext);
		if(Cp <= 0)
			break;
		if(g_Config.m_CcChatEmojiTint && IsEmojiCodepoint(Cp))
		{
			const int Len = pNext - p;
			if(!vRanges.empty() && vRanges.back().m_Begin + vRanges.back().m_Len == Offset && vRanges.back().m_Color == EmojiColor)
				vRanges.back().m_Len += Len;
			else
				vRanges.push_back({Offset, Len, EmojiColor});
		}
		p = pNext;
	}
	for(const SRange &Range : vRanges)
		Cursor.m_vColorSplits.emplace_back(Cursor.m_CharCount + Range.m_Begin, Range.m_Len, Range.m_Color);
}

float CCChatPlus::StickerHeight(int Sticker, float FontSize) const
{
	if(Sticker < 0 || Sticker >= NUM_STICKERS || !g_Config.m_CcChatStickers)
		return 0.0f;
	return FontSize * 6.5f * (g_Config.m_CcChatStickerSize / 100.0f);
}

void CCChatPlus::RenderSticker(int Sticker, float X, float Y, float FontSize, float Alpha)
{
	if(Sticker < 0 || Sticker >= (int)m_vStickerTextures.size() || !g_Config.m_CcChatStickers)
		return;
	const float Size = StickerHeight(Sticker, FontSize);
	if(Size <= 0.0f || m_vStickerTextures[Sticker].IsNullTexture())
		return;
	Graphics()->TextureSet(m_vStickerTextures[Sticker]);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
	Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
	const IGraphics::CQuadItem Item(X, Y, Size, Size);
	Graphics()->QuadsDrawTL(&Item, 1);
	Graphics()->QuadsEnd();
}

// ----- input -----

bool CCChatPlus::Inside(const CUIRect &Rect, vec2 Pos)
{
	return Pos.x >= Rect.x && Pos.x <= Rect.x + Rect.w && Pos.y >= Rect.y && Pos.y <= Rect.y + Rect.h;
}

vec2 CCChatPlus::MousePos(const CChat &Chat) const
{
	return Chat.ChatMousePos();
}

void CCChatPlus::OnChatClosed()
{
	m_Panel = PANEL_NONE;
	m_RectsValid = false;
	m_vLinkLines.clear();
	m_HoverLink = -1;
	m_LayoutHint = false;
	m_aLayoutInput[0] = '\0';
}

void CCChatPlus::InsertEmoji(CChat &Chat, int Index)
{
	if(Index < 0 || Index >= (int)m_vEmoji.size())
		return;
	Chat.m_Input.Insert(m_vEmoji[Index].m_aText, Chat.m_Input.GetCursorOffset());
	RememberEmoji(Index);
}

void CCChatPlus::SendSticker(CChat &Chat, int Index)
{
	if(Index < 0 || Index >= NUM_STICKERS)
		return;
	char aLine[64];
	str_format(aLine, sizeof(aLine), "%s%s]", STICKER_PREFIX, s_apStickers[Index]);
	Chat.SendChatQueued(aLine);
	m_Panel = PANEL_NONE;
	// like after Enter: the chat closes, what you typed stays for later
	Chat.DisableMode();
	GameClient()->OnRelease();
}

void CCChatPlus::RecentEmoji(std::vector<int> &vOut) const
{
	vOut.clear();
	const char *p = g_Config.m_CcChatEmojiRecent;
	while(*p)
	{
		const int Index = str_toint(p);
		if(Index >= 0 && Index < (int)m_vEmoji.size() && std::find(vOut.begin(), vOut.end(), Index) == vOut.end())
			vOut.push_back(Index);
		const char *pComma = str_find(p, ",");
		if(!pComma)
			break;
		p = pComma + 1;
	}
}

void CCChatPlus::RememberEmoji(int Index)
{
	std::vector<int> vRecent;
	RecentEmoji(vRecent);
	vRecent.erase(std::remove(vRecent.begin(), vRecent.end(), Index), vRecent.end());
	vRecent.insert(vRecent.begin(), Index);
	if((int)vRecent.size() > MAX_RECENT)
		vRecent.resize(MAX_RECENT);
	char aBuf[sizeof(g_Config.m_CcChatEmojiRecent)] = "";
	for(size_t i = 0; i < vRecent.size(); i++)
	{
		char aNum[16];
		str_format(aNum, sizeof(aNum), i == 0 ? "%d" : ",%d", vRecent[i]);
		str_append(aBuf, aNum);
	}
	str_copy(g_Config.m_CcChatEmojiRecent, aBuf);
}

bool CCChatPlus::OnChatInput(CChat &Chat, const IInput::CEvent &Event)
{
	if(!m_RectsValid)
		return false;
	const vec2 Mouse = MousePos(Chat);
	const bool Press = (Event.m_Flags & IInput::FLAG_PRESS) != 0;

	if(m_Panel != PANEL_NONE)
	{
		if(Press && Event.m_Key == KEY_ESCAPE)
		{
			m_Panel = PANEL_NONE;
			return true;
		}
		if(Inside(m_PanelRect, Mouse) && (Event.m_Key == KEY_MOUSE_WHEEL_UP || Event.m_Key == KEY_MOUSE_WHEEL_DOWN))
		{
			if(Press)
			{
				const int Slot = m_Panel == PANEL_STICKERS ? 2 : (m_Category == 0 ? 0 : 1);
				m_aScroll[Slot] += Event.m_Key == KEY_MOUSE_WHEEL_UP ? -12.0f : 12.0f;
				m_aScroll[Slot] = std::max(0.0f, m_aScroll[Slot]);
			}
			return true;
		}
	}

	if(Event.m_Key != KEY_MOUSE_1)
		return false;
	// the release of a click we used is ours too
	if(!Press)
		return m_Panel != PANEL_NONE && Inside(m_PanelRect, Mouse);
	if(Ui()->IsPopupOpen())
		return false;

	if(g_Config.m_CcChatPickers && Inside(m_EmojiButton, Mouse))
	{
		m_Panel = m_Panel == PANEL_EMOJI ? PANEL_NONE : PANEL_EMOJI;
		m_PanelOpenTime = Client()->GlobalTime();
		return true;
	}
	if(g_Config.m_CcChatPickers && Inside(m_StickerButton, Mouse))
	{
		m_Panel = m_Panel == PANEL_STICKERS ? PANEL_NONE : PANEL_STICKERS;
		m_PanelOpenTime = Client()->GlobalTime();
		return true;
	}

	if(m_Panel != PANEL_NONE)
	{
		if(Inside(m_PanelRect, Mouse))
		{
			for(size_t i = 0; i < m_vTabRects.size(); i++)
			{
				if(Inside(m_vTabRects[i], Mouse))
				{
					m_Category = (int)i;
					m_aScroll[m_Category == 0 ? 0 : 1] = 0.0f;
					return true;
				}
			}
			if(Inside(m_GridRect, Mouse))
			{
				for(const SCell &Cell : m_vCells)
				{
					if(!Inside(Cell.m_Rect, Mouse))
						continue;
					if(m_Panel == PANEL_EMOJI)
						InsertEmoji(Chat, Cell.m_Index);
					else
						SendSticker(Chat, Cell.m_Index);
					return true;
				}
			}
			return true;
		}
		// a click somewhere else closes the panel
		m_Panel = PANEL_NONE;
		return true;
	}

	// a click on a message with a link opens it
	if(g_Config.m_CcChatLinks && Chat.m_ActionLineIndex < 0 && Chat.m_TranslateMessageHoverLine < 0 &&
		!(Chat.m_TranslateButtonRectValid && Inside(Chat.m_TranslateButtonRect, Mouse)))
	{
		for(const SLinkLine &Link : m_vLinkLines)
		{
			if(Inside(Link.m_Rect, Mouse))
			{
				Client()->ViewLink(Link.m_Url.c_str());
				return true;
			}
		}
	}
	return false;
}

void CCChatPlus::NoteLine(CChat &Chat, const char *pText, float X, float Y, float W, float H, float Alpha)
{
	if(!g_Config.m_CcChatLinks || Chat.m_Mode == CChat::MODE_NONE || Alpha <= 0.1f)
		return;
	char aUrl[512];
	if(!FirstLink(pText, aUrl, sizeof(aUrl)))
		return;
	SLinkLine Link;
	Link.m_Rect = {X, Y, W, H};
	Link.m_Url = aUrl;
	m_vLinkLines.push_back(Link);
}

void CCChatPlus::DrawIconButton(const CUIRect &Rect, const char *pIcon, bool Active, bool Hovered)
{
	const float Rounding = Rect.h * 0.3f;
	if(Active || Hovered)
	{
		const ColorRGBA Fill = Active ? CCNeon::ACCENT.WithAlpha(0.9f) : CCNeon::HOVER.WithAlpha(0.85f);
		if(Active)
			CCNeon::Glow(Rect, Rounding, CCNeon::NEON, 0.7f, IGraphics::CORNER_ALL, 0.4f, 3);
		Graphics()->DrawRect(Rect.x, Rect.y, Rect.w, Rect.h, Fill, IGraphics::CORNER_ALL, Rounding);
	}
	const float Size = Rect.h * 0.62f;
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING |
				     ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT |
				     ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
	TextRender()->TextColor(Active ? CCNeon::TEXT : (Hovered ? CCNeon::ACCENT_TEXT : ColorRGBA(1.0f, 1.0f, 1.0f, 0.8f)));
	const float TextW = TextRender()->TextWidth(Size, pIcon);
	TextRender()->Text(Rect.x + (Rect.w - TextW) / 2.0f, Rect.y + (Rect.h - Size) / 2.0f, Size, pIcon);
	TextRender()->SetRenderFlags(0);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

float CCChatPlus::RenderInputExtras(CChat &Chat, float X, float Y, float ButtonH, float InputX, float InputY, float FontSize)
{
	m_RectsValid = true;
	m_vLinkLines.clear();

	// the hint of the layout fix, worked out again only when the text changes
	const char *pInput = Chat.m_Input.GetString();
	if(str_comp(pInput, m_aLayoutInput) != 0)
	{
		str_copy(m_aLayoutInput, pInput);
		m_LayoutHint = FixLayout(pInput, m_aLayoutFixed, sizeof(m_aLayoutFixed));
	}

	float Used = 0.0f;
	if(g_Config.m_CcChatPickers)
	{
		const float Size = ButtonH;
		const float Gap = 2.0f;
		m_EmojiButton = {X, Y, Size, Size};
		m_StickerButton = {X + Size + Gap, Y, Size, Size};
		const vec2 Mouse = MousePos(Chat);
		DrawIconButton(m_EmojiButton, "\xEF\x84\x98" /* face-smile */, m_Panel == PANEL_EMOJI, Inside(m_EmojiButton, Mouse));
		DrawIconButton(m_StickerButton, "\xEF\x89\x89" /* note-sticky */, m_Panel == PANEL_STICKERS, Inside(m_StickerButton, Mouse));
		Used = Size * 2.0f + Gap;
	}
	else
	{
		m_EmojiButton = m_StickerButton = {-1000.0f, -1000.0f, 0.0f, 0.0f};
		m_Panel = PANEL_NONE;
	}

	// the panel opens above the input, its rectangle is used by the input before it is drawn
	const float Cell = FontSize * 2.3f;
	const float Pad = FontSize * 0.6f;
	const float PanelW = Cell * 10.0f + Pad * 2.0f;
	const float PanelH = FontSize * 2.6f + Cell * 6.0f + Pad * 3.0f + FontSize * 1.2f;
	m_PanelRect = {InputX, InputY - PanelH - FontSize * 0.8f, PanelW, PanelH};
	return Used;
}

void CCChatPlus::DrawPanel(CChat &Chat, const CUIRect &Panel, float FontSize)
{
	const vec2 Mouse = MousePos(Chat);
	const float Open = std::clamp((Client()->GlobalTime() - m_PanelOpenTime) / 0.14f, 0.0f, 1.0f);
	const float Ease = 1.0f - (1.0f - Open) * (1.0f - Open);
	CUIRect Rect = Panel;
	Rect.y += (1.0f - Ease) * FontSize * 1.5f;
	const float Alpha = Ease;
	const float Rounding = FontSize * 0.9f;
	const float Pad = FontSize * 0.6f;

	CCNeon::Glow(Rect, Rounding, CCNeon::NEON.WithAlpha(0.6f * Alpha), 0.8f, IGraphics::CORNER_ALL, 0.6f, 4);
	Graphics()->DrawRect(Rect.x, Rect.y, Rect.w, Rect.h, CCNeon::PANEL.WithMultipliedAlpha(Alpha), IGraphics::CORNER_ALL, Rounding);
	Graphics()->DrawRect(Rect.x, Rect.y, Rect.w, FontSize * 0.25f, CCNeon::ACCENT.WithAlpha(0.85f * Alpha), IGraphics::CORNER_T, Rounding * 0.5f);

	// tabs
	m_vTabRects.clear();
	CUIRect Tabs = {Rect.x + Pad, Rect.y + Pad, Rect.w - Pad * 2.0f, FontSize * 2.6f};
	if(m_Panel == PANEL_EMOJI)
	{
		const int NumTabs = NUM_CATEGORIES + 1;
		const float TabW = Tabs.w / NumTabs;
		for(int t = 0; t < NumTabs; t++)
		{
			CUIRect Tab = {Tabs.x + t * TabW + 1.0f, Tabs.y, TabW - 2.0f, Tabs.h};
			m_vTabRects.push_back(Tab);
			const bool Selected = m_Category == t;
			const bool Hovered = Inside(Tab, Mouse);
			if(Selected || Hovered)
				Graphics()->DrawRect(Tab.x, Tab.y, Tab.w, Tab.h, (Selected ? CCNeon::ACCENT.WithAlpha(0.35f) : CCNeon::HOVER.WithAlpha(0.7f)).WithMultipliedAlpha(Alpha), IGraphics::CORNER_ALL, FontSize * 0.6f);
			if(Selected)
				Graphics()->DrawRect(Tab.x + Tab.w * 0.25f, Tab.y + Tab.h - FontSize * 0.3f, Tab.w * 0.5f, FontSize * 0.3f, CCNeon::NEON.WithAlpha(Alpha), IGraphics::CORNER_ALL, FontSize * 0.15f);
			const float IconSize = Tab.h * 0.62f;
			if(t == 0)
			{
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				TextRender()->TextColor(ColorRGBA(1.0f, 1.0f, 1.0f, (Selected ? 1.0f : 0.7f) * Alpha));
				const char *pClock = "\xEF\x80\x97"; // clock
				const float W = TextRender()->TextWidth(IconSize * 0.85f, pClock);
				TextRender()->Text(Tab.x + (Tab.w - W) / 2.0f, Tab.y + (Tab.h - IconSize * 0.85f) / 2.0f, IconSize * 0.85f, pClock);
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
			else
			{
				int First = -1;
				for(size_t i = 0; i < m_vEmoji.size() && First < 0; i++)
					if(m_vEmoji[i].m_Category == t - 1)
						First = (int)i;
				if(First >= 0 && !m_EmojiAtlas.IsNullTexture())
				{
					const float U0 = (First % m_AtlasColumns) / (float)m_AtlasColumns, V0 = (First / m_AtlasColumns) / (float)m_AtlasRows;
					Graphics()->TextureSet(m_EmojiAtlas);
					Graphics()->QuadsBegin();
					Graphics()->SetColor(1.0f, 1.0f, 1.0f, (Selected ? 1.0f : 0.75f) * Alpha);
					Graphics()->QuadsSetSubset(U0, V0, U0 + 1.0f / m_AtlasColumns, V0 + 1.0f / m_AtlasRows);
					const IGraphics::CQuadItem Item(Tab.x + (Tab.w - IconSize) / 2.0f, Tab.y + (Tab.h - IconSize) / 2.0f, IconSize, IconSize);
					Graphics()->QuadsDrawTL(&Item, 1);
					Graphics()->QuadsEnd();
				}
			}
		}
	}
	else
	{
		TextRender()->TextColor(CCNeon::TEXT.WithAlpha(Alpha));
		TextRender()->Text(Tabs.x + FontSize * 0.3f, Tabs.y + (Tabs.h - FontSize * 1.1f) / 2.0f, FontSize * 1.1f, Localize("Stickers"));
		TextRender()->TextColor(CCNeon::TEXT_DIM.WithAlpha(Alpha));
		const char *pHint = Localize("Other clients see the name of the sticker");
		const float HintSize = FontSize * 0.75f;
		TextRender()->Text(Tabs.x + Tabs.w - TextRender()->TextWidth(HintSize, pHint), Tabs.y + (Tabs.h - HintSize) / 2.0f, HintSize, pHint);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}

	// what the grid shows
	std::vector<int> vItems;
	if(m_Panel == PANEL_EMOJI)
	{
		if(m_Category == 0)
		{
			RecentEmoji(vItems);
			if(vItems.empty()) // nothing used yet, show the faces
				for(size_t i = 0; i < m_vEmoji.size() && vItems.size() < 30; i++)
					vItems.push_back((int)i);
		}
		else
			for(size_t i = 0; i < m_vEmoji.size(); i++)
				if(m_vEmoji[i].m_Category == m_Category - 1)
					vItems.push_back((int)i);
	}
	else
		for(int i = 0; i < NUM_STICKERS; i++)
			vItems.push_back(i);

	const float FooterH = FontSize * 1.2f;
	m_GridRect = {Rect.x + Pad, Tabs.y + Tabs.h + Pad, Rect.w - Pad * 2.0f, Rect.y + Rect.h - (Tabs.y + Tabs.h + Pad) - Pad - FooterH};
	const int Columns = m_Panel == PANEL_EMOJI ? 10 : 4;
	const float Cell = m_GridRect.w / Columns;
	const int Rows = ((int)vItems.size() + Columns - 1) / Columns;
	const int Slot = m_Panel == PANEL_STICKERS ? 2 : (m_Category == 0 ? 0 : 1);
	const float MaxScroll = std::max(0.0f, Rows * Cell - m_GridRect.h);
	m_aScroll[Slot] = std::clamp(m_aScroll[Slot], 0.0f, MaxScroll);
	const float Scroll = m_aScroll[Slot];

	const float XScale = Graphics()->ScreenWidth() / (300.0f * Graphics()->ScreenAspect());
	const float YScale = Graphics()->ScreenHeight() / 300.0f;
	Graphics()->ClipEnable((int)(m_GridRect.x * XScale), (int)(m_GridRect.y * YScale), (int)(m_GridRect.w * XScale), (int)(m_GridRect.h * YScale));
	m_vCells.clear();
	for(size_t n = 0; n < vItems.size(); n++)
	{
		const int Col = (int)n % Columns, Row = (int)n / Columns;
		CUIRect CellRect = {m_GridRect.x + Col * Cell, m_GridRect.y + Row * Cell - Scroll, Cell, Cell};
		if(CellRect.y + CellRect.h < m_GridRect.y || CellRect.y > m_GridRect.y + m_GridRect.h)
			continue;
		m_vCells.push_back({CellRect, vItems[n]});
		const bool Hovered = Inside(CellRect, Mouse) && Inside(m_GridRect, Mouse);
		if(Hovered)
			Graphics()->DrawRect(CellRect.x + 0.5f, CellRect.y + 0.5f, CellRect.w - 1.0f, CellRect.h - 1.0f, CCNeon::HOVER.WithAlpha(0.9f * Alpha), IGraphics::CORNER_ALL, Cell * 0.22f);
		const float Grow = Hovered ? 1.12f : 1.0f;
		const float Inner = Cell * (m_Panel == PANEL_EMOJI ? 0.74f : 0.9f) * Grow;
		const float IX = CellRect.x + (Cell - Inner) / 2.0f, IY = CellRect.y + (Cell - Inner) / 2.0f;
		if(m_Panel == PANEL_EMOJI)
		{
			if(m_EmojiAtlas.IsNullTexture())
				continue;
			const int Index = vItems[n];
			const float U0 = (Index % m_AtlasColumns) / (float)m_AtlasColumns, V0 = (Index / m_AtlasColumns) / (float)m_AtlasRows;
			Graphics()->TextureSet(m_EmojiAtlas);
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
			Graphics()->QuadsSetSubset(U0, V0, U0 + 1.0f / m_AtlasColumns, V0 + 1.0f / m_AtlasRows);
			const IGraphics::CQuadItem Item(IX, IY, Inner, Inner);
			Graphics()->QuadsDrawTL(&Item, 1);
			Graphics()->QuadsEnd();
		}
		else if(vItems[n] < (int)m_vStickerTextures.size() && !m_vStickerTextures[vItems[n]].IsNullTexture())
		{
			Graphics()->TextureSet(m_vStickerTextures[vItems[n]]);
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
			Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
			const IGraphics::CQuadItem Item(IX, IY, Inner, Inner);
			Graphics()->QuadsDrawTL(&Item, 1);
			Graphics()->QuadsEnd();
		}
	}
	Graphics()->ClipDisable();

	// a thin scroll bar when there is more
	if(MaxScroll > 0.0f)
	{
		const float BarH = std::max(FontSize, m_GridRect.h * m_GridRect.h / (Rows * Cell));
		const float BarY = m_GridRect.y + (m_GridRect.h - BarH) * (Scroll / MaxScroll);
		Graphics()->DrawRect(Rect.x + Rect.w - Pad * 0.75f, BarY, FontSize * 0.25f, BarH, CCNeon::ACCENT_TEXT.WithAlpha(0.6f * Alpha), IGraphics::CORNER_ALL, FontSize * 0.12f);
	}

	// footer: the empty recent page and the credit of the emoji
	const float FooterY = Rect.y + Rect.h - Pad * 0.5f - FooterH;
	const float FooterSize = FontSize * 0.7f;
	TextRender()->TextColor(CCNeon::TEXT_DIM.WithAlpha(0.8f * Alpha));
	if(m_Panel == PANEL_EMOJI)
		TextRender()->Text(Rect.x + Pad, FooterY + (FooterH - FooterSize) / 2.0f, FooterSize, "Twemoji (CC-BY 4.0)");
	else
		TextRender()->Text(Rect.x + Pad, FooterY + (FooterH - FooterSize) / 2.0f, FooterSize, Localize("Click a sticker to send it"));
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CCChatPlus::RenderLinkHover(CChat &Chat, float Width, float Height)
{
	if(Chat.m_Mode == CChat::MODE_NONE)
		return;
	const float FontSize = Chat.FontSize();
	const vec2 Mouse = MousePos(Chat);

	// the hint of the layout fix above the input
	if(m_LayoutHint && m_RectsValid)
	{
		char aText[320];
		str_format(aText, sizeof(aText), "%s  ", m_aLayoutFixed);
		const char *pSub = Localize("Shift+Enter: send as typed");
		const float Size = FontSize * 0.95f;
		const float SubSize = FontSize * 0.75f;
		const float IconSize = Size;
		const float TextW = TextRender()->TextWidth(Size, aText) + TextRender()->TextWidth(SubSize, pSub);
		const float Pad = FontSize * 0.5f;
		const float Y = (m_Panel != PANEL_NONE ? m_PanelRect.y : m_PanelRect.y + m_PanelRect.h) - Size - Pad * 2.0f - FontSize * 0.4f;
		CUIRect Pill = {m_PanelRect.x, Y, IconSize + Pad * 3.0f + TextW, Size + Pad * 2.0f};
		Pill.w = std::min(Pill.w, Width - Pill.x - 4.0f);
		Graphics()->DrawRect(Pill.x, Pill.y, Pill.w, Pill.h, CCNeon::PANEL, IGraphics::CORNER_ALL, Pill.h * 0.5f);
		Graphics()->DrawRect(Pill.x, Pill.y, Pill.h, Pill.h, CCNeon::ACCENT.WithAlpha(0.9f), IGraphics::CORNER_ALL, Pill.h * 0.5f);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->TextColor(CCNeon::TEXT);
		const float KeyW = TextRender()->TextWidth(IconSize * 0.75f, FontIcon::KEYBOARD);
		TextRender()->Text(Pill.x + (Pill.h - KeyW) / 2.0f, Pill.y + (Pill.h - IconSize * 0.75f) / 2.0f, IconSize * 0.75f, FontIcon::KEYBOARD);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		const float TX = Pill.x + Pill.h + Pad;
		TextRender()->TextColor(CCNeon::ACCENT_TEXT);
		TextRender()->Text(TX, Pill.y + Pad, Size, aText);
		TextRender()->TextColor(CCNeon::TEXT_DIM);
		TextRender()->Text(TX + TextRender()->TextWidth(Size, aText), Pill.y + Pad + (Size - SubSize), SubSize, pSub);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}

	if(m_Panel != PANEL_NONE && m_RectsValid)
		DrawPanel(Chat, m_PanelRect, FontSize);

	// the address of the link under the mouse
	m_HoverLink = -1;
	if(m_Panel == PANEL_NONE)
	{
		for(size_t i = 0; i < m_vLinkLines.size(); i++)
			if(Inside(m_vLinkLines[i].m_Rect, Mouse))
				m_HoverLink = (int)i;
	}
	if(m_HoverLink >= 0)
	{
		const char *pUrl = m_vLinkLines[m_HoverLink].m_Url.c_str();
		char aShort[96];
		str_truncate(aShort, sizeof(aShort), pUrl, 80);
		if(str_length(pUrl) > 80)
			str_append(aShort, "…");
		char aText[160];
		str_format(aText, sizeof(aText), "%s  %s", Localize("Click to open"), aShort);
		const float Size = FontSize * 0.8f;
		const float Pad = FontSize * 0.45f;
		const float W = TextRender()->TextWidth(Size, aText) + Pad * 2.0f;
		float X = std::min(Mouse.x + FontSize, Width - W - 2.0f);
		float Y = std::max(2.0f, Mouse.y - Size - Pad * 3.0f);
		Graphics()->DrawRect(X, Y, W, Size + Pad * 2.0f, CCNeon::ELEVATED.WithAlpha(0.96f), IGraphics::CORNER_ALL, Pad);
		Graphics()->DrawRect(X, Y + Size + Pad * 2.0f - FontSize * 0.15f, W, FontSize * 0.15f, CCNeon::ACCENT_TEXT, IGraphics::CORNER_B, Pad);
		TextRender()->TextColor(CCNeon::TEXT);
		TextRender()->Text(X + Pad, Y + Pad, Size, aText);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	(void)Height;
}

void CCChatPlus::UnloadAll()
{
	Graphics()->UnloadTexture(&m_EmojiAtlas);
	for(auto &Texture : m_vStickerTextures)
		Graphics()->UnloadTexture(&Texture);
	m_vStickerTextures.clear();
}
