/* Cr1stal Client: the map of the day and the client level. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_DAILY_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_DAILY_H

#include "cclient_dailypick.h"

#include <game/client/component.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class IHttpRequest;

// Every day one KoG map is the map of the day, the same for every player of the client (the list comes from
// the site, the choice depends only on the date). Your best time on it goes to a table of the day.
// Finishing it also gives experience for the client level.
class CCDaily : public CComponent
{
public:
	struct SEntry
	{
		std::string m_Name;
		std::string m_Key;
		int m_Ms = 0;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;

	// the map of today, false while the list is not loaded yet
	bool HasMap() const { return m_HasMap; }
	const CCDailyPick::SMap &Map() const { return m_Map; }
	const char *Day() const { return m_Day.c_str(); }
	// seconds until the next map
	int SecondsLeft() const;

	// the table of today, fastest first
	const std::vector<SEntry> &Table() const { return m_vTable; }
	bool TableLoading() const { return m_pTable != nullptr; }
	// your best time today in ms (0 if none) and your place in the table (0 if not in it)
	int MyBestMs() const;
	int MyPlace() const;
	// asks for the table again (at most every 20 seconds)
	void RefreshTable();

	// called by the playtime when you finish a map
	void OnFinish(const char *pMap, int TimeMs);

	// ---- level ----
	int64_t Xp() const;
	int Level() const { return CCDailyPick::LevelOfXp(Xp()); }
	// 0..1 inside the current level
	float LevelProgress() const;
	int DailyDays() const { return (int)m_vDoneDays.size(); }

	static void FormatMs(int Ms, char *pBuf, int BufSize);

private:
	std::vector<CCDailyPick::SCategory> m_vList;
	std::shared_ptr<IHttpRequest> m_pList;
	int64_t m_ListTry = 0;
	// the list of the site was loaded at least once (before that the list that comes with the client is used)
	bool m_SiteList = false;

	bool m_HasMap = false;
	CCDailyPick::SMap m_Map;
	std::string m_Day;

	std::shared_ptr<IHttpRequest> m_pTable;
	std::vector<SEntry> m_vTable;
	std::string m_TableDay;
	int64_t m_TableAt = 0;

	// days you finished the map of the day, with your best time ("2026-11-28 83456 Mapname")
	struct SDone
	{
		std::string m_Day;
		int m_Ms = 0;
		std::string m_Map;
	};
	std::vector<SDone> m_vDoneDays;
	int64_t m_NextLevelShare = 0;

	void Choose();
	void ReadList();
	void LoadBuiltInList();
	void ReadTable();
	void Load();
	void Save();
	void ShareLevel();
	static void NameKey(char (&aOut)[17], const char *pName);
};

#endif
