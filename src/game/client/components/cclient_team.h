/* Cr1stal Client: your team of friends and their shared KoG records. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_TEAM_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_TEAM_H

#include "cclient_kogparse.h"

#include <game/client/component.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class IHttpRequest;

// A team is a name and a short list of players (friends or not) that is kept in a file on your computer.
// The numbers of the members come from the KoG site, one page after the other, and are kept in the same file,
// so the team page has something to show offline. The shared records are the maps that two or more of the team
// have a place on in their best-maps list.
class CCTeam : public CComponent
{
public:
	static constexpr int MAX_MEMBERS = 7;

	struct SMember
	{
		std::string m_Name;
		int m_Points = -1; // -1 until the site answered
		int m_Rank = 0;
		int64_t m_FetchedAt = 0;
		int64_t m_LastTry = 0; // unix time of the last request, to not ask again and again
		bool m_Failed = false;
		CCKogParse::SDetails m_Details;
	};

	// one map of the shared records, the members who have a place on it
	struct SShared
	{
		std::string m_Map;
		struct SEntry
		{
			std::string m_Name;
			std::string m_Time;
			int m_Place = 0;
			int m_Of = 0;
		};
		std::vector<SEntry> m_vEntries;
		int m_BestPlace = 0;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;

	const char *TeamName() const { return m_aName; }
	void SetTeamName(const char *pName);
	const std::vector<SMember> &Members() const { return m_vMembers; }
	bool IsMember(const char *pName) const;
	bool Full() const { return (int)m_vMembers.size() >= MAX_MEMBERS; }
	bool Add(const char *pName);
	void Remove(int Index);

	// the page calls this while it is on screen; stale members are asked for, one at a time
	void PageIsOpen() { m_PageSeen = true; }
	// asks for everybody now
	void RefreshAll();
	bool Loading() const { return m_pRequest != nullptr; }

	// you are the first of the team, your numbers come from the profile
	bool OwnKnown() const;
	int OwnPoints() const;
	int OwnRank() const;
	const CCKogParse::SDetails &OwnDetails() const;
	const char *OwnName() const;

	// the sum of the points of everybody who is known (you included)
	int TotalPoints() const;
	int TotalFinished() const;
	// the maps of the best lists that more than one of the team have, the ones with the best place first
	std::vector<SShared> SharedRecords(int Max) const;

private:
	void Load();
	void Save() const;
	void StartNext();
	void ReadResult();
	void StartRequest(int Attempt);

	char m_aName[32] = "";
	std::vector<SMember> m_vMembers;
	bool m_PageSeen = false;
	bool m_Dirty = false;

	std::shared_ptr<IHttpRequest> m_pRequest;
	int m_RequestIndex = -1;
	int m_Attempt = 0;
	int64_t m_NextTry = 0;
};

#endif
