/* Cr1stal Client: the window "What's new" after an update. Based on DDNet, see licence.txt. */
#include "cclient_whatsnew.h"

#include "cclient_neon.h"

#include <base/str.h>

#include <engine/client.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/cclient_version.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

int CCWhatsNew::CurrentKey()
{
	return CCLIENT_VERSION_MAJOR * 100 + CCLIENT_VERSION_MINOR;
}

void CCWhatsNew::OnInit()
{
	Load();
}

void CCWhatsNew::Load()
{
	m_vVersions.clear();
	char *pFile = Storage()->ReadFileStr("cclient/changelog.txt", IStorage::TYPE_ALL);
	if(!pFile)
		return;
	char *pLine = pFile;
	while(pLine && *pLine)
	{
		char *pNext = const_cast<char *>(str_find(pLine, "\n"));
		if(pNext)
			*pNext++ = '\0';
		const int Len = str_length(pLine);
		if(Len > 0 && pLine[Len - 1] == '\r')
			pLine[Len - 1] = '\0';
		const char *p = str_utf8_skip_whitespaces(pLine);
		if(p[0] == '[')
		{
			// [2.00] title
			const char *pEnd = str_find(p, "]");
			if(pEnd)
			{
				SVersion Version;
				Version.m_Name.assign(p + 1, pEnd - p - 1);
				const char *pDot = str_find(Version.m_Name.c_str(), ".");
				Version.m_Key = str_toint(Version.m_Name.c_str()) * 100 + (pDot ? str_toint(pDot + 1) : 0);
				Version.m_Title = str_utf8_skip_whitespaces(pEnd + 1);
				m_vVersions.push_back(Version);
			}
		}
		else if(!m_vVersions.empty() && str_startswith(p, "## "))
			m_vVersions.back().m_vLines.push_back({true, p + 3});
		else if(!m_vVersions.empty() && str_startswith(p, "- "))
			m_vVersions.back().m_vLines.push_back({false, p + 2});
		pLine = pNext;
	}
	free(pFile);
	std::sort(m_vVersions.begin(), m_vVersions.end(), [](const SVersion &A, const SVersion &B) { return A.m_Key > B.m_Key; });
}

void CCWhatsNew::Open()
{
	// shows the news of this version (and of the ones you missed)
	m_ShowFrom = std::min(g_Config.m_CcWhatsNewSeen, CurrentKey() - 1);
	m_OpenTime = Client()->GlobalTime();
	m_ScrollRegion.ScrollRelative(CScrollRegion::SCROLLRELATIVE_UP);
	GameClient()->m_Menus.CcOpenWhatsNew();
}

void CCWhatsNew::OnRender()
{
	if(m_Checked)
		return;
	// once per start, in the main menu, when nothing else is open
	if(Client()->State() != IClient::STATE_OFFLINE || !GameClient()->m_Menus.IsActive() || !GameClient()->m_Menus.CcPopupFree())
		return;
	m_Checked = true;
	if(!g_Config.m_CcWhatsNew || g_Config.m_CcWhatsNewSeen >= CurrentKey())
		return;
	const bool HasNews = std::any_of(m_vVersions.begin(), m_vVersions.end(), [](const SVersion &Version) { return Version.m_Key > g_Config.m_CcWhatsNewSeen && Version.m_Key <= CurrentKey(); });
	if(!HasNews)
	{
		g_Config.m_CcWhatsNewSeen = CurrentKey();
		return;
	}
	Open();
}

float CCWhatsNew::LineHeight(const SLine &Line, float Width)
{
	CTextCursor Cursor;
	Cursor.m_FontSize = Line.m_Heading ? 15.0f : 12.5f;
	Cursor.m_LineWidth = Width;
	Cursor.m_Flags = 0;
	TextRender()->TextEx(&Cursor, Line.m_Text.c_str());
	return Cursor.Height();
}

