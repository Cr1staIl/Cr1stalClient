/* Cr1stal Client: statistics of your run on the HUD. Based on DDNet, see licence.txt. */
#include "cclient_runstats.h"

#include "hud_layout.h"

#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/gamecore.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

// how long the numbers of a finished run stay on the screen
static const int FINISH_SHOW_SECONDS = 15;
// longer than this in one step (a teleport, a lag) is not counted as the way you went
static const float MAX_STEP_PX = 400.0f;
static const int MAX_STEP_TICKS = 25;
static const int MAX_LINES = 6;

void CCRunStats::OnConsoleInit()
{
	Console()->Register("cc_hud_editor", "", CFGFLAG_CLIENT, ConHudEditor, this, "Open the HUD editor to move and resize the parts of the HUD");
}

void CCRunStats::ConHudEditor(IConsole::IResult *pResult, void *pUserData)
{
	CCRunStats *pSelf = static_cast<CCRunStats *>(pUserData);
	if(pSelf->Client()->State() != IClient::STATE_ONLINE && pSelf->Client()->State() != IClient::STATE_DEMOPLAYBACK)
	{
		pSelf->GameClient()->Echo(Localize("Join a game first"));
		return;
	}
	pSelf->GameClient()->m_Menus.SetActive(false);
	pSelf->GameClient()->m_HudEditor.Activate();
}

void CCRunStats::OnReset()
{
	m_Running = false;
	m_Finished = false;
	m_WasAlive = false;
	m_RaceTick = -1;
	m_LastTick = -1;
}

void CCRunStats::OnMapLoad()
{
	OnReset();
}

void CCRunStats::StartAttempt(int Tick)
{
	m_Running = true;
	m_Finished = false;
	m_StartTick = Tick;
	m_LastTick = Tick;
	m_Ticks = 0;
	m_FreezeTicks = 0;
	m_Hooks = 0;
	m_HooksCaught = 0;
	m_Jumps = 0;
	m_SpeedSum = 0.0f;
	m_MaxSpeed = 0.0f;
	m_Way = 0.0f;
	m_RaceTick = GameClient()->LastRaceTick();

	// start from what the tee does now, so that a hook that is already out is not counted as a new one
	const int Id = GameClient()->m_Snap.m_LocalClientId;
	if(Id >= 0 && Id < MAX_CLIENTS && GameClient()->m_Snap.m_aCharacters[Id].m_Active)
	{
		const CNetObj_Character &Cur = GameClient()->m_Snap.m_aCharacters[Id].m_Cur;
		m_LastHookState = Cur.m_HookState;
		m_LastJumped = Cur.m_Jumped;
		m_LastPos = vec2(Cur.m_X, Cur.m_Y);
	}
}

void CCRunStats::Stop()
{
	m_Running = false;
}

