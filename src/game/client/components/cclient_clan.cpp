/* Cr1stal Client: clans with roles, a weekly tournament and a wardrobe. Based on DDNet, see licence.txt. */
#include "cclient_clan.h"

#include "cclient_cosmetics.h"
#include "cclient_lobby.h"
#include "cclient_playtime.h"
#include "cclient_presence.h"

#include <base/hash.h>
#include <base/io.h>
#include <base/math.h>
#include <base/mem.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/http.h>
#include <engine/image.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <chrono>
#include <cmath>

static constexpr int64_t FRESH_INVITE_MS = 24LL * 3600 * 1000;
static constexpr int MAX_AVATAR_BYTES = 350 * 1024;
static constexpr int MAX_BANNER_BYTES = 900 * 1024;
static constexpr const char *CACHE_FOLDER = "cclient_clanimg";

static const char *JsonString(const json_value *pObject, const char *pKey)
{
	const json_value *pValue = json_object_get(pObject, pKey);
	return pValue != &json_value_none && pValue->type == json_string ? pValue->u.string.ptr : nullptr;
}

static bool JsonInt(const json_value *pObject, const char *pKey, int64_t *pOut)
{
	const json_value *pValue = json_object_get(pObject, pKey);
	if(pValue == &json_value_none)
		return false;
	if(pValue->type == json_integer)
		*pOut = pValue->u.integer;
	else if(pValue->type == json_double)
		*pOut = (int64_t)pValue->u.dbl;
	else
		return false;
	return true;
}

static bool IsKey(const char *pText)
{
	if(str_length(pText) != 16)
		return false;
	for(const char *p = pText; *p; p++)
		if(!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')))
			return false;
	return true;
}

static int64_t LocalMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// number of characters (not bytes) of an UTF-8 text
static int CharCount(const char *pText)
{
	int Count = 0;
	for(const char *p = pText; *p; p++)
		if(((unsigned char)*p & 0xC0) != 0x80)
			Count++;
	return Count;
}

static std::string Escaped(const std::string &Text)
{
	char aBuf[512];
	EscapeJson(aBuf, sizeof(aBuf), Text.c_str());
	return aBuf;
}

// ---------------------------------------------------------------------------
// basics
// ---------------------------------------------------------------------------

void CCClan::IdOf(char (&aOut)[17], const char *pClanName)
{
	char aLower[96];
	str_copy(aLower, pClanName);
	for(char *p = aLower; *p; p++)
		if(*p >= 'A' && *p <= 'Z')
			*p = (char)(*p - 'A' + 'a');
	char aSalted[128];
	str_format(aSalted, sizeof(aSalted), "clan:%s", aLower);
	CCPresence::NameKey(aOut, aSalted);
}

bool CCClan::Enabled() const
{
	return g_Config.m_CcClans && GameClient()->m_CLobby.Enabled();
}

bool CCClan::Ready() const
{
	return Enabled() && GameClient()->m_CLobby.Ready() && m_PointerLoaded;
}

int64_t CCClan::NowMs() const
{
	return GameClient()->m_CLobby.Ready() ? GameClient()->m_CLobby.ServerNowMs() : LocalMs();
}

void CCClan::Put(const char *pPath, const char *pBody)
{
	GameClient()->m_CPresence.Send(pPath, "PUT", pBody);
}

void CCClan::Delete(const char *pPath)
{
	GameClient()->m_CPresence.Send(pPath, "DELETE", "null");
}

void CCClan::SetStatus(const char *pText, bool Error)
{
	str_copy(m_aStatus, pText);
	m_StatusError = Error;
	m_StatusTime = time_get();
	if(Client()->State() == IClient::STATE_ONLINE)
		GameClient()->Echo(pText);
}

float CCClan::StatusAlpha() const
{
	if(m_aStatus[0] == '\0')
		return 0.0f;
	const float Age = (float)(time_get() - m_StatusTime) / (float)time_freq();
	if(Age < 0.25f)
		return Age / 0.25f;
	return std::clamp(1.0f - (Age - 4.5f) / 1.0f, 0.0f, 1.0f);
}

ColorRGBA CCClan::ColorOf(int Rgb, float Alpha)
{
	return ColorRGBA(((Rgb >> 16) & 0xFF) / 255.0f, ((Rgb >> 8) & 0xFF) / 255.0f, (Rgb & 0xFF) / 255.0f, Alpha);
}

int CCClan::RgbOf(ColorRGBA Color)
{
	const auto Byte = [](float V) { return (int)std::clamp(V * 255.0f + 0.5f, 0.0f, 255.0f); };
	return (Byte(Color.r) << 16) | (Byte(Color.g) << 8) | Byte(Color.b);
}

const CCClan::SClan *CCClan::FindClan(const char *pId) const
{
	for(const SClan &Clan : m_vClans)
		if(Clan.m_Id == pId)
			return &Clan;
	return nullptr;
}

void CCClan::OnInit()
{
	for(int i = 0; i < NUM_AVATARS; i++)
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "cclient/clan/avatar_%d.png", i);
		m_aAvatarPreset[i] = Graphics()->LoadTexture(aPath, IStorage::TYPE_ALL);
	}
	for(int i = 0; i < NUM_BANNERS; i++)
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "cclient/clan/banner_%d.png", i);
		m_aBannerPreset[i] = Graphics()->LoadTexture(aPath, IStorage::TYPE_ALL);
	}
	Storage()->CreateFolder(CACHE_FOLDER, IStorage::TYPE_SAVE);
	Storage()->CreateFolder(UploadFolder(), IStorage::TYPE_SAVE);
}

void CCClan::OnShutdown()
{
	for(SPoll *pPoll : {&m_Pointer, &m_Card, &m_ClanList, &m_MembersPoll, &m_ApplicationsPoll, &m_InvitesPoll, &m_WeekPoll, &m_BoardPoll, &m_PrevPoll, &m_TrophyPoll})
		if(pPoll->m_pRequest)
			pPoll->m_pRequest->Abort();
}

void CCClan::ForgetClan()
{
	if(!m_AppliedTag.empty() && str_comp(g_Config.m_PlayerClan, m_AppliedTag.c_str()) == 0)
		Console()->ExecuteLine("player_clan \"\"", IConsole::CLIENT_ID_UNSPECIFIED);
	m_AppliedTag.clear();
	m_ClanId.clear();
	m_HaveOwn = false;
	m_Own = SClan();
	m_OwnRank = RANK_MEMBER;
	m_vMembers.clear();
	m_MembersLoaded = false;
	m_vApplications.clear();
	m_WeekData.clear();
	m_SnapValid = false;
	m_BaseXpKnown = false;
	m_BaseWeekFor = -1;
	m_SnapWeek = -1;
	m_WeekPoints = 0;
	m_WeekSeconds = 0;
	m_WrittenXp = m_WrittenWeekPoints = m_WrittenWeekSeconds = -1;
	m_WrittenTotalPoints = m_WrittenTotalSeconds = -1;
	for(SPoll *pPoll : {&m_Card, &m_MembersPoll, &m_ApplicationsPoll, &m_WeekPoll, &m_TrophyPoll})
	{
		if(pPoll->m_pRequest)
			pPoll->m_pRequest->Abort();
		pPoll->m_pRequest = nullptr;
		pPoll->m_Next = 0;
	}
	m_Pointer.m_Next = 0;
	GameClient()->m_CSeason.DropUnowned();
}

void CCClan::ResetAll()
{
	ForgetClan();
	m_PointerLoaded = false;
	m_vInvites.clear();
	m_vIgnoredInvites.clear();
	m_vInvitedAt.clear();
	m_vAppliedTo.clear();
	m_PrevWeekDone = -1;
	m_AwardedWeek = -1;
	m_BoardLoaded = false;
	for(SPoll *pPoll : {&m_Pointer, &m_ClanList, &m_InvitesPoll, &m_BoardPoll, &m_PrevPoll})
	{
		if(pPoll->m_pRequest)
			pPoll->m_pRequest->Abort();
		pPoll->m_pRequest = nullptr;
		pPoll->m_Next = 0;
	}
}

// ---------------------------------------------------------------------------
// ranks, level
// ---------------------------------------------------------------------------

const char *CCClan::DefaultRankName(int Rank)
{
	switch(Rank)
	{
	case RANK_OFFICER: return Localize("Officer", "Clan rank");
	case RANK_DEPUTY: return Localize("Deputy", "Clan rank");
	case RANK_LEADER: return Localize("Leader", "Clan rank");
	}
	return Localize("Member", "Clan rank");
}

const char *CCClan::RankName(int Rank) const
{
	Rank = std::clamp(Rank, 0, (int)NUM_RANKS - 1);
	static char s_aaBuf[NUM_RANKS][40];
	if(HaveCard() && !m_Own.m_RoleNames.empty())
	{
		// "Leader|Deputy|Officer|Member" from the highest rank to the lowest
		const int Wanted = NUM_RANKS - 1 - Rank;
		int Index = 0;
		size_t Start = 0;
		const std::string &Names = m_Own.m_RoleNames;
		while(true)
		{
			const size_t End = Names.find('|', Start);
			if(Index == Wanted)
			{
				const std::string Part = Names.substr(Start, End == std::string::npos ? std::string::npos : End - Start);
				if(!Part.empty())
				{
					str_copy(s_aaBuf[Rank], Part.c_str());
					return s_aaBuf[Rank];
				}
				break;
			}
			if(End == std::string::npos)
				break;
			Start = End + 1;
			Index++;
		}
	}
	return DefaultRankName(Rank);
}

bool CCClan::CanKick(const SMember &Target) const
{
	return InClan() && m_OwnRank >= RANK_OFFICER && Target.m_Rank < m_OwnRank && Target.m_Key != m_aOwnKey;
}

int CCClan::NextRankUp(const SMember &Target) const
{
	if(!InClan() || Target.m_Key == m_aOwnKey)
		return -1;
	if(m_OwnRank >= RANK_LEADER && Target.m_Rank < RANK_DEPUTY)
		return Target.m_Rank + 1;
	if(m_OwnRank == RANK_DEPUTY && Target.m_Rank == RANK_MEMBER)
		return RANK_OFFICER;
	return -1;
}

