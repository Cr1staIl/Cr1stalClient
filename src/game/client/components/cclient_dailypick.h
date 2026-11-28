/* Cr1stal Client: which KoG map is the map of the day, and the client level. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_DAILYPICK_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_DAILYPICK_H

// Only the standard library, so it can be tested on its own. The site (assets/cc-daily.js) does exactly the
// same, so the game and the site always show the same map.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace CCDailyPick {

struct SMap
{
	std::string m_Name;
	std::string m_Category;
	int m_Points = 0;
	int m_Stars = 0;
};

struct SCategory
{
	std::string m_Name;
	std::vector<SMap> m_vMaps;
};

// the difficulty of each weekday, Monday first
inline const char *CategoryOfWeekday(int Weekday)
{
	static const char *s_apSchedule[7] = {"Main", "Hard", "Insane", "Main", "Hard", "Insane", "Extreme"};
	return s_apSchedule[((Weekday % 7) + 7) % 7];
}

// "Category=name:points:stars,name:points:stars" per line
inline std::vector<SCategory> ParseList(const std::string &Text)
{
	std::vector<SCategory> vOut;
	size_t Pos = 0;
	while(Pos < Text.size())
	{
		size_t End = Text.find('\n', Pos);
		if(End == std::string::npos)
			End = Text.size();
		std::string Line = Text.substr(Pos, End - Pos);
		Pos = End + 1;
		if(!Line.empty() && Line.back() == '\r')
			Line.pop_back();
		const size_t Eq = Line.find('=');
		if(Eq == std::string::npos || Eq == 0)
			continue;
		SCategory Category;
		Category.m_Name = Line.substr(0, Eq);
		size_t Item = Eq + 1;
		while(Item < Line.size())
		{
			size_t Comma = Line.find(',', Item);
			if(Comma == std::string::npos)
				Comma = Line.size();
			const std::string Entry = Line.substr(Item, Comma - Item);
			Item = Comma + 1;
			// the name may hold ':' only in theory, so the numbers are taken from the end
			const size_t C2 = Entry.rfind(':');
			const size_t C1 = C2 == std::string::npos || C2 == 0 ? std::string::npos : Entry.rfind(':', C2 - 1);
			SMap Map;
			Map.m_Category = Category.m_Name;
			if(C1 == std::string::npos)
				Map.m_Name = Entry;
			else
			{
				Map.m_Name = Entry.substr(0, C1);
				Map.m_Points = std::atoi(Entry.c_str() + C1 + 1);
				Map.m_Stars = std::atoi(Entry.c_str() + C2 + 1);
			}
			if(!Map.m_Name.empty())
				Category.m_vMaps.push_back(Map);
		}
		if(!Category.m_vMaps.empty())
			vOut.push_back(Category);
	}
	return vOut;
}

// FNV-1a over the bytes, 32 bit
inline uint32_t Hash(const std::string &Text)
{
	uint32_t H = 2166136261u;
	for(unsigned char c : Text)
	{
		H ^= c;
		H *= 16777619u;
	}
	return H;
}

// days since 1970-01-01 to "YYYY-MM-DD" (UTC), without the time functions of the system
inline std::string DayString(int64_t Days)
{
	// Howard Hinnant's civil_from_days
	Days += 719468;
	const int64_t Era = (Days >= 0 ? Days : Days - 146096) / 146097;
	const unsigned Doe = (unsigned)(Days - Era * 146097);
	const unsigned Yoe = (Doe - Doe / 1460 + Doe / 36524 - Doe / 146096) / 365;
	const int64_t Y = (int64_t)Yoe + Era * 400;
	const unsigned Doy = Doe - (365 * Yoe + Yoe / 4 - Yoe / 100);
	const unsigned Mp = (5 * Doy + 2) / 153;
	const unsigned D = Doy - (153 * Mp + 2) / 5 + 1;
	const unsigned M = Mp < 10 ? Mp + 3 : Mp - 9;
	char aBuf[32];
	std::snprintf(aBuf, sizeof(aBuf), "%04d-%02u-%02u", (int)(Y + (M <= 2)), M, D);
	return aBuf;
}

inline int64_t DayOf(int64_t UnixTime) { return UnixTime >= 0 ? UnixTime / 86400 : (UnixTime - 86399) / 86400; }
// 0 is Monday (1970-01-01 was a Thursday)
inline int WeekdayOf(int64_t Days) { return (int)(((Days + 3) % 7 + 7) % 7); }

// the map of the day; false when the list has no maps of that difficulty
inline bool Pick(const std::vector<SCategory> &vList, int64_t UnixTime, SMap &Out, std::string &Day)
{
	const int64_t Days = DayOf(UnixTime);
	Day = DayString(Days);
	const std::string Wanted = CategoryOfWeekday(WeekdayOf(Days));
	for(const SCategory &Category : vList)
	{
		if(Category.m_Name != Wanted || Category.m_vMaps.empty())
			continue;
		Out = Category.m_vMaps[Hash(Day) % Category.m_vMaps.size()];
		return true;
	}
	return false;
}

// ---- the client level ----
// Level L is reached at 50 * (L - 1) * L experience: 2 at 100, 5 at 1000, 10 at 4500, 20 at 19000.
inline int64_t XpOfLevel(int Level) { return Level <= 1 ? 0 : 50LL * (Level - 1) * Level; }

inline int LevelOfXp(int64_t Xp)
{
	int Level = 1;
	while(Level < 999 && XpOfLevel(Level + 1) <= Xp)
		Level++;
	return Level;
}

// experience: a minute in game 1, a finished map 30 + 4 x its KoG points, a finished map of the day 150
inline int64_t Xp(int64_t PlaySeconds, int64_t Finishes, int64_t FinishPoints, int64_t DailyDays)
{
	return PlaySeconds / 60 + Finishes * 30 + FinishPoints * 4 + DailyDays * 150;
}

// the title of a level (english, the menu translates it) and its colour as 0xRRGGBB
struct STier
{
	int m_From;
	const char *m_pTitle;
	unsigned m_Color;
};

inline const STier &TierOf(int Level)
{
	static const STier s_aTiers[] = {
		{1, "Rookie", 0xB5A9C0},
		{5, "Hooksman", 0x7CC4FF},
		{10, "Freeze walker", 0x6EE7F2},
		{15, "Gores master", 0xFF7C9E},
		{25, "Extremal", 0xFF285A},
		{40, "Legend", 0xFFC266},
		{60, "Crystal", 0xF6EEFF},
	};
	int Found = 0;
	for(int i = 0; i < (int)(sizeof(s_aTiers) / sizeof(s_aTiers[0])); i++)
		if(Level >= s_aTiers[i].m_From)
			Found = i;
	return s_aTiers[Found];
}

} // namespace CCDailyPick

#endif
