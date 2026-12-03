/* Cr1stal Client: reading the answers of a KoG server to /points and /top5points. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_RANKPARSE_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_RANKPARSE_H

// Only the standard library, so it can be tested on its own. A line that is not understood gives nothing, never a crash.

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace CCRankParse {

enum EKind
{
	KIND_TOTAL = 0,
	KIND_FIXED,
	KIND_SEASON,
	KIND_PVP,
	KIND_TEAM,
	// the ladders that only the server knows by name (like "mvp"); they have no words in the answers of /points
	KIND_EXTRA0,
	KIND_EXTRA1,
	KIND_EXTRA2,
	NUM_KINDS
};
inline constexpr int NUM_PARSED_KINDS = KIND_EXTRA0;

struct SValue
{
	int m_Kind = KIND_TOTAL;
	long long m_Value = -1; // -1: the line has no number for it
	int m_Rank = 0; // 0: the line has no place for it
};

struct SLadderEntry
{
	int m_Rank = 0;
	std::string m_Name;
	long long m_Points = 0;
};

inline std::string Lower(const std::string &In)
{
	std::string Out = In;
	for(char &c : Out)
		c = (char)std::tolower((unsigned char)c);
	return Out;
}

inline bool Contains(const std::string &Lowered, const char *pWhat)
{
	return Lowered.find(pWhat) != std::string::npos;
}

inline bool IsDigit(char c)
{
	return c >= '0' && c <= '9';
}

// the number that starts at pPos: digits, a comma between groups of digits is allowed ("16,797")
inline bool ReadNumber(const std::string &Text, size_t Pos, long long *pOut, size_t *pEnd = nullptr)
{
	if(Pos >= Text.size() || !IsDigit(Text[Pos]))
		return false;
	long long Value = 0;
	size_t i = Pos;
	while(i < Text.size())
	{
		if(IsDigit(Text[i]))
		{
			if(Value > 100000000000LL)
				return false;
			Value = Value * 10 + (Text[i] - '0');
			i++;
		}
		else if(Text[i] == ',' && i + 3 < Text.size() && IsDigit(Text[i + 1]) && IsDigit(Text[i + 2]) && IsDigit(Text[i + 3]) && (i + 4 >= Text.size() || !IsDigit(Text[i + 4])))
			i++;
		else
			break;
	}
	*pOut = Value;
	if(pEnd)
		*pEnd = i;
	return true;
}

inline std::string Trim(const std::string &In)
{
	size_t a = 0, b = In.size();
	while(a < b && std::isspace((unsigned char)In[a]))
		a++;
	while(b > a && std::isspace((unsigned char)In[b - 1]))
		b--;
	return In.substr(a, b - a);
}

// "-------- Top Points --------"
inline bool IsLadderHeader(const std::string &Line)
{
	const std::string Low = Lower(Line);
	return Low.find("---") != std::string::npos && Contains(Low, "top") && Contains(Low, "point");
}

// "12. name Points: 3,456" (the answer of /top5points, and of /points on a server of DDNet, which adds ", requested by x")
inline bool ParseLadderLine(const std::string &Line, SLadderEntry *pOut)
{
	size_t i = 0;
	while(i < Line.size() && std::isspace((unsigned char)Line[i]))
		i++;
	long long Rank = 0;
	size_t After = 0;
	if(!ReadNumber(Line, i, &Rank, &After) || After >= Line.size() || Line[After] != '.' || Rank <= 0 || Rank > 10000000)
		return false;
	const std::string Rest = Line.substr(After + 1);
	const std::string Low = Lower(Rest);
	// the last "points" word is the border between the name and the number
	size_t Word = Low.rfind("points");
	size_t Num = Word == std::string::npos ? 0 : Word + 6;
	long long Points = 0;
	std::string Name;
	if(Word != std::string::npos)
	{
		while(Num < Rest.size() && (Rest[Num] == ':' || Rest[Num] == ' ' || Rest[Num] == '='))
			Num++;
		if(!ReadNumber(Rest, Num, &Points))
			return false;
		Name = Trim(Rest.substr(0, Word));
	}
	else
	{
		// "3. name: 1,234" or "3. name 1234": the last number is the points, the rest the name
		std::string Cut = Rest;
		const size_t Req = Low.find(", requested by");
		if(Req != std::string::npos)
			Cut = Rest.substr(0, Req);
		size_t End = Cut.size();
		while(End > 0 && !IsDigit(Cut[End - 1]))
			End--;
		if(End == 0)
			return false;
		size_t Begin = End;
		while(Begin > 0 && (IsDigit(Cut[Begin - 1]) || (Cut[Begin - 1] == ',' && Begin >= 2 && IsDigit(Cut[Begin - 2]))))
			Begin--;
		if(!ReadNumber(Cut, Begin, &Points))
			return false;
		Name = Cut.substr(0, Begin);
		while(!Name.empty() && (Name.back() == ':' || Name.back() == '=' || Name.back() == '-' || Name.back() == ' '))
			Name.pop_back();
		Name = Trim(Name);
	}
	if(Name.empty())
		return false;
	pOut->m_Rank = (int)Rank;
	pOut->m_Name = Name;
	pOut->m_Points = Points;
	return true;
}

// the first number of Text that is not the place ("rank 5", "#5")
inline void FindValueAndRank(const std::string &Text, long long *pValue, int *pRank)
{
	const std::string Low = Lower(Text);
	*pValue = -1;
	*pRank = 0;
	for(size_t i = 0; i < Text.size(); i++)
	{
		if(!IsDigit(Text[i]))
			continue;
		// the start of a number, not the middle of a word like "GER3"
		if(i > 0 && std::isalpha((unsigned char)Text[i - 1]))
		{
			while(i < Text.size() && (IsDigit(Text[i]) || std::isalpha((unsigned char)Text[i])))
				i++;
			continue;
		}
		long long Number = 0;
		size_t End = i;
		if(!ReadNumber(Text, i, &Number, &End))
			break;
		// is it a place? "#12" or "rank 12" or "rank: 12" or "place 12"
		size_t Back = i;
		while(Back > 0 && (Text[Back - 1] == ' ' || Text[Back - 1] == ':' || Text[Back - 1] == '='))
			Back--;
		bool IsRank = false;
		if(Back > 0 && Text[Back - 1] == '#')
			IsRank = true;
		else if(Back >= 4 && Low.compare(Back - 4, 4, "rank") == 0)
			IsRank = true;
		else if(Back >= 5 && Low.compare(Back - 5, 5, "place") == 0)
			IsRank = true;
		if(IsRank)
		{
			if(*pRank == 0 && Number < 100000000)
				*pRank = (int)Number;
		}
		else if(*pValue < 0)
			*pValue = Number;
		i = End > i ? End - 1 : i;
	}
}

inline int KindOfSegment(const std::string &Lowered)
{
	if(Contains(Lowered, "fixed"))
		return KIND_FIXED;
	if(Contains(Lowered, "season"))
		return KIND_SEASON;
	if(Contains(Lowered, "pvp"))
		return KIND_PVP;
	if(Contains(Lowered, "team"))
		return KIND_TEAM;
	if(Contains(Lowered, "point") || Contains(Lowered, "total"))
		return KIND_TOTAL;
	return -1;
}

// "Points: 1,234 | Fixed points: 12 (rank 40) | Season points: 5" and the like: the numbers by the name of the kind
inline std::vector<SValue> ParsePointsLine(const std::string &Line)
{
	// the end of DDNet answer is not about the points
	std::string Text = Line;
	{
		const std::string Low = Lower(Text);
		const size_t Requested = Low.find(", requested by");
		if(Requested != std::string::npos)
			Text = Text.substr(0, Requested);
	}
	// segments: | ; newline and a comma followed by a space
	std::vector<std::string> vSegments;
	std::string Current;
	for(size_t i = 0; i < Text.size(); i++)
	{
		const char c = Text[i];
		if(c == '|' || c == ';' || c == '\n' || (c == ',' && i + 1 < Text.size() && Text[i + 1] == ' '))
		{
			vSegments.push_back(Current);
			Current.clear();
		}
		else
			Current += c;
	}
	vSegments.push_back(Current);

	// a segment that names two kinds ("Points: 5 / Fixed: 3") is cut in front of the second name
	{
		std::vector<std::string> vSplit;
		static const char *const s_apNames[] = {"fixed", "season", "pvp", "team", "total"};
		for(const std::string &Segment : vSegments)
		{
			const std::string Low = Lower(Segment);
			std::vector<size_t> vCuts;
			for(const char *pName : s_apNames)
			{
				const size_t Pos = Low.find(pName);
				if(Pos == std::string::npos || Pos == 0)
					continue;
				// anything before the name that is a word or a number, not only separators
				bool Content = false;
				for(size_t i = 0; i < Pos; i++)
					Content = Content || std::isalnum((unsigned char)Low[i]);
				if(Content)
					vCuts.push_back(Pos);
			}
			std::sort(vCuts.begin(), vCuts.end());
			size_t From = 0;
			for(const size_t Cut : vCuts)
			{
				vSplit.push_back(Segment.substr(From, Cut - From));
				From = Cut;
			}
			vSplit.push_back(Segment.substr(From));
		}
		vSegments = vSplit;
	}

	std::vector<SValue> vOut;
	auto Find = [&](int Kind) -> SValue * {
		for(SValue &V : vOut)
			if(V.m_Kind == Kind)
				return &V;
		return nullptr;
	};
	int LastKind = -1;
	for(const std::string &Segment : vSegments)
	{
		const std::string Low = Lower(Segment);
		long long Value;
		int Rank;
		FindValueAndRank(Segment, &Value, &Rank);
		int Kind = KindOfSegment(Low);
		if(Kind < 0)
		{
			// "(rank 40)" or "Rank: 40" alone belongs to the kind before it
			if(Rank > 0 && Value < 0 && LastKind >= 0)
			{
				SValue *pPrev = Find(LastKind);
				if(pPrev && pPrev->m_Rank == 0)
					pPrev->m_Rank = Rank;
			}
			else if(Rank > 0 && Value < 0 && Contains(Low, "rank") && vOut.empty())
			{
				SValue New;
				New.m_Kind = KIND_TOTAL;
				New.m_Rank = Rank;
				vOut.push_back(New);
				LastKind = KIND_TOTAL;
			}
			continue;
		}
		if(Value < 0 && Rank == 0)
			continue;
		SValue *pOld = Find(Kind);
		if(!pOld)
		{
			vOut.push_back(SValue());
			pOld = &vOut.back();
			pOld->m_Kind = Kind;
		}
		if(Value >= 0)
			pOld->m_Value = Value;
		if(Rank > 0)
			pOld->m_Rank = Rank;
		LastKind = Kind;
	}
	// a kind with only a place and no number is of no use
	std::vector<SValue> vClean;
	for(const SValue &V : vOut)
		if(V.m_Value >= 0 || V.m_Rank > 0)
			vClean.push_back(V);
	return vClean;
}

// what a chat command of the server is, from its name. Only the commands that give the ladder of points count:
// /top5 and /top5team are the ranks of the maps and are not of interest here.
struct SCommandKind
{
	int m_Kind = -1; // KIND_*, -1 = not of interest
	bool m_Extra = false; // a ladder with a name of its own (the label is in m_Label)
	std::string m_Label;
};
inline bool OptionalParams(const std::string &Params)
{
	return Params.empty() || Params[0] == '?';
}
inline SCommandKind ClassifyTopCommand(const std::string &Name)
{
	SCommandKind Out;
	const std::string Low = Lower(Name);
	if(Low.compare(0, 3, "top") != 0)
		return Out;
	const bool Point = Contains(Low, "point");
	if(Contains(Low, "fixed"))
		Out.m_Kind = KIND_FIXED;
	else if(Contains(Low, "season"))
		Out.m_Kind = KIND_SEASON;
	else if(Contains(Low, "pvp"))
		Out.m_Kind = KIND_PVP;
	else if(Contains(Low, "team") && Point)
		Out.m_Kind = KIND_TEAM;
	else if(Contains(Low, "mvp") || Contains(Low, "score"))
	{
		Out.m_Kind = KIND_EXTRA0;
		Out.m_Extra = true;
		Out.m_Label = Contains(Low, "mvp") ? "MVP" : "Score";
	}
	else if(Point)
		Out.m_Kind = KIND_TOTAL;
	return Out;
}
// the commands that answer with your own points: /points and its relatives
inline SCommandKind ClassifyPointsCommand(const std::string &Name)
{
	SCommandKind Out;
	const std::string Low = Lower(Name);
	if(Low.compare(0, 3, "top") == 0 || Contains(Low, "set") || Contains(Low, "reset") || Contains(Low, "give"))
		return Out;
	if(Contains(Low, "fixed") && Contains(Low, "point"))
		Out.m_Kind = KIND_FIXED;
	else if(Contains(Low, "season") && Contains(Low, "point"))
		Out.m_Kind = KIND_SEASON;
	else if(Contains(Low, "pvp") && Contains(Low, "point"))
		Out.m_Kind = KIND_PVP;
	else if(Contains(Low, "mvp"))
	{
		Out.m_Kind = KIND_EXTRA0;
		Out.m_Extra = true;
		Out.m_Label = "MVP";
	}
	else if(Low == "points" || Low == "point" || Low == "mypoints")
		Out.m_Kind = KIND_TOTAL;
	return Out;
}

// "Fixed points" of a page of the site with its tags removed: "...Total points16,797Fixed points0Season points..."
inline bool FindLabelledNumber(const std::string &Text, const char *pLabel, long long *pOut)
{
	const std::string Low = Lower(Text);
	const std::string Label = Lower(pLabel);
	size_t Pos = 0;
	while((Pos = Low.find(Label, Pos)) != std::string::npos)
	{
		size_t i = Pos + Label.size();
		// a data block of the page: "Fixed points","value":12
		if(Low.compare(i, 10, "\",\"value\":") == 0)
			i += 10;
		const size_t Limit = i + 8;
		while(i < Text.size() && i < Limit && !IsDigit(Text[i]) && !std::isalpha((unsigned char)Text[i]))
			i++;
		if(i < Text.size() && IsDigit(Text[i]) && ReadNumber(Text, i, pOut))
			return true;
		Pos += Label.size();
	}
	return false;
}

} // namespace CCRankParse

#endif
