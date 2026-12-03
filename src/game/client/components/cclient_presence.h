/* Cr1stal Client: who on the server also uses Cr1stal Client, and their game packs. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_PRESENCE_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_PRESENCE_H

#include <base/types.h>
#include <base/vmath.h>

#include <engine/graphics.h>

#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

class IHttpRequest;

// Every Cr1stal Client player writes a small note to our database while being
// on a server: a hash of the server, a hash and the text of the name, and the
// hash of their game pack. Then everyone reads the notes of the server they are on.
// The packs are uploaded once and are found by their sha256, so the picture you
// download is exactly the one the other player uses.
class CCPresence : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override;
	static const char *DatabaseUrl();
	// the 16 hex chars that stand for a nickname in the database (the same for every note about that player)
	static void NameKey(char (&aOut)[17], const char *pName);

	// hash of the server you are on, empty when you are on none
	const char *ServerHash() const { return m_aServer; }
	// writes to the database (fire and forget), pPath without the ".json"
	void Send(const char *pPath, const char *pMethod, const char *pBody);
	// the last time (time_get) the database refused a write to a path that has pContains in it, 0 = never. It refuses
	// a note that has a field its rules do not know, so this tells when the rules of the site are older than the client.
	int64_t RejectedAt(const char *pContains) const;

	// this player uses Cr1stal Client (you always do)
	bool IsCrystal(int ClientId) const;
	// hash of the other player's game pack when it is downloaded, else nullptr
	const char *PackOf(int ClientId) const;

	// the dance you play (an id of the season, "e_wave"), the other Cr1stal Client players see it on your tee.
	// nullptr: it ended.
	void SendEmote(const char *pId);
	// the dance that plays now on the tee of another player and how many seconds it runs, false when none
	bool EmoteOf(int ClientId, const char **ppId, float *pSeconds) const;

	// the client icon as a small avatar, the badge of Cr1stal Client players
	void RenderBadge(vec2 Center, float Size, float Alpha) const;

private:
	struct SEntry
	{
		std::string m_Name;
		std::string m_Key;
		char m_aPack[17] = "";
		int64_t m_Time = 0;
	};

	char m_aServer[17] = "";
	char m_aaPublished[2][17] = {"", ""};
	int64_t m_NextPublish = 0;
	int64_t m_NextPoll = 0;
	int64_t m_NextMatch = 0;

	std::vector<SEntry> m_vEntries;
	bool m_aCrystal[MAX_CLIENTS] = {};
	char m_aaPack[MAX_CLIENTS][17] = {};

	// your own pack
	char m_aOwnFile[IO_MAX_PATH_LENGTH] = "";
	char m_aOwnPack[17] = "";
	std::string m_OwnPackData; // base64, only until it is uploaded
	bool m_OwnPackChecked = false;

	// packs of others
	std::set<std::string> m_ReadyPacks;
	std::set<std::string> m_FailedPacks;
	std::string m_DownloadingPack;

	std::shared_ptr<IHttpRequest> m_pPoll;

	// dances of the others: every player has one note with the dance he plays, a new note is played once
	struct SDance
	{
		char m_aId[24] = "";
		double m_Start = 0.0; // seconds of time_get when this client saw it
	};
	SDance m_aDance[MAX_CLIENTS];
	std::set<std::string> m_SeenDances;
	bool m_DanceBaseline = false;
	char m_aOwnDanceKey[17] = "";
	int64_t m_NextDancePoll = 0;
	std::shared_ptr<IHttpRequest> m_pDancePoll;
	void PollDances();
	void ReadDances();
	std::shared_ptr<IHttpRequest> m_pPackCheck;
	std::shared_ptr<IHttpRequest> m_pPackDownload;
	struct SSent
	{
		std::shared_ptr<IHttpRequest> m_pRequest;
		std::string m_Path;
	};
	std::vector<SSent> m_vSent; // fire and forget
	std::vector<std::pair<std::string, int64_t>> m_vRejected; // path and time_get of the writes the database refused

	IGraphics::CTextureHandle m_Badge;
	void UploadStats();
	int64_t m_NextStats = 0;
	void Publish();
	void Unpublish();
	void Poll();
	void ReadPoll();
	void Match();
	void UpdateOwnPack();
	void UpdatePackCheck();
	void UpdateDownload();
};

#endif
