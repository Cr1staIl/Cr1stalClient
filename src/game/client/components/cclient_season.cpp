/* Cr1stal Client: seasons with a battle pass, daily quests and cosmetics. Based on DDNet, see licence.txt. */
#include "cclient_season.h"

#include "cclient_daily.h"
#include "cclient_dailypick.h"
#include "cclient_playtime.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/shared/config.h>
#include <engine/shared/localization.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cstdlib>

static const char *const s_pSeasonFile = "cclient_season.txt";

// ---------------------------------------------------------------------------
// the season: "New Year", 2026-11-30 to 2027-01-12 (UTC days, both included)
// ---------------------------------------------------------------------------

// days since 1970-01-01 of a date (Howard Hinnant's days_from_civil)
static int64_t DaysFromCivil(int Year, int Month, int Day)
{
	Year -= Month <= 2;
	const int64_t Era = (Year >= 0 ? Year : Year - 399) / 400;
	const unsigned Yoe = (unsigned)(Year - Era * 400);
	const unsigned Doy = (153 * (Month + (Month > 2 ? -3 : 9)) + 2) / 5 + Day - 1;
	const unsigned Doe = Yoe * 365 + Yoe / 4 - Yoe / 100 + Doy;
	return Era * 146097 + (int64_t)Doe - 719468;
}

static int64_t SeasonStart() { return DaysFromCivil(2026, 11, 30) * 86400; }
static int64_t SeasonEnd() { return (DaysFromCivil(2027, 1, 12) + 1) * 86400; }

// ---------------------------------------------------------------------------
// the catalog
// ---------------------------------------------------------------------------

