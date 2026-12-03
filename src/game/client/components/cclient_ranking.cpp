/* Cr1stal Client: the points of your KoG account, your place and the top of the ladder, for the leaderboard page. Based on DDNet, see licence.txt. */
#include "cclient_ranking.h"

#include "cclient_kogstats.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>

#include <algorithm>
#include <cstdlib>
#include <initializer_list>

static const char *const s_pRankingFile = "cclient_ranking.txt";
// the ask again time of a page that stays open
static const int64_t s_RefreshSeconds = 5 * 60;
// in the background, while playing: first when you have been on the server a short time, then rarely
static const int64_t s_BackgroundSeconds = 10 * 60;
static const double s_JoinDelaySeconds = 25.0;
// time to wait for the lines of one answer, and the gap to the next question (the server may be strict with chat)
static const double s_WindowSeconds = 2.0;
static const double s_GapSeconds = 2.4;

namespace
{
const char *OwnName(IClient *pClient)
{
	return g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : pClient->PlayerName();
}
} // namespace

void CCRanking::OnInit()
{
	Load();
	KeepOwnName();
}

void CCRanking::OnShutdown()
{
	if(m_Dirty)
		Save();
}

bool CCRanking::CanAsk() const
{
	return Client()->State() == IClient::STATE_ONLINE && str_comp(Client()->ServerInfo().m_aCommunityId, "kog") == 0;
}

void CCRanking::PageIsOpen()
{
	m_PageOpenAt = time_get();
}

void CCRanking::SetKind(int Kind, long long Value, int Rank, int64_t At)
{
	if(Kind < 0 || Kind >= CCRankParse::NUM_KINDS)
		return;
	SKind &Slot = m_aKinds[Kind];
	// an older answer does not replace a newer one
	if(At < Slot.m_At)
		return;
	if(Value >= 0)
		Slot.m_Value = Value;
	if(Rank > 0)
		Slot.m_Rank = Rank;
	Slot.m_At = At;
	m_UpdatedAt = std::max(m_UpdatedAt, At);
	m_Dirty = true;
}

void CCRanking::KeepOwnName()
{
	const char *pName = OwnName(Client());
	if(str_comp(m_aName, pName) == 0)
		return;
	// the numbers belong to the nickname: another nickname starts empty
	if(m_aName[0] != '\0')
	{
		for(SKind &Slot : m_aKinds)
			Slot = SKind();
		m_UpdatedAt = 0;
		m_ServerAt = 0;
		m_SiteAt = 0;
		m_Dirty = true;
	}
	str_copy(m_aName, pName);
}

void CCRanking::TakeFromSite()
{
	const CCKogStats &Kog = GameClient()->m_CKogStats;
	if(Kog.SiteKindsAt() == 0 || Kog.SiteKindsAt() == m_SiteAt || str_comp(Kog.Name(), m_aName) != 0)
		return;
	m_SiteAt = Kog.SiteKindsAt();
	for(const CCRankParse::SValue &Value : Kog.SiteKinds())
		SetKind(Value.m_Kind, Value.m_Value, Value.m_Rank, Kog.SiteKindsAt());
}

void CCRanking::Refresh(bool Force)
{
	if(!CanAsk() || Busy())
		return;
	if(!Force && time_timestamp() - m_UpdatedAt < s_RefreshSeconds)
		return;
	StartRound();
}

void CCRanking::StartRound()
{
	m_vQueue.clear();
	SQuestion Points;
	Points.m_Type = WINDOW_POINTS;
	m_vQueue.push_back(Points);
	for(const int Start : {1, 1 + SHOWN_TOP / 2, TOP_LIMIT})
	{
		SQuestion Top;
		Top.m_Type = WINDOW_TOP;
		Top.m_Start = Start;
		m_vQueue.push_back(Top);
	}
	SQuestion Near;
	Near.m_Type = WINDOW_TOP;
	Near.m_Near = true;
	m_vQueue.push_back(Near);
	m_GotAnswer = false;
	m_NoAnswer = false;
	m_NextSend = 0;
	m_RoundAt = time_timestamp();
}

