/* Cr1stal Client: the card of a player (banner, frame, level, KoG points). Based on DDNet, see licence.txt. */
#include "cclient_playercard.h"

#include "cclient_presence.h"
#include "cclient_profile_art.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/http.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>

#include <game/client/gameclient.h>

#include <algorithm>

namespace
{
	const char *const s_apKogUrls[] = {
		"https://dev.kog.tw/players/%s",
		"https://kog.tw/players/%s",
	};
	constexpr int NUM_KOG_URLS = (int)(sizeof(s_apKogUrls) / sizeof(s_apKogUrls[0]));
	constexpr int64_t CARD_SECONDS = 5 * 60; // level, frame and banner are asked again after this
	constexpr int64_t KOG_SECONDS = 10 * 60;
	constexpr int MAX_REQUESTS = 6;

	bool ValidId(const char *pId)
	{
		if(!pId || str_length(pId) > 24)
			return false;
		for(const char *p = pId; *p; p++)
			if(!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_'))
				return false;
		return true;
	}
} // namespace

bool CCPlayerCard::IsOwnName(const char *pName) const
{
	return pName && pName[0] && (str_comp(pName, Client()->PlayerName()) == 0 || str_comp(pName, Client()->DummyName()) == 0);
}

CCPlayerCard::SCard &CCPlayerCard::Own(SCard &Out) const
{
	// your own card is known without asking anybody
	Out.m_Level = GameClient()->m_CDaily.Level();
	Out.m_Frame = GameClient()->m_CSeason.Equipped(CCSeason::CAT_FRAME);
	Out.m_Banner = GameClient()->m_CSeason.Equipped(CCSeason::CAT_BANNER);
	const CCKogStats &Kog = GameClient()->m_CKogStats;
	if(Kog.KnownForName(Client()->PlayerName()))
	{
		Out.m_KogPoints = Kog.Points();
		Out.m_KogRank = Kog.Rank();
	}
	Out.m_KogLoading = Kog.Loading();
	Out.m_KogMissing = Kog.NotFound();
	Out.m_CardLoaded = true;
	return Out;
}

const CCPlayerCard::SCard *CCPlayerCard::Get(int ClientId, bool Full)
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS || !GameClient()->m_aClients[ClientId].m_Active)
		return nullptr;
	const char *pName = GameClient()->m_aClients[ClientId].m_aName;
	if(!pName[0])
		return nullptr;
	if(IsOwnName(pName))
	{
		if(Full)
			GameClient()->m_CKogStats.Request(false);
		return &Own(m_OwnCard);
	}

	SCard &Card = m_Cards[pName];
	const int64_t Now = time_timestamp();
	const bool Crystal = GameClient()->m_CPresence.IsCrystal(ClientId);
	// only Cr1stal Client players have a frame, a banner and a level
	if(Crystal && Now - Card.m_CardTime > CARD_SECONDS)
	{
		Card.m_CardTime = Now;
		Ask(pName, REQ_CARD);
		Ask(pName, REQ_LEVEL);
	}
	if(Full && !Card.m_KogLoading && Now - Card.m_KogTime > KOG_SECONDS)
	{
		Card.m_KogTime = Now;
		Card.m_KogLoading = true;
		Ask(pName, REQ_KOG);
	}
	return &Card;
}

void CCPlayerCard::Ask(const std::string &Name, int Kind, int Attempt)
{
	if((int)m_vRequests.size() >= MAX_REQUESTS * 3)
		return;
	char aUrl[512];
	if(Kind == REQ_KOG)
	{
		char aEscaped[256];
		EscapeUrl(aEscaped, sizeof(aEscaped), Name.c_str());
		str_format(aUrl, sizeof(aUrl), s_apKogUrls[Attempt], aEscaped);
	}
	else
	{
		char aKey[17];
		CCPresence::NameKey(aKey, Name.c_str());
		str_format(aUrl, sizeof(aUrl), "%s/%s/%s.json", CCPresence::DatabaseUrl(), Kind == REQ_LEVEL ? "lv" : "pc", aKey);
	}
	SRequest Request;
	Request.m_Name = Name;
	Request.m_Kind = Kind;
	Request.m_Attempt = Attempt;
	Request.m_pHttp = HttpGet(aUrl);
	Request.m_pHttp->Timeout(CTimeout{8000, 0, 500, 5});
	Request.m_pHttp->MaxResponseSize(Kind == REQ_KOG ? 2 * 1024 * 1024 : 16 * 1024);
	Request.m_pHttp->LogProgress(HTTPLOG::NONE);
	Request.m_pHttp->FailOnErrorStatus(false);
	Http()->Run(Request.m_pHttp);
	m_vRequests.push_back(std::move(Request));
}

