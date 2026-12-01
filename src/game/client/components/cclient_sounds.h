/* Cr1stal Client: the volume of every kind of sound, own sounds for freeze and finish. Based on DDNet, see licence.txt. */
#ifndef GAME_CLIENT_COMPONENTS_CCLIENT_SOUNDS_H
#define GAME_CLIENT_COMPONENTS_CCLIENT_SOUNDS_H

#include <game/client/component.h>

// how loud a sound of the game is played (1 = as before), from the volume of its kind in the settings
float CcSoundGroupVolume(int SetId);

class CCSounds : public CComponent
{
public:
	enum EGroup
	{
		GROUP_HOOK = 0,
		GROUP_JUMP,
		GROUP_WEAPONS,
		GROUP_PAIN,
		GROUP_DEATH,
		GROUP_CHAT,
		GROUP_OTHER,
		GROUP_FREEZE, // own sound
		GROUP_FINISH, // own sound
		NUM_GROUPS,
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnUpdate() override;
	void OnMessage(int MsgType, void *pRawMsg) override;

	static int *GroupVolume(int Group);
	static const char *GroupName(int Group);
	// plays a sound of the kind, to try the volume in the settings
	void Preview(int Group);

private:
	void PlayOwn(int Group);

	int m_FreezeSample = -1;
	int m_FinishSample = -1;
	bool m_WasFrozen = false;
	int64_t m_IgnoreFreezeUntil = 0;
	int64_t m_LastFinish = 0;
};

#endif
