/* Cr1stal Client: lobby, play with friends in one locked team. Based on DDNet, see licence.txt. */
#include "cclient_lobby.h"

#include "cclient_friends.h"
#include "cclient_presence.h"

#include <base/math.h>
#include <base/secure.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/http.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <chrono>

// seconds a note may be old and still count
static constexpr int64_t FRESH_ONLINE_MS = 110 * 1000;
static constexpr int64_t FRESH_MEMBER_MS = 22 * 1000;
static constexpr int64_t FRESH_LEADER_MS = 32 * 1000;
static constexpr int64_t FRESH_INVITE_MS = 5 * 60 * 1000;

static int64_t LocalMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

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

// the first address of a list "a b c", cut to what the database takes
static void FirstAddress(char *pOut, int OutSize, const char *pAddresses)
{
	str_copy(pOut, pAddresses, OutSize);
	char *pSpace = const_cast<char *>(str_find(pOut, " "));
	if(pSpace)
		*pSpace = '\0';
}

bool CCLobby::Enabled() const
{
	return g_Config.m_CcLobby && g_Config.m_CcSharePresence;
}

const char *CCLobby::OwnName() const
{
	return g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : Client()->PlayerName();
}

int64_t CCLobby::ServerNowMs() const
{
	return LocalMs() + m_OffsetMs;
}

void CCLobby::OnConsoleInit()
{
	Console()->Register("cc_lobby_accept", "", CFGFLAG_CLIENT, ConAccept, this, "Accept the newest invite to a lobby");
	Console()->Register("cc_lobby_leave", "", CFGFLAG_CLIENT, ConLeave, this, "Leave your lobby");
}

void CCLobby::ConAccept(IConsole::IResult *pResult, void *pUserData)
{
	CCLobby *pSelf = static_cast<CCLobby *>(pUserData);
	if(pSelf->m_vInvites.empty())
		pSelf->Notify(Localize("No invites right now"));
	else
		pSelf->Accept((int)pSelf->m_vInvites.size() - 1);
}

void CCLobby::ConLeave(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CCLobby *>(pUserData)->Leave();
}

void CCLobby::OnInit()
{
	m_Go = time_timestamp();
}

void CCLobby::OnShutdown()
{
	if(m_InLobby)
		Leave();
}

void CCLobby::Notify(const char *pText)
{
	if(Client()->State() == IClient::STATE_ONLINE)
		GameClient()->Echo(pText);
}

void CCLobby::OnStateChange(int NewState, int OldState)
{
	if(NewState == IClient::STATE_ONLINE && m_Launching && !m_LaunchJoined)
	{
		m_LaunchJoined = true;
		m_LaunchJoinTime = time_get();
		m_LaunchTeamTries = 0;
		m_LaunchTeamTime = 0;
		m_LaunchLocked = false;
	}
	if(NewState == IClient::STATE_OFFLINE && OldState == IClient::STATE_ONLINE && m_LaunchJoined)
		m_Launching = false;
}

// ---------- writing to the database ----------

void CCLobby::Put(const char *pPath, const char *pBody)
{
	GameClient()->m_CPresence.Send(pPath, "PUT", pBody);
}

void CCLobby::Delete(const char *pPath)
{
	GameClient()->m_CPresence.Send(pPath, "DELETE", "null");
}

void CCLobby::SendHeartbeat()
{
	m_NextHeartbeat = time_get() + time_freq() * 40;
	char aEscaped[128];
	char aUrl[256];
	char aBody[640];
	str_format(aUrl, sizeof(aUrl), "%s/o/%s.json", CCPresence::DatabaseUrl(), m_aOwnKey);
	// where you play and if you are AFK, only for the friends list (not in streamer mode)
	char aAddress[128], aServer[64], aMap[64];
	GameClient()->m_CFriends.FillPresence(aAddress, sizeof(aAddress), aServer, sizeof(aServer), aMap, sizeof(aMap));
	const int Flags = GameClient()->m_CFriends.PresenceFlags();
	int Length = str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"t\":{\".sv\":\"timestamp\"}", EscapeJson(aEscaped, sizeof(aEscaped), m_aOwnName));
	if(Flags != 0)
		Length += str_format(aBody + Length, sizeof(aBody) - Length, ",\"f\":%d", Flags);
	if(aAddress[0])
	{
		char aEscapedAddress[260], aEscapedServer[140], aEscapedMap[140];
		Length += str_format(aBody + Length, sizeof(aBody) - Length, ",\"a\":\"%s\"", EscapeJson(aEscapedAddress, sizeof(aEscapedAddress), aAddress));
		if(aServer[0])
			Length += str_format(aBody + Length, sizeof(aBody) - Length, ",\"s\":\"%s\"", EscapeJson(aEscapedServer, sizeof(aEscapedServer), aServer));
		if(aMap[0])
			Length += str_format(aBody + Length, sizeof(aBody) - Length, ",\"m\":\"%s\"", EscapeJson(aEscapedMap, sizeof(aEscapedMap), aMap));
	}
	str_append(aBody, "}", sizeof(aBody));
	m_pHeartbeat = HttpPostJson(aUrl, aBody);
	m_pHeartbeat->HeaderString("X-HTTP-Method-Override", "PUT");
	m_pHeartbeat->Timeout(CTimeout{5000, 15000, 500, 10});
	m_pHeartbeat->MaxResponseSize(4096);
	m_pHeartbeat->LogProgress(HTTPLOG::NONE);
	Http()->Run(m_pHeartbeat);
}

