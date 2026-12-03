/* Cr1stal Client: the points of your KoG account, your place and the ladders, for the leaderboard page. Based on DDNet, see licence.txt. */
#include "cclient_ranking.h"

#include "cclient_kogstats.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/components/chat.h>
#include <game/client/gameclient.h>

#include <algorithm>
#include <cstdlib>
#include <initializer_list>

static const char *const s_pRankingFile = "cclient_ranking.txt";
// the page is open inside a game: the ladders are asked again when they are older than this
static const int64_t s_PageSeconds = 90;
// in the background, while playing: first when you have been on the server a short time, then rarely
static const int64_t s_BackgroundSeconds = 10 * 60;
static const double s_JoinDelaySeconds = 25.0;
// time to wait for the lines of one answer, and the gap to the next question (the server may be strict with chat)
static const double s_WindowSeconds = 2.0;
static const double s_GapSeconds = 2.4;
static const double s_SlowGapSeconds = 3.2;
// the commands that are looked for in the list of the server at most
static const size_t s_MaxPointsCommands = 5;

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
	// what a server without the list of commands knows about
	m_aTopCommand[CCRankParse::KIND_TOTAL] = "top5points";
	m_aTopTakesStart[CCRankParse::KIND_TOTAL] = true;
	m_vPointsCommands.push_back({"points", CCRankParse::KIND_TOTAL});
}

void CCRanking::OnShutdown()
{
	if(m_Dirty)
		Save();
}

bool CCRanking::CanAsk() const
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return false;
	const CServerInfo &Info = Client()->ServerInfo();
	// the community says it, and a server of KoG says it in its name too
	return str_comp(Info.m_aCommunityId, "kog") == 0 || str_find_nocase(Info.m_aName, "kog") != nullptr;
}

const char *CCRanking::ExtraLabel(int Kind) const
{
	if(Kind < CCRankParse::KIND_EXTRA0 || Kind >= CCRankParse::NUM_KINDS)
		return "";
	return m_aExtraLabel[Kind - CCRankParse::KIND_EXTRA0];
}

void CCRanking::PageIsOpen(int ShownKind)
{
	m_PageOpenAt = time_get();
	m_ShownKind = ShownKind;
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
	if(!Kog.KnownForName(m_aName))
		return;
	const int64_t At = std::max(Kog.FetchedAt(), Kog.SiteKindsAt());
	if(At == 0 || At == m_SiteAt)
		return;
	m_SiteAt = At;
	// the total comes with every answer of the site, the other kinds only when the page shows them
	SetKind(CCRankParse::KIND_TOTAL, Kog.Points(), Kog.Rank(), Kog.FetchedAt() > 0 ? Kog.FetchedAt() : At);
	for(const CCRankParse::SValue &Value : Kog.SiteKinds())
		SetKind(Value.m_Kind, Value.m_Value, Value.m_Rank, Kog.SiteKindsAt() > 0 ? Kog.SiteKindsAt() : At);
}

// the chat commands of the server tell which ladders it has: /top5points, /top5fixedpoints ...
void CCRanking::FindCommands()
{
	std::vector<std::pair<std::string, std::string>> vCommands;
	const bool FromServer = GameClient()->m_Chat.ServerCommands(vCommands);
	if(!FromServer || vCommands.empty() || vCommands.size() == m_NumCommandsSeen)
		return;
	m_NumCommandsSeen = vCommands.size();

	for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
	{
		m_aTopCommand[Kind].clear();
		m_aTopTakesStart[Kind] = false;
	}
	m_vPointsCommands.clear();
	std::string Text;
	int NextExtra = CCRankParse::KIND_EXTRA0;
	// a ladder with a name of its own gets a place, the same name again the same place
	const auto ExtraSlot = [&](const std::string &Label) -> int {
		for(int i = CCRankParse::KIND_EXTRA0; i < NextExtra; i++)
			if(str_comp_nocase(m_aExtraLabel[i - CCRankParse::KIND_EXTRA0], Label.c_str()) == 0)
				return i;
		if(NextExtra >= CCRankParse::NUM_KINDS)
			return -1;
		str_copy(m_aExtraLabel[NextExtra - CCRankParse::KIND_EXTRA0], Label.c_str());
		return NextExtra++;
	};
	const auto AddToText = [&](const std::string &Name) {
		if(!Text.empty())
			Text += ", ";
		Text += "/" + Name;
	};
	for(const auto &Command : vCommands)
	{
		if(!CCRankParse::OptionalParams(Command.second))
			continue;
		const bool TakesNumber = Command.second.find('i') != std::string::npos;
		const CCRankParse::SCommandKind Top = CCRankParse::ClassifyTopCommand(Command.first);
		if(Top.m_Kind >= 0)
		{
			const int Kind = Top.m_Extra ? ExtraSlot(Top.m_Label) : Top.m_Kind;
			// the first command of a kind is the one that is used
			if(Kind >= 0 && m_aTopCommand[Kind].empty())
			{
				m_aTopCommand[Kind] = Command.first;
				m_aTopTakesStart[Kind] = TakesNumber;
				AddToText(Command.first);
			}
			continue;
		}
		const CCRankParse::SCommandKind Points = CCRankParse::ClassifyPointsCommand(Command.first);
		if(Points.m_Kind >= 0 && m_vPointsCommands.size() < s_MaxPointsCommands)
		{
			const int Kind = Points.m_Extra ? ExtraSlot(Points.m_Label) : Points.m_Kind;
			if(Kind < 0)
				continue;
			m_vPointsCommands.push_back({Command.first, Kind});
			AddToText(Command.first);
		}
	}
	// a server that lists none of them still answers /points, like every server of DDNet
	if(m_vPointsCommands.empty())
		m_vPointsCommands.push_back({"points", CCRankParse::KIND_TOTAL});
	if(m_aTopCommand[CCRankParse::KIND_TOTAL].empty())
	{
		m_aTopCommand[CCRankParse::KIND_TOTAL] = "top5points";
		m_aTopTakesStart[CCRankParse::KIND_TOTAL] = true;
	}
	m_CommandsText = Text;
}