int CCClan::NextRankDown(const SMember &Target) const
{
	if(!InClan() || Target.m_Key == m_aOwnKey)
		return -1;
	if(m_OwnRank >= RANK_LEADER && Target.m_Rank > RANK_MEMBER && Target.m_Rank < RANK_LEADER)
		return Target.m_Rank - 1;
	if(m_OwnRank == RANK_DEPUTY && Target.m_Rank == RANK_OFFICER)
		return RANK_MEMBER;
	return -1;
}

int64_t CCClan::XpOfLevel(int Level)
{
	Level = std::max(Level, 1);
	return 200LL * Level * (Level - 1);
}

int CCClan::LevelOfXp(int64_t Xp)
{
	int Level = 1;
	while(Level < MAX_LEVEL && XpOfLevel(Level + 1) <= Xp)
		Level++;
	return Level;
}

float CCClan::LevelProgress() const
{
	if(!HaveCard())
		return 0.0f;
	const int Level = LevelOfXp(m_Own.m_Xp);
	if(Level >= MAX_LEVEL)
		return 1.0f;
	const int64_t From = XpOfLevel(Level);
	const int64_t To = XpOfLevel(Level + 1);
	return std::clamp((float)(m_Own.m_Xp - From) / (float)(To - From), 0.0f, 1.0f);
}

bool CCClan::IsOnline(const SMember &Member) const
{
	if(Member.m_Key == m_aOwnKey)
		return true;
	return GameClient()->m_CLobby.IsOnline(Member.m_Name.c_str());
}

int64_t CCClan::WeekIndex() const
{
	return (NowMs() / 86400000LL + 3) / 7;
}

int CCClan::SecondsToWeekEnd() const
{
	const int64_t NextStartDay = (WeekIndex() + 1) * 7 - 3;
	return (int)std::max<int64_t>(0, NextStartDay * 86400LL - NowMs() / 1000);
}

// ---------------------------------------------------------------------------
// reading
// ---------------------------------------------------------------------------

bool CCClan::StartPoll(SPoll &Poll, const char *pUrl, int MaxSize, int64_t IntervalMs, const char *pFor)
{
	const int64_t Now = time_get();
	if(Poll.m_pRequest || Now < Poll.m_Next)
		return false;
	Poll.m_Next = Now + time_freq() * IntervalMs / 1000;
	Poll.m_For = pFor;
	Poll.m_pRequest = HttpGet(pUrl);
	Poll.m_pRequest->Timeout(CTimeout{5000, 15000, 500, 10});
	Poll.m_pRequest->MaxResponseSize(MaxSize);
	Poll.m_pRequest->LogProgress(HTTPLOG::NONE);
	Http()->Run(Poll.m_pRequest);
	return true;
}

json_value *CCClan::TakePoll(SPoll &Poll)
{
	if(!Poll.m_pRequest || !Poll.m_pRequest->Done())
		return nullptr;
	std::shared_ptr<IHttpRequest> pRequest = Poll.m_pRequest;
	Poll.m_pRequest = nullptr;
	if(pRequest->State() != EHttpState::DONE)
		return nullptr;
	return pRequest->ResultJson();
}

void CCClan::ParseClan(const char *pId, const json_value *pEntry, SClan &Out) const
{
	Out = SClan();
	Out.m_Id = pId;
	const auto Str = [&](const char *pKey, std::string &Dst) {
		const char *pValue = JsonString(pEntry, pKey);
		if(pValue)
			Dst = pValue;
	};
	const auto Num = [&](const char *pKey, int &Dst, int64_t Lo, int64_t Hi) {
		int64_t Value = 0;
		if(JsonInt(pEntry, pKey, &Value))
			Dst = (int)std::clamp(Value, Lo, Hi);
	};
	Str("n", Out.m_Name);
	Str("tg", Out.m_Tag);
	Str("d", Out.m_Desc);
	Str("ld", Out.m_Leader);
	Str("rn", Out.m_RoleNames);
	Num("am", Out.m_AvatarMode, 0, 2);
	Num("ap", Out.m_AvatarPreset, 0, NUM_AVATARS - 1);
	Num("fs", Out.m_Pattern, 0, NUM_PATTERNS - 1);
	Num("fi", Out.m_Symbol, 0, NUM_SYMBOLS - 1);
	Num("fc", Out.m_ColorA, 0, 0xFFFFFF);
	Num("fd", Out.m_ColorB, 0, 0xFFFFFF);
	Num("bm", Out.m_BannerMode, 0, 2);
	Num("bp", Out.m_BannerPreset, 0, NUM_BANNERS - 1);
	int Open = 1, Auto = 0;
	Num("op", Open, 0, 1);
	Num("aa", Auto, 0, 1);
	Out.m_Open = Open != 0;
	Out.m_AutoAccept = Auto != 0;
	Num("mc", Out.m_Members, 0, MAX_MEMBERS);
	Num("tr", Out.m_Trophies, 0, 9999);
	int64_t Xp = 0;
	if(JsonInt(pEntry, "xp", &Xp))
		Out.m_Xp = std::max<int64_t>(0, Xp);
	const char *pAvatarHash = JsonString(pEntry, "ah");
	if(pAvatarHash && IsKey(pAvatarHash))
		Out.m_AvatarHash = pAvatarHash;
	const char *pBannerHash = JsonString(pEntry, "bh");
	if(pBannerHash && IsKey(pBannerHash))
		Out.m_BannerHash = pBannerHash;
	// a picture that was never uploaded falls back to the drawn one
	if(Out.m_AvatarMode == AVATAR_UPLOAD && Out.m_AvatarHash.empty())
		Out.m_AvatarMode = AVATAR_DRAWN;
	if(Out.m_BannerMode == BANNER_UPLOAD && Out.m_BannerHash.empty())
		Out.m_BannerMode = BANNER_COLORS;
}