void CCLobby::ReadHeartbeat()
{
	if(!m_pHeartbeat || !m_pHeartbeat->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = m_pHeartbeat;
	m_pHeartbeat = nullptr;
	if(pRequest->State() != EHttpState::DONE)
		return;
	json_value *pJson = pRequest->ResultJson();
	int64_t ServerTime = 0;
	if(pJson && pJson->type == json_object && JsonInt(pJson, "t", &ServerTime) && ServerTime > 0)
	{
		// the answer to our write has the real time of the database in it
		m_OffsetMs = ServerTime - LocalMs();
		m_HaveOffset = true;
	}
	if(pJson)
		json_value_free(pJson);
}

// ---------- who is online ----------

void CCLobby::PollOnline()
{
	const bool PageOpen = time_get() - m_PageSeen < time_freq();
	// the friends list needs the notes too, just not as often as a page that is on the screen
	m_NextOnlinePoll = time_get() + time_freq() * (PageOpen ? 15 : 30);
	char aUrl[320];
	str_format(aUrl, sizeof(aUrl), "%s/o.json?orderBy=%%22t%%22&startAt=%lld&limitToLast=250", CCPresence::DatabaseUrl(), (long long)(ServerNowMs() - FRESH_ONLINE_MS));
	m_pOnline = HttpGet(aUrl);
	m_pOnline->Timeout(CTimeout{5000, 15000, 500, 10});
	m_pOnline->MaxResponseSize(256 * 1024);
	m_pOnline->LogProgress(HTTPLOG::NONE);
	Http()->Run(m_pOnline);
}

void CCLobby::ReadOnline()
{
	if(!m_pOnline || !m_pOnline->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = m_pOnline;
	m_pOnline = nullptr;
	if(pRequest->State() != EHttpState::DONE)
		return;
	json_value *pJson = pRequest->ResultJson();
	if(pJson && pJson->type == json_object)
	{
		m_vOnlineNames.clear();
		m_vOnline.clear();
		const int64_t Now = ServerNowMs();
		for(unsigned i = 0; i < pJson->u.object.length; i++)
		{
			const json_value *pEntry = pJson->u.object.values[i].value;
			const char *pName = JsonString(pEntry, "n");
			int64_t Time = 0;
			if(!pName || !JsonInt(pEntry, "t", &Time) || Time < Now - FRESH_ONLINE_MS)
				continue;
			if(str_comp(pJson->u.object.values[i].name, m_aOwnKey) == 0)
				continue;
			m_vOnlineNames.push_back(pName);
			SOnline Online;
			Online.m_Name = pName;
			int64_t Flags = 0;
			if(JsonInt(pEntry, "f", &Flags))
				Online.m_Flags = (int)Flags;
			const char *pAddress = JsonString(pEntry, "a");
			const char *pServer = JsonString(pEntry, "s");
			const char *pMap = JsonString(pEntry, "m");
			if(pAddress)
				Online.m_Address = pAddress;
			if(pServer)
				Online.m_Server = pServer;
			if(pMap)
				Online.m_Map = pMap;
			m_vOnline.push_back(std::move(Online));
		}
		std::sort(m_vOnlineNames.begin(), m_vOnlineNames.end(), [](const std::string &A, const std::string &B) { return str_comp_nocase(A.c_str(), B.c_str()) < 0; });
	}
	else if(pJson && pJson->type == json_null)
	{
		m_vOnlineNames.clear();
		m_vOnline.clear();
	}
	if(pJson)
		json_value_free(pJson);
}

const CCLobby::SOnline *CCLobby::FindOnline(const char *pName) const
{
	for(const SOnline &Online : m_vOnline)
		if(str_comp(Online.m_Name.c_str(), pName) == 0)
			return &Online;
	return nullptr;
}

bool CCLobby::IsOnline(const char *pName) const
{
	for(const std::string &Name : m_vOnlineNames)
		if(str_comp(Name.c_str(), pName) == 0)
			return true;
	return false;
}

// ---------- invites ----------

void CCLobby::PollInbox()
{
	const bool PageOpen = time_get() - m_PageSeen < time_freq();
	m_NextInboxPoll = time_get() + time_freq() * (PageOpen ? 4 : 15);
	char aUrl[256];
	str_format(aUrl, sizeof(aUrl), "%s/inv/%s.json", CCPresence::DatabaseUrl(), m_aOwnKey);
	m_pInbox = HttpGet(aUrl);
	m_pInbox->Timeout(CTimeout{5000, 15000, 500, 10});
	m_pInbox->MaxResponseSize(32 * 1024);
	m_pInbox->LogProgress(HTTPLOG::NONE);
	Http()->Run(m_pInbox);
}

void CCLobby::ReadInbox()
{
	if(!m_pInbox || !m_pInbox->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = m_pInbox;
	m_pInbox = nullptr;
	if(pRequest->State() != EHttpState::DONE)
		return;
	json_value *pJson = pRequest->ResultJson();
	if(pJson && (pJson->type == json_object || pJson->type == json_null))
	{
		std::vector<SInvite> vInvites;
		std::vector<SJoinInvite> vJoinInvites;
		const int64_t Now = ServerNowMs();
		if(pJson->type == json_object)
		{
			for(unsigned i = 0; i < pJson->u.object.length && vInvites.size() < 6 && vJoinInvites.size() < 6; i++)
			{
				const json_value *pEntry = pJson->u.object.values[i].value;
				const char *pFrom = pJson->u.object.values[i].name;
				const char *pName = JsonString(pEntry, "n");
				const char *pLobby = JsonString(pEntry, "l");
				const char *pLeader = JsonString(pEntry, "ln");
				const char *pAddress = JsonString(pEntry, "a");
				int64_t Time = 0;
				if(!IsKey(pFrom) || !pName || !JsonInt(pEntry, "t", &Time) || Time < Now - FRESH_INVITE_MS)
					continue;
				char aId[64];
				str_format(aId, sizeof(aId), "%s:%lld", pFrom, (long long)Time);
				if(std::find(m_vIgnored.begin(), m_vIgnored.end(), aId) != m_vIgnored.end())
					continue;
				if(pAddress && pAddress[0])
				{
					// a friend asks to join him on his server
					SJoinInvite Join;
					Join.m_FromKey = pFrom;
					Join.m_FromName = pName;
					Join.m_Address = pAddress;
					const char *pServer = JsonString(pEntry, "s");
					const char *pMap = JsonString(pEntry, "m");
					Join.m_Server = pServer ? pServer : "";
					Join.m_Map = pMap ? pMap : "";
					Join.m_Time = Time;
					vJoinInvites.push_back(std::move(Join));
					continue;
				}
				if(!pLobby || !IsKey(pLobby))
					continue;
				if(m_InLobby && str_comp(pLobby, m_aLobby) == 0)
					continue;
				SInvite Invite;
				Invite.m_FromKey = pFrom;
				Invite.m_FromName = pName;
				Invite.m_Lobby = pLobby;
				Invite.m_LeaderName = pLeader ? pLeader : pName;
				Invite.m_Time = Time;
				vInvites.push_back(Invite);
			}
		}
		for(const SInvite &Invite : vInvites)
		{
			const bool Known = std::any_of(m_vInvites.begin(), m_vInvites.end(), [&](const SInvite &Old) { return Old.m_FromKey == Invite.m_FromKey && Old.m_Time == Invite.m_Time; });
			if(!Known && !g_Config.m_CcStreamerMode)
			{
				char aText[160];
				str_format(aText, sizeof(aText), Localize("%s invites you to a lobby (console: cc_lobby_accept)"), Invite.m_FromName.c_str());
				Notify(aText);
			}
		}
		m_vInvites = vInvites;
		m_vJoinInvites = vJoinInvites;
	}
	if(pJson)
		json_value_free(pJson);
}

void CCLobby::RemoveJoinInvite(const char *pFromKey)
{
	for(size_t i = 0; i < m_vJoinInvites.size(); i++)
	{
		if(m_vJoinInvites[i].m_FromKey != pFromKey)
			continue;
		char aPath[96];
		str_format(aPath, sizeof(aPath), "inv/%s/%s", m_aOwnKey, pFromKey);
		Delete(aPath);
		char aId[64];
		str_format(aId, sizeof(aId), "%s:%lld", pFromKey, (long long)m_vJoinInvites[i].m_Time);
		m_vIgnored.push_back(aId);
		m_vJoinInvites.erase(m_vJoinInvites.begin() + i);
		return;
	}
}

void CCLobby::InviteToServer(const char *pName, const char *pAddress, const char *pServer, const char *pMap)
{
	if(!Enabled() || !m_HaveOffset || !pName[0] || !pAddress[0] || str_comp(pName, m_aOwnName) == 0)
		return;
	char aTarget[17];
	CCPresence::NameKey(aTarget, pName);
	char aPath[96];
	str_format(aPath, sizeof(aPath), "inv/%s/%s", aTarget, m_aOwnKey);
	char aOwn[128], aAddress[260], aServer[140], aMap[140];
	char aBody[700];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"a\":\"%s\",\"s\":\"%s\",\"m\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}",
		EscapeJson(aOwn, sizeof(aOwn), m_aOwnName), EscapeJson(aAddress, sizeof(aAddress), pAddress),
		EscapeJson(aServer, sizeof(aServer), pServer), EscapeJson(aMap, sizeof(aMap), pMap));
	Put(aPath, aBody);
}

void CCLobby::Invite(const char *pName)
{
	if(!Enabled() || !m_HaveOffset || !pName[0] || str_comp(pName, m_aOwnName) == 0 || IsFull())
		return;
	if(!m_InLobby)
		Create();
	char aTarget[17];
	CCPresence::NameKey(aTarget, pName);
	char aPath[96];
	str_format(aPath, sizeof(aPath), "inv/%s/%s", aTarget, m_aOwnKey);
	char aOwn[128], aLeader[128];
	char aBody[420];
	str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"l\":\"%s\",\"ln\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}",
		EscapeJson(aOwn, sizeof(aOwn), m_aOwnName), m_aLobby, EscapeJson(aLeader, sizeof(aLeader), m_aLeaderName));
	Put(aPath, aBody);

	for(auto &Entry : m_vInvitedAt)
	{
		if(str_comp(Entry.first.c_str(), pName) == 0)
		{
			Entry.second = time_get();
			return;
		}
	}
	m_vInvitedAt.emplace_back(pName, time_get());
}

bool CCLobby::InvitedRecently(const char *pName) const
{
	for(const auto &Entry : m_vInvitedAt)
		if(str_comp(Entry.first.c_str(), pName) == 0)
			return time_get() - Entry.second < time_freq() * 45;
	return false;
}

void CCLobby::Accept(int Index)
{
	if(Index < 0 || Index >= (int)m_vInvites.size() || !Enabled())
		return;
	const SInvite Invite = m_vInvites[Index];
	if(m_InLobby)
		Leave();

	m_InLobby = true;
	m_IsLeader = false;
	str_copy(m_aLobby, Invite.m_Lobby.c_str());
	str_copy(m_aLeaderName, Invite.m_LeaderName.c_str());
	m_vMembers.clear();
	m_aLobbyServer[0] = '\0';
	m_aLobbyServerName[0] = '\0';
	m_SeenGo = -1;
	m_LeaderMissing = 0;
	m_LeaderSeen = time_get();
	m_PublishNow = true;
	m_NextLobbyPoll = 0;

	char aPath[96];
	str_format(aPath, sizeof(aPath), "inv/%s/%s", m_aOwnKey, Invite.m_FromKey.c_str());
	Delete(aPath);
	char aId[64];
	str_format(aId, sizeof(aId), "%s:%lld", Invite.m_FromKey.c_str(), (long long)Invite.m_Time);
	m_vIgnored.push_back(aId);
	m_vInvites.erase(m_vInvites.begin() + Index);
}

void CCLobby::Decline(int Index)
{
	if(Index < 0 || Index >= (int)m_vInvites.size())
		return;
	const SInvite Invite = m_vInvites[Index];
	char aPath[96];
	str_format(aPath, sizeof(aPath), "inv/%s/%s", m_aOwnKey, Invite.m_FromKey.c_str());
	Delete(aPath);
	char aId[64];
	str_format(aId, sizeof(aId), "%s:%lld", Invite.m_FromKey.c_str(), (long long)Invite.m_Time);
	m_vIgnored.push_back(aId);
	m_vInvites.erase(m_vInvites.begin() + Index);
}

// ---------- the lobby ----------

void CCLobby::Create()
{
	if(!Enabled() || !m_aOwnKey[0])
		return;
	if(m_InLobby)
		Leave();
	m_InLobby = true;
	m_IsLeader = true;
	str_copy(m_aLobby, m_aOwnKey);
	str_copy(m_aLeaderName, m_aOwnName);
	m_aLobbyServer[0] = '\0';
	m_aLobbyServerName[0] = '\0';
	m_vMembers.clear();
	m_LeaderMissing = 0;
	m_SeenGo = -1;
	m_PublishNow = true;
	m_NextLobbyPoll = time_get() + time_freq() * 2;
}

void CCLobby::ForgetLobby()
{
	m_InLobby = false;
	m_IsLeader = false;
	m_aLobby[0] = '\0';
	m_aLeaderName[0] = '\0';
	m_vMembers.clear();
	m_pLobbyPoll = nullptr;
	m_Launching = false;
}

void CCLobby::Leave()
{
	if(!m_InLobby)
		return;
	char aPath[96];
	if(m_IsLeader)
		str_format(aPath, sizeof(aPath), "lb/%s", m_aLobby);
	else
		str_format(aPath, sizeof(aPath), "lb/%s/m/%s", m_aLobby, m_aOwnKey);
	Delete(aPath);
	ForgetLobby();
}

void CCLobby::SetServer(const char *pAddress, const char *pName)
{
	char aAddress[128];
	FirstAddress(aAddress, sizeof(aAddress), pAddress);
	str_copy(g_Config.m_CcLobbyServer, aAddress, sizeof(g_Config.m_CcLobbyServer));
	str_copy(g_Config.m_CcLobbyServerName, pName, sizeof(g_Config.m_CcLobbyServerName));
	m_PublishNow = true;
}

bool CCLobby::HasServer() const
{
	return m_IsLeader || !m_InLobby ? g_Config.m_CcLobbyServer[0] != '\0' : m_aLobbyServer[0] != '\0';
}

const char *CCLobby::ServerName() const
{
	if(m_InLobby && !m_IsLeader)
		return m_aLobbyServerName;
	return g_Config.m_CcLobbyServerName;
}

bool CCLobby::CanPlay() const
{
	return (!m_InLobby || m_IsLeader) && g_Config.m_CcLobbyServer[0] != '\0' && Client()->State() == IClient::STATE_OFFLINE;
}

void CCLobby::Play()
{
	if(!CanPlay())
		return;
	if(!m_InLobby || m_vMembers.size() <= 1)
	{
		// nobody to wait for: just join
		GameClient()->m_Menus.Connect(g_Config.m_CcLobbyServer);
		return;
	}
	m_Go++;
	// teams are 1 to 63; a random one is not likely to be taken
	m_Team = 1 + (int)secure_rand_below(60);
	m_PublishNow = true;
	StartLaunch(g_Config.m_CcLobbyServer, m_Team);
}

void CCLobby::StartLaunch(const char *pAddress, int Team)
{
	m_Launching = true;
	m_LaunchJoined = false;
	m_LaunchTeam = Team;
	m_LaunchTeamTries = 0;
	m_LaunchLocked = false;
	m_LaunchStart = time_get();
	m_LaunchTeamTime = 0;
	m_LaunchLastCommand = 0;
	GameClient()->m_Menus.Connect(pAddress);
}

bool CCLobby::EveryoneIsInTeam(int Team) const
{
	for(const SMember &Member : m_vMembers)
	{
		if(Member.m_Key == m_aOwnKey)
			continue;
		bool Found = false;
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			const auto &Data = GameClient()->m_aClients[i];
			if(Data.m_Active && str_comp(Data.m_aName, Member.m_Name.c_str()) == 0 && GameClient()->m_Teams.Team(i) == Team)
			{
				Found = true;
				break;
			}
		}
		if(!Found)
			return false;
	}
	return true;
}

