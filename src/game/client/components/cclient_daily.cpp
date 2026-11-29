/* Cr1stal Client: the map of the day and the client level. Based on DDNet, see licence.txt. */
#include "cclient_daily.h"

#include <base/hash.h>
#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/http.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/storage.h>

#include <game/client/components/cclient_playtime.h>
#include <game/client/components/cclient_presence.h>
#include <game/client/gameclient.h>

#include <algorithm>
#include <cstdlib>

static const char *const s_pListUrl = "https://cr1stal-client.web.app/assets/daily-maps.txt";
static const char *const s_pBuiltInList = "cclient/daily-maps.txt";
static const char *const s_pDailyFile = "cclient_daily.txt";

void CCDaily::NameKey(char (&aOut)[17], const char *pName)
{
	// the same key as the presence and the site use for a nickname
	char aSalted[256];
	str_format(aSalted, sizeof(aSalted), "cr1stal:%s", pName);
	const SHA256_DIGEST Digest = sha256(aSalted, str_length(aSalted));
	char aStr[SHA256_MAXSTRSIZE];
	sha256_str(Digest, aStr, sizeof(aStr));
	str_copy(aOut, aStr);
}

void CCDaily::FormatMs(int Ms, char *pBuf, int BufSize)
{
	if(Ms <= 0)
	{
		str_copy(pBuf, "-", BufSize);
		return;
	}
	const int Minutes = Ms / 60000;
	const int Seconds = (Ms / 1000) % 60;
	const int Hundredths = (Ms / 10) % 100;
	if(Minutes >= 60)
		str_format(pBuf, BufSize, "%d:%02d:%02d.%02d", Minutes / 60, Minutes % 60, Seconds, Hundredths);
	else
		str_format(pBuf, BufSize, "%d:%02d.%02d", Minutes, Seconds, Hundredths);
}

void CCDaily::OnInit()
{
	Load();
	LoadBuiltInList();
	Choose();
}

// the same list as on the site comes with the client, so the map of the day is there even when the site cannot be reached
void CCDaily::LoadBuiltInList()
{
	char *pFile = Storage()->ReadFileStr(s_pBuiltInList, IStorage::TYPE_ALL);
	if(!pFile)
		return;
	std::vector<CCDailyPick::SCategory> vList = CCDailyPick::ParseList(std::string(pFile, std::min<size_t>(str_length(pFile), 1024 * 1024)));
	free(pFile);
	if(!vList.empty())
		m_vList = std::move(vList);
}

int CCDaily::SecondsLeft() const
{
	const int64_t Now = time_timestamp();
	return (int)(86400 - ((Now % 86400) + 86400) % 86400);
}

void CCDaily::Choose()
{
	if(m_vList.empty())
		return;
	CCDailyPick::SMap Map;
	std::string Day;
	m_HasMap = CCDailyPick::Pick(m_vList, time_timestamp(), Map, Day);
	if(m_HasMap && Day != m_Day)
	{
		m_Map = Map;
		m_Day = Day;
		// a new day: a new table
		m_vTable.clear();
		m_TableAt = 0;
	}
}

void CCDaily::ReadList()
{
	if(!m_pList || !m_pList->Done())
		return;
	if(m_pList->State() == EHttpState::DONE && m_pList->StatusCode() == 200)
	{
		unsigned char *pData = nullptr;
		size_t Size = 0;
		m_pList->Result(&pData, &Size);
		if(pData && Size > 0)
		{
			std::vector<CCDailyPick::SCategory> vList = CCDailyPick::ParseList(std::string((const char *)pData, std::min<size_t>(Size, 1024 * 1024)));
			if(!vList.empty())
			{
				m_vList = std::move(vList);
				m_SiteList = true;
				m_Day.clear();
				Choose();
			}
		}
	}
	m_pList = nullptr;
}

