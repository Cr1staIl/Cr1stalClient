/* Cr1stal Client: lobby, play with friends in one locked team. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_LOBBY_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_LOBBY_H

#include <base/time.h>
#include <base/types.h>

#include <engine/console.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class IHttpRequest;

// A lobby is a small note in our database (like the presence notes): the leader writes the server
// and a start signal, everybody in the lobby writes who they are and what they look like. Invites are
// notes in the inbox of the invited player. Everybody only reads what is addressed to them or to
// their lobby. When the leader presses Play, every client of the lobby connects to the server and
// asks for the same team, then the leader locks it, so the whole group is together and nobody else
// can join. Nothing here changes the game itself, it only sends the usual chat commands.
class CCLobby : public CComponent
{
public:
	static constexpr int MAX_MEMBERS = 5;

	struct SMember
	{
		std::string m_Key;
		std::string m_Name;
		std::string m_Skin;
		bool m_Custom = false;
		int m_Body = 0;
		int m_Feet = 0;
		bool m_Leader = false;
		// the cosmetics of the person (ids of CCSeason), only how the lobby looks
		std::string m_Emote = "e_none";
		std::string m_Pad = "p_neon";
		std::string m_Plate = "n_classic";
		std::string m_Title = "t_none";
		std::string m_Hat = "h_none";
		std::string m_Face = "f_none";
		std::string m_Acc = "a_none";
	};
	struct SInvite
	{
		std::string m_FromKey;
		std::string m_FromName;
		std::string m_Lobby;
		std::string m_LeaderName;
		int64_t m_Time = 0;
	};

	// a player seen in Cr1stal Client in the last minutes, with what he wrote to his note
	struct SOnline
	{
		std::string m_Name;
		std::string m_Address;
		std::string m_Server;
		std::string m_Map;
		int m_Flags = 0;
	};
	// somebody asks you to join the server he plays on
	struct SJoinInvite
	{
		std::string m_FromKey;
		std::string m_FromName;
		std::string m_Address;
		std::string m_Server;
		std::string m_Map;
		int64_t m_Time = 0;
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnInit() override;
	void OnUpdate() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override;

	bool Enabled() const;
	// the lobby page calls this while it is on screen, so the data is fresh
	void PageIsOpen() { m_PageSeen = time_get(); }

	// the time of the database server in milliseconds (the local clock when it did not answer yet)
	int64_t ServerNowMs() const;
	// the database answered, so lobbies and invites work
	bool Ready() const { return m_HaveOffset; }
	const char *OwnKey() const { return m_aOwnKey; }
	bool InLobby() const { return m_InLobby; }
	bool IsLeader() const { return m_InLobby && m_IsLeader; }
	const std::vector<SMember> &Members() const { return m_vMembers; }
	const char *LeaderName() const { return m_aLeaderName; }
	bool IsFull() const { return (int)m_vMembers.size() >= MAX_MEMBERS; }

	void Create();
	void Leave();
	// invites a player by nickname (makes your own lobby first when you have none)
	void Invite(const char *pName);
	void Accept(int Index);
	void Decline(int Index);
	const std::vector<SInvite> &Invites() const { return m_vInvites; }
	// this player was seen in Cr1stal Client a short time ago
	bool IsOnline(const char *pName) const;
	const std::vector<std::string> &OnlineNames() const { return m_vOnlineNames; }
	const std::vector<SOnline> &Online() const { return m_vOnline; }
	const SOnline *FindOnline(const char *pName) const;
	// the invites to a server (the card of the friends shows them)
	const std::vector<SJoinInvite> &JoinInvites() const { return m_vJoinInvites; }
	void RemoveJoinInvite(const char *pFromKey);
	// asks a player to join you on the server you are on
	void InviteToServer(const char *pName, const char *pAddress, const char *pServer, const char *pMap);
	bool InvitedRecently(const char *pName) const;

	// where the lobby plays (the leader picks it)
	void SetServer(const char *pAddress, const char *pName);
	const char *ServerName() const;
	bool HasServer() const;
	bool CanPlay() const;
	void Play();
	// the team the lobby asks for after it starts, 0 when nothing is going on
	int LaunchTeam() const { return m_Launching ? m_LaunchTeam : 0; }
	bool Launching() const { return m_Launching; }

private:
	static void ConAccept(IConsole::IResult *pResult, void *pUserData);
	static void ConLeave(IConsole::IResult *pResult, void *pUserData);

	const char *OwnName() const;
	void Put(const char *pPath, const char *pBody);
	void Delete(const char *pPath);
	void SendHeartbeat();
	void ReadHeartbeat();
	void PollOnline();
	void ReadOnline();
	void PollInbox();
	void ReadInbox();
	void PollLobby();
	void ReadLobby();
	void PublishLobby();
	void ForgetLobby();
	void StartLaunch(const char *pAddress, int Team);
	void UpdateLaunch();
	bool EveryoneIsInTeam(int Team) const;
	void Notify(const char *pText);

	char m_aOwnKey[17] = "";
	bool m_InLobby = false;
	bool m_IsLeader = false;
	char m_aLobby[17] = "";
	char m_aLeaderName[MAX_NAME_LENGTH] = "";
	char m_aOwnName[MAX_NAME_LENGTH] = "";
	char m_aLobbyServer[128] = ""; // what the leader wrote to the note, for the members
	char m_aLobbyServerName[48] = "";
	std::vector<SMember> m_vMembers;
	std::vector<SInvite> m_vInvites;
	std::vector<std::string> m_vIgnored; // keys of invites that were declined or accepted
	std::vector<std::string> m_vOnlineNames;
	std::vector<SOnline> m_vOnline;
	std::vector<SJoinInvite> m_vJoinInvites;
	std::vector<std::pair<std::string, int64_t>> m_vInvitedAt;

	// the leader's state, written to the note
	int64_t m_Go = 0;
	int m_Team = 0;
	int64_t m_SeenGo = -1; // the last start signal that was handled, -1 until the first read
	int m_LeaderMissing = 0;
	int64_t m_LeaderSeen = 0;

	// the server clock: the database tells it back when we write our note
	bool m_HaveOffset = false;
	int64_t m_OffsetMs = 0;

	int64_t m_PageSeen = 0;
	int64_t m_NextHeartbeat = 0;
	int64_t m_NextOnlinePoll = 0;
	int64_t m_NextInboxPoll = 0;
	int64_t m_NextLobbyPoll = 0;
	int64_t m_NextPublish = 0;
	bool m_PublishNow = false;
	// the database refused the note with the hat, face and accessory (its rules are older): the note goes without them
	bool m_MemberShort = false;
	int64_t m_MemberFullAt = 0;
	int64_t m_MemberShortAt = 0;
	bool m_RefusedNotified = false;

	std::shared_ptr<IHttpRequest> m_pHeartbeat;
	std::shared_ptr<IHttpRequest> m_pOnline;
	std::shared_ptr<IHttpRequest> m_pInbox;
	std::shared_ptr<IHttpRequest> m_pLobbyPoll;

	// after Play: connect, ask for the team, lock it
	bool m_Launching = false;
	bool m_LaunchJoined = false;
	int m_LaunchTeam = 0;
	int m_LaunchTeamTries = 0;
	bool m_LaunchLocked = false;
	int64_t m_LaunchStart = 0;
	int64_t m_LaunchJoinTime = 0;
	int64_t m_LaunchLastCommand = 0;
	int64_t m_LaunchTeamTime = 0;
};

#endif