void CCLobby::UpdateLaunch()
{
	if(!m_Launching)
		return;
	const int64_t Now = time_get();
	const int64_t Freq = time_freq();
	if(!m_LaunchJoined)
	{
		if(Now - m_LaunchStart > 120 * Freq)
			m_Launching = false;
		return;
	}
	if(Client()->State() != IClient::STATE_ONLINE || Now - m_LaunchJoinTime < 2 * Freq)
		return;
	const int Own = GameClient()->m_aLocalIds[0];
	if(Own < 0 || Own >= MAX_CLIENTS || !GameClient()->m_aClients[Own].m_Active)
		return;

	if(GameClient()->m_Teams.Team(Own) != m_LaunchTeam)
	{
		if(m_LaunchTeamTries >= 6)
		{
			// the team may be taken or the server has no teams: stop asking
			if(Now - m_LaunchLastCommand > 8 * Freq)
			{
				m_Launching = false;
				Notify(Localize("Could not join the team of the lobby"));
			}
			return;
		}
		if(Now - m_LaunchLastCommand >= 3 * Freq)
		{
			char aCommand[32];
			str_format(aCommand, sizeof(aCommand), "/team %d", m_LaunchTeam);
			GameClient()->m_Chat.SendChat(0, aCommand);
			m_LaunchTeamTries++;
			m_LaunchLastCommand = Now;
		}
		return;
	}

	if(m_LaunchTeamTime == 0)
		m_LaunchTeamTime = Now;
	if(IsLeader() && !m_LaunchLocked)
	{
		// lock when everybody is in, or after a while so a late friend does not keep the team open forever
		if(EveryoneIsInTeam(m_LaunchTeam) || Now - m_LaunchTeamTime > 15 * Freq)
		{
			GameClient()->m_Chat.SendChat(0, "/lock 1");
			m_LaunchLocked = true;
			Notify(Localize("Team of the lobby is locked"));
			m_Launching = false;
		}
		return;
	}
	if(!IsLeader())
		m_Launching = false;
}

