/* Cr1stal Client: the volume of every kind of sound, own sounds for freeze and finish. Based on DDNet, see licence.txt. */
#include "cclient_sounds.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/shared/config.h>
#include <engine/sound.h>

#include <generated/protocol.h>

#include <game/client/components/sounds.h>
#include <game/client/gameclient.h>
#include <game/client/race.h>
#include <game/localization.h>

float CcSoundGroupVolume(int SetId)
{
	int Group;
	switch(SetId)
	{
	case SOUND_HOOK_LOOP:
	case SOUND_HOOK_ATTACH_GROUND:
	case SOUND_HOOK_ATTACH_PLAYER:
	case SOUND_HOOK_NOATTACH:
		Group = CCSounds::GROUP_HOOK;
		break;
	case SOUND_PLAYER_JUMP:
	case SOUND_PLAYER_AIRJUMP:
	case SOUND_BODY_LAND:
	case SOUND_PLAYER_SKID:
		Group = CCSounds::GROUP_JUMP;
		break;
	case SOUND_GUN_FIRE:
	case SOUND_SHOTGUN_FIRE:
	case SOUND_GRENADE_FIRE:
	case SOUND_HAMMER_FIRE:
	case SOUND_HAMMER_HIT:
	case SOUND_NINJA_FIRE:
	case SOUND_GRENADE_EXPLODE:
	case SOUND_NINJA_HIT:
	case SOUND_LASER_FIRE:
	case SOUND_LASER_BOUNCE:
	case SOUND_WEAPON_SWITCH:
	case SOUND_WEAPON_NOAMMO:
	case SOUND_HIT:
		Group = CCSounds::GROUP_WEAPONS;
		break;
	case SOUND_PLAYER_PAIN_SHORT:
	case SOUND_PLAYER_PAIN_LONG:
	case SOUND_TEE_CRY:
		Group = CCSounds::GROUP_PAIN;
		break;
	case SOUND_PLAYER_DIE:
	case SOUND_PLAYER_SPAWN:
		Group = CCSounds::GROUP_DEATH;
		break;
	case SOUND_CHAT_SERVER:
	case SOUND_CHAT_CLIENT:
	case SOUND_CHAT_HIGHLIGHT:
		Group = CCSounds::GROUP_CHAT;
		break;
	default:
		Group = CCSounds::GROUP_OTHER;
		break;
	}
	return *CCSounds::GroupVolume(Group) / 100.0f;
}

int *CCSounds::GroupVolume(int Group)
{
	switch(Group)
	{
	case GROUP_HOOK: return &g_Config.m_CcSndHook;
	case GROUP_JUMP: return &g_Config.m_CcSndJump;
	case GROUP_WEAPONS: return &g_Config.m_CcSndWeapons;
	case GROUP_PAIN: return &g_Config.m_CcSndPain;
	case GROUP_DEATH: return &g_Config.m_CcSndDeath;
	case GROUP_CHAT: return &g_Config.m_CcSndChat;
	case GROUP_FREEZE: return &g_Config.m_CcSndFreeze;
	case GROUP_FINISH: return &g_Config.m_CcSndFinish;
	default: return &g_Config.m_CcSndOther;
	}
}

const char *CCSounds::GroupName(int Group)
{
	switch(Group)
	{
	case GROUP_HOOK: return Localize("Hook");
	case GROUP_JUMP: return Localize("Jumps and landing");
	case GROUP_WEAPONS: return Localize("Weapons and hits");
	case GROUP_PAIN: return Localize("Pain (shots in freeze)");
	case GROUP_DEATH: return Localize("Kill and spawn");
	case GROUP_CHAT: return Localize("Chat");
	case GROUP_FREEZE: return Localize("Freeze (own sound)");
	case GROUP_FINISH: return Localize("Finish (own sound)");
	default: return Localize("Other (pickups, menu)");
	}
}

void CCSounds::OnInit()
{
	m_FreezeSample = Sound()->LoadOpus("audio/cclient_freeze.opus");
	m_FinishSample = Sound()->LoadOpus("audio/cclient_finish.opus");
}

void CCSounds::OnReset()
{
	m_WasFrozen = false;
	m_IgnoreFreezeUntil = time_get() + time_freq();
}

void CCSounds::OnStateChange(int NewState, int OldState)
{
	if(NewState != OldState)
		OnReset();
}

void CCSounds::OnUpdate()
{
	if(Client()->State() != IClient::STATE_ONLINE)
	{
		m_WasFrozen = false;
		return;
	}
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId < 0 || LocalId >= MAX_CLIENTS || GameClient()->m_Snap.m_SpecInfo.m_Active || !GameClient()->m_Snap.m_aCharacters[LocalId].m_Active)
	{
		m_WasFrozen = false;
		return;
	}
	const bool Frozen = GameClient()->m_aClients[LocalId].m_FreezeEnd != 0;
	if(Frozen && !m_WasFrozen && time_get() > m_IgnoreFreezeUntil)
		PlayOwn(GROUP_FREEZE);
	m_WasFrozen = Frozen;
}

void CCSounds::OnMessage(int MsgType, void *pRawMsg)
{
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId < 0)
		return;
	bool Finished = false;
	if(MsgType == NETMSGTYPE_SV_RACEFINISH)
	{
		const CNetMsg_Sv_RaceFinish *pMsg = (CNetMsg_Sv_RaceFinish *)pRawMsg;
		Finished = pMsg->m_ClientId == LocalId;
	}
	else if(MsgType == NETMSGTYPE_SV_CHAT)
	{
		// servers that only say it in the chat ("name finished in: 01:23.45")
		const CNetMsg_Sv_Chat *pMsg = (CNetMsg_Sv_Chat *)pRawMsg;
		if(pMsg->m_ClientId != -1)
			return;
		char aName[MAX_NAME_LENGTH];
		Finished = CRaceHelper::TimeFromFinishMessage(pMsg->m_pMessage, aName, sizeof(aName)) > 0 && str_comp(aName, GameClient()->m_aClients[LocalId].m_aName) == 0;
	}
	// a server can tell it both ways, one sound is enough
	if(Finished && time_get() - m_LastFinish > 2 * time_freq())
	{
		m_LastFinish = time_get();
		PlayOwn(GROUP_FINISH);
	}
}

void CCSounds::PlayOwn(int Group)
{
	const int Sample = Group == GROUP_FREEZE ? m_FreezeSample : m_FinishSample;
	const float Volume = *GroupVolume(Group) / 100.0f;
	if(Sample < 0 || Volume <= 0.0f || !g_Config.m_SndGame || GameClient()->m_SuppressEvents)
		return;
	Sound()->Play(CSounds::CHN_GLOBAL, Sample, 0, Volume);
}

void CCSounds::Preview(int Group)
{
	switch(Group)
	{
	case GROUP_FREEZE:
	case GROUP_FINISH:
		PlayOwn(Group);
		return;
	case GROUP_HOOK: GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_HOOK_ATTACH_GROUND, 1.0f); return;
	case GROUP_JUMP: GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_PLAYER_JUMP, 1.0f); return;
	case GROUP_WEAPONS: GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_HAMMER_FIRE, 1.0f); return;
	case GROUP_PAIN: GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_PLAYER_PAIN_LONG, 1.0f); return;
	case GROUP_DEATH: GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_PLAYER_SPAWN, 1.0f); return;
	case GROUP_CHAT: GameClient()->m_Sounds.Play(CSounds::CHN_GUI, SOUND_CHAT_CLIENT, 1.0f); return;
	default: GameClient()->m_Sounds.Play(CSounds::CHN_GUI, SOUND_MENU, 1.0f); return;
	}
}