using SItem = CCSeason::SItem;
static const SItem s_aItems[] = {
	// emotes: the tee plays them on its pad
	{"e_none", CCSeason::CAT_EMOTE, Localizable("No emote"), CCSeason::RARITY_COMMON, 0, 0},
	{"e_wave", CCSeason::CAT_EMOTE, Localizable("Wave"), CCSeason::RARITY_COMMON, 0, 0},
	{"e_spin", CCSeason::CAT_EMOTE, Localizable("Spin"), CCSeason::RARITY_COMMON, 0, 3},
	{"e_snowflake", CCSeason::CAT_EMOTE, Localizable("Snow flurry"), CCSeason::RARITY_COMMON, 4, 0},
	{"e_hop", CCSeason::CAT_EMOTE, Localizable("Jingle hop"), CCSeason::RARITY_RARE, 8, 0},
	{"e_shiver", CCSeason::CAT_EMOTE, Localizable("Frozen shiver"), CCSeason::RARITY_RARE, 12, 0},
	{"e_heart", CCSeason::CAT_EMOTE, Localizable("Heart pop"), CCSeason::RARITY_EPIC, 16, 0},
	{"e_salute", CCSeason::CAT_EMOTE, Localizable("Fireworks"), CCSeason::RARITY_LEGENDARY, 20, 0},
	{"e_crystal", CCSeason::CAT_EMOTE, Localizable("Crystal dance"), CCSeason::RARITY_LEGENDARY, 24, 0},
	// pads
	{"p_neon", CCSeason::CAT_PAD, Localizable("Neon ring"), CCSeason::RARITY_COMMON, 0, 0},
	{"p_ember", CCSeason::CAT_PAD, Localizable("Ember"), CCSeason::RARITY_RARE, 0, 10},
	{"p_frost", CCSeason::CAT_PAD, Localizable("Frost ring"), CCSeason::RARITY_COMMON, 2, 0},
	{"p_candy", CCSeason::CAT_PAD, Localizable("Candy cane"), CCSeason::RARITY_COMMON, 5, 0},
	{"p_gold", CCSeason::CAT_PAD, Localizable("Golden star"), CCSeason::RARITY_RARE, 9, 0},
	{"p_aurora", CCSeason::CAT_PAD, Localizable("Aurora"), CCSeason::RARITY_EPIC, 13, 0},
	{"p_snowglobe", CCSeason::CAT_PAD, Localizable("Snow globe"), CCSeason::RARITY_EPIC, 17, 0},
	{"p_crown", CCSeason::CAT_PAD, Localizable("Crystal crown"), CCSeason::RARITY_LEGENDARY, 21, 0},
	// name plates
	{"n_classic", CCSeason::CAT_PLATE, Localizable("Classic plate"), CCSeason::RARITY_COMMON, 0, 0},
	{"n_frost", CCSeason::CAT_PLATE, Localizable("Frost plate"), CCSeason::RARITY_COMMON, 1, 0},
	{"n_candy", CCSeason::CAT_PLATE, Localizable("Candy plate"), CCSeason::RARITY_COMMON, 6, 0},
	{"n_gold", CCSeason::CAT_PLATE, Localizable("Gold plate"), CCSeason::RARITY_RARE, 10, 0},
	{"n_aurora", CCSeason::CAT_PLATE, Localizable("Aurora plate"), CCSeason::RARITY_EPIC, 14, 0},
	{"n_ember", CCSeason::CAT_PLATE, Localizable("Ember plate"), CCSeason::RARITY_EPIC, 18, 0},
	{"n_crystal", CCSeason::CAT_PLATE, Localizable("Crystal plate"), CCSeason::RARITY_LEGENDARY, 22, 0},
	// titles: shown on the plate
	{"t_none", CCSeason::CAT_TITLE, Localizable("No title"), CCSeason::RARITY_COMMON, 0, 0},
	{"t_hooksman", CCSeason::CAT_TITLE, Localizable("Hooksman"), CCSeason::RARITY_COMMON, 0, 5},
	{"t_freeze", CCSeason::CAT_TITLE, Localizable("Freeze walker"), CCSeason::RARITY_COMMON, 0, 10},
	{"t_gores", CCSeason::CAT_TITLE, Localizable("Gores master"), CCSeason::RARITY_RARE, 0, 15},
	{"t_extremal", CCSeason::CAT_TITLE, Localizable("Extremal"), CCSeason::RARITY_EPIC, 0, 25},
	{"t_legend", CCSeason::CAT_TITLE, Localizable("Legend"), CCSeason::RARITY_LEGENDARY, 0, 40},
	{"t_crystal", CCSeason::CAT_TITLE, Localizable("Crystal"), CCSeason::RARITY_LEGENDARY, 0, 60},
	{"t_snow_hooker", CCSeason::CAT_TITLE, Localizable("Snow hooker"), CCSeason::RARITY_COMMON, 3, 0},
	{"t_gift_giver", CCSeason::CAT_TITLE, Localizable("Gift giver"), CCSeason::RARITY_RARE, 7, 0},
	{"t_frostbite", CCSeason::CAT_TITLE, Localizable("Frostbite"), CCSeason::RARITY_RARE, 11, 0},
	{"t_midwinter", CCSeason::CAT_TITLE, Localizable("Midwinter"), CCSeason::RARITY_EPIC, 15, 0},
	{"t_new_year_pro", CCSeason::CAT_TITLE, Localizable("New Year pro"), CCSeason::RARITY_LEGENDARY, 19, 0},
	{"t_santa", CCSeason::CAT_TITLE, Localizable("Santa's helper"), CCSeason::RARITY_LEGENDARY, 23, 0},
	{"t_midnight", CCSeason::CAT_TITLE, Localizable("Midnight crystal"), CCSeason::RARITY_LEGENDARY, 24, 0},
};
static constexpr int s_NumItems = (int)(sizeof(s_aItems) / sizeof(s_aItems[0]));

int CCSeason::NumItems() { return s_NumItems; }
const SItem &CCSeason::ItemAt(int Index) { return s_aItems[std::clamp(Index, 0, s_NumItems - 1)]; }

const SItem *CCSeason::Find(const char *pId)
{
	for(const SItem &Item : s_aItems)
		if(str_comp(Item.m_pId, pId) == 0)
			return &Item;
	return nullptr;
}

const char *CCSeason::CategoryName(int Cat)
{
	switch(Cat)
	{
	case CAT_EMOTE: return Localizable("Emotes", "Locker");
	case CAT_PAD: return Localizable("Pads", "Locker");
	case CAT_PLATE: return Localizable("Plates", "Locker");
	case CAT_TITLE: return Localizable("Titles", "Locker");
	}
	return "";
}

ColorRGBA CCSeason::RarityColor(int Rarity)
{
	switch(Rarity)
	{
	case RARITY_RARE: return ColorRGBA(0.42f, 0.74f, 1.0f, 1.0f);
	case RARITY_EPIC: return ColorRGBA(0.80f, 0.45f, 1.0f, 1.0f);
	case RARITY_LEGENDARY: return ColorRGBA(1.0f, 0.76f, 0.32f, 1.0f);
	}
	return ColorRGBA(0.72f, 0.69f, 0.78f, 1.0f);
}

