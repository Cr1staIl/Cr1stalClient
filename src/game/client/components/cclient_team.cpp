/* Cr1stal Client: your team of friends and their shared KoG records. Based on DDNet, see licence.txt. */
#include "cclient_team.h"

#include "cclient_kogstats.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/http.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>

#include <algorithm>
#include <cstdlib>

static const char *const s_pTeamFile = "cclient_team.txt";
// the same pages as the profile uses: the new site first, then the main address
static const char *const s_apPlayerUrls[] = {
	"https://dev.kog.tw/players/%s",
	"https://kog.tw/players/%s",
};
static constexpr int NUM_URLS = 2;
static constexpr int64_t STALE_SECONDS = 10 * 60;
static constexpr int64_t RETRY_SECONDS = 60;

namespace
{
std::string Clean(std::string Text)
{
	for(char &c : Text)
		if(c == '\t' || c == '\n' || c == '\r')
			c = ' ';
	return Text;
}
} // namespace

const char *CCTeam::OwnName() const
{
	return g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
}

bool CCTeam::OwnKnown() const
{
	return GameClient()->m_CKogStats.KnownForName(OwnName());
}

int CCTeam::OwnPoints() const
{
	return OwnKnown() ? GameClient()->m_CKogStats.Points() : -1;
}

int CCTeam::OwnRank() const
{
	return OwnKnown() ? GameClient()->m_CKogStats.Rank() : 0;
}

const CCKogParse::SDetails &CCTeam::OwnDetails() const
{
	return GameClient()->m_CKogStats.Details();
}

void CCTeam::SetTeamName(const char *pName)
{
	if(str_comp(m_aName, pName) == 0)
		return;
	str_copy(m_aName, pName);
	m_Dirty = true;
}

bool CCTeam::IsMember(const char *pName) const
{
	for(const SMember &Member : m_vMembers)
		if(str_comp_nocase(Member.m_Name.c_str(), pName) == 0)
			return true;
	return false;
}

bool CCTeam::Add(const char *pName)
{
	char aName[MAX_NAME_LENGTH];
	str_copy(aName, pName);
	str_utf8_trim_right(aName);
	if(!aName[0] || Full() || IsMember(aName) || str_comp_nocase(aName, OwnName()) == 0)
		return false;
	SMember Member;
	Member.m_Name = aName;
	m_vMembers.push_back(std::move(Member));
	m_Dirty = true;
	return true;
}

void CCTeam::Remove(int Index)
{
	if(Index < 0 || Index >= (int)m_vMembers.size())
		return;
	// an answer that is on its way is not for this one any more
	if(m_pRequest && m_RequestIndex == Index)
		m_pRequest = nullptr;
	else if(m_RequestIndex > Index)
		m_RequestIndex--;
	m_vMembers.erase(m_vMembers.begin() + Index);
	m_Dirty = true;
}

void CCTeam::RefreshAll()
{
	for(SMember &Member : m_vMembers)
	{
		Member.m_FetchedAt = 0;
		Member.m_LastTry = 0;
	}
	m_NextTry = 0;
}

// ---------------------------------------------------------------------------
// the numbers of the team
// ---------------------------------------------------------------------------

int CCTeam::TotalPoints() const
{
	int Total = std::max(0, OwnPoints());
	for(const SMember &Member : m_vMembers)
		Total += std::max(0, Member.m_Points);
	return Total;
}

int CCTeam::TotalFinished() const
{
	int Total = std::max(0, OwnDetails().m_MapsFinished);
	for(const SMember &Member : m_vMembers)
		Total += std::max(0, Member.m_Details.m_MapsFinished);
	return Total;
}