void CCRunStats::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	const int Id = GameClient()->m_Snap.m_LocalClientId;
	if(Id < 0 || Id >= MAX_CLIENTS || GameClient()->m_Snap.m_SpecInfo.m_Active || !GameClient()->m_Snap.m_aCharacters[Id].m_Active)
	{
		// dead or watching somebody else: this try is over
		Stop();
		m_WasAlive = false;
		return;
	}

	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	const int RaceTick = GameClient()->LastRaceTick();
	if(!m_WasAlive)
	{
		// the tee just came into the game
		m_WasAlive = true;
		StartAttempt(Tick);
		return;
	}
	if(m_Running && RaceTick >= 0 && RaceTick != m_RaceTick)
	{
		// the server started the time again (you are on the start line), so the numbers start again too
		StartAttempt(Tick);
		return;
	}
	if(!m_Running)
	{
		// after the finish, or after a death: it goes on when the server starts the time
		if(RaceTick >= 0 && RaceTick != m_RaceTick)
			StartAttempt(Tick);
		return;
	}

	const int Dt = Tick - m_LastTick;
	if(Dt <= 0)
		return;
	m_LastTick = Tick;

	const CNetObj_Character &Cur = GameClient()->m_Snap.m_aCharacters[Id].m_Cur;
	const vec2 Pos = vec2(Cur.m_X, Cur.m_Y);
	if(Dt > MAX_STEP_TICKS)
	{
		// we were away for a while (lag, the window was not drawn): do not count this step
		m_LastPos = Pos;
		m_LastHookState = Cur.m_HookState;
		m_LastJumped = Cur.m_Jumped;
		return;
	}

	m_Ticks += Dt;

	const CGameClient::CClientData &Data = GameClient()->m_aClients[Id];
	if(Data.m_FreezeEnd != 0 || Data.m_DeepFrozen || Data.m_LiveFrozen)
		m_FreezeTicks += Dt;

	// the hook goes out (flying) and, if it is lucky, holds on to something (grabbed)
	if(Cur.m_HookState == HOOK_FLYING && m_LastHookState != HOOK_FLYING)
		m_Hooks++;
	if(Cur.m_HookState == HOOK_GRABBED && m_LastHookState != HOOK_GRABBED)
		m_HooksCaught++;
	m_LastHookState = Cur.m_HookState;

	// the first jump from the ground and the second one in the air are different bits, every new bit is a jump
	const int NewJumps = Cur.m_Jumped & ~m_LastJumped & 3;
	m_Jumps += (NewJumps & 1) + ((NewJumps >> 1) & 1);
	m_LastJumped = Cur.m_Jumped;

	// the speed in tiles per second, it is the same number as the movement info shows
	const float Speed = length(vec2(Cur.m_VelX, Cur.m_VelY)) / 256.0f * Client()->GameTickSpeed() / 32.0f;
	m_SpeedSum += Speed * Dt;
	m_MaxSpeed = std::max(m_MaxSpeed, Speed);

	const float Step = distance(Pos, m_LastPos);
	if(Step < MAX_STEP_PX)
		m_Way += Step / 32.0f;
	m_LastPos = Pos;
}

int64_t CCRunStats::TimeMs() const
{
	if(m_Finished)
		return m_FinalTimeMs;
	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	const int From = m_RaceTick >= 0 ? m_RaceTick : m_StartTick;
	return std::max<int64_t>(0, (int64_t)(Tick - From) * 1000 / Client()->GameTickSpeed());
}

void CCRunStats::OnFinish(int FinishTimeMs)
{
	if(!m_Running)
		return;
	const int64_t LiveTimeMs = TimeMs();
	m_Running = false;
	m_Finished = true;
	m_FinalTimeMs = FinishTimeMs > 0 ? FinishTimeMs : (int)LiveTimeMs;
	m_FinishedAt = time_get();
	if(g_Config.m_CcRunStats && g_Config.m_CcRunStatsChat)
		WriteToChat();
}

int CCRunStats::BuildLines(SLine *pLines, bool Preview) const
{
	int Count = 0;
	const float Seconds = Preview ? 83.45f : TimeMs() / 1000.0f;
	const int Ticks = Preview ? 4170 : std::max(1, m_Ticks);
	const int FreezeTicks = Preview ? 640 : m_FreezeTicks;
	const int Hooks = Preview ? 54 : m_Hooks;
	const int Caught = Preview ? 31 : m_HooksCaught;
	const int Jumps = Preview ? 87 : m_Jumps;
	const float AvgSpeed = Preview ? 14.2f : m_SpeedSum / (float)Ticks;
	const float MaxSpeed = Preview ? 31.4f : m_MaxSpeed;
	const float Way = Preview ? 612.0f : m_Way;
	const bool Finished = !Preview && m_Finished;

	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Finished ? Localize("Finished") : Localize("Run time");
		str_time_float(Seconds, ETimeFormat::MINS_CENTISECS, Line.m_aValue, sizeof(Line.m_aValue));
		str_copy(Line.m_aSample, "000:00.00");
	}
	if(g_Config.m_CcRunStatsFreeze)
	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Localize("In freeze");
		const float FreezeSeconds = FreezeTicks / (float)Client()->GameTickSpeed();
		str_format(Line.m_aValue, sizeof(Line.m_aValue), "%.1fs (%d%%)", FreezeSeconds, round_to_int(FreezeTicks * 100.0f / Ticks));
		str_copy(Line.m_aSample, "000.0s (100%)");
	}
	if(g_Config.m_CcRunStatsHooks)
	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Localize("Hooks (hit)");
		str_format(Line.m_aValue, sizeof(Line.m_aValue), "%d (%d)", Hooks, Caught);
		str_copy(Line.m_aSample, "0000 (0000)");
	}
	if(g_Config.m_CcRunStatsJumps)
	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Localize("Jumps");
		str_format(Line.m_aValue, sizeof(Line.m_aValue), "%d", Jumps);
		str_copy(Line.m_aSample, "00000");
	}
	if(g_Config.m_CcRunStatsSpeed)
	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Localize("Speed avg / top");
		str_format(Line.m_aValue, sizeof(Line.m_aValue), "%.1f / %.1f", AvgSpeed, MaxSpeed);
		str_copy(Line.m_aSample, "00.0 / 00.0");
	}
	if(g_Config.m_CcRunStatsDistance)
	{
		SLine &Line = pLines[Count++];
		Line.m_pLabel = Localize("Way, tiles");
		str_format(Line.m_aValue, sizeof(Line.m_aValue), "%d", round_to_int(Way));
		str_copy(Line.m_aSample, "00000");
	}
	return Count;
}