void CCClan::ReadPointer()
{
	json_value *pJson = TakePoll(m_Pointer);
	if(!pJson)
		return;
	if(pJson->type == json_object)
	{
		const char *pClan = JsonString(pJson, "c");
		if(pClan && IsKey(pClan))
		{
			if(m_ClanId != pClan)
			{
				ForgetClan();
				m_ClanId = pClan;
				m_ClanSince = time_get();
			}
			m_PointerLoaded = true;
		}
	}
	else if(pJson->type == json_null)
	{
		m_PointerLoaded = true;
		if(InClan() && time_get() > m_JoinGrace)
		{
			ForgetClan();
			SetStatus(Localize("You are no longer in a clan"), true);
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadCard()
{
	json_value *pJson = TakePoll(m_Card);
	if(!pJson)
		return;
	if(InClan() && m_Card.m_For == m_ClanId)
	{
		if(pJson->type == json_object)
		{
			SClan Card;
			ParseClan(m_ClanId.c_str(), pJson, Card);
			if(!Card.m_Name.empty())
			{
				// what we know better than the card: the count and the experience, until the next change is written
				m_Own = Card;
				m_HaveOwn = true;
			}
		}
		else if(pJson->type == json_null && time_get() > m_JoinGrace)
		{
			char aKey[64];
			str_format(aKey, sizeof(aKey), "cu/%s", m_aOwnKey);
			Delete(aKey);
			ForgetClan();
			SetStatus(Localize("The clan does not exist any more"), true);
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadClanList()
{
	json_value *pJson = TakePoll(m_ClanList);
	if(!pJson)
		return;
	if(pJson->type == json_object || pJson->type == json_null)
	{
		std::vector<SClan> vClans;
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length; i++)
			{
				const char *pId = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				if(!IsKey(pId) || pEntry->type != json_object)
					continue;
				SClan Clan;
				ParseClan(pId, pEntry, Clan);
				if(Clan.m_Name.empty() || Clan.m_Tag.empty())
					continue;
				vClans.push_back(std::move(Clan));
			}
		}
		std::sort(vClans.begin(), vClans.end(), [](const SClan &A, const SClan &B) {
			if(A.m_Xp != B.m_Xp)
				return A.m_Xp > B.m_Xp;
			return str_comp_nocase(A.m_Name.c_str(), B.m_Name.c_str()) < 0;
		});
		m_vClans = std::move(vClans);
		m_ClansLoaded = true;
	}
	json_value_free(pJson);
}

void CCClan::ApplyWeekData()
{
	for(SMember &Member : m_vMembers)
	{
		const auto It = m_WeekData.find(Member.m_Key);
		Member.m_WeekPoints = It != m_WeekData.end() ? It->second.first : 0;
		Member.m_WeekSeconds = It != m_WeekData.end() ? It->second.second : 0;
	}
}

void CCClan::ReadMembers()
{
	json_value *pJson = TakePoll(m_MembersPoll);
	if(!pJson)
		return;
	if(InClan() && m_MembersPoll.m_For == m_ClanId && (pJson->type == json_object || pJson->type == json_null))
	{
		std::vector<SMember> vMembers;
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length; i++)
			{
				const char *pKey = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				const char *pName = pEntry->type == json_object ? JsonString(pEntry, "n") : nullptr;
				int64_t Rank = 0;
				if(!IsKey(pKey) || !pName || !JsonInt(pEntry, "r", &Rank))
					continue; // half notes (written by a player that was removed) are no members
				SMember Member;
				Member.m_Key = pKey;
				Member.m_Name = pName;
				Member.m_Rank = (int)std::clamp<int64_t>(Rank, 0, NUM_RANKS - 1);
				int64_t Xp = 0;
				if(JsonInt(pEntry, "x", &Xp))
					Member.m_Xp = std::max<int64_t>(0, Xp);
				vMembers.push_back(std::move(Member));
			}
		}
		std::sort(vMembers.begin(), vMembers.end(), [](const SMember &A, const SMember &B) {
			if(A.m_Rank != B.m_Rank)
				return A.m_Rank > B.m_Rank;
			if(A.m_Xp != B.m_Xp)
				return A.m_Xp > B.m_Xp;
			return str_comp_nocase(A.m_Name.c_str(), B.m_Name.c_str()) < 0;
		});

		const SMember *pOwn = nullptr;
		for(const SMember &Member : vMembers)
			if(Member.m_Key == m_aOwnKey)
				pOwn = &Member;
		if(!pOwn)
		{
			if(time_get() > m_JoinGrace)
			{
				char aKey[64];
				str_format(aKey, sizeof(aKey), "cu/%s", m_aOwnKey);
				Delete(aKey);
				ForgetClan();
				SetStatus(Localize("You are no longer in the clan"), true);
			}
		}
		else
		{
			m_OwnRank = pOwn->m_Rank;
			if(!m_BaseXpKnown)
			{
				m_BaseXp = pOwn->m_Xp;
				m_BaseXpKnown = true;
			}
			m_vMembers = std::move(vMembers);
			m_MembersLoaded = true;
			ApplyWeekData();

			// the card shows the count, the experience and the leader: the members keep them right
			if(m_HaveOwn && time_get() >= m_NextAggregate)
			{
				int64_t Xp = 0;
				const SMember *pLeader = nullptr;
				for(const SMember &Member : m_vMembers)
				{
					Xp += Member.m_Xp;
					if(Member.m_Rank == RANK_LEADER)
						pLeader = &Member;
				}
				bool Wrote = false;
				if(m_Own.m_Members != (int)m_vMembers.size())
				{
					m_Own.m_Members = (int)m_vMembers.size();
					WriteLeaf(m_ClanId.c_str(), "mc", std::to_string(m_Own.m_Members));
					Wrote = true;
				}
				if(m_Own.m_Xp != Xp)
				{
					m_Own.m_Xp = Xp;
					WriteLeaf(m_ClanId.c_str(), "xp", std::to_string((long long)Xp));
					Wrote = true;
				}
				if(pLeader && m_Own.m_Leader != pLeader->m_Name)
				{
					m_Own.m_Leader = pLeader->m_Name;
					WriteLeaf(m_ClanId.c_str(), "ld", "\"" + Escaped(pLeader->m_Name) + "\"");
					Wrote = true;
				}
				if(Wrote)
					m_NextAggregate = time_get() + time_freq() * 45;
			}
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadApplications()
{
	json_value *pJson = TakePoll(m_ApplicationsPoll);
	if(!pJson)
		return;
	if(InClan() && m_ApplicationsPoll.m_For == m_ClanId && (pJson->type == json_object || pJson->type == json_null))
	{
		m_vApplications.clear();
		const int64_t Now = NowMs();
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length && m_vApplications.size() < 30; i++)
			{
				const char *pKey = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				const char *pName = pEntry->type == json_object ? JsonString(pEntry, "n") : nullptr;
				int64_t Time = 0;
				if(!IsKey(pKey) || !pName || !JsonInt(pEntry, "t", &Time) || Time < Now - 7LL * 86400 * 1000)
					continue;
				SApplication App;
				App.m_Key = pKey;
				App.m_Name = pName;
				m_vApplications.push_back(std::move(App));
			}
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadInvites()
{
	json_value *pJson = TakePoll(m_InvitesPoll);
	if(!pJson)
		return;
	if(pJson->type == json_object || pJson->type == json_null)
	{
		std::vector<SInvite> vInvites;
		const int64_t Now = NowMs();
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length && vInvites.size() < 8; i++)
			{
				const char *pId = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				if(!IsKey(pId) || pEntry->type != json_object)
					continue;
				const char *pName = JsonString(pEntry, "n");
				const char *pTag = JsonString(pEntry, "tg");
				const char *pBy = JsonString(pEntry, "by");
				int64_t Time = 0;
				if(!pName || !pTag || !pBy || !JsonInt(pEntry, "t", &Time) || Time < Now - FRESH_INVITE_MS)
					continue;
				char aStamp[64];
				str_format(aStamp, sizeof(aStamp), "%s:%lld", pId, (long long)Time);
				if(std::find(m_vIgnoredInvites.begin(), m_vIgnoredInvites.end(), aStamp) != m_vIgnoredInvites.end())
					continue;
				if(m_ClanId == pId)
					continue;
				SInvite Invite;
				Invite.m_ClanId = pId;
				Invite.m_ClanName = pName;
				Invite.m_Tag = pTag;
				Invite.m_By = pBy;
				Invite.m_Time = Time;
				vInvites.push_back(std::move(Invite));
			}
		}
		for(const SInvite &Invite : vInvites)
		{
			const bool Known = std::any_of(m_vInvites.begin(), m_vInvites.end(), [&](const SInvite &Old) { return Old.m_ClanId == Invite.m_ClanId && Old.m_Time == Invite.m_Time; });
			if(!Known && Client()->State() == IClient::STATE_ONLINE)
			{
				char aText[160];
				str_format(aText, sizeof(aText), Localize("%s invites you to the clan %s"), Invite.m_By.c_str(), Invite.m_ClanName.c_str());
				GameClient()->Echo(aText);
			}
		}
		m_vInvites = std::move(vInvites);
	}
	json_value_free(pJson);
}

void CCClan::ReadWeek()
{
	json_value *pJson = TakePoll(m_WeekPoll);
	if(!pJson)
		return;
	char aFor[64];
	str_format(aFor, sizeof(aFor), "%s/%lld", m_ClanId.c_str(), (long long)WeekIndex());
	if(InClan() && m_WeekPoll.m_For == aFor && (pJson->type == json_object || pJson->type == json_null))
	{
		m_WeekData.clear();
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length; i++)
			{
				const char *pKey = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				int64_t Points = 0, Seconds = 0;
				if(!IsKey(pKey) || pEntry->type != json_object || !JsonInt(pEntry, "p", &Points) || !JsonInt(pEntry, "s", &Seconds))
					continue;
				m_WeekData[pKey] = {std::max<int64_t>(0, Points), std::max<int64_t>(0, Seconds)};
			}
		}
		ApplyWeekData();
		if(m_BaseWeekFor != WeekIndex())
		{
			// the numbers of this week that the database knows are where we continue
			const auto It = m_WeekData.find(m_aOwnKey);
			m_BaseWeekPoints = It != m_WeekData.end() ? It->second.first : 0;
			m_BaseWeekSeconds = It != m_WeekData.end() ? It->second.second : 0;
			m_BaseWeekFor = WeekIndex();
			m_SnapWeek = -1;
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadBoard()
{
	json_value *pJson = TakePoll(m_BoardPoll);
	if(!pJson)
		return;
	if(m_BoardPoll.m_For == std::to_string((long long)WeekIndex()) && (pJson->type == json_object || pJson->type == json_null))
	{
		std::vector<SBoardRow> vRows;
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length; i++)
			{
				const char *pId = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				const char *pName = pEntry->type == json_object ? JsonString(pEntry, "n") : nullptr;
				const char *pTag = pEntry->type == json_object ? JsonString(pEntry, "tg") : nullptr;
				int64_t Points = 0, Seconds = 0, Members = 0;
				if(!IsKey(pId) || !pName || !pTag || !JsonInt(pEntry, "p", &Points) || !JsonInt(pEntry, "s", &Seconds))
					continue;
				JsonInt(pEntry, "mc", &Members);
				if(m_ClansLoaded && !FindClan(pId))
					continue; // the clan does not exist any more
				SBoardRow Row;
				Row.m_Id = pId;
				Row.m_Name = pName;
				Row.m_Tag = pTag;
				Row.m_Points = std::max<int64_t>(0, Points);
				Row.m_Seconds = std::max<int64_t>(0, Seconds);
				Row.m_Members = (int)std::clamp<int64_t>(Members, 0, MAX_MEMBERS);
				vRows.push_back(std::move(Row));
			}
		}
		m_avBoard[BOARD_POINTS] = vRows;
		std::sort(m_avBoard[BOARD_POINTS].begin(), m_avBoard[BOARD_POINTS].end(), [](const SBoardRow &A, const SBoardRow &B) { return A.m_Points != B.m_Points ? A.m_Points > B.m_Points : A.m_Seconds > B.m_Seconds; });
		m_avBoard[BOARD_TIME] = vRows;
		std::sort(m_avBoard[BOARD_TIME].begin(), m_avBoard[BOARD_TIME].end(), [](const SBoardRow &A, const SBoardRow &B) { return A.m_Seconds != B.m_Seconds ? A.m_Seconds > B.m_Seconds : A.m_Points > B.m_Points; });
		m_BoardLoaded = true;
	}
	json_value_free(pJson);
}

void CCClan::ReadPrev()
{
	json_value *pJson = TakePoll(m_PrevPoll);
	if(!pJson)
		return;
	const int64_t Week = WeekIndex();
	if(m_PrevPoll.m_For == std::to_string((long long)(Week - 1)) && (pJson->type == json_object || pJson->type == json_null))
	{
		m_aLastWinner[BOARD_POINTS] = SBoardRow();
		m_aLastWinner[BOARD_TIME] = SBoardRow();
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length; i++)
			{
				const char *pId = pJson->u.object.values[i].name;
				const json_value *pEntry = pJson->u.object.values[i].value;
				const char *pName = pEntry->type == json_object ? JsonString(pEntry, "n") : nullptr;
				const char *pTag = pEntry->type == json_object ? JsonString(pEntry, "tg") : nullptr;
				int64_t Points = 0, Seconds = 0, Members = 0;
				if(!IsKey(pId) || !pName || !pTag || !JsonInt(pEntry, "p", &Points) || !JsonInt(pEntry, "s", &Seconds))
					continue;
				JsonInt(pEntry, "mc", &Members);
				SBoardRow Row;
				Row.m_Id = pId;
				Row.m_Name = pName;
				Row.m_Tag = pTag;
				Row.m_Points = Points;
				Row.m_Seconds = Seconds;
				Row.m_Members = (int)std::clamp<int64_t>(Members, 0, MAX_MEMBERS);
				// a win needs a little play: some points, half an hour together
				if(Points > 0 && (m_aLastWinner[BOARD_POINTS].m_Id.empty() || Points > m_aLastWinner[BOARD_POINTS].m_Points))
					m_aLastWinner[BOARD_POINTS] = Row;
				if(Seconds >= 1800 && (m_aLastWinner[BOARD_TIME].m_Id.empty() || Seconds > m_aLastWinner[BOARD_TIME].m_Seconds))
					m_aLastWinner[BOARD_TIME] = Row;
			}
		}
		m_PrevWeekDone = Week;
		if(InClan() && m_AwardedWeek != Week)
		{
			const int Mask = (m_aLastWinner[BOARD_POINTS].m_Id == m_ClanId ? 1 : 0) | (m_aLastWinner[BOARD_TIME].m_Id == m_ClanId ? 2 : 0);
			if(Mask)
			{
				char aPath[96];
				str_format(aPath, sizeof(aPath), "cr/%s/%lld", m_ClanId.c_str(), (long long)(Week - 1));
				Put(aPath, std::to_string(Mask).c_str());
				m_CountTrophies = true;
				m_TrophyPoll.m_Next = time_get() + time_freq() * 4;
			}
			m_AwardedWeek = Week;
		}
	}
	json_value_free(pJson);
}

void CCClan::ReadTrophies()
{
	json_value *pJson = TakePoll(m_TrophyPoll);
	if(!pJson)
		return;
	if(InClan() && m_TrophyPoll.m_For == m_ClanId)
	{
		int Count = 0;
		if(pJson->type == json_object)
			Count = (int)std::min<unsigned>(pJson->u.object.length, 9999);
		if(m_HaveOwn && Count != m_Own.m_Trophies)
		{
			m_Own.m_Trophies = Count;
			WriteLeaf(m_ClanId.c_str(), "tr", std::to_string(Count));
		}
		m_CountTrophies = false;
	}
	json_value_free(pJson);
}

void CCClan::UpdatePolls()
{
	const bool Page = time_get() - m_PageSeen < time_freq();
	char aUrl[256];
	const char *pBase = CCPresence::DatabaseUrl();
	const int64_t Week = WeekIndex();

	str_format(aUrl, sizeof(aUrl), "%s/cu/%s.json", pBase, m_aOwnKey);
	StartPoll(m_Pointer, aUrl, 1024, Page ? 15000 : 45000);
	ReadPointer();

	str_format(aUrl, sizeof(aUrl), "%s/ci/%s.json", pBase, m_aOwnKey);
	StartPoll(m_InvitesPoll, aUrl, 32 * 1024, Page ? 8000 : 40000);
	ReadInvites();

	if(Page)
	{
		str_format(aUrl, sizeof(aUrl), "%s/cx.json", pBase);
		StartPoll(m_ClanList, aUrl, 768 * 1024, 20000);
		str_format(aUrl, sizeof(aUrl), "%s/ct/%lld.json", pBase, (long long)Week);
		StartPoll(m_BoardPoll, aUrl, 192 * 1024, 20000, std::to_string((long long)Week).c_str());
	}
	ReadClanList();
	ReadBoard();

	if(InClan())
	{
		str_format(aUrl, sizeof(aUrl), "%s/cx/%s.json", pBase, m_ClanId.c_str());
		StartPoll(m_Card, aUrl, 8192, Page ? 10000 : 60000, m_ClanId.c_str());
		str_format(aUrl, sizeof(aUrl), "%s/cm/%s.json", pBase, m_ClanId.c_str());
		StartPoll(m_MembersPoll, aUrl, 96 * 1024, Page ? 8000 : 90000, m_ClanId.c_str());
		char aFor[64];
		str_format(aFor, sizeof(aFor), "%s/%lld", m_ClanId.c_str(), (long long)Week);
		str_format(aUrl, sizeof(aUrl), "%s/cw/%lld/%s.json", pBase, (long long)Week, m_ClanId.c_str());
		StartPoll(m_WeekPoll, aUrl, 96 * 1024, Page ? 10000 : 120000, aFor);
		if(CanInvite() && Page)
		{
			str_format(aUrl, sizeof(aUrl), "%s/ca/%s.json", pBase, m_ClanId.c_str());
			StartPoll(m_ApplicationsPoll, aUrl, 32 * 1024, 8000, m_ClanId.c_str());
		}
		if(m_CountTrophies)
		{
			str_format(aUrl, sizeof(aUrl), "%s/cr/%s.json", pBase, m_ClanId.c_str());
			StartPoll(m_TrophyPoll, aUrl, 16 * 1024, 5000, m_ClanId.c_str());
		}
	}
	ReadCard();
	ReadMembers();
	ReadWeek();
	ReadApplications();
	ReadTrophies();
	if(!InClan() || !CanInvite())
		m_vApplications.clear();

	// who won last week and did we? once a week, also when the page is closed
	if(m_PrevWeekDone != Week && m_PointerLoaded)
	{
		str_format(aUrl, sizeof(aUrl), "%s/ct/%lld.json", pBase, (long long)(Week - 1));
		StartPoll(m_PrevPoll, aUrl, 192 * 1024, 15000, std::to_string((long long)(Week - 1)).c_str());
	}
	ReadPrev();
}

// ---------------------------------------------------------------------------
// what you give to the clan
// ---------------------------------------------------------------------------

void CCClan::UpdateContribution()
{
	if(!InClan() || !m_MembersLoaded || !m_BaseXpKnown)
		return;
	const CCPlaytime &Playtime = GameClient()->m_CPlaytime;
	const int64_t Seconds = Playtime.Total();
	const int Points = Playtime.Points();
	const int Finished = Playtime.NumFinished();
	if(!m_SnapValid)
	{
		m_SnapSeconds = Seconds;
		m_SnapPoints = Points;
		m_SnapFinished = Finished;
		m_SnapValid = true;
	}
	const int64_t Week = WeekIndex();
	if(m_BaseWeekFor != Week)
		return; // the numbers of this week are not read yet
	if(m_SnapWeek != Week)
	{
		m_WSnapSeconds = Seconds;
		m_WSnapPoints = Points;
		m_SnapWeek = Week;
	}
	const int64_t DeltaPoints = std::max(0, Points - m_SnapPoints);
	const int64_t DeltaSeconds = std::max<int64_t>(0, Seconds - m_SnapSeconds);
	const int64_t DeltaFinished = std::max(0, Finished - m_SnapFinished);
	const int64_t Xp = m_BaseXp + DeltaPoints * 10 + DeltaSeconds / 60 + DeltaFinished * 5;
	m_WeekPoints = m_BaseWeekPoints + std::max(0, Points - m_WSnapPoints);
	m_WeekSeconds = std::min<int64_t>(604800, m_BaseWeekSeconds + std::max<int64_t>(0, Seconds - m_WSnapSeconds));

	for(SMember &Member : m_vMembers)
	{
		if(Member.m_Key == m_aOwnKey)
		{
			Member.m_Xp = std::max(Member.m_Xp, Xp);
			Member.m_WeekPoints = m_WeekPoints;
			Member.m_WeekSeconds = m_WeekSeconds;
		}
	}
	if(time_get() < m_NextContribution)
		return;
	if(Xp == m_WrittenXp && m_WeekPoints == m_WrittenWeekPoints && m_WeekSeconds == m_WrittenWeekSeconds)
		return;
	m_NextContribution = time_get() + time_freq() * 90;
	char aPath[128];
	if(Xp != m_WrittenXp)
	{
		str_format(aPath, sizeof(aPath), "cm/%s/%s/x", m_ClanId.c_str(), m_aOwnKey);
		Put(aPath, std::to_string((long long)Xp).c_str());
	}
	if(m_WeekPoints != m_WrittenWeekPoints || m_WeekSeconds != m_WrittenWeekSeconds)
	{
		str_format(aPath, sizeof(aPath), "cw/%lld/%s/%s", (long long)Week, m_ClanId.c_str(), m_aOwnKey);
		char aBody[200];
		str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"p\":%lld,\"s\":%lld,\"t\":{\".sv\":\"timestamp\"}}", Escaped(m_aOwnName).c_str(), (long long)m_WeekPoints, (long long)m_WeekSeconds);
		Put(aPath, aBody);
	}
	m_WrittenXp = Xp;
	m_WrittenWeekPoints = m_WeekPoints;
	m_WrittenWeekSeconds = m_WeekSeconds;
}