void CCLobby::PublishLobby()
{
	const int64_t Now = time_get();
	m_NextPublish = Now + time_freq() * 5;
	m_PublishNow = false;
	char aEscapedA[160], aEscapedB[160], aEscapedC[160];
	char aPath[96];
	char aBody[640];

	if(m_IsLeader)
	{
		char aServer[128];
		FirstAddress(aServer, sizeof(aServer), g_Config.m_CcLobbyServer);
		str_format(aPath, sizeof(aPath), "lb/%s/h", m_aLobby);
		str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"sv\":\"%s\",\"sn\":\"%s\",\"go\":%lld,\"tm\":%d,\"t\":{\".sv\":\"timestamp\"}}",
			EscapeJson(aEscapedA, sizeof(aEscapedA), m_aOwnName), EscapeJson(aEscapedB, sizeof(aEscapedB), aServer),
			EscapeJson(aEscapedC, sizeof(aEscapedC), g_Config.m_CcLobbyServerName), (long long)m_Go, m_Team);
		Put(aPath, aBody);
	}

	str_format(aPath, sizeof(aPath), "lb/%s/m/%s", m_aLobby, m_aOwnKey);
	const CCSeason &Season = GameClient()->m_CSeason;
	char aEmote[48], aPad[48], aPlate[48], aTitle[48], aHat[48], aFace[48], aAcc[48];
	// The database refuses a whole note when it has a field its rules do not know. When the rules of the site are
	// older than this client the note is sent without hat, face and accessory, so the lobby still works.
	const CCPresence &Presence = GameClient()->m_CPresence;
	if(!m_MemberShort && m_MemberFullAt != 0 && Presence.RejectedAt("/m/") >= m_MemberFullAt)
		m_MemberShort = true;
	if(m_MemberShort && m_MemberShortAt != 0 && Presence.RejectedAt("/m/") >= m_MemberShortAt && !m_RefusedNotified)
	{
		// even the short note was refused: the rules of the site do not know the lobby at all
		m_RefusedNotified = true;
		Notify(Localize("The database refused the lobby data. The rules of the site need an update."));
	}
	if(m_MemberShort)
	{
		m_MemberShortAt = time_get();
		str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"sk\":\"%s\",\"b\":%d,\"f\":%d,\"c\":%d,\"em\":\"%s\",\"pd\":\"%s\",\"pl\":\"%s\",\"ti\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}",
			EscapeJson(aEscapedA, sizeof(aEscapedA), m_aOwnName), EscapeJson(aEscapedB, sizeof(aEscapedB), g_Config.m_ClPlayerSkin),
			g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet, g_Config.m_ClPlayerUseCustomColor ? 1 : 0,
			EscapeJson(aEmote, sizeof(aEmote), Season.Equipped(CCSeason::CAT_EMOTE)), EscapeJson(aPad, sizeof(aPad), Season.Equipped(CCSeason::CAT_PAD)),
			EscapeJson(aPlate, sizeof(aPlate), Season.Equipped(CCSeason::CAT_PLATE)), EscapeJson(aTitle, sizeof(aTitle), Season.Equipped(CCSeason::CAT_TITLE)));
	}
	else
	{
		m_MemberFullAt = time_get();
		str_format(aBody, sizeof(aBody), "{\"n\":\"%s\",\"sk\":\"%s\",\"b\":%d,\"f\":%d,\"c\":%d,\"em\":\"%s\",\"pd\":\"%s\",\"pl\":\"%s\",\"ti\":\"%s\",\"ha\":\"%s\",\"fc\":\"%s\",\"ac\":\"%s\",\"t\":{\".sv\":\"timestamp\"}}",
			EscapeJson(aEscapedA, sizeof(aEscapedA), m_aOwnName), EscapeJson(aEscapedB, sizeof(aEscapedB), g_Config.m_ClPlayerSkin),
			g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet, g_Config.m_ClPlayerUseCustomColor ? 1 : 0,
			EscapeJson(aEmote, sizeof(aEmote), Season.Equipped(CCSeason::CAT_EMOTE)), EscapeJson(aPad, sizeof(aPad), Season.Equipped(CCSeason::CAT_PAD)),
			EscapeJson(aPlate, sizeof(aPlate), Season.Equipped(CCSeason::CAT_PLATE)), EscapeJson(aTitle, sizeof(aTitle), Season.Equipped(CCSeason::CAT_TITLE)),
			EscapeJson(aHat, sizeof(aHat), Season.Equipped(CCSeason::CAT_HAT)), EscapeJson(aFace, sizeof(aFace), Season.Equipped(CCSeason::CAT_FACE)),
			EscapeJson(aAcc, sizeof(aAcc), Season.Equipped(CCSeason::CAT_ACC)));
	}
	Put(aPath, aBody);
}