void CCRanking::SendNext()
{
	while(!m_vQueue.empty())
	{
		const SQuestion Question = m_vQueue.front();
		m_vQueue.erase(m_vQueue.begin());
		char aCommand[48];
		if(Question.m_Type == WINDOW_POINTS)
			str_copy(aCommand, "say /points");
		else
		{
			int Start = Question.m_Start;
			if(Question.m_Near)
			{
				// the five around you, you in the middle. Not needed when you are in the first ten.
				if(Rank() <= SHOWN_TOP)
					continue;
				Start = std::max(1, Rank() - 2);
			}
			str_format(aCommand, sizeof(aCommand), "say /top5points %d", Start);
		}
		m_WindowType = Question.m_Type;
		m_WindowEnd = time_get() + (int64_t)(time_freq() * s_WindowSeconds);
		m_NextSend = time_get() + (int64_t)(time_freq() * s_GapSeconds);
		Console()->ExecuteLine(aCommand, IConsole::CLIENT_ID_UNSPECIFIED);
		return;
	}
}

void CCRanking::OnUpdate()
{
	KeepOwnName();
	TakeFromSite();

	const int64_t Now = time_get();
	if(m_WindowType != WINDOW_NONE && Now > m_WindowEnd)
	{
		if(m_WindowType == WINDOW_POINTS && !m_GotAnswer)
			m_NoAnswer = true;
		m_WindowType = WINDOW_NONE;
	}

	if(!CanAsk())
	{
		m_vQueue.clear();
		m_OnlineSince = 0;
	}
	else
	{
		if(m_OnlineSince == 0)
			m_OnlineSince = Now;
		// in the background: a while after joining, when what the server told is old
		if(g_Config.m_CcRankingAuto && !Busy() && Now - m_OnlineSince > (int64_t)(time_freq() * s_JoinDelaySeconds) && time_timestamp() - m_ServerAt >= s_BackgroundSeconds && time_timestamp() - m_RoundAt >= s_BackgroundSeconds)
			StartRound();
		// the page is open: ask when the numbers are old
		const bool PageOpen = m_PageOpenAt != 0 && Now - m_PageOpenAt < time_freq();
		if(PageOpen && !Busy() && time_timestamp() - m_UpdatedAt >= s_RefreshSeconds && time_timestamp() - m_RoundAt >= 60 && (m_UpdatedAt != 0 || !m_NoAnswer))
			StartRound();
		if(m_WindowType == WINDOW_NONE && !m_vQueue.empty() && Now >= m_NextSend)
			SendNext();
	}

	if(m_Dirty && time_timestamp() - m_SavedAt >= 5 && m_WindowType == WINDOW_NONE)
		Save();
}

bool CCRanking::OnServerLine(const char *pLine)
{
	if(m_WindowType == WINDOW_NONE || time_get() > m_WindowEnd || !pLine || !pLine[0])
		return false;
	const std::string Line(pLine);
	const int64_t Stamp = time_timestamp();

	if(m_WindowType == WINDOW_POINTS)
	{
		const std::string Low = CCRankParse::Lower(Line);
		if(!CCRankParse::Contains(Low, "point") && !CCRankParse::Contains(Low, "rank"))
			return false;
		// the reward of a finished map is not the answer
		if(CCRankParse::Contains(Low, "earned") || CCRankParse::Contains(Low, "finish"))
			return false;
		if(m_aLastReply[0] == '\0')
			str_copy(m_aLastReply, pLine);
		// DDNet writes "168. name Points: 16797, requested by name"
		CCRankParse::SLadderEntry Entry;
		if(CCRankParse::ParseLadderLine(Line, &Entry))
		{
			SetKind(CCRankParse::KIND_TOTAL, Entry.m_Points, Entry.m_Rank, Stamp);
			m_GotAnswer = true;
			m_ServerAt = Stamp;
			return true;
		}
		const std::vector<CCRankParse::SValue> vValues = CCRankParse::ParsePointsLine(Line);
		if(vValues.empty())
			return false;
		for(const CCRankParse::SValue &Value : vValues)
			SetKind(Value.m_Kind, Value.m_Value, Value.m_Rank, Stamp);
		m_GotAnswer = true;
		m_ServerAt = Stamp;
		return true;
	}

	// the top of the ladder
	if(CCRankParse::IsLadderHeader(Line))
		return true;
	CCRankParse::SLadderEntry Entry;
	if(!CCRankParse::ParseLadderLine(Line, &Entry))
		return false;
	m_Ladder[Entry.m_Rank] = Entry;
	m_UpdatedAt = std::max(m_UpdatedAt, Stamp);
	m_ServerAt = Stamp;
	m_GotAnswer = true;
	m_Dirty = true;
	// your own line in the ladder tells your place and points too
	if(str_comp(Entry.m_Name.c_str(), m_aName) == 0)
		SetKind(CCRankParse::KIND_TOTAL, Entry.m_Points, Entry.m_Rank, Stamp);
	return true;
}

