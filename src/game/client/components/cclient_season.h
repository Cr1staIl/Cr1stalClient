/* Cr1stal Client: seasons with a battle pass, daily quests and cosmetics. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_SEASON_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_SEASON_H

#include <base/color.h>

#include <game/client/component.h>

#include <cstdint>
#include <string>
#include <vector>

// The client has seasons, like a game: a season runs for some weeks, the experience you earn while it runs
// fills the battle pass, and every tier of the pass unlocks a cosmetic. Cosmetics only change how your tee,
// its pad and its name plate look in the lobby, they never change the game. Every day three new quests give
// extra season points. Everything is free and nothing is bought.
class CCSeason : public CComponent
{
public:
	enum
	{
		CAT_EMOTE = 0,
		CAT_PAD,
		CAT_PLATE,
		CAT_TITLE,
		CAT_HAT,
		CAT_FACE,
		CAT_ACC,
		CAT_FRAME, // the frame around your picture on the profile
		CAT_BANNER, // the banner of your profile
		NUM_CATS, // the things you can wear
		// the things that only open the choice of a clan (the leader of the clan wears them in the clan, nobody wears them as a person)
		CAT_CLAN_AVATAR = NUM_CATS,
		CAT_CLAN_BANNER,
	};
	enum
	{
		RARITY_COMMON = 0,
		RARITY_RARE,
		RARITY_EPIC,
		RARITY_LEGENDARY,
	};
	struct SItem
	{
		const char *m_pId;
		int m_Cat;
		const char *m_pName;
		int m_Rarity;
		int m_Tier; // battle pass tier that gives it, 0 when not from the pass
		int m_Level; // client level that gives it, 0 when not from a level
		int m_ClanLevel = 0; // level of your clan that gives it (the wardrobe of the clan), 0 when not from a clan
		int m_ClanTrophies = 0; // tournament trophies of your clan that give it
	};

	static constexpr int NUM_TIERS = 50;
	static constexpr int SP_PER_TIER = 200;
	static constexpr int NUM_QUESTS = 5;
	static constexpr int NUM_WEEKLY = 3;

	enum EPhase
	{
		PHASE_BEFORE,
		PHASE_ACTIVE,
		PHASE_ENDED,
	};

	enum
	{
		QUEST_PLAY = 0, // minutes in game
		QUEST_FINISH, // finished maps
		QUEST_POINTS, // KoG points from new maps
		QUEST_DAILY_MAP, // the map of the day
		QUEST_HARD, // a map of Hard or higher
		NUM_QUEST_TYPES,
		QUEST_DAYS = NUM_QUEST_TYPES, // weekly only: days on which three daily quests were done
	};
	struct SQuest
	{
		int m_Type = 0;
		int m_Goal = 1;
		int m_Reward = 0; // season points
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;

	// ---- catalog ----
	static int NumItems();
	static const SItem &ItemAt(int Index);
	static const SItem *Find(const char *pId);
	static const char *CategoryName(int Cat);
	static ColorRGBA RarityColor(int Rarity);
	static const char *RarityName(int Rarity);
	static const char *DefaultItem(int Cat);
	// a preset picture of a clan (avatars 6..11, banners 3..5 are rewards of the pass, the others are free)
	bool ClanAvatarOwned(int Preset) const;
	bool ClanBannerOwned(int Preset) const;
	// the items a tier gives (at most Max), returns how many
	static int ItemsOfTier(int Tier, const SItem **ppOut, int Max);

	bool Owned(const SItem &Item) const;
	const char *Equipped(int Cat) const { return Cat >= 0 && Cat < NUM_CATS ? m_aaEquipped[Cat] : ""; }
	void Equip(int Cat, const char *pId);
	// takes off what is worn but not owned any more (clan items when you leave the clan)
	void DropUnowned();
	// the item belongs to the wardrobe of the clans
	static bool IsClanItem(const SItem &Item) { return Item.m_ClanLevel > 0 || Item.m_ClanTrophies > 0; }
	// short text that says how an item is unlocked ("Tier 4", "Level 10", "")
	void UnlockText(const SItem &Item, char *pBuf, int BufSize) const;

	// ---- season ----
	const char *SeasonName() const;
	EPhase Phase() const;
	// seconds until the season ends (when active) or starts (before it), 0 after the end
	int64_t SecondsLeft() const;
	int64_t Sp() const;
	// tiers reached, 0..NUM_TIERS
	int Tier() const;
	// 0..1 on the way to the next tier
	float TierProgress() const;
	// snow in the menu while the season runs
	bool SnowOn() const;

	// ---- quests ----
	SQuest Quest(int Index) const;
	int QuestProgress(int Index) const;
	bool QuestDone(int Index) const;
	int SecondsToNewQuests() const;
	// the quests of the week: bigger goals, bigger rewards
	SQuest Weekly(int Index) const;
	int WeeklyProgress(int Index) const;
	bool WeeklyDone(int Index) const;
	int SecondsToNewWeek() const;
	static void QuestText(const SQuest &Quest, char *pBuf, int BufSize);
	// called by the playtime when you finish a map (Category is a CCPlaytime category)
	void OnFinish(int Category);

	// a message that the menu shows for a few seconds ("Quest done +80")
	const char *Toast() const { return m_aToast; }
	// 0..1 how visible the toast is
	float ToastAlpha() const;

private:
	char m_aaEquipped[NUM_CATS][24] = {};
	int64_t m_BaseXp = -1;
	int64_t m_Bonus = 0;

	// the quests of one day: counters at the start of the day and what happened since
	int64_t m_QuestDay = -1;
	int64_t m_SnapSeconds = 0;
	int m_SnapPoints = 0;
	int m_TodayFinishes = 0;
	int m_TodayHard = 0;
	int m_PaidMask = 0;

	// the quests of the week
	int64_t m_WeekIndex = -1;
	int64_t m_WeekSnapSeconds = 0;
	int m_WeekSnapPoints = 0;
	int m_WeekFinishes = 0;
	int m_WeekHard = 0;
	int m_WeekDays = 0;
	int64_t m_WeekDayCounted = -1;
	int m_WeekPaidMask = 0;

	char m_aToast[96] = "";
	int64_t m_ToastTime = 0;
	int64_t m_NextCheck = 0;
	int64_t m_LastSave = 0;
	bool m_Dirty = false;
	bool m_Loaded = false;

	void Load();
	void Save();
	void NewDay(int64_t Day);
	void NewWeek(int64_t Week);
	static int64_t WeekOf(int64_t Day) { return (Day + 3) / 7; }
	void CheckQuests();
	void ShowToast(const char *pText);
	static int64_t Today();
};

#endif