void CCLobby::PollLobby()
{
	const bool PageOpen = time_get() - m_PageSeen < time_freq();
	const int Seconds = PageOpen ? 2 : (Client()->State() == IClient::STATE_ONLINE ? 6 : 3);
	m_NextLobbyPoll = time_get() + time_freq() * Seconds;
	char aUrl[256];
	str_format(aUrl, sizeof(aUrl), "%s/lb/%s.json", CCPresence::DatabaseUrl(), m_aLobby);
	m_pLobbyPoll = HttpGet(aUrl);
	m_pLobbyPoll->Timeout(CTimeout{5000, 15000, 500, 10});
	m_pLobbyPoll->MaxResponseSize(64 * 1024);
	m_pLobbyPoll->LogProgress(HTTPLOG::NONE);
	Http()->Run(m_pLobbyPoll);
}

void CCLobby::ReadLobby()
{
	if(!m_pLobbyPoll || !m_pLobbyPoll->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = m_pLobbyPoll;
	m_pLobbyPoll = nullptr;
	if(!m_InLobby || pRequest->State() != EHttpState::DONE)
		return;
	json_value *pJson = pRequest->ResultJson();
	if(!pJson)
		return;
	const int64_t Now = ServerNowMs();

	if(pJson->type == json_null)
	{
		// nothing is written (yet): a leader has just made the lobby, a member lost it when 3 reads in a row are empty
		if(!m_IsLeader && ++m_LeaderMissing >= 3)
		{
			Notify(Localize("The lobby was closed"));
			ForgetLobby();
		}
		json_value_free(pJson);
		return;
	}

	if(pJson->type == json_object)
	{
		const json_value *pHead = json_object_get(pJson, "h");
		bool LeaderFresh = m_IsLeader;
		if(pHead != &json_value_none && pHead->type == json_object)
		{
			int64_t Time = 0;
			if(JsonInt(pHead, "t", &Time) && Time >= Now - FRESH_LEADER_MS)
				LeaderFresh = true;
			if(!m_IsLeader)
			{
				const char *pLeader = JsonString(pHead, "n");
				if(pLeader)
					str_copy(m_aLeaderName, pLeader);
				const char *pServer = JsonString(pHead, "sv");
				const char *pServerName = JsonString(pHead, "sn");
				str_copy(m_aLobbyServer, pServer ? pServer : "");
				str_copy(m_aLobbyServerName, pServerName ? pServerName : "");
				int64_t Go = 0, Team = 0;
				JsonInt(pHead, "go", &Go);
				JsonInt(pHead, "tm", &Team);
				if(LeaderFresh)
				{
					if(m_SeenGo < 0)
						m_SeenGo = Go;
					else if(Go != m_SeenGo)
					{
						m_SeenGo = Go;
						if(m_aLobbyServer[0] && Team >= 1 && Team <= 63)
						{
							// only from the menu: a game that is running is never left without you asking
							if(Client()->State() == IClient::STATE_OFFLINE)
								StartLaunch(m_aLobbyServer, (int)Team);
							else
								Notify(Localize("The lobby started a game. Leave your server to join it"));
						}
					}
				}
			}
		}
		if(LeaderFresh)
		{
			m_LeaderMissing = 0;
		}
		else if(!m_IsLeader && ++m_LeaderMissing >= 3)
		{
			Notify(Localize("The lobby was closed"));
			json_value_free(pJson);
			ForgetLobby();
			return;
		}

		std::vector<SMember> vMembers;
		const json_value *pMembers = json_object_get(pJson, "m");
		if(pMembers != &json_value_none && pMembers->type == json_object)
		{
			for(unsigned i = 0; i < pMembers->u.object.length; i++)
			{
				const json_value *pEntry = pMembers->u.object.values[i].value;
				const char *pKey = pMembers->u.object.values[i].name;
				const char *pName = JsonString(pEntry, "n");
				int64_t Time = 0;
				if(!IsKey(pKey) || !pName || !JsonInt(pEntry, "t", &Time) || Time < Now - FRESH_MEMBER_MS)
					continue;
				SMember Member;
				Member.m_Key = pKey;
				Member.m_Name = pName;
				const char *pSkin = JsonString(pEntry, "sk");
				Member.m_Skin = pSkin ? pSkin : "default";
				int64_t Body = 0, Feet = 0, Custom = 0;
				JsonInt(pEntry, "b", &Body);
				JsonInt(pEntry, "f", &Feet);
				JsonInt(pEntry, "c", &Custom);
				Member.m_Body = (int)Body;
				Member.m_Feet = (int)Feet;
				Member.m_Custom = Custom != 0;
				Member.m_Leader = Member.m_Key == m_aLobby;
				// only ids of our own catalog are taken, anything else is the plain look
				const auto Cosmetic = [&](const char *pField, int Cat) {
					const char *pId = JsonString(pEntry, pField);
					const CCSeason::SItem *pItem = pId ? CCSeason::Find(pId) : nullptr;
					return std::string(pItem && pItem->m_Cat == Cat ? pItem->m_pId : CCSeason::DefaultItem(Cat));
				};
				Member.m_Emote = Cosmetic("em", CCSeason::CAT_EMOTE);
				Member.m_Pad = Cosmetic("pd", CCSeason::CAT_PAD);
				Member.m_Plate = Cosmetic("pl", CCSeason::CAT_PLATE);
				Member.m_Title = Cosmetic("ti", CCSeason::CAT_TITLE);
				Member.m_Hat = Cosmetic("ha", CCSeason::CAT_HAT);
				Member.m_Face = Cosmetic("fc", CCSeason::CAT_FACE);
				Member.m_Acc = Cosmetic("ac", CCSeason::CAT_ACC);
				vMembers.push_back(Member);
			}
		}
		// you are always in your own list, also in the first moments before your note is there
		const bool HaveOwn = std::any_of(vMembers.begin(), vMembers.end(), [&](const SMember &Member) { return Member.m_Key == m_aOwnKey; });
		if(!HaveOwn)
		{
			SMember Own;
			Own.m_Key = m_aOwnKey;
			Own.m_Name = m_aOwnName;
			Own.m_Skin = g_Config.m_ClPlayerSkin;
			Own.m_Body = g_Config.m_ClPlayerColorBody;
			Own.m_Feet = g_Config.m_ClPlayerColorFeet;
			Own.m_Custom = g_Config.m_ClPlayerUseCustomColor != 0;
			Own.m_Leader = Own.m_Key == m_aLobby;
			vMembers.push_back(Own);
		}
		std::stable_sort(vMembers.begin(), vMembers.end(), [](const SMember &A, const SMember &B) {
			if(A.m_Leader != B.m_Leader)
				return A.m_Leader;
			return A.m_Key < B.m_Key;
		});
		if((int)vMembers.size() > MAX_MEMBERS)
			vMembers.resize(MAX_MEMBERS);
		m_vMembers = vMembers;
	}
	json_value_free(pJson);
}

// ---------- every frame ----------

void CCLobby::OnUpdate()
{
	if(!Enabled())
	{
		if(m_InLobby)
			Leave();
		m_vInvites.clear();
		return;
	}
	const char *pName = OwnName();
	if(!pName[0])
		return;
	if(str_comp(pName, m_aOwnName) != 0)
	{
		// a new nickname is a new player for the database
		if(m_InLobby)
			Leave();
		str_copy(m_aOwnName, pName);
		CCPresence::NameKey(m_aOwnKey, pName);
		m_NextHeartbeat = 0;
		m_vInvites.clear();
		m_vInvitedAt.clear();
	}

	ReadHeartbeat();
	ReadOnline();
	ReadInbox();
	ReadLobby();

	const int64_t Now = time_get();
	if(Now >= m_NextHeartbeat && !m_pHeartbeat)
		SendHeartbeat();
	if(!m_HaveOffset)
		return;

	const bool PageOpen = Now - m_PageSeen < time_freq();
	if((PageOpen || GameClient()->m_CFriends.WantsOnline()) && Now >= m_NextOnlinePoll && !m_pOnline)
		PollOnline();
	if(Now >= m_NextInboxPoll && !m_pInbox)
		PollInbox();
	if(m_InLobby)
	{
		if(Now >= m_NextLobbyPoll && !m_pLobbyPoll)
			PollLobby();
		if(m_PublishNow || Now >= m_NextPublish)
			PublishLobby();
	}
	UpdateLaunch();
}
