/* Cr1stal Client: friends (online, where they play, the card with a join button), AFK status and the two modes. Based on DDNet, see licence.txt. */
#include "cclient_friends.h"

#include "cclient_lobby.h"
#include "cclient_neon.h"
#include "hud_layout.h"
#include "menus_cc_ui.h"

#include <base/io.h>
#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/friends.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <generated/client_data.h>

#include <game/client/components/sounds.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cstdlib>

static const char *const s_pWantFile = "cclient_wantplay.txt";
static constexpr int MAX_WANT = 40;
static constexpr int64_t ALERT_REPEAT_SECONDS = 5 * 60;
static constexpr int64_t START_GRACE_SECONDS = 50;

namespace
{
bool SameName(const char *pA, const char *pB)
{
	return pA[0] && str_comp(pA, pB) == 0;
}

// a table of the visual settings that the KoG performance mode switches off, with the value it gives them
struct SPerfSetting
{
	int *m_pValue;
	int m_On;
};

void PerfSettings(SPerfSetting *pOut, int *pNum)
{
	const SPerfSetting aSettings[] = {
		{&g_Config.m_BcOptimizer, 1},
		{&g_Config.m_BcOptimizerDisableParticles, 1},
		{&g_Config.m_BcOptimizerDisableHighDetail, 1},
		{&g_Config.m_BcMotionBlur, 0},
		{&g_Config.m_BcJellyTee, 0},
		{&g_Config.m_Bc3dParticles, 0},
		{&g_Config.m_BcLaserGlow, 0},
		{&g_Config.m_BcShotgunGlow, 0},
		{&g_Config.m_BcRocketGlow, 0},
		{&g_Config.m_BcFreezeLightning, 0},
		{&g_Config.m_BcFreezePull, 0},
		{&g_Config.m_BcCursorTrail, 0},
		{&g_Config.m_BcHookTether, 0},
		{&g_Config.m_BcAirJump, 0},
		{&g_Config.m_BcHammerSlash, 0},
		{&g_Config.m_CcHubTransitions, 0},
		{&g_Config.m_CcLobbyBackdrop, 0},
		{&g_Config.m_CcSeasonSnow, 0},
	};
	*pNum = sizeof(aSettings) / sizeof(aSettings[0]);
	for(int i = 0; i < *pNum; i++)
		pOut[i] = aSettings[i];
}
} // namespace

// ---------------------------------------------------------------------------
// start
// ---------------------------------------------------------------------------

void CCFriends::OnConsoleInit()
{
	Console()->Register("cc_friend_join", "", CFGFLAG_CLIENT, ConJoin, this, "Join the friend on the card (or the newest invite)");
	Console()->Register("cc_friend_dismiss", "", CFGFLAG_CLIENT, ConDismiss, this, "Close the card of a friend");
}

void CCFriends::ConJoin(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CCFriends *>(pUserData)->JoinAlert();
}

void CCFriends::ConDismiss(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CCFriends *>(pUserData)->DismissAlert();
}

void CCFriends::OnInit()
{
	m_StartTime = time_get();
	m_LastInput = time_get();
	LoadFiles();
}

void CCFriends::OnShutdown()
{
	SaveWant();
}

void CCFriends::LoadFiles()
{
	char *pFile = Storage()->ReadFileStr(s_pWantFile, IStorage::TYPE_SAVE);
	if(!pFile)
		return;
	char *pLine = pFile;
	while(pLine && *pLine && (int)m_vWant.size() < MAX_WANT)
	{
		char *pNext = (char *)str_find(pLine, "\n");
		if(pNext)
			*pNext++ = '\0';
		str_utf8_trim_right(pLine);
		if(pLine[0])
			m_vWant.push_back(pLine);
		pLine = pNext;
	}
	free(pFile);
}

