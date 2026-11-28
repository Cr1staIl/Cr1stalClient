/* Cr1stal Client: reading the details of a player page of the KoG site. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_KOGPARSE_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_KOGPARSE_H

// Only the standard library, so it can be tested on its own. A changed page gives empty lists, never a crash.

#include <cstdlib>
#include <string>
#include <vector>

namespace CCKogParse {

struct STeammate
{
	std::string m_Name;
	int m_Times = 0;
};

struct SBestMap
{
	std::string m_Map;
	std::string m_Time;
	int m_Place = 0;
	int m_Of = 0;
};

struct SDetails
{
	std::vector<STeammate> m_vTeammates; // "Most often with", most first
	std::vector<SBestMap> m_vBestMaps; // best placements
	std::string m_MostPlayed; // the map played most often
	int m_MostPlayedTimes = 0;
	int m_MapsFinished = -1;
	int m_MapsTotal = -1;

	bool Empty() const { return m_vTeammates.empty() && m_vBestMaps.empty() && m_MostPlayed.empty() && m_MapsFinished < 0; }
};

// "&amp;" and friends back to text, tags removed, spaces trimmed
inline std::string DecodeHtml(const std::string &In)
{
	std::string Out;
	Out.reserve(In.size());
	bool InTag = false;
	for(size_t i = 0; i < In.size(); i++)
	{
		const char c = In[i];
		if(c == '<')
		{
			InTag = true;
			continue;
		}
		if(InTag)
		{
			if(c == '>')
				InTag = false;
			continue;
		}
		if(c == '&')
		{
			const size_t End = In.find(';', i);
			if(End != std::string::npos && End - i <= 10)
			{
				const std::string Entity = In.substr(i + 1, End - i - 1);
				std::string Rep;
				if(Entity == "amp")
					Rep = "&";
				else if(Entity == "lt")
					Rep = "<";
				else if(Entity == "gt")
					Rep = ">";
				else if(Entity == "quot")
					Rep = "\"";
				else if(Entity == "apos" || Entity == "#039" || Entity == "#39")
					Rep = "'";
				else if(!Entity.empty() && Entity[0] == '#')
				{
					unsigned long Code = Entity.size() > 1 && (Entity[1] == 'x' || Entity[1] == 'X') ? std::strtoul(Entity.c_str() + 2, nullptr, 16) : std::strtoul(Entity.c_str() + 1, nullptr, 10);
					// as utf-8
					if(Code < 0x80)
						Rep += (char)Code;
					else if(Code < 0x800)
					{
						Rep += (char)(0xC0 | (Code >> 6));
						Rep += (char)(0x80 | (Code & 0x3F));
					}
					else if(Code < 0x10000)
					{
						Rep += (char)(0xE0 | (Code >> 12));
						Rep += (char)(0x80 | ((Code >> 6) & 0x3F));
						Rep += (char)(0x80 | (Code & 0x3F));
					}
					else if(Code < 0x110000)
					{
						Rep += (char)(0xF0 | (Code >> 18));
						Rep += (char)(0x80 | ((Code >> 12) & 0x3F));
						Rep += (char)(0x80 | ((Code >> 6) & 0x3F));
						Rep += (char)(0x80 | (Code & 0x3F));
					}
				}
				if(!Rep.empty())
				{
					Out += Rep;
					i = End;
					continue;
				}
			}
		}
		Out += c;
	}
	// trim and squeeze spaces
	std::string Clean;
	bool Space = false;
	for(char c : Out)
	{
		if(c == ' ' || c == '\t' || c == '\n' || c == '\r')
		{
			Space = !Clean.empty();
			continue;
		}
		if(Space)
			Clean += ' ';
		Space = false;
		Clean += c;
	}
	return Clean;
}

// the first whole number in the text, "2,934" gives 2934
inline int Number(const std::string &Text, size_t From = 0)
{
	size_t i = From;
	while(i < Text.size() && !(Text[i] >= '0' && Text[i] <= '9'))
		i++;
	long long Value = -1;
	for(; i < Text.size() && ((Text[i] >= '0' && Text[i] <= '9') || Text[i] == ','); i++)
	{
		if(Text[i] == ',')
			continue;
		Value = (Value < 0 ? 0 : Value) * 10 + (Text[i] - '0');
		if(Value > 2000000000LL)
			return -1;
	}
	return (int)Value;
}

// the html between pStart and pEnd that comes after From, empty if one of them is missing
inline std::string Between(const std::string &Page, const char *pStart, const char *pEnd, size_t From = 0, size_t *pAfter = nullptr)
{
	const size_t a = Page.find(pStart, From);
	if(a == std::string::npos)
		return "";
	const size_t b = Page.find(pEnd, a + std::char_traits<char>::length(pStart));
	if(b == std::string::npos)
		return "";
	if(pAfter)
		*pAfter = b + std::char_traits<char>::length(pEnd);
	return Page.substr(a + std::char_traits<char>::length(pStart), b - a - std::char_traits<char>::length(pStart));
}

// the html of the panel with this heading id
inline std::string Section(const std::string &Page, const char *pId)
{
	const std::string Key = std::string("aria-labelledby=\"") + pId + "\"";
	const size_t a = Page.find(Key);
	if(a == std::string::npos)
		return "";
	const size_t b = Page.find("</section>", a);
	return Page.substr(a, (b == std::string::npos ? Page.size() : b) - a);
}

inline SDetails Parse(const std::string &Page)
{
	SDetails D;

	// <dt>Maps finished</dt><dd>1,087<span>/ 1,095</span></dd>
	{
		const std::string Dd = Between(Page, "<dt>Maps finished</dt>", "</dd>");
		if(!Dd.empty())
		{
			D.m_MapsFinished = Number(Dd);
			const size_t Slash = Dd.find('/');
			if(Slash != std::string::npos)
				D.m_MapsTotal = Number(Dd, Slash);
		}
	}

	// <dt>Most played map</dt><dd><a href="/maps/Himalaya">Himalaya</a> <span class="pf-sub-inline">33×</span></dd>
	{
		const std::string Dd = Between(Page, "<dt>Most played map</dt>", "</dd>");
		const std::string Name = Between(Dd, "\">", "</a>");
		if(!Name.empty())
		{
			D.m_MostPlayed = DecodeHtml(Name);
			const size_t Sub = Dd.find("pf-sub-inline");
			if(Sub != std::string::npos)
				D.m_MostPlayedTimes = Number(Dd, Sub);
		}
	}

	// the chips of "Most often with": <a href=".." class="badge ..">NAME <span class="text-muted">×108</span></a>
	{
		const std::string Team = Section(Page, "pf-team");
		size_t Pos = 0;
		while(D.m_vTeammates.size() < 10)
		{
			const size_t Badge = Team.find("class=\"badge", Pos);
			if(Badge == std::string::npos)
				break;
			const size_t Open = Team.find('>', Badge);
			const size_t Muted = Team.find("<span class=\"text-muted\">", Open);
			const size_t Close = Team.find("</a>", Open);
			if(Open == std::string::npos || Muted == std::string::npos || Close == std::string::npos || Muted > Close)
				break;
			STeammate Mate;
			Mate.m_Name = DecodeHtml(Team.substr(Open + 1, Muted - Open - 1));
			Mate.m_Times = Number(Team.substr(Muted, Close - Muted));
			if(!Mate.m_Name.empty())
				D.m_vTeammates.push_back(Mate);
			Pos = Close;
		}
	}

	// <span class="medal medal-1">1</span> <a href="/maps/shiro2">shiro2</a> <span class="pf-sub-inline">of 2,934</span></span> <span class="tabular-nums">2:49.46</span>
	{
		const std::string Best = Section(Page, "pf-best");
		size_t Pos = 0;
		while(D.m_vBestMaps.size() < 10)
		{
			const size_t Medal = Best.find("class=\"medal medal-", Pos);
			if(Medal == std::string::npos)
				break;
			size_t After = Medal;
			SBestMap Map;
			Map.m_Place = Number(Between(Best, ">", "</span>", Medal, &After));
			Map.m_Map = DecodeHtml(Between(Best, "\">", "</a>", Best.find("<a href=\"/maps/", After), &After));
			Map.m_Of = Number(Between(Best, "pf-sub-inline\">", "</span>", After, &After));
			Map.m_Time = DecodeHtml(Between(Best, "tabular-nums\">", "</span>", After, &After));
			if(!Map.m_Map.empty())
				D.m_vBestMaps.push_back(Map);
			Pos = After > Medal ? After : Medal + 1;
		}
	}
	return D;
}

} // namespace CCKogParse

#endif