void CCClan::UpdateTotals()
{
	// the weekly numbers of the whole clan, what the tournament compares
	if(!InClan() || !m_HaveOwn || !m_MembersLoaded || m_BaseWeekFor != WeekIndex() || time_get() < m_NextTotals)
		return;
	int64_t Points = 0, Seconds = 0;
	for(const SMember &Member : m_vMembers)
	{
		Points += Member.m_WeekPoints;
		Seconds += Member.m_WeekSeconds;
	}
	if(Points == m_WrittenTotalPoints && Seconds == m_WrittenTotalSeconds)
		return;
	m_NextTotals = time_get() + time_freq() * 75;
	m_WrittenTotalPoints = Points;
	m_WrittenTotalSeconds = Seconds;
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ct/%lld/%s", (long long)WeekIndex(), m_ClanId.c_str());
	char aBody[320];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"tg\":\"%s\",\"p\":%lld,\"s\":%lld,\"mc\":%d,\"t\":{\".sv\":\"timestamp\"}}",
		Escaped(m_Own.m_Name).c_str(), Escaped(m_Own.m_Tag).c_str(), (long long)Points, (long long)Seconds, (int)m_vMembers.size());
	Put(aPath, aBody);
}

void CCClan::UpdateTag()
{
	// the tag of the clan stands in front of the name in the game, once when you join and when the clan changes it
	if(!g_Config.m_CcClanTag || !HaveCard() || m_Own.m_Tag.empty())
		return;
	if(m_AppliedTag == m_Own.m_Tag)
		return;
	if(str_find(m_Own.m_Tag.c_str(), "\"") || str_find(m_Own.m_Tag.c_str(), "\\"))
		return;
	char aCommand[96];
	str_format(aCommand, sizeof(aCommand), "player_clan \"%s\"", m_Own.m_Tag.c_str());
	Console()->ExecuteLine(aCommand, IConsole::CLIENT_ID_UNSPECIFIED);
	m_AppliedTag = m_Own.m_Tag;
}

void CCClan::OnUpdate()
{
	if(!Enabled())
	{
		if(m_PointerLoaded || InClan())
			ResetAll();
		return;
	}
	const char *pName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
	if(!pName[0] || !GameClient()->m_CLobby.Ready())
		return;
	if(str_comp(pName, m_aOwnName) != 0)
	{
		// a new nickname is a new player for the database
		ResetAll();
		str_copy(m_aOwnName, pName);
		CCPresence::NameKey(m_aOwnKey, pName);
	}
	UpdatePolls();
	UpdateCreate();
	UpdateContribution();
	UpdateTotals();
	UpdateDownload();
	UpdateTag();
}

// ---------------------------------------------------------------------------
// writing
// ---------------------------------------------------------------------------

void CCClan::WriteLeaf(const char *pClanId, const char *pLeaf, const std::string &RawValue)
{
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cx/%s/%s", pClanId, pLeaf);
	Put(aPath, RawValue.c_str());
}