void CCDaily::RefreshTable()
{
	if(m_pTable || !m_HasMap)
		return;
	const int64_t Now = time_timestamp();
	if(m_TableAt != 0 && Now - m_TableAt < 20)
		return;
	m_TableAt = Now;
	char aUrl[256];
	str_format(aUrl, sizeof(aUrl), "%s/daily/%s.json", CCPresence::DatabaseUrl(), m_Day.c_str());
	m_pTable = HttpGet(aUrl);
	m_pTable->Timeout(CTimeout{8000, 0, 500, 5});
	m_pTable->MaxResponseSize(512 * 1024);
	m_pTable->LogProgress(HTTPLOG::FAILURE);
	m_pTable->FailOnErrorStatus(false);
	Http()->Run(m_pTable);
	m_TableDay = m_Day;
}

void CCDaily::ReadTable()
{
	if(!m_pTable || !m_pTable->Done())
		return;
	std::shared_ptr<IHttpRequest> pTable = m_pTable;
	m_pTable = nullptr;
	if(pTable->State() != EHttpState::DONE || pTable->StatusCode() != 200 || m_TableDay != m_Day)
		return;
	json_value *pJson = pTable->ResultJson();
	m_vTable.clear();
	if(pJson && pJson->type == json_object)
	{
		for(unsigned i = 0; i < pJson->u.object.length; i++)
		{
			const json_value *pEntry = pJson->u.object.values[i].value;
			const json_value *pName = json_object_get(pEntry, "n");
			const json_value *pMs = json_object_get(pEntry, "ms");
			if(pName == &json_value_none || pName->type != json_string || pMs == &json_value_none || pMs->type != json_integer || pMs->u.integer <= 0)
				continue;
			SEntry Entry;
			Entry.m_Name = pName->u.string.ptr;
			Entry.m_Key = pJson->u.object.values[i].name;
			Entry.m_Ms = (int)std::min<json_int_t>(pMs->u.integer, 2000000000);
			m_vTable.push_back(Entry);
		}
		std::sort(m_vTable.begin(), m_vTable.end(), [](const SEntry &A, const SEntry &B) { return A.m_Ms < B.m_Ms; });
	}
	if(pJson)
		json_value_free(pJson);
}

int CCDaily::MyBestMs() const
{
	for(const SDone &Done : m_vDoneDays)
		if(Done.m_Day == m_Day)
			return Done.m_Ms;
	return 0;
}

int CCDaily::MyPlace() const
{
	char aKey[17];
	NameKey(aKey, g_Config.m_PlayerName);
	for(size_t i = 0; i < m_vTable.size(); i++)
		if(m_vTable[i].m_Key == aKey)
			return (int)i + 1;
	return 0;
}

void CCDaily::OnFinish(const char *pMap, int TimeMs)
{
	Choose();
	if(!m_HasMap || TimeMs <= 0 || str_comp_nocase(pMap, m_Map.m_Name.c_str()) != 0)
		return;
	// only finishes on King of Gores count, there the map is the same for everyone
	if(str_comp(Client()->ServerInfo().m_aCommunityId, "kog") != 0)
		return;

	bool Better = true;
	bool Found = false;
	for(SDone &Done : m_vDoneDays)
	{
		if(Done.m_Day != m_Day)
			continue;
		Found = true;
		Better = Done.m_Ms <= 0 || TimeMs < Done.m_Ms;
		if(Better)
			Done.m_Ms = TimeMs;
	}
	if(!Found)
		m_vDoneDays.push_back({m_Day, TimeMs, m_Map.m_Name});
	Save();

	if(Better && g_Config.m_CcSharePresence && g_Config.m_PlayerName[0])
	{
		char aKey[17];
		NameKey(aKey, g_Config.m_PlayerName);
		char aPath[128];
		str_format(aPath, sizeof(aPath), "daily/%s/%s", m_Day.c_str(), aKey);
		char aName[64], aMap[160], aBody[512];
		EscapeJson(aName, sizeof(aName), g_Config.m_PlayerName);
		EscapeJson(aMap, sizeof(aMap), m_Map.m_Name.c_str());
		str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"ms\":%d,\"m\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}", aName, TimeMs, aMap);
		GameClient()->m_CPresence.Send(aPath, "PUT", aBody);
		// the new place shows up a moment later
		m_TableAt = time_timestamp() - 17;
	}
	m_NextLevelShare = 0;
}