void CCFriends::SaveWant() const
{
	IOHANDLE File = Storage()->OpenFile(s_pWantFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	for(const std::string &Map : m_vWant)
	{
		io_write(File, Map.c_str(), Map.size());
		io_write_newline(File);
	}
	io_close(File);
}

// ---------------------------------------------------------------------------
// the list of friends
// ---------------------------------------------------------------------------

bool CCFriends::WantsOnline() const
{
	return g_Config.m_CcLobby && g_Config.m_CcSharePresence && GameClient()->Friends() && GameClient()->Friends()->NumFriends() > 0;
}

int CCFriends::NumOnline() const
{
	int Num = 0;
	for(const SFriend &Friend : m_vFriends)
		Num += Friend.m_Online ? 1 : 0;
	return Num;
}

void CCFriends::Rebuild()
{
	m_NextRebuild = time_get() + time_freq() * 3;
	std::vector<SFriend> vNew;
	IFriends *pFriends = GameClient()->Friends();
	if(!pFriends)
		return;
	const CCLobby &Lobby = GameClient()->m_CLobby;
	const bool Online = Client()->State() == IClient::STATE_ONLINE;

	for(int i = 0; i < pFriends->NumFriends(); i++)
	{
		const CFriendInfo *pInfo = pFriends->GetFriend(i);
		// a friend with only a clan is a clan, not a player
		if(!pInfo->m_aName[0])
			continue;
		bool Duplicate = false;
		for(const SFriend &Old : vNew)
			Duplicate = Duplicate || Old.m_Name == pInfo->m_aName;
		if(Duplicate)
			continue;
		SFriend Friend;
		Friend.m_Name = pInfo->m_aName;
		Friend.m_Clan = pInfo->m_aClan;

		// 1: the note of a Cr1stal Client player
		if(const CCLobby::SOnline *pNote = Lobby.FindOnline(pInfo->m_aName))
		{
			Friend.m_Online = true;
			Friend.m_Crystal = true;
			Friend.m_Afk = (pNote->m_Flags & FLAG_AFK) != 0;
			Friend.m_Hidden = (pNote->m_Flags & FLAG_HIDDEN) != 0;
			if(!pNote->m_Address.empty())
			{
				Friend.m_Playing = true;
				str_copy(Friend.m_aAddress, pNote->m_Address.c_str());
				str_copy(Friend.m_aServer, pNote->m_Server.c_str());
				str_copy(Friend.m_aMap, pNote->m_Map.c_str());
			}
		}

		// 2: the server list (only what the list knows from the last refresh)
		if(!Friend.m_Playing && ServerBrowser())
		{
			for(int s = 0; s < ServerBrowser()->NumServers() && !Friend.m_Playing; s++)
			{
				const CServerInfo *pServer = ServerBrowser()->Get(s);
				if(pServer->m_FriendState == IFriends::FRIEND_NO)
					continue;
				for(const CServerInfo::CClient &Player : pServer->m_vClients)
				{
					if(Player.m_FriendState != IFriends::FRIEND_PLAYER || !SameName(Player.m_aName, pInfo->m_aName))
						continue;
					Friend.m_Online = true;
					Friend.m_Playing = true;
					Friend.m_Afk = Friend.m_Afk || Player.m_Afk;
					if(pServer->m_NumAddresses > 0)
						net_addr_str(&pServer->m_aAddresses[0], Friend.m_aAddress, sizeof(Friend.m_aAddress), true);
					str_copy(Friend.m_aServer, pServer->m_aName);
					str_copy(Friend.m_aMap, pServer->m_aMap);
					break;
				}
			}
		}

		// 3: the server you are on
		if(Online)
		{
			for(int c = 0; c < MAX_CLIENTS; c++)
			{
				const CGameClient::CClientData &Data = GameClient()->m_aClients[c];
				if(!Data.m_Active || !SameName(Data.m_aName, pInfo->m_aName) || c == GameClient()->m_aLocalIds[0] || c == GameClient()->m_aLocalIds[1])
					continue;
				Friend.m_Online = true;
				Friend.m_WithYou = true;
				Friend.m_Playing = true;
				Friend.m_Afk = Friend.m_Afk || Data.m_Afk;
				net_addr_str(&Client()->ServerAddress(), Friend.m_aAddress, sizeof(Friend.m_aAddress), true);
				str_copy(Friend.m_aServer, Client()->ServerInfo().m_aName);
				if(GameClient()->Map())
					str_copy(Friend.m_aMap, GameClient()->Map()->BaseName());
				break;
			}
		}
		vNew.push_back(std::move(Friend));
	}

	// online first, then by name
	std::stable_sort(vNew.begin(), vNew.end(), [](const SFriend &A, const SFriend &B) {
		if(A.m_Online != B.m_Online)
			return A.m_Online;
		if(A.m_WithYou != B.m_WithYou)
			return A.m_WithYou;
		if(A.m_Playing != B.m_Playing)
			return A.m_Playing;
		return str_comp_nocase(A.m_Name.c_str(), B.m_Name.c_str()) < 0;
	});
	m_vFriends = std::move(vNew);
	FindAlerts();
}

// ---------------------------------------------------------------------------
// the card
// ---------------------------------------------------------------------------

void CCFriends::QueueAlert(const SAlert &Alert)
{
	for(const SAlert &Old : m_vQueue)
		if(Old.m_Name == Alert.m_Name && Old.m_Kind == Alert.m_Kind)
			return;
	if(m_HaveAlert && m_Alert.m_Name == Alert.m_Name && m_Alert.m_Kind == Alert.m_Kind)
		return;
	if(m_vQueue.size() < 5)
		m_vQueue.push_back(Alert);
}

void CCFriends::FindAlerts()
{
	const int64_t Now = time_get();
	const bool Grace = Now - m_StartTime < time_freq() * START_GRACE_SECONDS;
	char aOwnAddress[128] = "";
	if(Client()->State() == IClient::STATE_ONLINE)
		net_addr_str(&Client()->ServerAddress(), aOwnAddress, sizeof(aOwnAddress), true);

	// a friend who plays somewhere new
	for(const SFriend &Friend : m_vFriends)
	{
		SSeen *pSeen = nullptr;
		for(SSeen &Seen : m_vSeen)
			if(Seen.m_Name == Friend.m_Name)
				pSeen = &Seen;
		if(!Friend.m_Playing || Friend.m_WithYou)
		{
			// he left the game: next time he starts to play it counts as new
			if(pSeen && !Friend.m_Playing)
				pSeen->m_aAddress[0] = '\0';
			continue;
		}
		const bool Same = pSeen && str_comp(pSeen->m_aAddress, Friend.m_aAddress) == 0;
		if(!pSeen)
		{
			m_vSeen.emplace_back();
			pSeen = &m_vSeen.back();
			pSeen->m_Name = Friend.m_Name;
		}
		str_copy(pSeen->m_aAddress, Friend.m_aAddress);
		pSeen->m_Time = Now;
		if(Same || Grace || Friend.m_Afk || str_comp(Friend.m_aAddress, aOwnAddress) == 0)
			continue;
		bool Recently = false;
		for(const auto &Entry : m_vAlertedAt)
			if(Entry.first == Friend.m_Name && Now - Entry.second < time_freq() * ALERT_REPEAT_SECONDS)
				Recently = true;
		if(Recently)
			continue;
		SAlert Alert;
		Alert.m_Kind = EAlert::PLAYING;
		Alert.m_Name = Friend.m_Name;
		str_copy(Alert.m_aAddress, Friend.m_aAddress);
		str_copy(Alert.m_aServer, Friend.m_aServer);
		str_copy(Alert.m_aMap, Friend.m_aMap);
		QueueAlert(Alert);
		bool Found = false;
		for(auto &Entry : m_vAlertedAt)
		{
			if(Entry.first == Friend.m_Name)
			{
				Entry.second = Now;
				Found = true;
			}
		}
		if(!Found)
			m_vAlertedAt.emplace_back(Friend.m_Name, Now);
	}

	// invites to a server
	for(const CCLobby::SJoinInvite &Invite : GameClient()->m_CLobby.JoinInvites())
	{
		char aId[64];
		str_format(aId, sizeof(aId), "%s:%lld", Invite.m_FromKey.c_str(), (long long)Invite.m_Time);
		if(std::find(m_vSeenInvites.begin(), m_vSeenInvites.end(), aId) != m_vSeenInvites.end())
			continue;
		m_vSeenInvites.push_back(aId);
		SAlert Alert;
		Alert.m_Kind = EAlert::INVITE;
		Alert.m_Name = Invite.m_FromName;
		Alert.m_InviteKey = Invite.m_FromKey;
		Alert.m_InviteTime = Invite.m_Time;
		str_copy(Alert.m_aAddress, Invite.m_Address.c_str());
		str_copy(Alert.m_aServer, Invite.m_Server.c_str());
		str_copy(Alert.m_aMap, Invite.m_Map.c_str());
		// an invite is more important than a friend who started to play
		m_vQueue.insert(m_vQueue.begin(), Alert);
	}
}

void CCFriends::ShowNextAlert()
{
	if(m_HaveAlert || m_vQueue.empty())
		return;
	m_Alert = m_vQueue.front();
	m_vQueue.erase(m_vQueue.begin());
	m_Alert.m_Start = time_get();
	m_HaveAlert = true;
	m_AlertShown = 0.0f;
	GameClient()->m_Sounds.Play(CSounds::CHN_GUI, SOUND_CHAT_HIGHLIGHT, 1.0f);
}

void CCFriends::JoinAlert()
{
	if(!m_HaveAlert)
		return;
	char aAddress[128];
	str_copy(aAddress, m_Alert.m_aAddress);
	if(m_Alert.m_Kind == EAlert::INVITE)
		GameClient()->m_CLobby.RemoveJoinInvite(m_Alert.m_InviteKey.c_str());
	m_HaveAlert = false;
	JoinAddress(aAddress);
}

void CCFriends::DismissAlert()
{
	if(!m_HaveAlert)
		return;
	if(m_Alert.m_Kind == EAlert::INVITE)
		GameClient()->m_CLobby.RemoveJoinInvite(m_Alert.m_InviteKey.c_str());
	m_HaveAlert = false;
}

void CCFriends::Join(const SFriend &Friend)
{
	if(Friend.m_aAddress[0])
		JoinAddress(Friend.m_aAddress);
}

void CCFriends::JoinAddress(const char *pAddress)
{
	if(!pAddress[0])
		return;
	GameClient()->m_Menus.SetActive(false);
	Client()->Connect(pAddress);
}

bool CCFriends::CanInviteToServer() const
{
	return Client()->State() == IClient::STATE_ONLINE && GameClient()->m_CLobby.Enabled() && GameClient()->m_CLobby.Ready();
}

bool CCFriends::InvitedToServerRecently(const char *pName) const
{
	for(const auto &Entry : m_vInvitedAt)
		if(Entry.first == pName)
			return time_get() - Entry.second < time_freq() * 45;
	return false;
}

void CCFriends::InviteToServer(const char *pName)
{
	if(!CanInviteToServer())
		return;
	char aAddress[128];
	net_addr_str(&Client()->ServerAddress(), aAddress, sizeof(aAddress), true);
	char aMap[64] = "";
	if(GameClient()->Map())
		str_copy(aMap, GameClient()->Map()->BaseName());
	GameClient()->m_CLobby.InviteToServer(pName, aAddress, Client()->ServerInfo().m_aName, aMap);
	for(auto &Entry : m_vInvitedAt)
	{
		if(Entry.first == pName)
		{
			Entry.second = time_get();
			return;
		}
	}
	m_vInvitedAt.emplace_back(pName, time_get());
}

// ---------------------------------------------------------------------------
// want to play
// ---------------------------------------------------------------------------

bool CCFriends::IsWanted(const char *pMap) const
{
	for(const std::string &Map : m_vWant)
		if(str_comp_nocase(Map.c_str(), pMap) == 0)
			return true;
	return false;
}

void CCFriends::AddWant(const char *pMap)
{
	char aMap[64];
	str_copy(aMap, pMap);
	str_utf8_trim_right(aMap);
	if(!aMap[0] || IsWanted(aMap) || (int)m_vWant.size() >= MAX_WANT)
		return;
	m_vWant.push_back(aMap);
	SaveWant();
}

void CCFriends::RemoveWant(int Index)
{
	if(Index < 0 || Index >= (int)m_vWant.size())
		return;
	m_vWant.erase(m_vWant.begin() + Index);
	SaveWant();
}

// ---------------------------------------------------------------------------
// AFK and presence
// ---------------------------------------------------------------------------

void CCFriends::UpdateAfk()
{
	const int64_t Now = time_get();
	if(Now < m_NextAfkPoll)
		return;
	m_NextAfkPoll = Now + time_freq() / 5;

	bool Active = false;
	const int Dummy = g_Config.m_ClDummy;
	const auto &Data = GameClient()->m_Controls.m_aInputData[Dummy];
	if(Data.m_Direction != m_LastDirection || Data.m_Jump != m_LastJump || Data.m_Fire != m_LastFire || Data.m_Hook != m_LastHook ||
		Data.m_TargetX != m_LastTargetX || Data.m_TargetY != m_LastTargetY)
		Active = true;
	m_LastDirection = Data.m_Direction;
	m_LastJump = Data.m_Jump;
	m_LastFire = Data.m_Fire;
	m_LastHook = Data.m_Hook;
	m_LastTargetX = Data.m_TargetX;
	m_LastTargetY = Data.m_TargetY;
	if(GameClient()->m_Chat.IsActive() || GameClient()->m_GameConsole.IsActive() || GameClient()->m_Scoreboard.IsActive())
		Active = true;
	if(!Active)
	{
		// any key held down counts as well (menus, binds, the wheel)
		for(int Key = KEY_FIRST + 1; Key < KEY_LAST && !Active; Key++)
			Active = Input()->KeyIsPressed(Key);
	}
	if(Active)
		m_LastInput = Now;

	const bool Focused = static_cast<IEngineGraphics *>(Graphics())->WindowActive() != 0;
	if(Focused)
		m_UnfocusedSince = 0;
	else if(m_UnfocusedSince == 0)
		m_UnfocusedSince = Now;
	// a minimised game is AFK after a moment (so a quick look at another window does not count)
	const bool Minimised = !Focused && Now - m_UnfocusedSince > time_freq() * 8;
	const bool Idle = Now - m_LastInput > time_freq() * 60 * g_Config.m_CcAfkMinutes;
	m_LocalAfk = g_Config.m_CcAfkStatus && Client()->State() == IClient::STATE_ONLINE && (Minimised || Idle);
}

bool CCFriends::IsAfk(int ClientId) const
{
	if(!g_Config.m_CcAfkStatus || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return false;
	if(ClientId == GameClient()->m_aLocalIds[0] || ClientId == GameClient()->m_aLocalIds[1])
		return m_LocalAfk || GameClient()->m_aClients[ClientId].m_Afk;
	if(GameClient()->m_aClients[ClientId].m_Afk)
		return true;
	if(!GameClient()->m_CPresence.IsCrystal(ClientId))
		return false;
	const CCLobby::SOnline *pNote = GameClient()->m_CLobby.FindOnline(GameClient()->m_aClients[ClientId].m_aName);
	return pNote && (pNote->m_Flags & FLAG_AFK);
}

int CCFriends::PresenceFlags() const
{
	int Flags = 0;
	if(m_LocalAfk)
		Flags |= FLAG_AFK;
	if(Client()->State() == IClient::STATE_ONLINE)
		Flags |= FLAG_PLAYING;
	if(g_Config.m_CcStreamerMode)
		Flags |= FLAG_HIDDEN;
	return Flags;
}

void CCFriends::FillPresence(char *pAddress, int AddressSize, char *pServer, int ServerSize, char *pMap, int MapSize) const
{
	pAddress[0] = pServer[0] = pMap[0] = '\0';
	// a streamer does not tell where he plays
	if(Client()->State() != IClient::STATE_ONLINE || g_Config.m_CcStreamerMode)
		return;
	net_addr_str(&Client()->ServerAddress(), pAddress, AddressSize, true);
	str_copy(pServer, Client()->ServerInfo().m_aName, ServerSize);
	if(GameClient()->Map())
		str_copy(pMap, GameClient()->Map()->BaseName(), MapSize);
}

// ---------------------------------------------------------------------------
// modes
// ---------------------------------------------------------------------------

void CCFriends::ApplyPerformance(bool On)
{
	SPerfSetting aSettings[24];
	int Num = 0;
	PerfSettings(aSettings, &Num);
	if(On)
	{
		// the values from before, so the mode can give them back (an old backup stays: the settings are the ones of the mode then)
		if(!g_Config.m_CcKogPerformanceBackup[0])
		{
			char aBackup[sizeof(g_Config.m_CcKogPerformanceBackup)] = "";
			for(int i = 0; i < Num; i++)
			{
				char aPart[16];
				str_format(aPart, sizeof(aPart), i == 0 ? "%d" : ",%d", *aSettings[i].m_pValue);
				str_append(aBackup, aPart);
			}
			str_copy(g_Config.m_CcKogPerformanceBackup, aBackup);
		}
		for(int i = 0; i < Num; i++)
			*aSettings[i].m_pValue = aSettings[i].m_On;
	}
	else
	{
		const char *pBackup = g_Config.m_CcKogPerformanceBackup;
		for(int i = 0; i < Num && pBackup[0]; i++)
		{
			*aSettings[i].m_pValue = str_toint(pBackup);
			const char *pComma = str_find(pBackup, ",");
			if(!pComma)
				break;
			pBackup = pComma + 1;
		}
		g_Config.m_CcKogPerformanceBackup[0] = '\0';
	}
}

void CCFriends::UpdateModes()
{
	if(!m_ModesInited)
	{
		m_ModesInited = true;
		// the settings of a running mode are in the config already
		m_AppliedPerformance = g_Config.m_CcKogPerformance && g_Config.m_CcKogPerformanceBackup[0];
		if(g_Config.m_CcKogPerformance && !m_AppliedPerformance)
		{
			ApplyPerformance(true);
			m_AppliedPerformance = true;
		}
		else if(!g_Config.m_CcKogPerformance && g_Config.m_CcKogPerformanceBackup[0])
			ApplyPerformance(false); // the mode was switched off while the client was not running
	}
	const bool Wanted = g_Config.m_CcKogPerformance != 0;
	if(Wanted != m_AppliedPerformance)
	{
		ApplyPerformance(Wanted);
		m_AppliedPerformance = Wanted;
	}
}

// ---------------------------------------------------------------------------
// every frame
// ---------------------------------------------------------------------------

void CCFriends::OnUpdate()
{
	// the keys F7 and F8 are given to the card once, and only when they are free. Not before the first
	// update: the config with the binds of the player is read after the components start
	if(!m_KeysChecked)
	{
		m_KeysChecked = true;
		if(!g_Config.m_CcFriendKeysSet)
		{
			g_Config.m_CcFriendKeysSet = 1;
			GameClient()->m_Binds.Bind(KEY_F7, "cc_friend_join", true);
			GameClient()->m_Binds.Bind(KEY_F8, "cc_friend_dismiss", true);
		}
	}

	UpdateModes();
	UpdateAfk();

	if(time_get() >= m_NextRebuild && (WantsOnline() || Client()->State() == IClient::STATE_ONLINE || !m_vFriends.empty()))
		Rebuild();

	if(Client()->State() != IClient::STATE_ONLINE || g_Config.m_CcStreamerMode || !g_Config.m_CcFriendAlerts)
	{
		m_vQueue.clear();
		m_HaveAlert = false;
		return;
	}
	if(m_HaveAlert && time_get() - m_Alert.m_Start > time_freq() * g_Config.m_CcFriendAlertSeconds)
		DismissAlert();
	ShowNextAlert();
}

// ---------------------------------------------------------------------------
// drawing of the card, in the place of the vote card
// ---------------------------------------------------------------------------

void CCFriends::OnRender()
{
	if(!m_HaveAlert || Client()->State() != IClient::STATE_ONLINE)
		return;
	RenderAlertCard();
}

void CCFriends::RenderAlertCard()
{
	const CCHubUi H(Ui(), TextRender(), Graphics());
	const float HudHeight = 300.0f;
	const float HudWidth = HudHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, HudWidth, HudHeight));

	const float Frame = std::min(Client()->RenderFrameTime(), 0.05f);
	m_AlertShown = std::min(1.0f, m_AlertShown + Frame * 5.0f);
	const float Ease = 1.0f - (1.0f - m_AlertShown) * (1.0f - m_AlertShown);
	const float Time = (float)Client()->GlobalTime();

	// where the vote card is; while a vote runs the card sits below it
	const auto Layout = HudLayout::Get(HudLayout::MODULE_VOTES, HudWidth, HudHeight);
	const float Scale = std::clamp(Layout.m_Scale / 100.0f, 0.25f, 3.0f);
	CUIRect Card = {Layout.m_X, Layout.m_Y, 128.0f * Scale, 40.0f * Scale};
	if(GameClient()->m_Voting.IsVoting())
		Card.y += 40.0f * Scale + 4.0f;
	Card.x = std::clamp(Card.x, 0.0f, std::max(0.0f, HudWidth - Card.w));
	Card.y = std::clamp(Card.y, 0.0f, std::max(0.0f, HudHeight - Card.h));
	// it slides in from the left edge
	Card.x -= (1.0f - Ease) * (Card.w + 6.0f);

	const bool Invite = m_Alert.m_Kind == EAlert::INVITE;
	const ColorRGBA Tint = Invite ? CCNeon::Rgb(0xFF5A8A) : CCNeon::NEON;
	CCNeon::DrawGlass(Card, 4.0f * Scale, Tint, 0.9f + 0.15f * std::sin(Time * 3.0f), 0.8f);

	CUIRect Body;
	Card.Margin(3.2f * Scale, &Body);
	CUIRect Row;

	// the name and the time that is left
	Body.HSplitTop(8.0f * Scale, &Row, &Body);
	{
		const float Left = std::max(0.0f, (float)(g_Config.m_CcFriendAlertSeconds) - (float)(time_get() - m_Alert.m_Start) / (float)time_freq());
		char aSeconds[16];
		str_format(aSeconds, sizeof(aSeconds), "%ds", (int)std::ceil(Left));
		CUIRect Heart, Name, Seconds;
		Row.VSplitLeft(7.0f * Scale, &Heart, &Name);
		Name.VSplitLeft(2.0f * Scale, nullptr, &Name);
		Name.VSplitRight(TextRender()->TextWidth(5.2f * Scale, aSeconds) + 1.0f, &Name, &Seconds);
		H.Icon(Heart, Invite ? FontIcon::COMMENT : FontIcon::HEART, 5.6f * Scale, Tint);
		H.Label(Name, m_Alert.m_Name.c_str(), 6.6f * Scale, TEXTALIGN_ML, CCNeon::TEXT);
		H.Label(Seconds, aSeconds, 5.2f * Scale, TEXTALIGN_MR, CCNeon::TEXT_DIM);
	}

	// what it is about
	Body.HSplitTop(1.0f * Scale, nullptr, &Body);
	Body.HSplitTop(6.0f * Scale, &Row, &Body);
	{
		char aText[200];
		if(Invite)
			str_format(aText, sizeof(aText), "%s", Localize("invites you to play"));
		else
			str_copy(aText, Localize("started to play"));
		if(m_Alert.m_aMap[0] || m_Alert.m_aServer[0])
		{
			char aWhere[140];
			if(m_Alert.m_aMap[0] && m_Alert.m_aServer[0])
				str_format(aWhere, sizeof(aWhere), "%s · %s", m_Alert.m_aMap, m_Alert.m_aServer);
			else
				str_copy(aWhere, m_Alert.m_aMap[0] ? m_Alert.m_aMap : m_Alert.m_aServer);
			str_format(aText, sizeof(aText), "%s: %s", Invite ? Localize("invites you to play") : Localize("started to play"), aWhere);
		}
		H.Label(Row, aText, 5.2f * Scale, TEXTALIGN_ML, CCNeon::TEXT_SUB);
	}

	// the two keys
	Body.HSplitTop(2.2f * Scale, nullptr, &Body);
	Body.HSplitTop(8.4f * Scale, &Row, &Body);
	{
		CUIRect JoinPill, DismissPill;
		Row.VSplitMid(&JoinPill, &DismissPill, 3.0f * Scale);
		char aKey[32] = "";
		char aLabel[96];
		GameClient()->m_Binds.GetKey("cc_friend_join", aKey, sizeof(aKey));
		if(aKey[0])
			str_format(aLabel, sizeof(aLabel), "%s  %s", aKey, Localize("Join"));
		else
			str_copy(aLabel, Localize("Join"));
		{
			CCNeon::DrawFramed(JoinPill, CCNeon::Rgb(0xC81A52, 0.9f), CCNeon::PRIMARY_EDGE, JoinPill.h / 2.0f);
			H.Label(JoinPill, aLabel, 5.4f * Scale, TEXTALIGN_MC, CCNeon::TEXT);
		}
		aKey[0] = '\0';
		GameClient()->m_Binds.GetKey("cc_friend_dismiss", aKey, sizeof(aKey));
		if(aKey[0])
			str_format(aLabel, sizeof(aLabel), "%s  %s", aKey, Localize("Dismiss"));
		else
			str_copy(aLabel, Localize("Dismiss"));
		H.Pill(DismissPill, aLabel, 5.4f * Scale, CCNeon::TEXT_SUB);
	}

	// the time that is left as a thin line at the bottom
	{
		const float Total = (float)g_Config.m_CcFriendAlertSeconds * (float)time_freq();
		const float Fraction = std::clamp(1.0f - (float)(time_get() - m_Alert.m_Start) / Total, 0.0f, 1.0f);
		CUIRect Line = Card;
		Line.x += 4.0f * Scale;
		Line.w -= 8.0f * Scale;
		Line.y = Card.y + Card.h - 1.6f * Scale;
		Line.h = 0.9f * Scale;
		Line.Draw(CCNeon::TRACK, IGraphics::CORNER_ALL, Line.h / 2.0f);
		Line.w *= Fraction;
		Line.Draw(Tint, IGraphics::CORNER_ALL, Line.h / 2.0f);
	}
}