std::string CCClan::CardJson(const SClan &Clan) const
{
	std::string Json = "{";
	Json += "\"n\":\"" + Escaped(Clan.m_Name) + "\",";
	Json += "\"tg\":\"" + Escaped(Clan.m_Tag) + "\",";
	Json += "\"d\":\"" + Escaped(Clan.m_Desc) + "\",";
	Json += "\"ld\":\"" + Escaped(Clan.m_Leader) + "\",";
	if(!Clan.m_RoleNames.empty())
		Json += "\"rn\":\"" + Escaped(Clan.m_RoleNames) + "\",";
	Json += "\"am\":" + std::to_string(Clan.m_AvatarMode) + ",";
	Json += "\"ap\":" + std::to_string(Clan.m_AvatarPreset) + ",";
	if(IsKey(Clan.m_AvatarHash.c_str()))
		Json += "\"ah\":\"" + Clan.m_AvatarHash + "\",";
	Json += "\"fs\":" + std::to_string(Clan.m_Pattern) + ",";
	Json += "\"fi\":" + std::to_string(Clan.m_Symbol) + ",";
	Json += "\"fc\":" + std::to_string(Clan.m_ColorA) + ",";
	Json += "\"fd\":" + std::to_string(Clan.m_ColorB) + ",";
	Json += "\"bm\":" + std::to_string(Clan.m_BannerMode) + ",";
	Json += "\"bp\":" + std::to_string(Clan.m_BannerPreset) + ",";
	if(IsKey(Clan.m_BannerHash.c_str()))
		Json += "\"bh\":\"" + Clan.m_BannerHash + "\",";
	Json += "\"op\":" + std::to_string(Clan.m_Open ? 1 : 0) + ",";
	Json += "\"aa\":" + std::to_string(Clan.m_AutoAccept ? 1 : 0) + ",";
	Json += "\"mc\":" + std::to_string(std::max(1, Clan.m_Members)) + ",";
	Json += "\"xp\":" + std::to_string((long long)Clan.m_Xp) + ",";
	Json += "\"tr\":" + std::to_string(Clan.m_Trophies) + ",";
	Json += "\"t\":{\".sv\":\"timestamp\"}}";
	return Json;
}

void CCClan::WriteMember(const char *pClanId, const char *pKey, const char *pName, int Rank)
{
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cm/%s/%s", pClanId, pKey);
	char aBody[200];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"r\":%d,\"x\":0,\"t\":{\".sv\":\"timestamp\"}}", Escaped(pName).c_str(), Rank);
	Put(aPath, aBody);
	// the player finds the clan under his own key
	str_format(aPath, sizeof(aPath), "cu/%s", pKey);
	str_format(aBody, sizeof(aBody), "{\"c\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}", pClanId);
	Put(aPath, aBody);
}

void CCClan::JoinClan(const SClan &Clan, int Rank)
{
	m_vMembers.clear();
	m_MembersLoaded = false;
	m_ClanId = Clan.m_Id;
	m_Own = Clan;
	m_HaveOwn = !Clan.m_Name.empty();
	m_Own.m_Members = std::max(1, Clan.m_Members + (Rank == RANK_LEADER ? 0 : 1));
	m_OwnRank = Rank;
	m_JoinGrace = time_get() + time_freq() * 25;
	m_SnapValid = false;
	m_BaseXpKnown = false;
	m_BaseXp = 0;
	m_BaseWeekFor = -1;
	m_SnapWeek = -1;
	m_WrittenXp = m_WrittenWeekPoints = m_WrittenWeekSeconds = -1;
	m_WrittenTotalPoints = m_WrittenTotalSeconds = -1;
	m_WeekData.clear();
	m_PointerLoaded = true;
	for(SPoll *pPoll : {&m_Card, &m_MembersPoll, &m_WeekPoll, &m_ApplicationsPoll})
		pPoll->m_Next = time_get() + time_freq() * 3;
	WriteMember(m_ClanId.c_str(), m_aOwnKey, m_aOwnName, Rank);
	// the invitations and applications of this clan are done
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ci/%s/%s", m_aOwnKey, m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "ca/%s/%s", m_ClanId.c_str(), m_aOwnKey);
	Delete(aPath);
	m_vInvites.erase(std::remove_if(m_vInvites.begin(), m_vInvites.end(), [&](const SInvite &Invite) { return Invite.m_ClanId == m_ClanId; }), m_vInvites.end());
	GameClient()->m_CSeason.DropUnowned();
}

static bool ValidText(const std::string &Text, int MinChars, int MaxChars)
{
	const int Chars = CharCount(Text.c_str());
	if(Chars < MinChars || Chars > MaxChars)
		return false;
	// no quotes or slashes, they would break the commands and the notes
	return Text.find('"') == std::string::npos && Text.find('\\') == std::string::npos && Text.find('|') == std::string::npos;
}

void CCClan::Create(const SClan &Draft)
{
	if(!Ready())
	{
		SetStatus(Localize("No connection to the clan service yet"), true);
		return;
	}
	if(InClan())
	{
		SetStatus(Localize("Leave your clan first"), true);
		return;
	}
	if(m_pCreateCheck)
		return;
	if(!ValidText(Draft.m_Name, NAME_MIN_CHARS, NAME_MAX_CHARS))
	{
		char aText[128];
		str_format(aText, sizeof(aText), Localize("The name needs %d to %d characters, without quotes"), NAME_MIN_CHARS, NAME_MAX_CHARS);
		SetStatus(aText, true);
		return;
	}
	if(!ValidText(Draft.m_Tag, TAG_MIN_CHARS, TAG_MAX_CHARS))
	{
		char aText[128];
		str_format(aText, sizeof(aText), Localize("The tag needs %d to %d characters, without quotes"), TAG_MIN_CHARS, TAG_MAX_CHARS);
		SetStatus(aText, true);
		return;
	}
	if(CharCount(Draft.m_Desc.c_str()) > DESC_MAX_CHARS || Draft.m_Desc.find('"') != std::string::npos || Draft.m_Desc.find('\\') != std::string::npos)
	{
		SetStatus(Localize("The description is too long or has quotes"), true);
		return;
	}
	m_Creating = Draft;
	for(char &Char : m_Creating.m_Tag)
		if(Char >= 'a' && Char <= 'z')
			Char = (char)(Char - 'a' + 'A');
	char aId[17];
	IdOf(aId, m_Creating.m_Name.c_str());
	m_Creating.m_Id = aId;
	m_Creating.m_Leader = m_aOwnName;
	m_Creating.m_Members = 1;
	m_Creating.m_Xp = 0;
	m_Creating.m_Trophies = 0;
	char aUrl[256];
	str_format(aUrl, sizeof(aUrl), "%s/cx/%s.json?shallow=true", CCPresence::DatabaseUrl(), aId);
	m_pCreateCheck = HttpGet(aUrl);
	m_pCreateCheck->Timeout(CTimeout{5000, 15000, 500, 10});
	m_pCreateCheck->MaxResponseSize(2048);
	m_pCreateCheck->LogProgress(HTTPLOG::NONE);
	Http()->Run(m_pCreateCheck);
	SetStatus(Localize("Creating the clan..."), false);
}

void CCClan::UpdateCreate()
{
	if(!m_pCreateCheck || !m_pCreateCheck->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = m_pCreateCheck;
	m_pCreateCheck = nullptr;
	json_value *pJson = pRequest->State() == EHttpState::DONE ? pRequest->ResultJson() : nullptr;
	if(!pJson)
	{
		SetStatus(Localize("No connection to the clan service"), true);
		return;
	}
	if(pJson->type == json_null && !InClan())
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "cx/%s", m_Creating.m_Id.c_str());
		Put(aPath, CardJson(m_Creating).c_str());
		const SClan Created = m_Creating;
		JoinClan(Created, RANK_LEADER);
		char aText[128];
		str_format(aText, sizeof(aText), Localize("The clan %s was created"), Created.m_Name.c_str());
		SetStatus(aText, false);
	}
	else if(pJson->type != json_null)
		SetStatus(Localize("A clan with this name exists already"), true);
	json_value_free(pJson);
}

void CCClan::Edit(const SClan &Changed)
{
	if(!HaveCard() || !CanEditLook())
		return;
	SClan &Old = m_Own;
	const auto Str = [&](const char *pLeaf, const std::string &New, std::string &Current) {
		if(New != Current)
		{
			Current = New;
			WriteLeaf(m_ClanId.c_str(), pLeaf, "\"" + Escaped(New) + "\"");
		}
	};
	const auto Num = [&](const char *pLeaf, int New, int &Current) {
		if(New != Current)
		{
			Current = New;
			WriteLeaf(m_ClanId.c_str(), pLeaf, std::to_string(New));
		}
	};
	if(!ValidText(Changed.m_Tag, TAG_MIN_CHARS, TAG_MAX_CHARS) || CharCount(Changed.m_Desc.c_str()) > DESC_MAX_CHARS || Changed.m_Desc.find('"') != std::string::npos || Changed.m_Desc.find('\\') != std::string::npos)
	{
		SetStatus(Localize("The tag or the description is not valid"), true);
		return;
	}
	std::string Tag = Changed.m_Tag;
	for(char &Char : Tag)
		if(Char >= 'a' && Char <= 'z')
			Char = (char)(Char - 'a' + 'A');
	Str("tg", Tag, Old.m_Tag);
	Str("d", Changed.m_Desc, Old.m_Desc);
	Num("am", Changed.m_AvatarMode, Old.m_AvatarMode);
	Num("ap", Changed.m_AvatarPreset, Old.m_AvatarPreset);
	if(IsKey(Changed.m_AvatarHash.c_str()))
		Str("ah", Changed.m_AvatarHash, Old.m_AvatarHash);
	Num("fs", Changed.m_Pattern, Old.m_Pattern);
	Num("fi", Changed.m_Symbol, Old.m_Symbol);
	Num("fc", Changed.m_ColorA, Old.m_ColorA);
	Num("fd", Changed.m_ColorB, Old.m_ColorB);
	Num("bm", Changed.m_BannerMode, Old.m_BannerMode);
	Num("bp", Changed.m_BannerPreset, Old.m_BannerPreset);
	if(IsKey(Changed.m_BannerHash.c_str()))
		Str("bh", Changed.m_BannerHash, Old.m_BannerHash);
	if(CanEditRules())
	{
		if(Changed.m_Open != Old.m_Open)
		{
			Old.m_Open = Changed.m_Open;
			WriteLeaf(m_ClanId.c_str(), "op", Old.m_Open ? "1" : "0");
		}
		if(Changed.m_AutoAccept != Old.m_AutoAccept)
		{
			Old.m_AutoAccept = Changed.m_AutoAccept;
			WriteLeaf(m_ClanId.c_str(), "aa", Old.m_AutoAccept ? "1" : "0");
		}
		if(!Changed.m_RoleNames.empty())
			Str("rn", Changed.m_RoleNames, Old.m_RoleNames);
	}
	SetStatus(Localize("Saved"), false);
}