void CCRanking::Refresh(bool Force)
{
	if(!CanAsk() || Busy())
		return;
	if(!Force && time_timestamp() - m_ServerAt < s_PageSeconds)
		return;
	StartRound(true);
}

void CCRanking::StartRound(bool Full)
{
	m_vQueue.clear();
	m_DeepKind = -1;
	FindCommands();
	for(const SPointsCommand &Command : m_vPointsCommands)
	{
		SQuestion Question;
		Question.m_Type = WINDOW_POINTS;
		Question.m_Kind = Command.m_Kind;
		Question.m_Command = Command.m_Name;
		m_vQueue.push_back(Question);
	}
	// the ladder that is shown goes first
	std::vector<int> vKinds;
	if(HasLadder(m_ShownKind) && !m_aTopCommand[m_ShownKind].empty())
		vKinds.push_back(m_ShownKind);
	for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
		if(Kind != m_ShownKind && !m_aTopCommand[Kind].empty())
			vKinds.push_back(Kind);
	for(const int Kind : vKinds)
	{
		std::vector<int> vStarts;
		if(!m_aTopTakesStart[Kind])
			vStarts = {0};
		else if(Full)
			vStarts = {1, 1 + SHOWN_TOP / 2, PLACE_MID, PLACE_TOP};
		else
			vStarts = {1, PLACE_TOP};
		for(const int Start : vStarts)
		{
			SQuestion Question;
			Question.m_Type = WINDOW_TOP;
			Question.m_Kind = Kind;
			Question.m_Start = Start;
			Question.m_Command = m_aTopCommand[Kind];
			m_vQueue.push_back(Question);
		}
		if(m_aTopTakesStart[Kind] && (Full || Kind == CCRankParse::KIND_TOTAL))
		{
			SQuestion Near;
			Near.m_Type = WINDOW_TOP;
			Near.m_Kind = Kind;
			Near.m_Near = true;
			Near.m_Command = m_aTopCommand[Kind];
			m_vQueue.push_back(Near);
		}
	}
	m_GotAnswer = false;
	m_NoAnswer = false;
	m_NextSend = 0;
	m_RoundAt = time_timestamp();
}

void CCRanking::LoadTop100(int Kind)
{
	if(!CanAsk() || Busy() || Kind < 0 || Kind >= CCRankParse::NUM_KINDS)
		return;
	FindCommands();
	if(m_aTopCommand[Kind].empty() || !m_aTopTakesStart[Kind])
		return;
	m_vQueue.clear();
	// 1..5 and 6..10 are known after a round, the rest in steps of five
	for(int Start = 1; Start <= PLACE_MID - 4; Start += 5)
	{
		if(LadderAt(Kind, Start) && LadderAt(Kind, Start + 4))
			continue;
		SQuestion Question;
		Question.m_Type = WINDOW_TOP;
		Question.m_Kind = Kind;
		Question.m_Start = Start;
		Question.m_Slow = true;
		Question.m_Command = m_aTopCommand[Kind];
		m_vQueue.push_back(Question);
	}
	if(m_vQueue.empty())
		return;
	m_DeepKind = Kind;
	m_GotAnswer = false;
	m_NoAnswer = false;
	m_NextSend = 0;
}