const char *CCSeason::RarityName(int Rarity)
{
	switch(Rarity)
	{
	case RARITY_RARE: return Localizable("Rare");
	case RARITY_EPIC: return Localizable("Epic");
	case RARITY_LEGENDARY: return Localizable("Legendary");
	}
	return Localizable("Common");
}

const char *CCSeason::DefaultItem(int Cat)
{
	switch(Cat)
	{
	case CAT_EMOTE: return "e_wave";
	case CAT_PAD: return "p_neon";
	case CAT_PLATE: return "n_classic";
	}
	return "t_none";
}

int CCSeason::ItemsOfTier(int Tier, const SItem **ppOut, int Max)
{
	int Num = 0;
	for(const SItem &Item : s_aItems)
		if(Item.m_Tier == Tier && Num < Max)
			ppOut[Num++] = &Item;
	return Num;
}

// ---------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------

int64_t CCSeason::Today()
{
	return CCDailyPick::DayOf(time_timestamp());
}

void CCSeason::OnInit()
{
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
		str_copy(m_aaEquipped[Cat], DefaultItem(Cat));
	Load();
	m_Loaded = true;
}

void CCSeason::OnShutdown()
{
	if(m_Dirty)
		Save();
}

void CCSeason::NewDay(int64_t Day)
{
	m_QuestDay = Day;
	m_SnapSeconds = GameClient()->m_CPlaytime.Total();
	m_SnapPoints = GameClient()->m_CPlaytime.Points();
	m_TodayFinishes = 0;
	m_TodayHard = 0;
	m_PaidMask = 0;
	m_Dirty = true;
}

CCSeason::EPhase CCSeason::Phase() const
{
	const int64_t Now = time_timestamp();
	if(Now < SeasonStart())
		return PHASE_BEFORE;
	if(Now >= SeasonEnd())
		return PHASE_ENDED;
	return PHASE_ACTIVE;
}

int64_t CCSeason::SecondsLeft() const
{
	const int64_t Now = time_timestamp();
	switch(Phase())
	{
	case PHASE_BEFORE: return SeasonStart() - Now;
	case PHASE_ACTIVE: return SeasonEnd() - Now;
	default: return 0;
	}
}

const char *CCSeason::SeasonName() const
{
	return Localize("New Year");
}

int64_t CCSeason::Sp() const
{
	if(m_BaseXp < 0 || Phase() == PHASE_BEFORE)
		return 0;
	return std::max<int64_t>(0, GameClient()->m_CDaily.Xp() - m_BaseXp) + m_Bonus;
}

int CCSeason::Tier() const
{
	return (int)std::min<int64_t>(NUM_TIERS, Sp() / SP_PER_TIER);
}

float CCSeason::TierProgress() const
{
	if(Tier() >= NUM_TIERS)
		return 1.0f;
	return std::clamp((float)(Sp() % SP_PER_TIER) / (float)SP_PER_TIER, 0.0f, 1.0f);
}

bool CCSeason::SnowOn() const
{
	return g_Config.m_CcSeasonSnow && Phase() == PHASE_ACTIVE;
}

bool CCSeason::Owned(const SItem &Item) const
{
	if(Item.m_Tier > 0)
		return Tier() >= Item.m_Tier;
	if(Item.m_Level > 0)
		return GameClient()->m_CDaily.Level() >= Item.m_Level;
	return true;
}

void CCSeason::UnlockText(const SItem &Item, char *pBuf, int BufSize) const
{
	if(Item.m_Tier > 0)
		str_format(pBuf, BufSize, Localize("Battle pass tier %d"), Item.m_Tier);
	else if(Item.m_Level > 0)
		str_format(pBuf, BufSize, Localize("Client level %d"), Item.m_Level);
	else
		str_copy(pBuf, Localize("Free"), BufSize);
}

void CCSeason::Equip(int Cat, const char *pId)
{
	const SItem *pItem = Find(pId);
	if(!pItem || pItem->m_Cat != Cat || Cat < 0 || Cat >= NUM_CATS || !Owned(*pItem))
		return;
	str_copy(m_aaEquipped[Cat], pId, sizeof(m_aaEquipped[Cat]));
	m_Dirty = true;
	Save();
}

// ---------------------------------------------------------------------------
// quests
// ---------------------------------------------------------------------------