void CCClan::Leave()
{
	if(!InClan())
		return;
	if(m_OwnRank >= RANK_LEADER)
	{
		if(m_vMembers.size() > 1)
		{
			SetStatus(Localize("Hand the leadership to somebody first, or disband the clan"), true);
			return;
		}
		Disband();
		return;
	}
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cm/%s/%s", m_ClanId.c_str(), m_aOwnKey);
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cu/%s", m_aOwnKey);
	Delete(aPath);
	ForgetClan();
	SetStatus(Localize("You left the clan"), false);
}

void CCClan::Disband()
{
	if(!InClan() || m_OwnRank < RANK_LEADER)
		return;
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cx/%s", m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cm/%s", m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "ca/%s", m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "ct/%lld/%s", (long long)WeekIndex(), m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cw/%lld/%s", (long long)WeekIndex(), m_ClanId.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cr/%s", m_ClanId.c_str());
	Delete(aPath);
	for(const SMember &Member : m_vMembers)
	{
		str_format(aPath, sizeof(aPath), "cu/%s", Member.m_Key.c_str());
		Delete(aPath);
	}
	str_format(aPath, sizeof(aPath), "cu/%s", m_aOwnKey);
	Delete(aPath);
	m_vClans.erase(std::remove_if(m_vClans.begin(), m_vClans.end(), [&](const SClan &Clan) { return Clan.m_Id == m_ClanId; }), m_vClans.end());
	ForgetClan();
	SetStatus(Localize("The clan was disbanded"), false);
}

void CCClan::Kick(const SMember &Target)
{
	if(!CanKick(Target))
		return;
	const SMember Copy = Target; // the list changes below
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cm/%s/%s", m_ClanId.c_str(), Copy.m_Key.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cu/%s", Copy.m_Key.c_str());
	Delete(aPath);
	str_format(aPath, sizeof(aPath), "cw/%lld/%s/%s", (long long)WeekIndex(), m_ClanId.c_str(), Copy.m_Key.c_str());
	Delete(aPath);
	m_vMembers.erase(std::remove_if(m_vMembers.begin(), m_vMembers.end(), [&](const SMember &Member) { return Member.m_Key == Copy.m_Key; }), m_vMembers.end());
	m_Own.m_Members = (int)m_vMembers.size();
	WriteLeaf(m_ClanId.c_str(), "mc", std::to_string(m_Own.m_Members));
	char aText[128];
	str_format(aText, sizeof(aText), Localize("%s was removed from the clan"), Copy.m_Name.c_str());
	SetStatus(aText, false);
}

void CCClan::SetRank(const SMember &Target, int Rank)
{
	if(Rank != NextRankUp(Target) && Rank != NextRankDown(Target))
		return;
	for(SMember &Member : m_vMembers)
		if(Member.m_Key == Target.m_Key)
			Member.m_Rank = Rank;
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cm/%s/%s/r", m_ClanId.c_str(), Target.m_Key.c_str());
	Put(aPath, std::to_string(Rank).c_str());
	char aText[160];
	str_format(aText, sizeof(aText), Localize("%s is now %s"), Target.m_Name.c_str(), RankName(Rank));
	SetStatus(aText, false);
}

void CCClan::TransferLeader(const SMember &Target)
{
	if(!InClan() || m_OwnRank < RANK_LEADER || Target.m_Key == m_aOwnKey)
		return;
	const SMember Copy = Target;
	char aPath[96];
	str_format(aPath, sizeof(aPath), "cm/%s/%s/r", m_ClanId.c_str(), Copy.m_Key.c_str());
	Put(aPath, std::to_string((int)RANK_LEADER).c_str());
	str_format(aPath, sizeof(aPath), "cm/%s/%s/r", m_ClanId.c_str(), m_aOwnKey);
	Put(aPath, std::to_string((int)RANK_DEPUTY).c_str());
	WriteLeaf(m_ClanId.c_str(), "ld", "\"" + Escaped(Copy.m_Name) + "\"");
	m_Own.m_Leader = Copy.m_Name;
	for(SMember &Member : m_vMembers)
	{
		if(Member.m_Key == Copy.m_Key)
			Member.m_Rank = RANK_LEADER;
		else if(Member.m_Key == m_aOwnKey)
			Member.m_Rank = RANK_DEPUTY;
	}
	m_OwnRank = RANK_DEPUTY;
	char aText[160];
	str_format(aText, sizeof(aText), Localize("%s is the new leader"), Copy.m_Name.c_str());
	SetStatus(aText, false);
}

void CCClan::InviteName(const char *pName)
{
	if(!HaveCard() || !CanInvite() || !pName[0])
		return;
	if(str_comp(pName, m_aOwnName) == 0)
		return;
	if((int)m_vMembers.size() >= MAX_MEMBERS)
	{
		SetStatus(Localize("The clan is full"), true);
		return;
	}
	for(const SMember &Member : m_vMembers)
	{
		if(Member.m_Name == pName)
		{
			SetStatus(Localize("This player is in the clan already"), true);
			return;
		}
	}
	char aTarget[17];
	CCPresence::NameKey(aTarget, pName);
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ci/%s/%s", aTarget, m_ClanId.c_str());
	char aBody[320];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"tg\":\"%s\",\"by\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}",
		Escaped(m_Own.m_Name).c_str(), Escaped(m_Own.m_Tag).c_str(), Escaped(m_aOwnName).c_str());
	Put(aPath, aBody);
	for(auto &Entry : m_vInvitedAt)
	{
		if(Entry.first == pName)
		{
			Entry.second = time_get();
			char aText[128];
			str_format(aText, sizeof(aText), Localize("Invitation sent to %s"), pName);
			SetStatus(aText, false);
			return;
		}
	}
	m_vInvitedAt.emplace_back(pName, time_get());
	char aText[128];
	str_format(aText, sizeof(aText), Localize("Invitation sent to %s"), pName);
	SetStatus(aText, false);
}

bool CCClan::InvitedRecently(const char *pName) const
{
	for(const auto &Entry : m_vInvitedAt)
		if(Entry.first == pName)
			return time_get() - Entry.second < time_freq() * 120;
	return false;
}

void CCClan::AcceptInvite(int Index)
{
	if(Index < 0 || Index >= (int)m_vInvites.size())
		return;
	if(InClan())
	{
		SetStatus(Localize("Leave your clan first"), true);
		return;
	}
	const SInvite Invite = m_vInvites[Index];
	SClan Clan;
	if(const SClan *pKnown = FindClan(Invite.m_ClanId.c_str()))
	{
		Clan = *pKnown;
		if(Clan.m_Members >= MAX_MEMBERS)
		{
			SetStatus(Localize("The clan is full"), true);
			return;
		}
	}
	else
	{
		Clan.m_Id = Invite.m_ClanId;
		Clan.m_Name = Invite.m_ClanName;
		Clan.m_Tag = Invite.m_Tag;
	}
	char aStamp[64];
	str_format(aStamp, sizeof(aStamp), "%s:%lld", Invite.m_ClanId.c_str(), (long long)Invite.m_Time);
	m_vIgnoredInvites.push_back(aStamp);
	JoinClan(Clan, RANK_MEMBER);
	char aText[128];
	str_format(aText, sizeof(aText), Localize("You joined the clan %s"), Invite.m_ClanName.c_str());
	SetStatus(aText, false);
}

void CCClan::DeclineInvite(int Index)
{
	if(Index < 0 || Index >= (int)m_vInvites.size())
		return;
	const SInvite Invite = m_vInvites[Index];
	char aStamp[64];
	str_format(aStamp, sizeof(aStamp), "%s:%lld", Invite.m_ClanId.c_str(), (long long)Invite.m_Time);
	m_vIgnoredInvites.push_back(aStamp);
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ci/%s/%s", m_aOwnKey, Invite.m_ClanId.c_str());
	Delete(aPath);
	m_vInvites.erase(m_vInvites.begin() + Index);
}

void CCClan::Apply(const SClan &Clan)
{
	if(InClan())
	{
		SetStatus(Localize("Leave your clan first"), true);
		return;
	}
	if(Clan.m_Members >= MAX_MEMBERS)
	{
		SetStatus(Localize("The clan is full"), true);
		return;
	}
	if(!Clan.m_Open)
	{
		SetStatus(Localize("This clan takes only invited players"), true);
		return;
	}
	if(Clan.m_AutoAccept)
	{
		JoinClan(Clan, RANK_MEMBER);
		char aText[128];
		str_format(aText, sizeof(aText), Localize("You joined the clan %s"), Clan.m_Name.c_str());
		SetStatus(aText, false);
		return;
	}
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ca/%s/%s", Clan.m_Id.c_str(), m_aOwnKey);
	char aBody[160];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}", Escaped(m_aOwnName).c_str());
	Put(aPath, aBody);
	m_vAppliedTo.push_back(Clan.m_Id);
	SetStatus(Localize("Your application was sent"), false);
}

bool CCClan::Applied(const char *pClanId) const
{
	return std::find(m_vAppliedTo.begin(), m_vAppliedTo.end(), pClanId) != m_vAppliedTo.end();
}

void CCClan::AcceptApplication(int Index)
{
	if(!HaveCard() || !CanInvite() || Index < 0 || Index >= (int)m_vApplications.size())
		return;
	if((int)m_vMembers.size() >= MAX_MEMBERS)
	{
		SetStatus(Localize("The clan is full"), true);
		return;
	}
	const SApplication App = m_vApplications[Index];
	WriteMember(m_ClanId.c_str(), App.m_Key.c_str(), App.m_Name.c_str(), RANK_MEMBER);
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ca/%s/%s", m_ClanId.c_str(), App.m_Key.c_str());
	Delete(aPath);
	m_vApplications.erase(m_vApplications.begin() + Index);
	SMember Member;
	Member.m_Key = App.m_Key;
	Member.m_Name = App.m_Name;
	m_vMembers.push_back(Member);
	m_Own.m_Members = (int)m_vMembers.size();
	WriteLeaf(m_ClanId.c_str(), "mc", std::to_string(m_Own.m_Members));
	char aText[128];
	str_format(aText, sizeof(aText), Localize("%s joined the clan"), App.m_Name.c_str());
	SetStatus(aText, false);
}