std::vector<CCTeam::SShared> CCTeam::SharedRecords(int Max) const
{
	std::vector<SShared> vShared;
	const auto Collect = [&](const char *pName, const CCKogParse::SDetails &Details) {
		for(const CCKogParse::SBestMap &Best : Details.m_vBestMaps)
		{
			SShared *pFound = nullptr;
			for(SShared &Shared : vShared)
				if(str_comp_nocase(Shared.m_Map.c_str(), Best.m_Map.c_str()) == 0)
					pFound = &Shared;
			if(!pFound)
			{
				vShared.emplace_back();
				pFound = &vShared.back();
				pFound->m_Map = Best.m_Map;
			}
			SShared::SEntry Entry;
			Entry.m_Name = pName;
			Entry.m_Time = Best.m_Time;
			Entry.m_Place = Best.m_Place;
			Entry.m_Of = Best.m_Of;
			pFound->m_vEntries.push_back(std::move(Entry));
			if(Best.m_Place > 0 && (pFound->m_BestPlace == 0 || Best.m_Place < pFound->m_BestPlace))
				pFound->m_BestPlace = Best.m_Place;
		}
	};
	Collect(OwnName(), OwnDetails());
	for(const SMember &Member : m_vMembers)
		Collect(Member.m_Name.c_str(), Member.m_Details);
	vShared.erase(std::remove_if(vShared.begin(), vShared.end(), [](const SShared &Shared) { return Shared.m_vEntries.size() < 2; }), vShared.end());
	std::stable_sort(vShared.begin(), vShared.end(), [](const SShared &A, const SShared &B) {
		if(A.m_vEntries.size() != B.m_vEntries.size())
			return A.m_vEntries.size() > B.m_vEntries.size();
		const int PlaceA = A.m_BestPlace > 0 ? A.m_BestPlace : 1 << 30;
		const int PlaceB = B.m_BestPlace > 0 ? B.m_BestPlace : 1 << 30;
		return PlaceA < PlaceB;
	});
	if((int)vShared.size() > Max)
		vShared.resize(Max);
	return vShared;
}

// ---------------------------------------------------------------------------
// the file
// ---------------------------------------------------------------------------

void CCTeam::OnInit()
{
	Load();
}

void CCTeam::OnShutdown()
{
	if(m_Dirty)
		Save();
}