void CCRanking::SendNext()
{
	while(!m_vQueue.empty())
	{
		const SQuestion Question = m_vQueue.front();
		m_vQueue.erase(m_vQueue.begin());
		char aCommand[96];
		if(Question.m_Type == WINDOW_POINTS)
			str_format(aCommand, sizeof(aCommand), "say /%s", Question.m_Command.c_str());
		else
		{
			int Start = Question.m_Start;
			if(Question.m_Near)
			{
				// the five around you, you in the middle. Not needed when you are in the first ten.
				const int Rank = m_aKinds[Question.m_Kind].m_Rank;
				if(Rank <= SHOWN_TOP)
					continue;
				Start = std::max(1, Rank - 2);
			}
			if(Start > 0)
				str_format(aCommand, sizeof(aCommand), "say /%s %d", Question.m_Command.c_str(), Start);
			else
				str_format(aCommand, sizeof(aCommand), "say /%s", Question.m_Command.c_str());
		}
		m_WindowType = Question.m_Type;
		m_WindowKind = Question.m_Kind;
		m_WindowEnd = time_get() + (int64_t)(time_freq() * s_WindowSeconds);
		m_NextSend = time_get() + (int64_t)(time_freq() * (Question.m_Slow ? s_SlowGapSeconds : s_GapSeconds));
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
		m_NumCommandsSeen = 0;
	}
	else
	{
		if(m_OnlineSince == 0)
			m_OnlineSince = Now;
		FindCommands();
		const int64_t Stamp = time_timestamp();
		// in the background: a while after joining, when what the server told is old
		if(g_Config.m_CcRankingAuto && !Busy() && Now - m_OnlineSince > (int64_t)(time_freq() * s_JoinDelaySeconds) && Stamp - m_ServerAt >= s_BackgroundSeconds && Stamp - m_RoundAt >= s_BackgroundSeconds)
			StartRound(false);
		// the page is open inside a game: at once, and again when it stays open
		const bool PageOpen = m_PageOpenAt != 0 && Now - m_PageOpenAt < time_freq();
		if(PageOpen && !Busy() && Stamp - m_ServerAt >= s_PageSeconds && Stamp - m_RoundAt >= s_PageSeconds && (m_ServerAt != 0 || !m_NoAnswer))
			StartRound(true);
		if(m_WindowType == WINDOW_NONE && !m_vQueue.empty() && Now >= m_NextSend)
			SendNext();
	}
	if(m_vQueue.empty() && m_WindowType == WINDOW_NONE)
		m_DeepKind = -1;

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
		// the reward of a finished map is not the answer
		if(CCRankParse::Contains(Low, "earned") || CCRankParse::Contains(Low, "finished"))
			return false;
		bool HasDigit = false;
		for(const char c : Line)
			HasDigit = HasDigit || CCRankParse::IsDigit(c);
		if(!HasDigit)
			return false;
		// the answer names the points, a place or the kind; for a ladder with a name of its own, any number will do
		const bool Extra = m_WindowKind >= CCRankParse::KIND_EXTRA0;
		if(!Extra && !CCRankParse::Contains(Low, "point") && !CCRankParse::Contains(Low, "rank") && !CCRankParse::Contains(Low, "#") && !CCRankParse::Contains(Low, "total") && !CCRankParse::Contains(Low, "season") && !CCRankParse::Contains(Low, "fixed"))
			return false;
		if(m_aLastReply[0] == '\0')
			str_copy(m_aLastReply, pLine);
		if(Extra)
		{
			long long Value;
			int Rank;
			CCRankParse::FindValueAndRank(Line, &Value, &Rank);
			if(Value < 0 && Rank == 0)
				return false;
			SetKind(m_WindowKind, Value, Rank, Stamp);
			m_GotAnswer = true;
			m_ServerAt = Stamp;
			return true;
		}
		// DDNet writes "168. name Points: 16797, requested by name"
		CCRankParse::SLadderEntry Entry;
		if(CCRankParse::ParseLadderLine(Line, &Entry))
		{
			SetKind(m_WindowKind, Entry.m_Points, Entry.m_Rank, Stamp);
			m_GotAnswer = true;
			m_ServerAt = Stamp;
			return true;
		}
		std::vector<CCRankParse::SValue> vValues = CCRankParse::ParsePointsLine(Line);
		if(vValues.empty())
			return false;
		// the command of a kind may answer without naming the kind
		if(m_WindowKind != CCRankParse::KIND_TOTAL && vValues.size() == 1 && vValues[0].m_Kind == CCRankParse::KIND_TOTAL)
			vValues[0].m_Kind = m_WindowKind;
		for(const CCRankParse::SValue &Value : vValues)
			SetKind(Value.m_Kind, Value.m_Value, Value.m_Rank, Stamp);
		m_GotAnswer = true;
		m_ServerAt = Stamp;
		return true;
	}

	// a ladder
	if(CCRankParse::IsLadderHeader(Line))
		return true;
	CCRankParse::SLadderEntry Entry;
	if(!CCRankParse::ParseLadderLine(Line, &Entry))
		return false;
	m_aLadders[m_WindowKind][Entry.m_Rank] = Entry;
	m_aLadderAt[m_WindowKind] = Stamp;
	m_UpdatedAt = std::max(m_UpdatedAt, Stamp);
	m_ServerAt = Stamp;
	m_GotAnswer = true;
	m_Dirty = true;
	// your own line in a ladder tells your place and points too
	if(str_comp(Entry.m_Name.c_str(), m_aName) == 0)
		SetKind(m_WindowKind, Entry.m_Points, Entry.m_Rank, Stamp);
	return true;
}