int64_t CCDaily::Xp() const
{
	const CCPlaytime &Playtime = GameClient()->m_CPlaytime;
	return CCDailyPick::Xp(Playtime.Total(), Playtime.NumFinished(), Playtime.Points(), (int64_t)m_vDoneDays.size());
}

float CCDaily::LevelProgress() const
{
	const int64_t Value = Xp();
	const int Lv = CCDailyPick::LevelOfXp(Value);
	const int64_t From = CCDailyPick::XpOfLevel(Lv);
	const int64_t To = CCDailyPick::XpOfLevel(Lv + 1);
	return To > From ? std::clamp((float)(Value - From) / (float)(To - From), 0.0f, 1.0f) : 1.0f;
}

void CCDaily::ShareLevel()
{
	if(!g_Config.m_CcSharePresence || !g_Config.m_PlayerName[0])
		return;
	char aKey[17];
	NameKey(aKey, g_Config.m_PlayerName);
	char aPath[64];
	str_format(aPath, sizeof(aPath), "lv/%s", aKey);
	char aName[64], aBody[256];
	EscapeJson(aName, sizeof(aName), g_Config.m_PlayerName);
	const int64_t Value = Xp();
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"lv\":%d,\"xp\":%lld,\"d\":%d,\"t\":{\".sv\":\"timestamp\"}}", aName, CCDailyPick::LevelOfXp(Value), (long long)Value, DailyDays());
	GameClient()->m_CPresence.Send(aPath, "PUT", aBody);
}

void CCDaily::OnUpdate()
{
	const int64_t Now = time_timestamp();
	ReadList();
	ReadTable();

	// the list: at the start, again every 6 hours, after a failure every 5 minutes
	if(!m_pList && (m_ListTry == 0 || Now - m_ListTry > (m_SiteList ? 6 * 3600 : 5 * 60)))
	{
		m_ListTry = Now;
		m_pList = HttpGet(s_pListUrl);
		m_pList->Timeout(CTimeout{8000, 0, 500, 5});
		m_pList->MaxResponseSize(1024 * 1024);
		m_pList->LogProgress(HTTPLOG::FAILURE);
		m_pList->FailOnErrorStatus(false);
		Http()->Run(m_pList);
	}

	// a new day starts at midnight UTC
	static int64_t s_LastChoose = 0;
	if(Now != s_LastChoose)
	{
		s_LastChoose = Now;
		Choose();
	}

	if(Now >= m_NextLevelShare)
	{
		m_NextLevelShare = Now + 5 * 60;
		ShareLevel();
	}
}

void CCDaily::Load()
{
	char *pFile = Storage()->ReadFileStr(s_pDailyFile, IStorage::TYPE_SAVE);
	if(!pFile)
		return;
	char *pLine = pFile;
	while(pLine && *pLine)
	{
		char *pNext = (char *)str_find(pLine, "\n");
		if(pNext)
			*pNext++ = '\0';
		char *apParts[3] = {pLine, nullptr, nullptr};
		int Num = 1;
		for(char *p = pLine; *p && Num < 3; p++)
			if(*p == '\t')
			{
				*p = '\0';
				apParts[Num++] = p + 1;
			}
		if(Num == 3 && str_length(apParts[0]) == 10)
			m_vDoneDays.push_back({apParts[0], str_toint(apParts[1]), apParts[2]});
		pLine = pNext;
	}
	free(pFile);
}

void CCDaily::Save()
{
	IOHANDLE File = Storage()->OpenFile(s_pDailyFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	std::string Out;
	char aLine[256];
	for(const SDone &Done : m_vDoneDays)
	{
		str_format(aLine, sizeof(aLine), "%s\t%d\t%s\n", Done.m_Day.c_str(), Done.m_Ms, Done.m_Map.c_str());
		Out += aLine;
	}
	io_write(File, Out.c_str(), Out.size());
	io_close(File);
}