void CCPlayerCard::Finish(SRequest &Request)
{
	SCard &Card = m_Cards[Request.m_Name];
	const bool Ok = Request.m_pHttp->State() == EHttpState::DONE && Request.m_pHttp->StatusCode() == 200;
	if(Request.m_Kind == REQ_KOG)
	{
		bool Parsed = false;
		if(Ok)
		{
			unsigned char *pData = nullptr;
			size_t Size = 0;
			Request.m_pHttp->Result(&pData, &Size);
			if(pData && Size > 0)
			{
				const std::string Page((const char *)pData, std::min<size_t>(Size, 2 * 1024 * 1024));
				int Rank = 0, Points = 0;
				if(CCKogStats::ParsePage(Page.c_str(), &Rank, &Points))
				{
					Card.m_KogPoints = Points;
					Card.m_KogRank = Rank;
					Card.m_KogMissing = false;
					Parsed = true;
				}
			}
		}
		if(!Parsed && Request.m_Attempt + 1 < NUM_KOG_URLS)
		{
			Ask(Request.m_Name, REQ_KOG, Request.m_Attempt + 1);
			return;
		}
		Card.m_KogLoading = false;
		if(!Parsed && Card.m_KogPoints < 0)
			Card.m_KogMissing = true;
		return;
	}

	if(!Ok)
		return;
	json_value *pJson = Request.m_pHttp->ResultJson();
	if(!pJson)
		return;
	if(pJson->type == json_object)
	{
		if(Request.m_Kind == REQ_LEVEL)
		{
			const json_value *pLevel = json_object_get(pJson, "lv");
			if(pLevel && pLevel->type == json_integer)
				Card.m_Level = json_int_get(pLevel);
		}
		else
		{
			const json_value *pFrame = json_object_get(pJson, "fr");
			const json_value *pBanner = json_object_get(pJson, "bn");
			if(pFrame && pFrame->type == json_string && ValidId(json_string_get(pFrame)))
				Card.m_Frame = json_string_get(pFrame);
			if(pBanner && pBanner->type == json_string && ValidId(json_string_get(pBanner)))
				Card.m_Banner = json_string_get(pBanner);
		}
	}
	Card.m_CardLoaded = true;
	json_value_free(pJson);
}

void CCPlayerCard::PublishOwn()
{
	if(!g_Config.m_CcSharePresence || !g_Config.m_PlayerName[0])
		return;
	const char *pFrame = GameClient()->m_CSeason.Equipped(CCSeason::CAT_FRAME);
	const char *pBanner = GameClient()->m_CSeason.Equipped(CCSeason::CAT_BANNER);
	if(!ValidId(pFrame) || !ValidId(pBanner))
		return;
	char aState[128];
	str_format(aState, sizeof(aState), "%s|%s|%s", g_Config.m_PlayerName, pFrame, pBanner);
	const int64_t Now = time_get();
	// again when something changed, else every ten minutes
	if(m_PublishedState == aState && Now < m_NextPublish)
		return;
	m_PublishedState = aState;
	m_NextPublish = Now + 10 * 60 * time_freq();
	char aKey[17];
	CCPresence::NameKey(aKey, g_Config.m_PlayerName);
	char aPath[64];
	str_format(aPath, sizeof(aPath), "pc/%s", aKey);
	char aName[64], aBody[256];
	EscapeJson(aName, sizeof(aName), g_Config.m_PlayerName);
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"fr\":\"%s\",\"bn\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}", aName, pFrame, pBanner);
	GameClient()->m_CPresence.Send(aPath, "PUT", aBody);
}

void CCPlayerCard::OnUpdate()
{
	std::vector<SRequest> vDone;
	for(auto It = m_vRequests.begin(); It != m_vRequests.end();)
	{
		if(It->m_pHttp->Done())
		{
			vDone.push_back(std::move(*It));
			It = m_vRequests.erase(It);
		}
		else
			++It;
	}
	for(SRequest &Request : vDone)
		Finish(Request);

	if(m_NextPublish == 0)
		m_NextPublish = time_get() + 15 * time_freq(); // not right at the start
	else if(time_get() >= m_NextPublish || m_PublishedState.empty() == false)
		PublishOwn();
}

void CCPlayerCard::OnShutdown()
{
	for(SRequest &Request : m_vRequests)
		Request.m_pHttp->Abort();
	m_vRequests.clear();
}

void CCPlayerCard::RenderRowBanner(const CUIRect &Row, int ClientId, float Rounding)
{
	if(!g_Config.m_CcPlayerCard)
		return;
	const SCard *pCard = Get(ClientId, false);
	if(!pCard || pCard->m_Banner.empty() || pCard->m_Banner == "bn_none")
		return;
	CCProfileArt::DrawBanner(Graphics(), Ui(), Row, pCard->m_Banner.c_str(), Client()->GlobalTime(), Rounding, 0.38f);
}
