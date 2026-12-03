/* Cr1stal Client: the points of your KoG account, your place and the ladders, for the leaderboard page. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_RANKING_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_RANKING_H

#include "cclient_rankparse.h"

#include <game/client/component.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The page of the leaderboard asks a KoG server, with the chat commands you could type yourself:
//   /points and its relatives   your points: total and the other kinds (fixed, season...)
//   /top5points n               five places of the ladder from place n (the server may have one such command
//                               for every kind of points, they are found in the list of its chat commands)
// The answers are kept out of the chat while they are read, and everything is kept in a file, so the page has
// something to show without a server. The main menu has no server, so the numbers are collected while you play:
// some seconds after you joined a KoG server (and then now and then, if it is not switched off), and at once when
// the page is opened inside a game. The site gives the same numbers as a second source. Nothing here plays for
// you: it only reads what the server tells anybody.
class CCRanking : public CComponent
{
public:
	static constexpr int PLACE_MID = 100; // the two places the page counts the way to
	static constexpr int PLACE_TOP = 200;
	static constexpr int SHOWN_TOP = 10;

	struct SKind
	{
		long long m_Value = -1;
		int m_Rank = 0;
		int64_t m_At = 0; // unix time of the answer, 0 = nothing known
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;

	// called by the chat for each line of the server. True means the line was the answer to our question
	// and must not be shown in the chat.
	bool OnServerLine(const char *pLine);

	// the page tells it is open (and which kind is shown), so the numbers are asked when they are old
	void PageIsOpen(int ShownKind);
	// asks everything again (the server must be a KoG server)
	void Refresh(bool Force);
	// asks for the first hundred places of one ladder, five at a time (about a minute)
	void LoadTop100(int Kind);
	bool CanAsk() const;
	bool Busy() const { return !m_vQueue.empty() || m_WindowType != WINDOW_NONE; }
	int PendingQuestions() const { return (int)m_vQueue.size(); }
	bool DeepLoading() const { return m_DeepKind >= 0 && Busy(); }

	// the numbers of the kinds (total, fixed, season...). The unknown ones have m_At == 0.
	const SKind &Kind(int Kind) const { return m_aKinds[Kind]; }
	bool KnownKind(int Kind) const { return m_aKinds[Kind].m_At != 0 && m_aKinds[Kind].m_Value >= 0; }
	// total points and the place on the ladder, -1 and 0 while unknown
	long long Points() const { return m_aKinds[CCRankParse::KIND_TOTAL].m_Value; }
	int Rank() const { return m_aKinds[CCRankParse::KIND_TOTAL].m_Rank; }
	// the name of a ladder that only the server knows ("MVP"), empty for the other kinds
	const char *ExtraLabel(int Kind) const;

	// the ladders: what the last questions brought
	bool HasLadder(int Kind) const { return !m_aTopCommand[Kind].empty() || !m_aLadders[Kind].empty(); }
	const CCRankParse::SLadderEntry *LadderAt(int Kind, int Rank) const;
	// how many of the places 1..100 are known
	int LoadedTop(int Kind) const;
	// the points of a place, -1 while unknown
	long long Threshold(int Kind, int Place) const;
	// points still missing to a place: 0 when you are there, -1 when not known
	long long MissingTo(int Kind, int Place) const;
	bool InTop(int Kind, int Place) const { return m_aKinds[Kind].m_Rank > 0 && m_aKinds[Kind].m_Rank <= Place; }
	int64_t LadderTime(int Kind) const { return m_aLadderAt[Kind]; }

	int64_t UpdatedAt() const { return m_UpdatedAt; }
	// the last time a server answered (the ladders are only as new as this), 0 = never
	int64_t ServerAt() const { return m_ServerAt; }
	const char *LastReply() const { return m_aLastReply; }
	// the chat commands of the server that matter here, for a line of help under the table ("top5points, ...")
	const std::string &CommandsText() const { return m_CommandsText; }
	// the server did not answer to the last question
	bool NoAnswer() const { return m_NoAnswer; }

private:
	enum
	{
		WINDOW_NONE = 0,
		WINDOW_POINTS,
		WINDOW_TOP,
	};
	struct SQuestion
	{
		int m_Type = WINDOW_POINTS;
		int m_Kind = CCRankParse::KIND_TOTAL;
		int m_Start = 1;
		bool m_Near = false; // the place is the one around the player, worked out when it is sent
		bool m_Slow = false; // a longer gap after it (the long loading)
		std::string m_Command;
	};
	struct SPointsCommand
	{
		std::string m_Name;
		int m_Kind = CCRankParse::KIND_TOTAL;
	};

	SKind m_aKinds[CCRankParse::NUM_KINDS];
	std::map<int, CCRankParse::SLadderEntry> m_aLadders[CCRankParse::NUM_KINDS];
	int64_t m_aLadderAt[CCRankParse::NUM_KINDS] = {};
	std::string m_aTopCommand[CCRankParse::NUM_KINDS]; // "top5points" and so on, empty: the server has none
	bool m_aTopTakesStart[CCRankParse::NUM_KINDS] = {};
	char m_aExtraLabel[3][24] = {"", "", ""};
	std::vector<SPointsCommand> m_vPointsCommands;
	std::string m_CommandsText;
	size_t m_NumCommandsSeen = 0;
	char m_aName[16 * 4] = "";
	int64_t m_UpdatedAt = 0;
	int64_t m_RoundAt = 0;
	int64_t m_ServerAt = 0;
	int64_t m_OnlineSince = 0; // time_get, 0 while not on a KoG server
	int64_t m_PageOpenAt = 0;
	int m_ShownKind = CCRankParse::KIND_TOTAL;
	int m_DeepKind = -1;
	std::vector<SQuestion> m_vQueue;
	int m_WindowType = WINDOW_NONE;
	int m_WindowKind = CCRankParse::KIND_TOTAL;
	int64_t m_WindowEnd = 0; // time_get
	int64_t m_NextSend = 0; // time_get
	bool m_GotAnswer = false;
	bool m_NoAnswer = false;
	bool m_Dirty = false;
	int64_t m_SavedAt = 0;
	int64_t m_SiteAt = 0;
	char m_aLastReply[160] = "";

	void SetKind(int Kind, long long Value, int Rank, int64_t At);
	void StartRound(bool Full);
	void SendNext();
	void TakeFromSite();
	void KeepOwnName();
	void FindCommands();
	void Load();
	void Save();
};

#endif