CCSeason::SQuest CCSeason::Quest(int Index) const
{
	const int64_t Day = m_QuestDay >= 0 ? m_QuestDay : Today();
	const uint32_t Seed = CCDailyPick::Hash(CCDailyPick::DayString(Day) + "/quests");
	SQuest Quest;
	Quest.m_Type = (int)((Seed % NUM_QUEST_TYPES + Index) % NUM_QUEST_TYPES);
	const int Variant = (int)(((Seed >> 8) + Index) % 3);
	static const int s_aPlayGoals[3] = {20, 30, 45};
	static const int s_aPlayRewards[3] = {50, 70, 100};
	static const int s_aFinishGoals[3] = {1, 2, 3};
	static const int s_aFinishRewards[3] = {60, 90, 120};
	static const int s_aPointGoals[3] = {5, 10, 15};
	static const int s_aPointRewards[3] = {70, 100, 130};
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Quest.m_Goal = s_aPlayGoals[Variant];
		Quest.m_Reward = s_aPlayRewards[Variant];
		break;
	case QUEST_FINISH:
		Quest.m_Goal = s_aFinishGoals[Variant];
		Quest.m_Reward = s_aFinishRewards[Variant];
		break;
	case QUEST_POINTS:
		Quest.m_Goal = s_aPointGoals[Variant];
		Quest.m_Reward = s_aPointRewards[Variant];
		break;
	case QUEST_DAILY_MAP:
		Quest.m_Goal = 1;
		Quest.m_Reward = 120;
		break;
	default:
		Quest.m_Goal = 1;
		Quest.m_Reward = 100;
		break;
	}
	return Quest;
}

int CCSeason::QuestProgress(int Index) const
{
	const SQuest Quest = this->Quest(Index);
	int Value = 0;
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Value = (int)std::max<int64_t>(0, (GameClient()->m_CPlaytime.Total() - m_SnapSeconds) / 60);
		break;
	case QUEST_FINISH:
		Value = m_TodayFinishes;
		break;
	case QUEST_POINTS:
		Value = std::max(0, GameClient()->m_CPlaytime.Points() - m_SnapPoints);
		break;
	case QUEST_DAILY_MAP:
		Value = GameClient()->m_CDaily.HasMap() && GameClient()->m_CDaily.MyBestMs() > 0 ? 1 : 0;
		break;
	default:
		Value = m_TodayHard;
		break;
	}
	return std::min(Value, Quest.m_Goal);
}

bool CCSeason::QuestDone(int Index) const
{
	return QuestProgress(Index) >= Quest(Index).m_Goal;
}

int CCSeason::SecondsToNewQuests() const
{
	return (int)(((Today() + 1) * 86400) - time_timestamp());
}

void CCSeason::QuestText(const SQuest &Quest, char *pBuf, int BufSize)
{
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		str_format(pBuf, BufSize, Localize("Play %d minutes"), Quest.m_Goal);
		break;
	case QUEST_FINISH:
		str_format(pBuf, BufSize, Quest.m_Goal == 1 ? Localize("Finish %d map") : Localize("Finish %d maps"), Quest.m_Goal);
		break;
	case QUEST_POINTS:
		str_format(pBuf, BufSize, Localize("Earn %d KoG points on new maps"), Quest.m_Goal);
		break;
	case QUEST_DAILY_MAP:
		str_copy(pBuf, Localize("Finish the map of the day"), BufSize);
		break;
	default:
		str_copy(pBuf, Localize("Finish a map of Hard or higher"), BufSize);
		break;
	}
}

void CCSeason::OnFinish(int Category)
{
	if(m_QuestDay != Today())
		NewDay(Today());
	m_TodayFinishes++;
	if(Category == CCPlaytime::CAT_HARD || Category == CCPlaytime::CAT_INSANE || Category == CCPlaytime::CAT_EXTREME)
		m_TodayHard++;
	m_Dirty = true;
	m_NextCheck = 0;
}

void CCSeason::ShowToast(const char *pText)
{
	str_copy(m_aToast, pText);
	m_ToastTime = time_get();
	if(Client()->State() == IClient::STATE_ONLINE)
		GameClient()->Echo(pText);
}

float CCSeason::ToastAlpha() const
{
	if(m_aToast[0] == '\0')
		return 0.0f;
	const float Age = (float)(time_get() - m_ToastTime) / (float)time_freq();
	if(Age < 4.0f)
		return std::min(1.0f, Age * 6.0f);
	return std::max(0.0f, 1.0f - (Age - 4.0f) * 2.0f);
}

