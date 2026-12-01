/* Cr1stal Client: the card of a player (banner, frame, level, KoG points). Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_PLAYERCARD_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_PLAYERCARD_H

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

class IHttpRequest;

// Every Cr1stal Client player writes his frame and banner under the hash of his name (pc/<key>), the level is
// already shared (lv/<key>). The card asks for both, and for the KoG points of the name on the KoG site,
// when you click a player in the scoreboard. Other clients get a card with the KoG points only.
class CCPlayerCard : public CComponent
{
public:
	struct SCard
	{
		int m_Level = 0; // 0 = unknown
		int m_KogPoints = -1; // -1 = unknown
		int m_KogRank = 0;
		std::string m_Frame;
		std::string m_Banner;
		bool m_KogLoading = false;
		bool m_KogMissing = false; // the KoG site has no player with this name
		bool m_CardLoaded = false;
		int64_t m_CardTime = 0;
		int64_t m_KogTime = 0;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnUpdate() override;
	void OnShutdown() override;

	// the card of a player in the game; asks for what is missing (Full: also the KoG points)
	const SCard *Get(int ClientId, bool Full);
	// the banner of a player behind his row in the scoreboard
	void RenderRowBanner(const CUIRect &Row, int ClientId, float Rounding);

private:
	enum
	{
		REQ_LEVEL = 0,
		REQ_CARD,
		REQ_KOG,
	};
	struct SRequest
	{
		std::string m_Name;
		int m_Kind;
		int m_Attempt;
		std::shared_ptr<IHttpRequest> m_pHttp;
	};

	void Ask(const std::string &Name, int Kind, int Attempt = 0);
	void Finish(SRequest &Request);
	void PublishOwn();
	SCard &Own(SCard &Out) const;
	bool IsOwnName(const char *pName) const;

	std::map<std::string, SCard> m_Cards;
	std::vector<SRequest> m_vRequests;
	SCard m_OwnCard;
	int64_t m_NextPublish = 0;
	std::string m_PublishedState;
};

#endif