CUIRect CCRunStats::GetRect(bool ForcePreview) const
{
	if(!ForcePreview && !HudLayout::IsEnabled(HudLayout::MODULE_RUN_STATS))
		return {};

	SLine aLines[MAX_LINES];
	const int Count = BuildLines(aLines, ForcePreview);

	const float HudHeight = HudLayout::CANVAS_HEIGHT;
	const float HudWidth = HudHeight * Graphics()->ScreenAspect();
	const auto Layout = HudLayout::Get(HudLayout::MODULE_RUN_STATS, HudWidth, HudHeight);
	const float Scale = std::clamp(Layout.m_Scale / 100.0f, 0.25f, 3.0f);
	const float FontSize = 5.0f * Scale;
	const float PaddingX = 5.0f * Scale;
	const float PaddingY = 3.5f * Scale;
	const float Gap = 1.6f * Scale;
	const float ColumnGap = 7.0f * Scale;

	float Width = 0.0f;
	for(int i = 0; i < Count; ++i)
	{
		const float LabelWidth = TextRender()->TextWidth(FontSize, aLines[i].m_pLabel, -1, -1.0f);
		const float ValueWidth = TextRender()->TextWidth(FontSize, aLines[i].m_aSample, -1, -1.0f);
		Width = std::max(Width, LabelWidth + ColumnGap + ValueWidth);
	}
	CUIRect Rect = {Layout.m_X, Layout.m_Y, Width + PaddingX * 2.0f, PaddingY * 2.0f + Count * FontSize + (Count - 1) * Gap};
	Rect.x = std::clamp(Rect.x, 0.0f, std::max(0.0f, HudWidth - Rect.w));
	Rect.y = std::clamp(Rect.y, 0.0f, std::max(0.0f, HudHeight - Rect.h));
	return Rect;
}

void CCRunStats::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	if(GameClient()->m_HudEditor.IsActive())
		return;
	if(g_Config.m_ClFocusMode && (g_Config.m_ClFocusModeHideHud || g_Config.m_ClFocusModeHideUI))
		return;
	if(!g_Config.m_CcRunStats || GameClient()->m_Snap.m_SpecInfo.m_Active)
		return;

	if(m_Finished && time_get() - m_FinishedAt > (int64_t)FINISH_SHOW_SECONDS * time_freq())
		m_Finished = false;
	if(!m_Running && !m_Finished)
		return;
	Render(false);
}