void CCTeam::Save() const
{
	IOHANDLE File = Storage()->OpenFile(s_pTeamFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	char aLine[512];
	str_format(aLine, sizeof(aLine), "T\t%s\n", Clean(m_aName).c_str());
	io_write(File, aLine, str_length(aLine));
	for(const SMember &Member : m_vMembers)
	{
		const std::string Name = Clean(Member.m_Name);
		str_format(aLine, sizeof(aLine), "M\t%s\t%d\t%d\t%lld\t%d\t%d\t%s\t%d\n", Name.c_str(), Member.m_Points, Member.m_Rank, (long long)Member.m_FetchedAt,
			Member.m_Details.m_MapsFinished, Member.m_Details.m_MapsTotal, Clean(Member.m_Details.m_MostPlayed).c_str(), Member.m_Details.m_MostPlayedTimes);
		io_write(File, aLine, str_length(aLine));
		for(const CCKogParse::SBestMap &Best : Member.m_Details.m_vBestMaps)
		{
			str_format(aLine, sizeof(aLine), "B\t%s\t%s\t%s\t%d\t%d\n", Name.c_str(), Clean(Best.m_Map).c_str(), Clean(Best.m_Time).c_str(), Best.m_Place, Best.m_Of);
			io_write(File, aLine, str_length(aLine));
		}
	}
	io_close(File);
}

void CCTeam::Load()
{
	char *pFile = Storage()->ReadFileStr(s_pTeamFile, IStorage::TYPE_SAVE);
	if(!pFile)
		return;
	char *pLine = pFile;
	while(pLine && *pLine)
	{
		char *pNext = (char *)str_find(pLine, "\n");
		if(pNext)
			*pNext++ = '\0';
		char *apParts[10] = {pLine};
		int Num = 1;
		for(char *p = pLine; *p && Num < 10; p++)
			if(*p == '\t')
			{
				*p = '\0';
				apParts[Num++] = p + 1;
			}
		if(apParts[0][0] == 'T' && Num >= 2)
			str_copy(m_aName, apParts[1]);
		else if(apParts[0][0] == 'M' && Num >= 9 && !Full())
		{
			SMember Member;
			Member.m_Name = apParts[1];
			Member.m_Points = str_toint(apParts[2]);
			Member.m_Rank = str_toint(apParts[3]);
			Member.m_FetchedAt = str_toint64_base(apParts[4]);
			Member.m_Details.m_MapsFinished = str_toint(apParts[5]);
			Member.m_Details.m_MapsTotal = str_toint(apParts[6]);
			Member.m_Details.m_MostPlayed = apParts[7];
			Member.m_Details.m_MostPlayedTimes = str_toint(apParts[8]);
			if(!Member.m_Name.empty())
				m_vMembers.push_back(std::move(Member));
		}
		else if(apParts[0][0] == 'B' && Num >= 6 && !m_vMembers.empty())
		{
			for(SMember &Member : m_vMembers)
			{
				if(Member.m_Name != apParts[1])
					continue;
				CCKogParse::SBestMap Best;
				Best.m_Map = apParts[2];
				Best.m_Time = apParts[3];
				Best.m_Place = str_toint(apParts[4]);
				Best.m_Of = str_toint(apParts[5]);
				Member.m_Details.m_vBestMaps.push_back(std::move(Best));
				break;
			}
		}
		pLine = pNext;
	}
	free(pFile);
}

// ---------------------------------------------------------------------------
// asking the site
// ---------------------------------------------------------------------------

void CCTeam::StartRequest(int Attempt)
{
	if(m_RequestIndex < 0 || m_RequestIndex >= (int)m_vMembers.size())
		return;
	m_Attempt = Attempt;
	char aEscaped[256];
	EscapeUrl(aEscaped, sizeof(aEscaped), m_vMembers[m_RequestIndex].m_Name.c_str());
	char aUrl[512];
	str_format(aUrl, sizeof(aUrl), s_apPlayerUrls[Attempt], aEscaped);
	std::shared_ptr<IHttpRequest> pRequest = HttpGet(aUrl);
	pRequest->Timeout(CTimeout{8000, 0, 500, 5});
	pRequest->LogProgress(HTTPLOG::FAILURE);
	pRequest->FailOnErrorStatus(false);
	Http()->Run(pRequest);
	m_pRequest = std::move(pRequest);
}

void CCTeam::StartNext()
{
	const int64_t Now = time_timestamp();
	for(int i = 0; i < (int)m_vMembers.size(); i++)
	{
		SMember &Member = m_vMembers[i];
		if(Now - Member.m_LastTry < RETRY_SECONDS)
			continue;
		if(Member.m_Points >= 0 && Now - Member.m_FetchedAt < STALE_SECONDS)
			continue;
		Member.m_LastTry = Now;
		m_RequestIndex = i;
		StartRequest(0);
		return;
	}
}

void CCTeam::ReadResult()
{
	if(!m_pRequest || !m_pRequest->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = std::move(m_pRequest);
	m_pRequest = nullptr;
	if(m_RequestIndex < 0 || m_RequestIndex >= (int)m_vMembers.size())
		return;
	SMember &Member = m_vMembers[m_RequestIndex];
	bool Ok = false;
	if(pRequest->State() == EHttpState::DONE && pRequest->StatusCode() == 200)
	{
		unsigned char *pData = nullptr;
		size_t Size = 0;
		pRequest->Result(&pData, &Size);
		if(pData && Size > 0)
		{
			const std::string Page((const char *)pData, std::min<size_t>(Size, 2 * 1024 * 1024));
			int Rank = 0, Points = 0;
			if(CCKogStats::ParsePage(Page.c_str(), &Rank, &Points))
			{
				Member.m_Points = Points;
				Member.m_Rank = Rank;
				Member.m_FetchedAt = time_timestamp();
				Member.m_Failed = false;
				Member.m_Details = CCKogParse::Parse(Page);
				m_Dirty = true;
				Ok = true;
			}
		}
	}
	if(!Ok)
	{
		if(m_Attempt + 1 < NUM_URLS)
		{
			StartRequest(m_Attempt + 1);
			return;
		}
		Member.m_Failed = true;
	}
}

void CCTeam::OnUpdate()
{
	ReadResult();
	const bool Seen = m_PageSeen;
	m_PageSeen = false;
	if(!m_pRequest && Seen && !m_vMembers.empty() && time_get() >= m_NextTry)
	{
		m_NextTry = time_get() + time_freq() / 2;
		StartNext();
	}
	// the file is written when something changed, not every frame
	static int64_t s_NextSave = 0;
	if(m_Dirty && time_get() >= s_NextSave && !m_pRequest)
	{
		s_NextSave = time_get() + time_freq() * 3;
		m_Dirty = false;
		Save();
	}
}
