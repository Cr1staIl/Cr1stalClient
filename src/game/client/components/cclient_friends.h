/* Cr1stal Client: friends (online, where they play, the card with a join button), AFK status and the two modes. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_FRIENDS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_FRIENDS_H

#include <base/types.h>

#include <engine/console.h>
#include <engine/shared/config.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <cstdint>
#include <string>
#include <vector>

// One list of friends from three sources: the notes of Cr1stal Client players (online, server, map, AFK),
// the server list of the game (friends on servers the browser knows) and the players of the server you are on.
// A card like the vote card shows up when a friend starts to play somewhere else or invites you.
// Here are also the AFK status of the nickname and the two modes (KoG performance and streamer).
class CCFriends : public CComponent
{
public:
	// bits of the flags a player writes to his note
	enum
	{
		FLAG_AFK = 1,
		FLAG_PLAYING = 2,
		FLAG_HIDDEN = 4,
	};

	struct SFriend
	{
		std::string m_Name;
		std::string m_Clan;
		bool m_Online = false; // seen in the last minutes (note, server list or your server)
		bool m_Crystal = false; // uses Cr1stal Client
		bool m_Afk = false;
		bool m_WithYou = false; // plays on your server
		bool m_Playing = false; // we know where
		bool m_Hidden = false; // the friend is in streamer mode
		char m_aAddress[128] = "";
		char m_aServer[64] = "";
		char m_aMap[64] = "";
	};

	enum class EAlert
	{
		PLAYING,
		INVITE,
	};
	struct SAlert
	{
		EAlert m_Kind = EAlert::PLAYING;
		std::string m_Name;
		char m_aAddress[128] = "";
		char m_aServer[64] = "";
		char m_aMap[64] = "";
		int64_t m_Start = 0;
		int64_t m_InviteTime = 0; // to remove the invite after joining
		std::string m_InviteKey;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnInit() override;
	void OnUpdate() override;
	void OnRender() override;
	void OnShutdown() override;

	// ---- friends ----
	const std::vector<SFriend> &Friends() const { return m_vFriends; }
	int NumOnline() const;
	// the lobby asks for the notes of players while this is true
	bool WantsOnline() const;
	// rebuilds the list now (the pages call it when they open)
	void Refresh() { m_NextRebuild = 0; }
	// joins the server of a friend
	void Join(const SFriend &Friend);
	void JoinAddress(const char *pAddress);
	// invites a friend to the server you are on (the friend sees a card with a join button)
	void InviteToServer(const char *pName);
	bool CanInviteToServer() const;
	bool InvitedToServerRecently(const char *pName) const;

	// ---- the card ----
	bool HasAlert() const { return m_HaveAlert; }
	const SAlert &Alert() const { return m_Alert; }
	void JoinAlert();
	void DismissAlert();

	// ---- want to play ----
	const std::vector<std::string> &WantList() const { return m_vWant; }
	void AddWant(const char *pMap);
	void RemoveWant(int Index);
	bool IsWanted(const char *pMap) const;

	// ---- AFK ----
	// you are AFK: the game is minimised or nothing was pressed for the set time
	bool LocalAfk() const { return m_LocalAfk; }
	// somebody else is AFK: the server says so or he told it through his note
	bool IsAfk(int ClientId) const;
	int PresenceFlags() const;
	void FillPresence(char *pAddress, int AddressSize, char *pServer, int ServerSize, char *pMap, int MapSize) const;

	// ---- modes ----
	bool Streamer() const { return g_Config.m_CcStreamerMode != 0; }

private:
	static void ConJoin(IConsole::IResult *pResult, void *pUserData);
	static void ConDismiss(IConsole::IResult *pResult, void *pUserData);

	void Rebuild();
	void FindAlerts();
	void QueueAlert(const SAlert &Alert);
	void ShowNextAlert();
	void UpdateAfk();
	void UpdateModes();
	void ApplyPerformance(bool On);
	void LoadFiles();
	void SaveWant() const;
	void RenderAlertCard();

	std::vector<SFriend> m_vFriends;
	std::vector<std::string> m_vWant;
	std::vector<std::pair<std::string, int64_t>> m_vInvitedAt;

	// where every friend was when we looked last (to see when somebody starts to play)
	struct SSeen
	{
		std::string m_Name;
		char m_aAddress[128] = "";
		int64_t m_Time = 0;
	};
	std::vector<SSeen> m_vSeen;
	std::vector<std::string> m_vSeenInvites;
	std::vector<std::pair<std::string, int64_t>> m_vAlertedAt;

	std::vector<SAlert> m_vQueue;
	bool m_HaveAlert = false;
	SAlert m_Alert;
	float m_AlertShown = 0.0f; // 0..1 slide in

	int64_t m_NextRebuild = 0;

	// AFK
	bool m_LocalAfk = false;
	int64_t m_LastInput = 0;
	int64_t m_UnfocusedSince = 0;
	int64_t m_NextAfkPoll = 0;
	int64_t m_StartTime = 0;
	bool m_KeysChecked = false;
	int m_LastDirection = 0;
	int m_LastJump = 0;
	int m_LastFire = 0;
	int m_LastHook = 0;
	int m_LastTargetX = 0;
	int m_LastTargetY = 0;

	// modes
	bool m_AppliedPerformance = false;
	bool m_ModesInited = false;
};

#endif
