/* Cr1stal Client: the window "What's new" after an update. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_WHATSNEW_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_WHATSNEW_H

#include <game/client/component.h>
#include <game/client/ui.h>
#include <game/client/ui_rect.h>
#include <game/client/ui_scrollregion.h>

#include <string>
#include <vector>

// The news come from data/cclient/changelog.txt. After an update the window opens once in the main menu with
// the news of every version you did not see yet; it can be opened again in the settings.
class CCWhatsNew : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnRender() override;

	// 200 for 2.00, the number the news are compared with
	static int CurrentKey();
	void Open();
	// draws the window, true when it was closed
	bool RenderWindow(CUIRect Box);

private:
	struct SLine
	{
		bool m_Heading;
		std::string m_Text;
	};
	struct SVersion
	{
		int m_Key = 0;
		std::string m_Name;
		std::string m_Title;
		std::vector<SLine> m_vLines;
	};

	void Load();
	float LineHeight(const SLine &Line, float Width);

	std::vector<SVersion> m_vVersions;
	int m_ShowFrom = 0; // the news of the versions newer than this are shown
	bool m_Checked = false;
	float m_OpenTime = 0.0f;
	CScrollRegion m_ScrollRegion;
	CButtonContainer m_CloseButton;
};

#endif