void CCClan::RejectApplication(int Index)
{
	if(!InClan() || !CanInvite() || Index < 0 || Index >= (int)m_vApplications.size())
		return;
	char aPath[96];
	str_format(aPath, sizeof(aPath), "ca/%s/%s", m_ClanId.c_str(), m_vApplications[Index].m_Key.c_str());
	Delete(aPath);
	m_vApplications.erase(m_vApplications.begin() + Index);
}

// ---------------------------------------------------------------------------
// pictures
// ---------------------------------------------------------------------------

IGraphics::CTextureHandle CCClan::HashedTexture(const std::string &Hash)
{
	if(!IsKey(Hash.c_str()))
		return IGraphics::CTextureHandle();
	const auto It = m_Downloaded.find(Hash);
	if(It != m_Downloaded.end())
		return It->second;
	if(std::find(m_vWantedImages.begin(), m_vWantedImages.end(), Hash) == m_vWantedImages.end() &&
		std::find(m_vFailedImages.begin(), m_vFailedImages.end(), Hash) == m_vFailedImages.end())
		m_vWantedImages.push_back(Hash);
	return IGraphics::CTextureHandle();
}

IGraphics::CTextureHandle CCClan::AvatarTexture(const SClan &Clan)
{
	if(Clan.m_AvatarMode == AVATAR_PRESET)
		return m_aAvatarPreset[std::clamp(Clan.m_AvatarPreset, 0, (int)NUM_AVATARS - 1)];
	if(Clan.m_AvatarMode == AVATAR_UPLOAD)
		return HashedTexture(Clan.m_AvatarHash);
	return IGraphics::CTextureHandle();
}

IGraphics::CTextureHandle CCClan::BannerTexture(const SClan &Clan)
{
	if(Clan.m_BannerMode == BANNER_PRESET)
		return m_aBannerPreset[std::clamp(Clan.m_BannerPreset, 0, (int)NUM_BANNERS - 1)];
	if(Clan.m_BannerMode == BANNER_UPLOAD)
		return HashedTexture(Clan.m_BannerHash);
	return IGraphics::CTextureHandle();
}