void CCSeason::CheckQuests()
{
	for(int i = 0; i < NUM_QUESTS; i++)
	{
		if((m_PaidMask & (1 << i)) || !QuestDone(i))
			continue;
		m_PaidMask |= 1 << i;
		m_Dirty = true;
		if(Phase() != PHASE_ACTIVE)
			continue;
		const SQuest Quest = this->Quest(i);
		m_Bonus += Quest.m_Reward;
		char aText[96];
		str_format(aText, sizeof(aText), Localize("Quest done: +%d season points"), Quest.m_Reward);
		ShowToast(aText);
	}
}

void CCSeason::OnUpdate()
{
	if(!m_Loaded)
		return;
	const int64_t Now = time_get();
	if(Now < m_NextCheck)
		return;
	m_NextCheck = Now + time_freq();

	if(m_QuestDay != Today())
		NewDay(Today());
	// the experience of the client when the season began for you
	if(Phase() != PHASE_BEFORE && m_BaseXp < 0)
	{
		m_BaseXp = GameClient()->m_CDaily.Xp();
		m_Dirty = true;
	}
	CheckQuests();
	if(m_Dirty && Now - m_LastSave > time_freq() * 10)
		Save();
}

// ---------------------------------------------------------------------------
// save and load
// ---------------------------------------------------------------------------

void CCSeason::Load()
{
	char *pFile = Storage()->ReadFileStr(s_pSeasonFile, IStorage::TYPE_SAVE);
	if(pFile)
	{
		char *pLine = pFile;
		while(pLine && *pLine)
		{
			char *pEnd = (char *)str_find(pLine, "\n");
			if(pEnd)
				*pEnd = '\0';
			if(str_startswith(pLine, "eq "))
			{
				const int Cat = str_toint(pLine + 3);
				const char *pId = str_find(pLine + 3, " ");
				const SItem *pItem = pId ? Find(pId + 1) : nullptr;
				if(pItem && Cat >= 0 && Cat < NUM_CATS && pItem->m_Cat == Cat)
					str_copy(m_aaEquipped[Cat], pItem->m_pId, sizeof(m_aaEquipped[Cat]));
			}
			else if(str_startswith(pLine, "base "))
				m_BaseXp = str_toint64_base(pLine + 5);
			else if(str_startswith(pLine, "bonus "))
				m_Bonus = str_toint64_base(pLine + 6);
			else if(str_startswith(pLine, "day "))
				m_QuestDay = str_toint64_base(pLine + 4);
			else if(str_startswith(pLine, "snap "))
			{
				m_SnapSeconds = str_toint64_base(pLine + 5);
				const char *pSpace = str_find(pLine + 5, " ");
				m_SnapPoints = pSpace ? str_toint(pSpace + 1) : 0;
			}
			else if(str_startswith(pLine, "today "))
			{
				m_TodayFinishes = str_toint(pLine + 6);
				const char *pSpace = str_find(pLine + 6, " ");
				m_TodayHard = pSpace ? str_toint(pSpace + 1) : 0;
			}
			else if(str_startswith(pLine, "paid "))
				m_PaidMask = str_toint(pLine + 5);
			pLine = pEnd ? pEnd + 1 : nullptr;
		}
		free(pFile);
	}
	// a different day than the one that was saved: new quests
	if(m_QuestDay != Today())
		NewDay(Today());
	// an item that is not yours any more (the level went back, a new install) is taken off
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
	{
		const SItem *pItem = Find(m_aaEquipped[Cat]);
		if(!pItem || !Owned(*pItem))
			str_copy(m_aaEquipped[Cat], DefaultItem(Cat), sizeof(m_aaEquipped[Cat]));
	}
}

void CCSeason::Save()
{
	m_LastSave = time_get();
	IOHANDLE File = Storage()->OpenFile(s_pSeasonFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	char aLine[160];
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
	{
		str_format(aLine, sizeof(aLine), "eq %d %s\n", Cat, m_aaEquipped[Cat]);
		io_write(File, aLine, str_length(aLine));
	}
	str_format(aLine, sizeof(aLine), "base %lld\nbonus %lld\nday %lld\nsnap %lld %d\ntoday %d %d\npaid %d\n",
		(long long)m_BaseXp, (long long)m_Bonus, (long long)m_QuestDay, (long long)m_SnapSeconds, m_SnapPoints, m_TodayFinishes, m_TodayHard, m_PaidMask);
	io_write(File, aLine, str_length(aLine));
	io_close(File);
	m_Dirty = false;
}
