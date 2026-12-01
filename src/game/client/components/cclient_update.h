/* Cr1stal Client: own updater. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_UPDATE_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_UPDATE_H

#include <game/client/component.h>

#include <memory>

class IHttpRequest;

// Windows: looks at the test-latest release of the repository, and when it has a newer build
// than the running one, downloads the installer and runs it silently. The installer closes
// the game, installs over it and starts it again.
class CCUpdate : public CComponent
{
public:
	enum class EState
	{
		NONE,
		CHECKING,
		UP_TO_DATE,
		AVAILABLE,
		DOWNLOADING,
		INSTALLING,
		FAILED,
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnRender() override;
	void OnShutdown() override;

	EState State() const { return m_State; }
	int LatestBuild() const { return m_LatestBuild; }
	// "2.00.75" of the newest build ("#75" when the server does not tell the version)
	const char *LatestVersion() const { return m_aLatestVersion; }
	static int CurrentBuild();
	float Progress() const;
	// only Windows builds made by GitHub know their number
	bool CanSelfUpdate() const;
	void Check();
	void Start();

private:
	EState m_State = EState::NONE;
	int m_LatestBuild = 0;
	char m_aLatestVersion[32] = "";
	int64_t m_LastCheck = 0; // when the version was asked for the last time
	std::shared_ptr<IHttpRequest> m_pVersionRequest;
	std::shared_ptr<IHttpRequest> m_pSetupRequest;
	void Finish();

	// in the game: a short hint that an update exists (the buttons are in the Esc menu)
	// and the progress while it downloads
	int m_ToastBuild = 0;
	int64_t m_ToastUntil = 0;
	EState m_PrevState = EState::NONE;
	int64_t m_FailedUntil = 0;
};

#endif