const CCRankParse::SLadderEntry *CCRanking::LadderAt(int Kind, int Rank) const
{
	if(Kind < 0 || Kind >= CCRankParse::NUM_KINDS)
		return nullptr;
	const auto It = m_aLadders[Kind].find(Rank);
	return It == m_aLadders[Kind].end() ? nullptr : &It->second;
}

int CCRanking::LoadedTop(int Kind) const
{
	int Count = 0;
	for(int Place = 1; Place <= PLACE_MID; Place++)
		if(LadderAt(Kind, Place))
			Count++;
	return Count;
}

long long CCRanking::Threshold(int Kind, int Place) const
{
	const CCRankParse::SLadderEntry *pEntry = LadderAt(Kind, Place);
	return pEntry ? pEntry->m_Points : -1;
}

long long CCRanking::MissingTo(int Kind, int Place) const
{
	if(InTop(Kind, Place))
		return 0;
	const long long Limit = Threshold(Kind, Place);
	const long long Mine = m_aKinds[Kind].m_Value;
	if(Limit < 0 || Mine < 0)
		return -1;
	const long long Missing = Limit - Mine;
	if(Missing <= 0)
		return m_aKinds[Kind].m_Rank > Place ? 1 : 0;
	return Missing;
}

// one line per thing, the fields split by tabs:
// N name / U time of the last answer / S time of the last answer of a server / K kind value place time /
// M kind place points name (a place of a ladder) / L place points name (the same, of the total ladder, older files)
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
	for(int Kind = 0; Kind < CCRankParse::NUM_KINDS; Kind++)
	{
		const int MyRank = m_aKinds[Kind].m_Rank;
		for(const auto &Pair : m_aLadders[Kind])
		{
			const int Place = Pair.first;
			const bool Wanted = Place <= PLACE_MID || (Place >= PLACE_TOP && Place < PLACE_TOP + 5) || (MyRank > 0 && std::abs(Place - MyRank) <= 4);
			if(!Wanted)
				continue;
			std::string Name = Pair.second.m_Name;
			for(char &c : Name)
				if(c == '\t' || c == '\n' || c == '\r')
					c = ' ';
			str_format(aLine, sizeof(aLine), "M\t%d\t%d\t%lld\t%s\n", Kind, Place, Pair.second.m_Points, Name.c_str());
			Out += aLine;
		}
		if(m_aLadderAt[Kind] != 0)
		{
			str_format(aLine, sizeof(aLine), "T\t%d\t%lld\n", Kind, (long long)m_aLadderAt[Kind]);
			Out += aLine;
		}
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
		case 'T':
		{
			const int Kind = (int)Number(1);
			if(Kind >= 0 && Kind < CCRankParse::NUM_KINDS)
				m_aLadderAt[Kind] = Number(2);
			break;
		}
		case 'M':
		case 'L':
		{
			// M kind place points name, the name is the rest of the line; L is the same without the kind
			const bool Old = vParts[0][0] == 'L';
			if(vParts.size() < (Old ? 4u : 5u))
				break;
			const int Kind = Old ? CCRankParse::KIND_TOTAL : (int)Number(1);
			CCRankParse::SLadderEntry Entry;
			Entry.m_Rank = (int)Number(Old ? 1 : 2);
			Entry.m_Points = Number(Old ? 2 : 3);
			Entry.m_Name = vParts[Old ? 3 : 4];
			if(Kind >= 0 && Kind < CCRankParse::NUM_KINDS && Entry.m_Rank > 0 && !Entry.m_Name.empty())
				m_aLadders[Kind][Entry.m_Rank] = Entry;
			break;
		}
		}
	}
	// the old file did not know the time of the ladder
	if(m_aLadderAt[CCRankParse::KIND_TOTAL] == 0 && !m_aLadders[CCRankParse::KIND_TOTAL].empty())
		m_aLadderAt[CCRankParse::KIND_TOTAL] = m_ServerAt;
}