const CCRankParse::SLadderEntry *CCRanking::LadderAt(int Rank) const
{
	const auto It = m_Ladder.find(Rank);
	return It == m_Ladder.end() ? nullptr : &It->second;
}

long long CCRanking::Threshold() const
{
	const CCRankParse::SLadderEntry *pEntry = LadderAt(TOP_LIMIT);
	return pEntry ? pEntry->m_Points : -1;
}

long long CCRanking::MissingToTop() const
{
	if(InTop())
		return 0;
	const long long Limit = Threshold();
	if(Limit < 0 || Points() < 0)
		return -1;
	const long long Missing = Limit - Points();
	if(Missing <= 0)
		return Rank() > TOP_LIMIT ? 1 : 0;
	return Missing;
}

// one line per thing, the fields split by tabs:
// N name / U time of the last answer / K kind value place time / L place points name
void CCRanking::Save()
{
	m_Dirty = false;
	m_SavedAt = time_timestamp();
	IOHANDLE File = Storage()->OpenFile(s_pRankingFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	std::string Out;
	char aLine[256];
	str_format(aLine, sizeof(aLine), "N\t%s\nU\t%lld\nS\t%lld\n", m_aName, (long long)m_UpdatedAt, (long long)m_ServerAt);
	Out += aLine;
	for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
	{
		const SKind &Slot = m_aKinds[Kind];
		if(Slot.m_At == 0)
			continue;
		str_format(aLine, sizeof(aLine), "K\t%d\t%lld\t%d\t%lld\n", Kind, Slot.m_Value, Slot.m_Rank, (long long)Slot.m_At);
		Out += aLine;
	}
	for(const auto &Pair : m_Ladder)
	{
		const int Place = Pair.first;
		const bool Wanted = Place <= SHOWN_TOP || (Place >= TOP_LIMIT && Place < TOP_LIMIT + 5) || (Rank() > 0 && std::abs(Place - Rank()) <= 4);
		if(!Wanted)
			continue;
		std::string Name = Pair.second.m_Name;
		for(char &c : Name)
			if(c == '\t' || c == '\n' || c == '\r')
				c = ' ';
		str_format(aLine, sizeof(aLine), "L\t%d\t%lld\t%s\n", Place, Pair.second.m_Points, Name.c_str());
		Out += aLine;
	}
	io_write(File, Out.c_str(), Out.size());
	io_close(File);
}

void CCRanking::Load()
{
	char *pFile = Storage()->ReadFileStr(s_pRankingFile, IStorage::TYPE_SAVE);
	if(!pFile)
		return;
	std::string Text(pFile);
	free(pFile);
	size_t Start = 0;
	while(Start < Text.size())
	{
		size_t End = Text.find('\n', Start);
		if(End == std::string::npos)
			End = Text.size();
		const std::string Line = Text.substr(Start, End - Start);
		Start = End + 1;
		std::vector<std::string> vParts;
		size_t From = 0;
		while(true)
		{
			const size_t Tab = Line.find('\t', From);
			if(Tab == std::string::npos || vParts.size() >= 4)
			{
				vParts.push_back(Line.substr(From));
				break;
			}
			vParts.push_back(Line.substr(From, Tab - From));
			From = Tab + 1;
		}
		if(vParts.empty() || vParts[0].size() != 1)
			continue;
		const auto Number = [&](size_t Index) -> long long {
			return Index < vParts.size() ? str_toint64_base(vParts[Index].c_str()) : 0;
		};
		switch(vParts[0][0])
		{
		case 'N':
			if(vParts.size() >= 2)
				str_copy(m_aName, vParts[1].c_str());
			break;
		case 'U':
			m_UpdatedAt = Number(1);
			break;
		case 'S':
			m_ServerAt = Number(1);
			break;
		case 'K':
			// K kind value place time
			if(vParts.size() >= 5)
			{
				const int Kind = (int)Number(1);
				if(Kind >= 0 && Kind < CCRankParse::NUM_KINDS)
				{
					SKind &Slot = m_aKinds[Kind];
					Slot.m_Value = Number(2);
					Slot.m_Rank = (int)Number(3);
					Slot.m_At = Number(4);
				}
			}
			break;
		case 'L':
			// L place points name (the name is the rest of the line)
			if(vParts.size() >= 4)
			{
				CCRankParse::SLadderEntry Entry;
				Entry.m_Rank = (int)Number(1);
				Entry.m_Points = Number(2);
				Entry.m_Name = vParts[3];
				if(Entry.m_Rank > 0 && !Entry.m_Name.empty())
					m_Ladder[Entry.m_Rank] = Entry;
			}
			break;
		}
	}
}