bool CCWhatsNew::RenderWindow(CUIRect Box)
{
	const float Open = std::clamp((Client()->GlobalTime() - m_OpenTime) / 0.22f, 0.0f, 1.0f);
	const float Ease = 1.0f - (1.0f - Open) * (1.0f - Open) * (1.0f - Open);
	Box.y += (1.0f - Ease) * 24.0f;

	// the window
	CCNeon::Glow(Box, 14.0f, CCNeon::NEON.WithAlpha(0.8f * Ease), 1.0f, IGraphics::CORNER_ALL, 1.5f, 5);
	CCNeon::DrawFramed(Box, CCNeon::PANEL.WithAlpha(0.98f), CCNeon::PRIMARY_EDGE.WithAlpha(0.5f * Ease), 14.0f);
	CUIRect Content;
	Box.Margin(18.0f, &Content);

	// header: the title and the version
	CUIRect Header, Title, Pill, Footer, Button;
	Content.HSplitTop(34.0f, &Header, &Content);
	Content.HSplitTop(10.0f, nullptr, &Content);
	char aVersion[32];
	str_copy(aVersion, CClientVersionString());
	const float PillW = TextRender()->TextWidth(13.0f, aVersion) + 24.0f;
	Header.VSplitRight(PillW, &Title, &Pill);
	Pill.HMargin(6.0f, &Pill);
	{
		SLabelProperties Props;
		Props.SetColor(CCNeon::TEXT);
		Ui()->DoLabel(&Title, Localize("What's new"), 26.0f, TEXTALIGN_ML, Props);
	}
	CCNeon::Glow(Pill, Pill.h / 2.0f, CCNeon::NEON, 0.6f);
	CCNeon::DrawFramed(Pill, CCNeon::ACCENT, CCNeon::PRIMARY_EDGE, Pill.h / 2.0f);
	Ui()->DoLabel(&Pill, aVersion, 13.0f, TEXTALIGN_MC);
	{
		CUIRect Line;
		Content.HSplitTop(1.0f, &Line, &Content);
		Line.Draw(CCNeon::LINE, IGraphics::CORNER_NONE, 0.0f);
		Content.HSplitTop(10.0f, nullptr, &Content);
	}

	Content.HSplitBottom(30.0f, &Content, &Footer);
	Content.HSplitBottom(12.0f, &Content, nullptr);

	// the news, scrollable
	CScrollRegionParams Params;
	Params.m_ScrollUnit = 60.0f;
	Params.m_ScrollbarMargin = 4.0f;
	m_ScrollRegion.Begin(&Content, &Params);
	const float TextW = Content.w - 30.0f;
	bool Any = false;
	for(const SVersion &Version : m_vVersions)
	{
		if(Version.m_Key <= m_ShowFrom || Version.m_Key > CurrentKey())
			continue;
		Any = true;
		CUIRect Row;
		Content.HSplitTop(24.0f, &Row, &Content);
		if(m_ScrollRegion.AddRect(Row))
		{
			char aTitle[256];
			str_format(aTitle, sizeof(aTitle), "%s  %s", Version.m_Name.c_str(), Version.m_Title.c_str());
			SLabelProperties Props;
			Props.SetColor(CCNeon::ACCENT_TEXT);
			Ui()->DoLabel(&Row, aTitle, 17.0f, TEXTALIGN_ML, Props);
		}
		for(const SLine &Line : Version.m_vLines)
		{
			const float H = LineHeight(Line, TextW);
			Content.HSplitTop(Line.m_Heading ? 10.0f : 3.0f, nullptr, &Content);
			Content.HSplitTop(H, &Row, &Content);
			if(!m_ScrollRegion.AddRect(Row))
				continue;
			CUIRect Text;
			Row.VSplitLeft(Line.m_Heading ? 4.0f : 22.0f, nullptr, &Text);
			SLabelProperties Props;
			Props.m_MaxWidth = TextW;
			if(Line.m_Heading)
			{
				Props.SetColor(CCNeon::TEXT);
				Ui()->DoLabel(&Text, Line.m_Text.c_str(), 15.0f, TEXTALIGN_TL, Props);
			}
			else
			{
				// a small neon dot in front of every point
				CUIRect Dot = {Row.x + 9.0f, Row.y + 12.5f * 0.5f - 1.5f, 5.0f, 5.0f};
				Dot.Draw(CCNeon::NEON, IGraphics::CORNER_ALL, 2.5f);
				Props.SetColor(CCNeon::TEXT_SUB);
				Ui()->DoLabel(&Text, Line.m_Text.c_str(), 12.5f, TEXTALIGN_TL, Props);
			}
		}
		Content.HSplitTop(16.0f, nullptr, &Content);
	}
	if(!Any)
	{
		CUIRect Row;
		Content.HSplitTop(24.0f, &Row, &Content);
		m_ScrollRegion.AddRect(Row);
		Ui()->DoLabel(&Row, Localize("Nothing new in this version"), 13.0f, TEXTALIGN_ML);
	}
	m_ScrollRegion.End();

	// footer: show after updates, close
	CUIRect Toggle;
	Footer.VSplitRight(150.0f, &Toggle, &Button);
	if(GameClient()->m_Menus.DoButton_CheckBox(&g_Config.m_CcWhatsNew, Localize("Show after every update"), g_Config.m_CcWhatsNew, &Toggle))
		g_Config.m_CcWhatsNew ^= 1;
	if(GameClient()->m_Menus.DoButton_Menu(&m_CloseButton, Localize("Got it"), 0, &Button) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
	{
		g_Config.m_CcWhatsNewSeen = std::max(g_Config.m_CcWhatsNewSeen, CurrentKey());
		return true;
	}
	return false;
}
