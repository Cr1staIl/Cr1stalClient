/* Cr1stal Client: clans with roles, a weekly tournament and a wardrobe. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_CLAN_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_CLAN_H

#include <base/color.h>
#include <base/time.h>
#include <base/types.h>

#include <engine/graphics.h>
#include <engine/shared/protocol.h>

#include <game/client/ui_rect.h>

#include <game/client/component.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

class IHttpRequest;
typedef struct _json_value json_value;

// A clan is a few small notes in our database, like the lobby: the card of the clan (name, tag, picture, level),
// one note per member, applications, invitations, and every week one note per member with what they played.
// Like everything else of the client it works on trust: there are no accounts, a player is the hash of the
// nickname. Nothing here touches the game, only the clan tag in front of your name can follow the clan.
//
// Ranks: member, officer (invites, takes applications, kicks members), deputy (also changes ranks of
// members and officers, edits the look of the clan) and the leader (everything, also the rules and the end of the clan).
// Level: everybody who plays adds to the experience of the clan (KoG points, minutes, finished maps).
// Tournament: every week the clans race for the most KoG points and for the most time played together.
class CCClan : public CComponent
{
public:
	static constexpr int MAX_MEMBERS = 30;
	static constexpr int MAX_LEVEL = 30;
	static constexpr int NUM_AVATARS = 12;
	static constexpr int NUM_BANNERS = 6;
	static constexpr int NUM_PATTERNS = 6;
	static constexpr int NUM_SYMBOLS = 12;
	static constexpr int NAME_MIN_CHARS = 2;
	static constexpr int NAME_MAX_CHARS = 16;
	static constexpr int TAG_MIN_CHARS = 2;
	static constexpr int TAG_MAX_CHARS = 5;
	static constexpr int DESC_MAX_CHARS = 80;
	static constexpr int ROLE_NAME_MAX_CHARS = 12;

	enum
	{
		RANK_MEMBER = 0,
		RANK_OFFICER,
		RANK_DEPUTY,
		RANK_LEADER,
		NUM_RANKS,
	};
	enum
	{
		// avatar: drawn by the client / one of the pictures that come with the client / a picture of the leader
		AVATAR_DRAWN = 0,
		AVATAR_PRESET,
		AVATAR_UPLOAD,
	};
	enum
	{
		// banner: two colours / one of the pictures that come with the client / a picture of the leader
		BANNER_COLORS = 0,
		BANNER_PRESET,
		BANNER_UPLOAD,
	};
	enum
	{
		BOARD_POINTS = 0,
		BOARD_TIME,
		NUM_BOARDS,
	};

	struct SClan
	{
		std::string m_Id;
		std::string m_Name;
		std::string m_Tag;
		std::string m_Desc;
		std::string m_Leader;
		std::string m_RoleNames; // the four names of the ranks, separated by |
		int m_AvatarMode = AVATAR_DRAWN;
		int m_AvatarPreset = 0;
		std::string m_AvatarHash;
		int m_Pattern = 0;
		int m_Symbol = 0;
		int m_ColorA = 0xE8194C;
		int m_ColorB = 0xFF7C9E;
		int m_BannerMode = BANNER_COLORS;
		int m_BannerPreset = 0;
		std::string m_BannerHash;
		bool m_Open = true; // players may apply
		bool m_AutoAccept = false; // applications are accepted at once
		int m_Members = 0;
		int64_t m_Xp = 0;
		int m_Trophies = 0;
	};
	struct SMember
	{
		std::string m_Key;
		std::string m_Name;
		int m_Rank = RANK_MEMBER;
		int64_t m_Xp = 0; // what the player gave to the clan in total
		int64_t m_WeekPoints = 0;
		int64_t m_WeekSeconds = 0;
	};
	struct SApplication
	{
		std::string m_Key;
		std::string m_Name;
	};
	struct SInvite
	{
		std::string m_ClanId;
		std::string m_ClanName;
		std::string m_Tag;
		std::string m_By;
		int64_t m_Time = 0;
	};
	struct SBoardRow
	{
		std::string m_Id;
		std::string m_Name;
		std::string m_Tag;
		int64_t m_Points = 0;
		int64_t m_Seconds = 0;
		int m_Members = 0;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;

	// clans work when the lobby works (same database, same server clock)
	bool Enabled() const;
	// the page calls this while it is on screen, so the data is fresh
	void PageIsOpen() { m_PageSeen = time_get(); }
	// the database answered and we know whether the player has a clan
	bool Ready() const;

	// ---- your clan ----
	bool InClan() const { return !m_ClanId.empty(); }
	bool HaveCard() const { return InClan() && m_HaveOwn; }
	const SClan &Own() const { return m_Own; }
	int OwnRank() const { return m_OwnRank; }
	const std::vector<SMember> &Members() const { return m_vMembers; }
	const std::vector<SApplication> &Applications() const { return m_vApplications; }
	const std::vector<SInvite> &Invites() const { return m_vInvites; }
	// the clans of the clan list (for the search page)
	const std::vector<SClan> &Clans() const { return m_vClans; }
	const SClan *FindClan(const char *pId) const;
	bool ClansLoaded() const { return m_ClansLoaded; }

	// ---- ranks and rights ----
	const char *RankName(int Rank) const;
	static const char *DefaultRankName(int Rank);
	bool CanInvite() const { return InClan() && m_OwnRank >= RANK_OFFICER; }
	bool CanEditLook() const { return InClan() && m_OwnRank >= RANK_DEPUTY; }
	bool CanEditRules() const { return InClan() && m_OwnRank >= RANK_LEADER; }
	bool CanKick(const SMember &Target) const;
	// the rank the player could get with one step up or down, -1 when not allowed
	int NextRankUp(const SMember &Target) const;
	int NextRankDown(const SMember &Target) const;

	// ---- level ----
	static int64_t XpOfLevel(int Level);
	static int LevelOfXp(int64_t Xp);
	int Level() const { return HaveCard() ? LevelOfXp(m_Own.m_Xp) : 0; }
	int Trophies() const { return HaveCard() ? m_Own.m_Trophies : 0; }
	// 0..1 on the way to the next level
	float LevelProgress() const;
	// what the player gave to the clan this week
	int64_t OwnWeekPoints() const { return m_WeekPoints; }
	int64_t OwnWeekSeconds() const { return m_WeekSeconds; }

	// ---- actions (their answer comes through Status()) ----
	void Create(const SClan &Draft);
	void Edit(const SClan &Changed);
	void Leave();
	void Disband();
	void Kick(const SMember &Target);
	void SetRank(const SMember &Target, int Rank);
	void TransferLeader(const SMember &Target);
	// a nickname, from the friends or typed
	void InviteName(const char *pName);
	bool InvitedRecently(const char *pName) const;
	void AcceptInvite(int Index);
	void DeclineInvite(int Index);
	// applies, or joins at once when the clan accepts everybody
	void Apply(const SClan &Clan);
	bool Applied(const char *pClanId) const;
	// a member is playing Cr1stal Client right now
	bool IsOnline(const SMember &Member) const;
	void AcceptApplication(int Index);
	void RejectApplication(int Index);

	// a short text about the last thing that happened ("Clan created"), with the time it appeared
	const char *Status() const { return m_aStatus; }
	bool StatusIsError() const { return m_StatusError; }
	// 0..1 how visible the status is
	float StatusAlpha() const;

	// ---- tournament ----
	int64_t WeekIndex() const;
	int SecondsToWeekEnd() const;
	const std::vector<SBoardRow> &Board(int Board) const { return m_avBoard[Board]; }
	// who won last week (empty rows when nobody did)
	const SBoardRow &LastWinner(int Board) const { return m_aLastWinner[Board]; }
	bool BoardLoaded() const { return m_BoardLoaded; }

	// ---- pictures ----
	IGraphics::CTextureHandle AvatarTexture(const SClan &Clan);
	IGraphics::CTextureHandle BannerTexture(const SClan &Clan);
	// the pictures the leader may put into this folder are listed here (file names without the folder)
	static const char *UploadFolder() { return "cclient_clan_upload"; }
	void ListUploads(std::vector<std::string> &vOut) const;
	void OpenUploadFolder();
	// reads a PNG of the upload folder and sends it to the database, hash is the name it will have
	bool UploadImage(const char *pFile, bool Banner, std::string &Hash, char *pError, int ErrorSize);

	// ---- how it looks ----
	// the clan avatar drawn by the client (pattern, symbol, two colours)
	static void DrawDrawnAvatar(IGraphics *pGraphics, const CUIRect &Rect, const SClan &Clan, float Time);
	static ColorRGBA ColorOf(int Rgb, float Alpha = 1.0f);
	static int RgbOf(ColorRGBA Color);

private:
	struct SPoll
	{
		std::shared_ptr<IHttpRequest> m_pRequest;
		int64_t m_Next = 0;
		std::string m_For; // what the request was about, an answer for something else is thrown away
		bool Busy() const { return m_pRequest != nullptr; }
	};

	std::string m_ClanId;
	bool m_PointerLoaded = false;
	bool m_ClansLoaded = false;
	bool m_HaveOwn = false;
	SClan m_Own;
	int m_OwnRank = RANK_MEMBER;
	std::vector<SMember> m_vMembers;
	bool m_MembersLoaded = false;
	std::vector<SApplication> m_vApplications;
	std::vector<SInvite> m_vInvites;
	std::vector<SClan> m_vClans;
	std::vector<std::string> m_vIgnoredInvites;
	std::vector<std::pair<std::string, int64_t>> m_vInvitedAt;
	std::vector<std::string> m_vAppliedTo;

	char m_aOwnName[MAX_NAME_LENGTH] = "";
	char m_aOwnKey[17] = "";
	int64_t m_PageSeen = 0;
	int64_t m_JoinGrace = 0; // after joining the roster may not show us yet
	int64_t m_ClanSince = 0;

	SPoll m_Pointer, m_Card, m_ClanList, m_MembersPoll, m_ApplicationsPoll, m_InvitesPoll, m_WeekPoll, m_BoardPoll, m_PrevPoll, m_TrophyPoll;

	// what you gave this week and in total: the database value when the session began plus what happened since
	bool m_SnapValid = false;
	int64_t m_SnapWeek = -1;
	int64_t m_SnapSeconds = 0;
	int m_SnapPoints = 0;
	int m_SnapFinished = 0;
	int64_t m_BaseXp = 0;
	int64_t m_BaseWeekPoints = 0;
	int64_t m_BaseWeekSeconds = 0;
	bool m_BaseXpKnown = false;
	int64_t m_BaseWeekFor = -1; // the week the weekly base was read for
	int64_t m_WSnapSeconds = 0;
	int m_WSnapPoints = 0;
	std::map<std::string, std::pair<int64_t, int64_t>> m_WeekData; // key -> points, seconds
	int64_t m_WrittenTotalPoints = -1;
	int64_t m_WrittenTotalSeconds = -1;
	bool m_CountTrophies = false;
	std::vector<std::string> m_vWantedImages;
	int64_t m_WeekPoints = 0;
	int64_t m_WeekSeconds = 0;
	int64_t m_WrittenXp = -1;
	int64_t m_WrittenWeekPoints = -1;
	int64_t m_WrittenWeekSeconds = -1;
	int64_t m_NextContribution = 0;
	int64_t m_NextAggregate = 0;
	int64_t m_NextTotals = 0;

	// the tournament
	std::vector<SBoardRow> m_avBoard[NUM_BOARDS];
	SBoardRow m_aLastWinner[NUM_BOARDS];
	bool m_BoardLoaded = false;
	int64_t m_PrevWeekDone = -1;
	int64_t m_AwardedWeek = -1;

	// the tag in front of your name
	std::string m_AppliedTag;

	// the pictures
	IGraphics::CTextureHandle m_aAvatarPreset[NUM_AVATARS];
	IGraphics::CTextureHandle m_aBannerPreset[NUM_BANNERS];
	std::map<std::string, IGraphics::CTextureHandle> m_Downloaded;
	std::vector<std::string> m_vFailedImages;
	std::shared_ptr<IHttpRequest> m_pImageDownload;
	std::string m_DownloadingImage;

	// creating a clan checks first that the name is free
	std::shared_ptr<IHttpRequest> m_pCreateCheck;
	SClan m_Creating;

	char m_aStatus[128] = "";
	bool m_StatusError = false;
	int64_t m_StatusTime = 0;

	// ---- internals ----
	static void IdOf(char (&aOut)[17], const char *pClanName);
	int64_t NowMs() const;
	void Put(const char *pPath, const char *pBody);
	void Delete(const char *pPath);
	void SetStatus(const char *pText, bool Error);
	void ResetAll();
	void ForgetClan();
	void WriteMember(const char *pClanId, const char *pKey, const char *pName, int Rank);
	void JoinClan(const SClan &Clan, int Rank);
	std::string CardJson(const SClan &Clan) const;
	void WriteLeaf(const char *pClanId, const char *pLeaf, const std::string &RawValue);

	bool StartPoll(SPoll &Poll, const char *pUrl, int MaxSize, int64_t IntervalMs, const char *pFor = "");
	json_value *TakePoll(SPoll &Poll);

	void ReadPointer();
	void ReadCard();
	void ReadClanList();
	void ReadMembers();
	void ReadApplications();
	void ReadInvites();
	void ReadWeek();
	void ReadBoard();
	void ReadPrev();
	void ReadTrophies();
	void ParseClan(const char *pId, const json_value *pEntry, SClan &Out) const;
	void UpdatePolls();
	void UpdateContribution();
	void UpdateTotals();
	void UpdateCreate();
	void UpdateDownload();
	void UpdateTag();
	void ApplyWeekData();
	IGraphics::CTextureHandle HashedTexture(const std::string &Hash);
};

#endif
