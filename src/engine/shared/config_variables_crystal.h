// This file can be included several times.

#ifndef MACRO_CONFIG_INT
#error "The config macros must be defined"
#define MACRO_CONFIG_INT(Name, ScriptName, Def, Min, Max, Save, Desc) ;
#define MACRO_CONFIG_COL(Name, ScriptName, Def, Save, Desc) ;
#define MACRO_CONFIG_STR(Name, ScriptName, Len, Def, Save, Desc) ;
#endif

// Cr1stal Client: internal
MACRO_CONFIG_INT(CcPerfReset, cc_perf_reset, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: internal, anti-aliasing from old test builds was reset once")

// Cr1stal Client: updater
MACRO_CONFIG_INT(CcUpdateCheck, cc_update_check, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: check for a new version when the game starts")

// Cr1stal Client: antiping
MACRO_CONFIG_INT(CcAntiPingGlide, cc_antiping_glide, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: when the server corrects the antiping prediction of other players, glide them to the right place instead of jumping")
MACRO_CONFIG_INT(CcAntiPingGlideTime, cc_antiping_glide_time, 70, 20, 250, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: how long such a correction is smoothed out, in milliseconds")

// Cr1stal Client: presence and game packs
MACRO_CONFIG_INT(CcClientBadge, cc_client_badge, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show the client avatar before the names of Cr1stal Client players")
MACRO_CONFIG_INT(CcOthersPacks, cc_others_packs, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show other Cr1stal Client players with their own game texture pack")
MACRO_CONFIG_INT(CcSharePresence, cc_share_presence, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: let other Cr1stal Client players see that you use it and see your game pack")
MACRO_CONFIG_INT(CcStyle, cc_style, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: new menu design (dark panels, neon, round shapes)")
MACRO_CONFIG_STR(CcMenuBackground, cc_menu_background, 64, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: picture behind the menus, a png in assets/backgrounds (empty for the neon background)")
MACRO_CONFIG_STR(CcGameBackground, cc_game_background, 64, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: picture from assets/backgrounds behind the map in game (empty for none)")
MACRO_CONFIG_INT(CcGameBackgroundAlpha, cc_game_background_alpha, 100, 10, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: opacity of the game background picture")
MACRO_CONFIG_INT(CcDeathMapRecord, cc_death_map_record, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: remember the places where you die, for the death map")
MACRO_CONFIG_INT(CcDeathMapKeySet, cc_death_map_key_set, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the key G was given to the death map once (set by the client)")
MACRO_CONFIG_INT(CcMarkers, cc_markers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show the markers of your team and share yours (needs sharing with other Cr1stal Client players)")
MACRO_CONFIG_INT(CcMarkerSound, cc_marker_sound, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: sound when a teammate puts a marker")

// Cr1stal Client: run statistics
MACRO_CONFIG_INT(CcRunStats, cc_run_stats, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show the statistics of your run (time in freeze, hooks, speed) on the HUD")
MACRO_CONFIG_INT(CcRunStatsFreeze, cc_run_stats_freeze, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: run statistics, show the time in freeze")
MACRO_CONFIG_INT(CcRunStatsHooks, cc_run_stats_hooks, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: run statistics, show how many times you threw the hook")
MACRO_CONFIG_INT(CcRunStatsJumps, cc_run_stats_jumps, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: run statistics, show how many times you jumped")
MACRO_CONFIG_INT(CcRunStatsSpeed, cc_run_stats_speed, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: run statistics, show the average and the top speed")
MACRO_CONFIG_INT(CcRunStatsDistance, cc_run_stats_distance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: run statistics, show the way you went")
MACRO_CONFIG_INT(CcRunStatsChat, cc_run_stats_chat, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: write the statistics of the run in the chat (only for you) when you finish")

// Cr1stal Client: lobby (play with friends, one locked team)
MACRO_CONFIG_INT(CcLobby, cc_lobby, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: let friends invite you to a lobby and show the lobby in the main menu")
MACRO_CONFIG_STR(CcLobbyServer, cc_lobby_server, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the server where your lobby plays (address)")
MACRO_CONFIG_STR(CcLobbyServerName, cc_lobby_server_name, 48, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the name of the server where your lobby plays")
MACRO_CONFIG_INT(CcSeasonSnow, cc_season_snow, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Snow in the main menu while a winter season runs")
MACRO_CONFIG_INT(CcMenuMusic, cc_menu_music, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Play the own menu soundtrack of the client in the main menu")
MACRO_CONFIG_INT(CcMenuMusicVolume, cc_menu_music_volume, 85, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Volume of the menu soundtrack")
MACRO_CONFIG_INT(CcEmoteKeySet, cc_emote_key_set, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: old flag of the first version of the dance wheel (not used any more)")
MACRO_CONFIG_INT(CcDanceKeySet, cc_dance_key_set, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the key E was given to the dance page of the emote wheel once (set by the client)")
MACRO_CONFIG_INT(CcDanceWheel, cc_dance_wheel, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: a second page with the dances of the season in the emote wheel")
MACRO_CONFIG_INT(CcShareDances, cc_share_dances, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: other Cr1stal Client players on the server see your dances")
MACRO_CONFIG_INT(CcSeeDances, cc_see_dances, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show the dances of other Cr1stal Client players on the server")
MACRO_CONFIG_INT(CcInGameDress, cc_in_game_dress, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show the hat, face and accessory of the locker and the season emotes on your own tee in the game (only you see them)")
MACRO_CONFIG_INT(CcLobbySmartPlay, cc_lobby_smart_play, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the play button of the lobby opens the server list while you are alone and starts the game when friends are with you")
MACRO_CONFIG_INT(CcLobbyBackdrop, cc_lobby_backdrop, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the animated background of the lobby stage")
MACRO_CONFIG_INT(CcHubTransitions, cc_hub_transitions, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: a smooth change between the tabs of the lobby")
MACRO_CONFIG_INT(CcPreviewTees, cc_preview_tees, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show your own tee in the previews of emotes and cosmetics")
MACRO_CONFIG_INT(CcClans, cc_clans, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: clans (needs the lobby)")
MACRO_CONFIG_INT(CcClanTag, cc_clan_tag, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: put the tag of your clan in front of your name in the game")

// Cr1stal Client: friends, team, showcase and modes
MACRO_CONFIG_INT(CcFriendAlerts, cc_friend_alerts, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: a card with a join button when a friend starts playing or invites you")
MACRO_CONFIG_INT(CcFriendAlertSeconds, cc_friend_alert_seconds, 20, 5, 60, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: how long the card of a friend stays on the screen")
MACRO_CONFIG_INT(CcAfkStatus, cc_afk_status, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show AFK above the nickname when the game is minimised or the player stands still for a long time")
MACRO_CONFIG_INT(CcAfkMinutes, cc_afk_minutes, 5, 1, 30, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: minutes without any input until you are AFK")
MACRO_CONFIG_INT(CcKogPerformance, cc_kog_performance, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: KoG performance mode, switches off the visual effects that cost FPS (the old values come back when it is switched off)")
MACRO_CONFIG_STR(CcKogPerformanceBackup, cc_kog_performance_backup, 160, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the settings from before the KoG performance mode (set by the client)")
MACRO_CONFIG_INT(CcStreamerMode, cc_streamer_mode, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: streamer mode, hides the server address, whispers and the alerts of friends and invites")
MACRO_CONFIG_INT(CcFriendKeysSet, cc_friend_keys_set, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the keys F7 and F8 were given to the card of the friends once (set by the client)")
MACRO_CONFIG_STR(CcShowcase, cc_showcase, 64, "rank,points,level", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: what is pinned to the showcase of your profile (up to four ids)")

// Cr1stal Client: chat
MACRO_CONFIG_INT(CcChatLayoutFix, cc_chat_layout_fix, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: fix a message typed with the wrong keyboard layout when it is sent (ghbdsn -> привіт), Shift+Enter sends it as typed")
MACRO_CONFIG_INT(CcChatLayoutLang, cc_chat_layout_lang, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the cyrillic layout of the fix (0 = from the language of the client, 1 = Ukrainian, 2 = Russian)")
MACRO_CONFIG_INT(CcChatLinks, cc_chat_links, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: links in the chat are coloured and open with a click while the chat is open")
MACRO_CONFIG_INT(CcChatEmojiTint, cc_chat_emoji_tint, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: emoji in the chat are drawn in the colour of the client")
MACRO_CONFIG_INT(CcChatPickers, cc_chat_pickers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: buttons for emoji and stickers next to the chat input")
MACRO_CONFIG_INT(CcChatStickers, cc_chat_stickers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show stickers in the chat as pictures")
MACRO_CONFIG_INT(CcChatStickerSize, cc_chat_sticker_size, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: size of the stickers in the chat (percent)")
MACRO_CONFIG_STR(CcChatEmojiRecent, cc_chat_emoji_recent, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the emoji you used last (set by the client)")

// Cr1stal Client: controls
MACRO_CONFIG_INT(CcBindConflicts, cc_bind_conflicts, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: check the binds for conflicts and warn when a key that is in use gets a new bind")
MACRO_CONFIG_INT(CcSensGame, cc_sens_game, 0, 0, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: sensitivity converter, the game (0 = CS2, 1 = Valorant, 2 = osu!, 3 = cm/360)")
MACRO_CONFIG_STR(CcSensValue, cc_sens_value, 16, "1.5", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: sensitivity converter, your sensitivity in the other game (or cm/360)")
MACRO_CONFIG_INT(CcSensDpi, cc_sens_dpi, 800, 50, 32000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: sensitivity converter, the DPI of your mouse")

// Cr1stal Client: sound
MACRO_CONFIG_STR(CcSndOutputDevice, cc_snd_output_device, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the audio device for the game sounds (empty = the default device of the system), switches without a restart")
MACRO_CONFIG_INT(CcSndHook, cc_snd_hook, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the hook sounds (percent of the game sound volume)")
MACRO_CONFIG_INT(CcSndJump, cc_snd_jump, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of jumps and landings (percent)")
MACRO_CONFIG_INT(CcSndWeapons, cc_snd_weapons, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the weapons and hits (percent)")
MACRO_CONFIG_INT(CcSndPain, cc_snd_pain, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the pain sounds, also when shooting in freeze (percent)")
MACRO_CONFIG_INT(CcSndDeath, cc_snd_death, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of kills and spawns (percent)")
MACRO_CONFIG_INT(CcSndChat, cc_snd_chat, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the chat sounds (percent of the chat sound volume)")
MACRO_CONFIG_INT(CcSndOther, cc_snd_other, 100, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the other game sounds (pickups, flags, menu)")
MACRO_CONFIG_INT(CcSndFreeze, cc_snd_freeze, 60, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the own sound when you get frozen (0 = off)")
MACRO_CONFIG_INT(CcSndFinish, cc_snd_finish, 70, 0, 150, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: volume of the own sound when you finish a map (0 = off)")

// Cr1stal Client: what's new
MACRO_CONFIG_INT(CcWhatsNew, cc_whats_new, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: show what is new once after the client was updated")
MACRO_CONFIG_INT(CcWhatsNewSeen, cc_whats_new_seen, 0, 0, 1000000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: the version of which the news were seen (set by the client)")

// Cr1stal Client: player card
MACRO_CONFIG_INT(CcPlayerCard, cc_player_card, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: a card with the banner, frame, level and KoG points of a player when you click him")

// Cr1stal Client: leaderboard
MACRO_CONFIG_INT(CcRankingAuto, cc_ranking_auto, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cr1stal Client: ask a KoG server for the points and the ladder in the background while playing, for the leaderboard page of the main menu")