void CCRunStats::Render(bool ForcePreview)
{
	if(!ForcePreview && !HudLayout::IsEnabled(HudLayout::MODULE_RUN_STATS))
		return;

	const float HudHeight = HudLayout::CANVAS_HEIGHT;
	const float HudWidth = HudHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreenToSize(HudWidth, HudHeight);

	const CUIRect Rect = GetRect(ForcePreview);
	if(Rect.w <= 0.0f || Rect.h <= 0.0f)
	{
		Ui()->MapScreen();
		return;
	}

	SLine aLines[MAX_LINES];
	const int Count = BuildLines(aLines, ForcePreview);

	const auto Layout = HudLayout::Get(HudLayout::MODULE_RUN_STATS, HudWidth, HudHeight);
	const float Scale = std::clamp(Layout.m_Scale / 100.0f, 0.25f, 3.0f);
	const float ModuleAlpha = HudLayout::AlphaFactor(HudLayout::MODULE_RUN_STATS);
	const float FontSize = 5.0f * Scale;
	const float PaddingX = 5.0f * Scale;
	const float PaddingY = 3.5f * Scale;
	const float Gap = 1.6f * Scale;

	if(Layout.m_BackgroundEnabled)
	{
		const ColorRGBA BackgroundColor = color_cast<ColorRGBA>(ColorHSLA(Layout.m_BackgroundColor, true)).WithMultipliedAlpha(ModuleAlpha);
		const int Corners = HudLayout::BackgroundCorners(IGraphics::CORNER_ALL, Rect.x, Rect.y, Rect.w, Rect.h, HudWidth, HudHeight);
		Graphics()->DrawRect(Rect.x, Rect.y, Rect.w, Rect.h, BackgroundColor, Corners, 4.0f * Scale);
	}

	const bool Finished = !ForcePreview && m_Finished;
	float Y = Rect.y + PaddingY;
	for(int i = 0; i < Count; ++i)
	{
		const bool IsTime = i == 0;
		TextRender()->TextColor(0.72f, 0.78f, 0.9f, ModuleAlpha);
		TextRender()->Text(Rect.x + PaddingX, Y, FontSize, aLines[i].m_pLabel, -1.0f);

		if(IsTime && Finished)
			TextRender()->TextColor(0.55f, 0.95f, 0.75f, ModuleAlpha);
		else
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, ModuleAlpha);
		const float ValueWidth = TextRender()->TextWidth(FontSize, aLines[i].m_aValue, -1, -1.0f);
		TextRender()->Text(Rect.x + Rect.w - PaddingX - ValueWidth, Y, FontSize, aLines[i].m_aValue, -1.0f);
		Y += FontSize + Gap;
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	Ui()->MapScreen();
}

void CCRunStats::WriteToChat() const
{
	char aTime[32];
	str_time_float(m_FinalTimeMs / 1000.0f, ETimeFormat::MINS_CENTISECS, aTime, sizeof(aTime));

	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "%s %s", Localize("Run"), aTime);
	char aPart[64];
	const int Ticks = std::max(1, m_Ticks);
	if(g_Config.m_CcRunStatsFreeze)
	{
		str_format(aPart, sizeof(aPart), " | %s %.1fs (%d%%)", Localize("in freeze"), m_FreezeTicks / (float)Client()->GameTickSpeed(), round_to_int(m_FreezeTicks * 100.0f / Ticks));
		str_append(aBuf, aPart, sizeof(aBuf));
	}
	if(g_Config.m_CcRunStatsHooks)
	{
		str_format(aPart, sizeof(aPart), " | %s %d (%d %s)", Localize("hooks"), m_Hooks, m_HooksCaught, Localize("hit"));
		str_append(aBuf, aPart, sizeof(aBuf));
	}
	if(g_Config.m_CcRunStatsJumps)
	{
		str_format(aPart, sizeof(aPart), " | %s %d", Localize("jumps"), m_Jumps);
		str_append(aBuf, aPart, sizeof(aBuf));
	}
	if(g_Config.m_CcRunStatsSpeed)
	{
		str_format(aPart, sizeof(aPart), " | %s %.1f / %.1f", Localize("speed"), m_SpeedSum / (float)Ticks, m_MaxSpeed);
		str_append(aBuf, aPart, sizeof(aBuf));
	}
	if(g_Config.m_CcRunStatsDistance)
	{
		str_format(aPart, sizeof(aPart), " | %s %d", Localize("way"), round_to_int(m_Way));
		str_append(aBuf, aPart, sizeof(aBuf));
	}
	GameClient()->Echo(aBuf);
}