void CCClan::UpdateDownload()
{
	if(m_pImageDownload)
	{
		if(!m_pImageDownload->Done())
			return;
		std::shared_ptr<IHttpRequest> pDownload = m_pImageDownload;
		m_pImageDownload = nullptr;
		const std::string Hash = m_DownloadingImage;
		m_DownloadingImage.clear();
		bool Ok = false;
		json_value *pJson = pDownload->State() == EHttpState::DONE ? pDownload->ResultJson() : nullptr;
		if(pJson && pJson->type == json_string)
		{
			std::vector<unsigned char> vData(pJson->u.string.length * 3 / 4 + 8);
			const int Size = str_base64_decode(vData.data(), (int)vData.size(), pJson->u.string.ptr);
			if(Size > 8 && mem_comp(vData.data(), "\x89PNG\r\n\x1a\n", 8) == 0)
			{
				// the name of the picture is its hash: only take exactly that picture
				const SHA256_DIGEST Digest = sha256(vData.data(), Size);
				char aStr[SHA256_MAXSTRSIZE];
				sha256_str(Digest, aStr, sizeof(aStr));
				if(str_comp_num(aStr, Hash.c_str(), 16) == 0)
				{
					char aFile[IO_MAX_PATH_LENGTH];
					str_format(aFile, sizeof(aFile), "%s/%s.png", CACHE_FOLDER, Hash.c_str());
					IOHANDLE File = Storage()->OpenFile(aFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
					if(File)
					{
						Ok = io_write(File, vData.data(), Size) == (unsigned)Size;
						io_close(File);
					}
					if(Ok)
					{
						const IGraphics::CTextureHandle Texture = Graphics()->LoadTexture(aFile, IStorage::TYPE_SAVE);
						if(Texture.IsValid())
							m_Downloaded[Hash] = Texture;
						else
							Ok = false;
					}
				}
			}
		}
		if(pJson)
			json_value_free(pJson);
		if(!Ok)
			m_vFailedImages.push_back(Hash);
		return;
	}

	for(size_t i = 0; i < m_vWantedImages.size();)
	{
		const std::string Hash = m_vWantedImages[i];
		char aFile[IO_MAX_PATH_LENGTH];
		str_format(aFile, sizeof(aFile), "%s/%s.png", CACHE_FOLDER, Hash.c_str());
		if(Storage()->FileExists(aFile, IStorage::TYPE_SAVE))
		{
			// seen before, it is in the folder already
			const IGraphics::CTextureHandle Texture = Graphics()->LoadTexture(aFile, IStorage::TYPE_SAVE);
			if(Texture.IsValid())
				m_Downloaded[Hash] = Texture;
			else
				m_vFailedImages.push_back(Hash);
			m_vWantedImages.erase(m_vWantedImages.begin() + i);
			continue;
		}
		char aUrl[256];
		str_format(aUrl, sizeof(aUrl), "%s/packs/%s.json", CCPresence::DatabaseUrl(), Hash.c_str());
		m_pImageDownload = HttpGet(aUrl);
		m_pImageDownload->Timeout(CTimeout{5000, 60000, 500, 10});
		m_pImageDownload->MaxResponseSize(1400 * 1024);
		m_pImageDownload->LogProgress(HTTPLOG::FAILURE);
		Http()->Run(m_pImageDownload);
		m_DownloadingImage = Hash;
		m_vWantedImages.erase(m_vWantedImages.begin() + i);
		return;
	}
}

static int ListPngCallback(const char *pName, int IsDir, int StorageType, void *pUser)
{
	if(IsDir)
		return 0;
	const int Length = str_length(pName);
	if(Length > 4 && str_endswith_nocase(pName, ".png") && Length < 80)
		static_cast<std::vector<std::string> *>(pUser)->push_back(pName);
	return 0;
}

void CCClan::ListUploads(std::vector<std::string> &vOut) const
{
	vOut.clear();
	Storage()->ListDirectory(IStorage::TYPE_SAVE, UploadFolder(), ListPngCallback, &vOut);
	std::sort(vOut.begin(), vOut.end(), [](const std::string &A, const std::string &B) { return str_comp_nocase(A.c_str(), B.c_str()) < 0; });
}

void CCClan::OpenUploadFolder()
{
	Storage()->CreateFolder(UploadFolder(), IStorage::TYPE_SAVE);
	char aPath[IO_MAX_PATH_LENGTH];
	Storage()->GetCompletePath(IStorage::TYPE_SAVE, UploadFolder(), aPath, sizeof(aPath));
	Client()->ViewFile(aPath);
}

bool CCClan::UploadImage(const char *pFile, bool Banner, std::string &Hash, char *pError, int ErrorSize)
{
	pError[0] = '\0';
	if(!Ready())
	{
		str_copy(pError, Localize("No connection to the clan service yet"), ErrorSize);
		return false;
	}
	if(str_find(pFile, "/") || str_find(pFile, "\\") || str_find(pFile, ".."))
	{
		str_copy(pError, Localize("This file name is not allowed"), ErrorSize);
		return false;
	}
	char aPath[IO_MAX_PATH_LENGTH];
	str_format(aPath, sizeof(aPath), "%s/%s", UploadFolder(), pFile);
	void *pData = nullptr;
	unsigned Size = 0;
	if(!Storage()->ReadFile(aPath, IStorage::TYPE_SAVE, &pData, &Size))
	{
		str_copy(pError, Localize("The file could not be read"), ErrorSize);
		return false;
	}
	bool Ok = false;
	const unsigned MaxBytes = Banner ? MAX_BANNER_BYTES : MAX_AVATAR_BYTES;
	if(Size < 100 || mem_comp(pData, "\x89PNG\r\n\x1a\n", 8) != 0)
		str_copy(pError, Localize("This is not a PNG picture"), ErrorSize);
	else if(Size > MaxBytes)
	{
		str_format(pError, ErrorSize, Localize("The picture is too big (at most %d KB)"), (int)(MaxBytes / 1024));
	}
	else
	{
		CImageInfo Image;
		if(!Graphics()->LoadPng(Image, (const uint8_t *)pData, Size, pFile))
			str_copy(pError, Localize("The picture could not be opened"), ErrorSize);
		else
		{
			const size_t W = Image.m_Width, H = Image.m_Height;
			Image.Free();
			const bool SizeOk = Banner ? (W >= 256 && H >= 64 && W <= 2048 && H <= 1024 && W >= H * 2) : (W >= 64 && H >= 64 && W <= 1024 && H <= 1024 && W <= H * 2 && H <= W * 2);
			if(!SizeOk)
				str_copy(pError, Banner ? Localize("The banner needs at least 256x64 pixels and must be wide (1024x256 is best)") : Localize("The avatar needs 64 to 1024 pixels and must be nearly square"), ErrorSize);
			else
			{
				const SHA256_DIGEST Digest = sha256(pData, Size);
				char aStr[SHA256_MAXSTRSIZE];
				sha256_str(Digest, aStr, sizeof(aStr));
				char aHash[17];
				str_copy(aHash, aStr);
				std::vector<char> vBase64(Size * 4 / 3 + 8);
				str_base64(vBase64.data(), (int)vBase64.size(), pData, (int)Size);
				// a picture that is in the database already is not written again (the database does not allow it)
				char aRemote[64];
				str_format(aRemote, sizeof(aRemote), "packs/%s", aHash);
				const std::string Body = std::string("\"") + vBase64.data() + "\"";
				Put(aRemote, Body.c_str());
				// our own copy, so we see it at once
				char aCache[IO_MAX_PATH_LENGTH];
				str_format(aCache, sizeof(aCache), "%s/%s.png", CACHE_FOLDER, aHash);
				IOHANDLE File = Storage()->OpenFile(aCache, IOFLAG_WRITE, IStorage::TYPE_SAVE);
				if(File)
				{
					io_write(File, pData, Size);
					io_close(File);
				}
				Hash = aHash;
				m_Downloaded.erase(Hash);
				m_vFailedImages.erase(std::remove(m_vFailedImages.begin(), m_vFailedImages.end(), Hash), m_vFailedImages.end());
				if(std::find(m_vWantedImages.begin(), m_vWantedImages.end(), Hash) == m_vWantedImages.end())
					m_vWantedImages.push_back(Hash);
				Ok = true;
			}
		}
	}
	free(pData);
	return Ok;
}

// ---------------------------------------------------------------------------
// the avatar the client draws
// ---------------------------------------------------------------------------

namespace
{
void Tri(IGraphics *pGraphics, vec2 A, vec2 B, vec2 C, ColorRGBA Color)
{
	pGraphics->TextureClear();
	pGraphics->QuadsBegin();
	pGraphics->SetColor(Color);
	const IGraphics::CFreeformItem Item(A.x, A.y, B.x, B.y, C.x, C.y, C.x, C.y);
	pGraphics->QuadsDrawFreeform(&Item, 1);
	pGraphics->QuadsEnd();
}

void Quad(IGraphics *pGraphics, vec2 A, vec2 B, vec2 C, vec2 D, ColorRGBA Color)
{
	// A B C D go around the shape
	pGraphics->TextureClear();
	pGraphics->QuadsBegin();
	pGraphics->SetColor(Color);
	const IGraphics::CFreeformItem Item(A.x, A.y, B.x, B.y, D.x, D.y, C.x, C.y);
	pGraphics->QuadsDrawFreeform(&Item, 1);
	pGraphics->QuadsEnd();
}

void Bar(IGraphics *pGraphics, vec2 P, vec2 Q, float Width, ColorRGBA Color)
{
	const vec2 Dir = normalize(Q - P);
	const vec2 Perp(-Dir.y * Width * 0.5f, Dir.x * Width * 0.5f);
	Quad(pGraphics, P - Perp, P + Perp, Q + Perp, Q - Perp, Color);
}

ColorRGBA Mix(ColorRGBA A, ColorRGBA B, float T)
{
	return ColorRGBA(A.r + (B.r - A.r) * T, A.g + (B.g - A.g) * T, A.b + (B.b - A.b) * T, A.a + (B.a - A.a) * T);
}
} // namespace

void CCClan::DrawDrawnAvatar(IGraphics *pGraphics, const CUIRect &Rect, const SClan &Clan, float Time)
{
	const ColorRGBA A = ColorOf(Clan.m_ColorA);
	const ColorRGBA B = ColorOf(Clan.m_ColorB);
	const ColorRGBA Dark(0.04f, 0.03f, 0.07f, 1.0f);
	const float S = std::min(Rect.w, Rect.h);
	const vec2 Mid(Rect.x + Rect.w / 2.0f, Rect.y + Rect.h / 2.0f);
	const float Round = S * 0.16f;

	// the field
	CUIRect Field = Rect;
	Field.Draw(Mix(A, Dark, 0.72f), IGraphics::CORNER_ALL, Round);
	CUIRect Inner;
	Rect.Margin(S * 0.045f, &Inner);
	const ColorRGBA FieldColor = Mix(A, Dark, 0.55f);
	const ColorRGBA PatternColor = Mix(B, Dark, 0.35f);
	switch(Clan.m_Pattern)
	{
	case 1: // two halves, top and bottom
	{
		Inner.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.8f);
		CUIRect Bottom;
		Inner.HSplitBottom(Inner.h * 0.45f, nullptr, &Bottom);
		Bottom.Draw(PatternColor.WithAlpha(0.55f), IGraphics::CORNER_B, Round * 0.8f);
		break;
	}
	case 2: // two halves, left and right
	{
		Inner.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.8f);
		CUIRect Right;
		Inner.VSplitRight(Inner.w * 0.45f, nullptr, &Right);
		Right.Draw(PatternColor.WithAlpha(0.55f), IGraphics::CORNER_R, Round * 0.8f);
		break;
	}
	case 3: // a stripe across
	{
		Inner.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.8f);
		const vec2 P(Inner.x + Inner.w * 0.1f, Inner.y + Inner.h * 0.9f);
		const vec2 Q(Inner.x + Inner.w * 0.9f, Inner.y + Inner.h * 0.1f);
		Bar(pGraphics, P, Q, S * 0.26f, PatternColor.WithAlpha(0.5f));
		break;
	}
	case 4: // a frame
	{
		Inner.Draw(PatternColor.WithAlpha(0.55f), IGraphics::CORNER_ALL, Round * 0.8f);
		CUIRect Core;
		Inner.Margin(S * 0.05f, &Core);
		Core.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.6f);
		break;
	}
	case 5: // a glowing disc
	{
		Inner.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.8f);
		const float Pulse = 0.92f + 0.08f * std::sin(Time * 2.0f);
		CCCosmetics::DrawEllipse(pGraphics, Mid, vec2(S * 0.36f * Pulse, S * 0.36f * Pulse), 0.0f, PatternColor.WithAlpha(0.5f));
		break;
	}
	default:
		Inner.Draw(FieldColor, IGraphics::CORNER_ALL, Round * 0.8f);
		break;
	}

	// the symbol
	const ColorRGBA Sym = Mix(B, ColorRGBA(1, 1, 1, 1), 0.55f);
	const float R = S * 0.27f;
	switch(Clan.m_Symbol)
	{
	case 0:
		CCCosmetics::DrawCrown(pGraphics, vec2(Mid.x, Mid.y + R * 0.1f), R * 2.0f, Sym);
		break;
	case 1:
		CCCosmetics::DrawDiamond(pGraphics, Mid, R * 1.5f, R * 2.1f, 0.0f, Sym);
		break;
	case 2:
		CCCosmetics::DrawSnowflake(pGraphics, Mid, R * 1.9f, Time * 0.2f, Sym);
		break;
	case 3: // star
	{
		const float Ro = R * 1.15f, Ri = R * 0.48f;
		vec2 aPoints[10];
		for(int i = 0; i < 10; i++)
		{
			const float Angle = -pi / 2.0f + i * pi / 5.0f;
			const float Radius = i % 2 == 0 ? Ro : Ri;
			aPoints[i] = Mid + vec2(std::cos(Angle), std::sin(Angle)) * Radius;
		}
		for(int i = 0; i < 10; i++)
			Tri(pGraphics, Mid, aPoints[i], aPoints[(i + 1) % 10], Sym);
		break;
	}
	case 4: // bolt
	{
		const vec2 P0 = Mid + vec2(R * 0.35f, -R * 1.1f), P1 = Mid + vec2(-R * 0.65f, R * 0.15f), P2 = Mid + vec2(-R * 0.05f, R * 0.15f);
		const vec2 P3 = Mid + vec2(-R * 0.35f, R * 1.1f), P4 = Mid + vec2(R * 0.65f, -R * 0.2f), P5 = Mid + vec2(R * 0.05f, -R * 0.2f);
		Tri(pGraphics, P0, P1, P5, Sym);
		Tri(pGraphics, P1, P2, P5, Sym);
		Tri(pGraphics, P5, P2, P4, Sym);
		Tri(pGraphics, P2, P3, P4, Sym);
		break;
	}
	case 5: // heart
	{
		CCCosmetics::DrawEllipse(pGraphics, Mid + vec2(-R * 0.45f, -R * 0.3f), vec2(R * 0.62f, R * 0.62f), 0.0f, Sym);
		CCCosmetics::DrawEllipse(pGraphics, Mid + vec2(R * 0.45f, -R * 0.3f), vec2(R * 0.62f, R * 0.62f), 0.0f, Sym);
		Tri(pGraphics, Mid + vec2(-R * 1.03f, -R * 0.05f), Mid + vec2(R * 1.03f, -R * 0.05f), Mid + vec2(0.0f, R * 1.15f), Sym);
		break;
	}
	case 6: // ring
		CCCosmetics::DrawEllipseRing(pGraphics, Mid, vec2(R * 1.1f, R * 1.1f), R * 0.3f, Sym);
		CCCosmetics::DrawEllipse(pGraphics, Mid, vec2(R * 0.28f, R * 0.28f), 0.0f, Sym);
		break;
	case 7: // the cross of the logo
		Bar(pGraphics, Mid + vec2(0.0f, -R * 1.15f), Mid + vec2(0.0f, R * 1.15f), R * 0.3f, Sym);
		Bar(pGraphics, Mid + vec2(-R * 0.55f, -R * 0.55f), Mid + vec2(R * 0.55f, -R * 0.55f), R * 0.26f, Sym);
		Bar(pGraphics, Mid + vec2(-R * 0.8f, R * 0.1f), Mid + vec2(R * 0.8f, R * 0.1f), R * 0.26f, Sym);
		break;
	case 8: // moon
		CCCosmetics::DrawEllipse(pGraphics, Mid, vec2(R * 1.05f, R * 1.05f), 0.0f, Sym);
		CCCosmetics::DrawEllipse(pGraphics, Mid + vec2(R * 0.5f, -R * 0.2f), vec2(R * 0.9f, R * 0.9f), 0.0f, Mix(A, Dark, 0.55f));
		break;
	case 9: // arrow up
		Tri(pGraphics, Mid + vec2(0.0f, -R * 1.2f), Mid + vec2(-R * 0.95f, R * 0.1f), Mid + vec2(R * 0.95f, R * 0.1f), Sym);
		Bar(pGraphics, Mid + vec2(0.0f, 0.0f), Mid + vec2(0.0f, R * 1.1f), R * 0.5f, Sym);
		break;
	case 10: // hexagon
	{
		for(int i = 0; i < 6; i++)
		{
			const float A0 = i * pi / 3.0f, A1 = (i + 1) * pi / 3.0f;
			Tri(pGraphics, Mid, Mid + vec2(std::cos(A0), std::sin(A0)) * R * 1.1f, Mid + vec2(std::cos(A1), std::sin(A1)) * R * 1.1f, Sym);
		}
		break;
	}
	default: // four dots
		for(int i = 0; i < 4; i++)
			CCCosmetics::DrawEllipse(pGraphics, Mid + vec2((i % 2 ? 1 : -1) * R * 0.55f, (i / 2 ? 1 : -1) * R * 0.55f), vec2(R * 0.42f, R * 0.42f), 0.0f, Sym);
		break;
	}
}
