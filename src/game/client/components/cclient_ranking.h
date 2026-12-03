/* Cr1stal Client: the points of your KoG account, your place and the top of the ladder, for the leaderboard page. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_RANKING_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_RANKING_H

#include "cclient_rankparse.h"

#include <game/client/component.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// The main menu has no server, so the numbers are collected while you play: some seconds after you joined a KoG
// server (and then now and then, if it is not switched off), and when the page is opened inside a game.
// The page of the leaderboard asks a KoG server, with the chat commands you could type yourself, for
//   /points            your points: total and the other kinds
//   /top5points 1, 6   the first ten of the ladder
//   /top5points 200    the points of place 200
//   /top5points n      the players around you
// The answers are kept out of the chat while they are read, and everything is kept in a file, so the page has
// something to show without a server. The site gives the same numbers as a second source. Nothing here plays
// for you: it only reads what the server tells anybody.
class CCRanking : public CComponent
{
public:
	static constexpr int TOP_LIMIT = 200; // the place that the clan leaders and the page look at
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

	// the page tells it is open, so the numbers are asked when they are old
	void PageIsOpen();
	// asks everything again (the server must be a KoG server)
	void Refresh(bool Force);
	bool CanAsk() const;
	bool Busy() const { return !m_vQueue.empty() || m_WindowType != WINDOW_NONE; }
	int PendingQuestions() const { return (int)m_vQueue.size(); }

	// the numbers of the kinds (total, fixed, season...). The unknown ones have m_At == 0.
	const SKind &Kind(int Kind) const { return m_aKinds[Kind]; }
	bool KnownKind(int Kind) const { return m_aKinds[Kind].m_At != 0 && m_aKinds[Kind].m_Value >= 0; }
	// total points and the place on the ladder, -1 and 0 while unknown
	long long Points() const { return m_aKinds[CCRankParse::KIND_TOTAL].m_Value; }
	int Rank() const { return m_aKinds[CCRankParse::KIND_TOTAL].m_Rank; }

	// the ladder: what the last questions brought
	const CCRankParse::SLadderEntry *LadderAt(int Rank) const;
	// the points of place TOP_LIMIT, -1 while unknown
	long long Threshold() const;
	// points still missing to place TOP_LIMIT: 0 when there already, -1 when not known
	long long MissingToTop() const;
	bool InTop() const { return Rank() > 0 && Rank() <= TOP_LIMIT; }

	int64_t UpdatedAt() const { return m_UpdatedAt; }
	// the last time a server answered (the ladder is only as new as this), 0 = never
	int64_t ServerAt() const { return m_ServerAt; }
	const char *LastReply() const { return m_aLastReply; }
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
		int m_Start = 1;
		bool m_Near = false; // the place is the one around the player, worked out when it is sent
	};

	SKind m_aKinds[CCRankParse::NUM_KINDS];
	std::map<int, CCRankParse::SLadderEntry> m_Ladder;
	char m_aName[16 * 4] = "";
	int64_t m_UpdatedAt = 0;
	int64_t m_RoundAt = 0;
	int64_t m_ServerAt = 0;
	int64_t m_OnlineSince = 0; // time_get, 0 while not on a KoG server
	int64_t m_PageOpenAt = 0;
	std::vector<SQuestion> m_vQueue;
	int m_WindowType = WINDOW_NONE;
	int64_t m_WindowEnd = 0; // time_get
	int64_t m_NextSend = 0; // time_get
	bool m_GotAnswer = false;
	bool m_NoAnswer = false;
	bool m_Dirty = false;
	int64_t m_SavedAt = 0;
	int64_t m_SiteAt = 0;
	char m_aLastReply[160] = "";

	void SetKind(int Kind, long long Value, int Rank, int64_t At);
	void StartRound();
	void SendNext();
	void TakeFromSite();
	void KeepOwnName();
	void Load();
	void Save();
};

#endif
