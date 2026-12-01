/* Cr1stal Client: seasons with a battle pass, daily quests and cosmetics. Based on DDNet, see licence.txt. */
#include "cclient_season.h"

#include "cclient_clan.h"
#include "cclient_daily.h"
#include "cclient_dailypick.h"
#include "cclient_playtime.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/shared/config.h>
#include <engine/shared/localization.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cstdlib>

static const char *const s_pSeasonFile = "cclient_season.txt";

// ---------------------------------------------------------------------------
// the season: "New Year", 2026-11-30 to 2027-01-12 (UTC days, both included)
// ---------------------------------------------------------------------------

// days since 1970-01-01 of a date (Howard Hinnant's days_from_civil)
static int64_t DaysFromCivil(int Year, int Month, int Day)
{
	Year -= Month <= 2;
	const int64_t Era = (Year >= 0 ? Year : Year - 399) / 400;
	const unsigned Yoe = (unsigned)(Year - Era * 400);
	const unsigned Doy = (153 * (Month + (Month > 2 ? -3 : 9)) + 2) / 5 + Day - 1;
	const unsigned Doe = Yoe * 365 + Yoe / 4 - Yoe / 100 + Doy;
	return Era * 146097 + (int64_t)Doe - 719468;
}

static int64_t SeasonStart() { return DaysFromCivil(2026, 11, 30) * 86400; }
static int64_t SeasonEnd() { return (DaysFromCivil(2027, 1, 12) + 1) * 86400; }

// ---------------------------------------------------------------------------
// the catalog
// ---------------------------------------------------------------------------

using SItem = CCSeason::SItem;
static const SItem s_aItems[] = {
	// emotes: the tee plays them on its pad (and in the game, on the second page of the emote wheel)
	{"e_none", CCSeason::CAT_EMOTE, Localizable("No emote"), CCSeason::RARITY_COMMON, 0, 0},
	{"e_wave", CCSeason::CAT_EMOTE, Localizable("Wave"), CCSeason::RARITY_COMMON, 0, 0},
	{"e_spin", CCSeason::CAT_EMOTE, Localizable("Spin"), CCSeason::RARITY_COMMON, 0, 3},
	{"e_snowflake", CCSeason::CAT_EMOTE, Localizable("Snow flurry"), CCSeason::RARITY_COMMON, 4, 0},
	{"e_clap", CCSeason::CAT_EMOTE, Localizable("Clap"), CCSeason::RARITY_COMMON, 6, 0},
	{"e_hop", CCSeason::CAT_EMOTE, Localizable("Jingle hop"), CCSeason::RARITY_RARE, 8, 0},
	{"e_cheer", CCSeason::CAT_EMOTE, Localizable("Victory"), CCSeason::RARITY_COMMON, 11, 0},
	{"e_shiver", CCSeason::CAT_EMOTE, Localizable("Frozen shiver"), CCSeason::RARITY_RARE, 12, 0},
	{"e_disco", CCSeason::CAT_EMOTE, Localizable("Disco"), CCSeason::RARITY_RARE, 15, 0},
	{"e_heart", CCSeason::CAT_EMOTE, Localizable("Heart pop"), CCSeason::RARITY_EPIC, 16, 0},
	{"e_robot", CCSeason::CAT_EMOTE, Localizable("Robot dance"), CCSeason::RARITY_RARE, 18, 0},
	{"e_salute", CCSeason::CAT_EMOTE, Localizable("Fireworks"), CCSeason::RARITY_LEGENDARY, 20, 0},
	{"e_floss", CCSeason::CAT_EMOTE, Localizable("Floss"), CCSeason::RARITY_EPIC, 22, 0},
	{"e_shuffle", CCSeason::CAT_EMOTE, Localizable("Shuffle"), CCSeason::RARITY_EPIC, 25, 0},
	{"e_angel", CCSeason::CAT_EMOTE, Localizable("Snow angel"), CCSeason::RARITY_EPIC, 28, 0},
	{"e_crystal", CCSeason::CAT_EMOTE, Localizable("Crystal dance"), CCSeason::RARITY_LEGENDARY, 30, 0},
	// pads
	{"p_neon", CCSeason::CAT_PAD, Localizable("Neon ring"), CCSeason::RARITY_COMMON, 0, 0},
	{"p_ember", CCSeason::CAT_PAD, Localizable("Ember"), CCSeason::RARITY_RARE, 0, 10},
	{"p_frost", CCSeason::CAT_PAD, Localizable("Frost ring"), CCSeason::RARITY_COMMON, 2, 0},
	{"p_mint", CCSeason::CAT_PAD, Localizable("Mint swirl"), CCSeason::RARITY_COMMON, 4, 0},
	{"p_candy", CCSeason::CAT_PAD, Localizable("Candy cane"), CCSeason::RARITY_COMMON, 5, 0},
	{"p_gold", CCSeason::CAT_PAD, Localizable("Golden star"), CCSeason::RARITY_RARE, 9, 0},
	{"p_aurora", CCSeason::CAT_PAD, Localizable("Aurora"), CCSeason::RARITY_EPIC, 13, 0},
	{"p_snowglobe", CCSeason::CAT_PAD, Localizable("Snow globe"), CCSeason::RARITY_EPIC, 17, 0},
	{"p_rose", CCSeason::CAT_PAD, Localizable("Rose quartz"), CCSeason::RARITY_RARE, 21, 0},
	{"p_crown", CCSeason::CAT_PAD, Localizable("Crystal crown"), CCSeason::RARITY_LEGENDARY, 25, 0},
	{"p_violet", CCSeason::CAT_PAD, Localizable("Violet nova"), CCSeason::RARITY_EPIC, 29, 0},
	{"p_sun", CCSeason::CAT_PAD, Localizable("Midnight sun"), CCSeason::RARITY_LEGENDARY, 33, 0},
	{"p_royal", CCSeason::CAT_PAD, Localizable("Royal stage"), CCSeason::RARITY_LEGENDARY, 40, 0},
	// podiums of two steps
	{"p_t_crystal", CCSeason::CAT_PAD, Localizable("Crystal podium"), CCSeason::RARITY_RARE, 0, 2},
	{"p_t_ice", CCSeason::CAT_PAD, Localizable("Ice podium"), CCSeason::RARITY_RARE, 0, 9},
	{"p_t_stars", CCSeason::CAT_PAD, Localizable("Stardust podium"), CCSeason::RARITY_EPIC, 0, 16},
	{"p_t_lava", CCSeason::CAT_PAD, Localizable("Lava podium"), CCSeason::RARITY_EPIC, 0, 22},
	{"p_t_void", CCSeason::CAT_PAD, Localizable("Void portal"), CCSeason::RARITY_LEGENDARY, 0, 30},
	{"p_t_gold", CCSeason::CAT_PAD, Localizable("Golden throne"), CCSeason::RARITY_LEGENDARY, 0, 38},
	{"p_t_fire", CCSeason::CAT_PAD, Localizable("Fire throne"), CCSeason::RARITY_LEGENDARY, 0, 45},
	// name plates
	{"n_classic", CCSeason::CAT_PLATE, Localizable("Classic plate"), CCSeason::RARITY_COMMON, 0, 0},
	{"n_frost", CCSeason::CAT_PLATE, Localizable("Frost plate"), CCSeason::RARITY_COMMON, 1, 0},
	{"n_candy", CCSeason::CAT_PLATE, Localizable("Candy plate"), CCSeason::RARITY_COMMON, 6, 0},
	{"n_snow", CCSeason::CAT_PLATE, Localizable("Snowdrift plate"), CCSeason::RARITY_COMMON, 8, 0},
	{"n_gold", CCSeason::CAT_PLATE, Localizable("Gold plate"), CCSeason::RARITY_RARE, 10, 0},
	{"n_aurora", CCSeason::CAT_PLATE, Localizable("Aurora plate"), CCSeason::RARITY_EPIC, 14, 0},
	{"n_ember", CCSeason::CAT_PLATE, Localizable("Ember plate"), CCSeason::RARITY_EPIC, 18, 0},
	{"n_crystal", CCSeason::CAT_PLATE, Localizable("Crystal plate"), CCSeason::RARITY_LEGENDARY, 24, 0},
	{"n_midnight", CCSeason::CAT_PLATE, Localizable("Midnight plate"), CCSeason::RARITY_EPIC, 27, 0},
	{"n_rose", CCSeason::CAT_PLATE, Localizable("Rose plate"), CCSeason::RARITY_RARE, 31, 0},
	{"n_frostfire", CCSeason::CAT_PLATE, Localizable("Frostfire plate"), CCSeason::RARITY_LEGENDARY, 39, 0},
	// titles: shown on the plate
	{"t_none", CCSeason::CAT_TITLE, Localizable("No title"), CCSeason::RARITY_COMMON, 0, 0},
	{"t_hooksman", CCSeason::CAT_TITLE, Localizable("Hooksman"), CCSeason::RARITY_COMMON, 0, 5},
	{"t_freeze", CCSeason::CAT_TITLE, Localizable("Freeze walker"), CCSeason::RARITY_COMMON, 0, 10},
	{"t_gores", CCSeason::CAT_TITLE, Localizable("Gores master"), CCSeason::RARITY_RARE, 0, 15},
	{"t_extremal", CCSeason::CAT_TITLE, Localizable("Extremal"), CCSeason::RARITY_EPIC, 0, 25},
	{"t_legend", CCSeason::CAT_TITLE, Localizable("Legend"), CCSeason::RARITY_LEGENDARY, 0, 40},
	{"t_crystal", CCSeason::CAT_TITLE, Localizable("Crystal"), CCSeason::RARITY_LEGENDARY, 0, 60},
	{"t_snow_hooker", CCSeason::CAT_TITLE, Localizable("Snow hooker"), CCSeason::RARITY_COMMON, 3, 0},
	{"t_gift_giver", CCSeason::CAT_TITLE, Localizable("Gift giver"), CCSeason::RARITY_RARE, 7, 0},
	{"t_frostbite", CCSeason::CAT_TITLE, Localizable("Frostbite"), CCSeason::RARITY_RARE, 11, 0},
	{"t_dancer", CCSeason::CAT_TITLE, Localizable("Dancer"), CCSeason::RARITY_RARE, 14, 0},
	{"t_midwinter", CCSeason::CAT_TITLE, Localizable("Midwinter"), CCSeason::RARITY_EPIC, 15, 0},
	{"t_new_year_pro", CCSeason::CAT_TITLE, Localizable("New Year pro"), CCSeason::RARITY_LEGENDARY, 19, 0},
	{"t_trendsetter", CCSeason::CAT_TITLE, Localizable("Trendsetter"), CCSeason::RARITY_RARE, 21, 0},
	{"t_santa", CCSeason::CAT_TITLE, Localizable("Santa's helper"), CCSeason::RARITY_LEGENDARY, 23, 0},
	{"t_blizzard", CCSeason::CAT_TITLE, Localizable("Blizzard"), CCSeason::RARITY_EPIC, 26, 0},
	{"t_icicle", CCSeason::CAT_TITLE, Localizable("Icicle"), CCSeason::RARITY_RARE, 29, 0},
	{"t_snowstorm", CCSeason::CAT_TITLE, Localizable("Snowstorm"), CCSeason::RARITY_RARE, 31, 0},
	{"t_aurora", CCSeason::CAT_TITLE, Localizable("Northern light"), CCSeason::RARITY_EPIC, 32, 0},
	{"t_countdown", CCSeason::CAT_TITLE, Localizable("Countdown"), CCSeason::RARITY_EPIC, 33, 0},
	{"t_resolution", CCSeason::CAT_TITLE, Localizable("Resolution"), CCSeason::RARITY_EPIC, 35, 0},
	{"t_midnight", CCSeason::CAT_TITLE, Localizable("Midnight crystal"), CCSeason::RARITY_LEGENDARY, 38, 0},
	{"t_champion", CCSeason::CAT_TITLE, Localizable("Season champion"), CCSeason::RARITY_LEGENDARY, 40, 0},
	// hats: they sit on the head of the tee
	{"h_none", CCSeason::CAT_HAT, Localizable("No hat"), CCSeason::RARITY_COMMON, 0, 0},
	{"h_cap", CCSeason::CAT_HAT, Localizable("Cap"), CCSeason::RARITY_COMMON, 0, 4},
	{"h_beanie", CCSeason::CAT_HAT, Localizable("Winter beanie"), CCSeason::RARITY_COMMON, 1, 0},
	{"h_party", CCSeason::CAT_HAT, Localizable("Party hat"), CCSeason::RARITY_COMMON, 5, 0},
	{"h_santa", CCSeason::CAT_HAT, Localizable("Santa hat"), CCSeason::RARITY_RARE, 10, 0},
	{"h_antlers", CCSeason::CAT_HAT, Localizable("Reindeer antlers"), CCSeason::RARITY_RARE, 12, 0},
	{"h_tophat", CCSeason::CAT_HAT, Localizable("Top hat"), CCSeason::RARITY_RARE, 19, 0},
	{"h_wizard", CCSeason::CAT_HAT, Localizable("Wizard hat"), CCSeason::RARITY_EPIC, 22, 0},
	{"h_icecrown", CCSeason::CAT_HAT, Localizable("Ice crown"), CCSeason::RARITY_EPIC, 28, 0},
	{"h_halo", CCSeason::CAT_HAT, Localizable("Halo"), CCSeason::RARITY_LEGENDARY, 35, 0},
	{"h_tiara", CCSeason::CAT_HAT, Localizable("Crystal tiara"), CCSeason::RARITY_LEGENDARY, 36, 0},
	{"h_catears", CCSeason::CAT_HAT, Localizable("Neon cat ears"), CCSeason::RARITY_RARE, 0, 6},
	{"h_propeller", CCSeason::CAT_HAT, Localizable("Propeller cap"), CCSeason::RARITY_RARE, 0, 13},
	{"h_horns", CCSeason::CAT_HAT, Localizable("Devil horns"), CCSeason::RARITY_EPIC, 0, 21},
	{"h_crown", CCSeason::CAT_HAT, Localizable("Royal crown"), CCSeason::RARITY_LEGENDARY, 0, 33},
	// faces: what the tee wears over its eyes and mouth
	{"f_none", CCSeason::CAT_FACE, Localizable("No face item"), CCSeason::RARITY_COMMON, 0, 0},
	{"f_shades", CCSeason::CAT_FACE, Localizable("Shades"), CCSeason::RARITY_COMMON, 0, 8},
	{"f_blush", CCSeason::CAT_FACE, Localizable("Rosy cheeks"), CCSeason::RARITY_COMMON, 2, 0},
	{"f_mono", CCSeason::CAT_FACE, Localizable("Monocle"), CCSeason::RARITY_RARE, 13, 0},
	{"f_mask", CCSeason::CAT_FACE, Localizable("Frost mask"), CCSeason::RARITY_RARE, 17, 0},
	{"f_beard", CCSeason::CAT_FACE, Localizable("Santa beard"), CCSeason::RARITY_EPIC, 23, 0},
	{"f_stars", CCSeason::CAT_FACE, Localizable("Star eyes"), CCSeason::RARITY_EPIC, 27, 0},
	{"f_cyber", CCSeason::CAT_FACE, Localizable("Cyber visor"), CCSeason::RARITY_LEGENDARY, 34, 0},
	{"f_hearts", CCSeason::CAT_FACE, Localizable("Heart eyes"), CCSeason::RARITY_EPIC, 0, 17},
	// accessories: scarves, wings and things that float around the tee
	{"a_none", CCSeason::CAT_ACC, Localizable("No accessory"), CCSeason::RARITY_COMMON, 0, 0},
	{"a_bow", CCSeason::CAT_ACC, Localizable("Bow tie"), CCSeason::RARITY_COMMON, 0, 7},
	{"a_scarf", CCSeason::CAT_ACC, Localizable("Red scarf"), CCSeason::RARITY_COMMON, 3, 0},
	{"a_headphones", CCSeason::CAT_ACC, Localizable("Headphones"), CCSeason::RARITY_RARE, 16, 0},
	{"a_cape", CCSeason::CAT_ACC, Localizable("Winter cape"), CCSeason::RARITY_RARE, 20, 0},
	{"a_wings", CCSeason::CAT_ACC, Localizable("Snow wings"), CCSeason::RARITY_EPIC, 24, 0},
	{"a_orbit", CCSeason::CAT_ACC, Localizable("Crystal orbit"), CCSeason::RARITY_EPIC, 26, 0},
	{"a_sprite", CCSeason::CAT_ACC, Localizable("Snow sprite"), CCSeason::RARITY_EPIC, 30, 0},
	{"a_aura", CCSeason::CAT_ACC, Localizable("Neon aura"), CCSeason::RARITY_LEGENDARY, 37, 0},
	{"a_medal", CCSeason::CAT_ACC, Localizable("Champion medal"), CCSeason::RARITY_RARE, 0, 11},
	{"a_crystalwings", CCSeason::CAT_ACC, Localizable("Crystal wings"), CCSeason::RARITY_LEGENDARY, 0, 35},
	{"a_flameaura", CCSeason::CAT_ACC, Localizable("Flame aura"), CCSeason::RARITY_LEGENDARY, 0, 42},
	// frames around the picture of the profile: they move
	{"fr_none", CCSeason::CAT_FRAME, Localizable("No frame"), CCSeason::RARITY_COMMON, 0, 0},
	{"fr_ring", CCSeason::CAT_FRAME, Localizable("Simple ring"), CCSeason::RARITY_COMMON, 0, 0},
	{"fr_neon", CCSeason::CAT_FRAME, Localizable("Neon pulse"), CCSeason::RARITY_COMMON, 0, 3},
	{"fr_spark", CCSeason::CAT_FRAME, Localizable("Spark orbit"), CCSeason::RARITY_RARE, 0, 7},
	{"fr_ember", CCSeason::CAT_FRAME, Localizable("Ember ring"), CCSeason::RARITY_RARE, 0, 12},
	{"fr_snowfall", CCSeason::CAT_FRAME, Localizable("Snowfall"), CCSeason::RARITY_RARE, 7, 0},
	{"fr_candy", CCSeason::CAT_FRAME, Localizable("Candy ring"), CCSeason::RARITY_RARE, 41, 0},
	{"fr_aurora", CCSeason::CAT_FRAME, Localizable("Aurora ring"), CCSeason::RARITY_EPIC, 42, 0},
	{"fr_laurel", CCSeason::CAT_FRAME, Localizable("Golden laurel"), CCSeason::RARITY_EPIC, 43, 0},
	{"fr_frostfire", CCSeason::CAT_FRAME, Localizable("Frostfire"), CCSeason::RARITY_EPIC, 44, 0},
	{"fr_prism", CCSeason::CAT_FRAME, Localizable("Prism"), CCSeason::RARITY_EPIC, 45, 0},
	{"fr_nova", CCSeason::CAT_FRAME, Localizable("Supernova"), CCSeason::RARITY_LEGENDARY, 46, 0},
	{"fr_halo", CCSeason::CAT_FRAME, Localizable("Crystal halo"), CCSeason::RARITY_LEGENDARY, 47, 0},
	{"fr_royal", CCSeason::CAT_FRAME, Localizable("Royal crown"), CCSeason::RARITY_LEGENDARY, 49, 0},
	{"fr_champion", CCSeason::CAT_FRAME, Localizable("Champion's ring"), CCSeason::RARITY_LEGENDARY, 50, 0},
	// frames of glowing fire
	{"fr_blaze", CCSeason::CAT_FRAME, Localizable("Fire ring"), CCSeason::RARITY_RARE, 0, 2},
	{"fr_crimson", CCSeason::CAT_FRAME, Localizable("Crimson flame"), CCSeason::RARITY_RARE, 0, 5},
	{"fr_sparkring", CCSeason::CAT_FRAME, Localizable("Spark dust"), CCSeason::RARITY_RARE, 0, 8},
	{"fr_hotring", CCSeason::CAT_FRAME, Localizable("Red-hot ring"), CCSeason::RARITY_RARE, 0, 11},
	{"fr_bluefire", CCSeason::CAT_FRAME, Localizable("Blue flame"), CCSeason::RARITY_EPIC, 0, 14},
	{"fr_toxicfire", CCSeason::CAT_FRAME, Localizable("Toxic flame"), CCSeason::RARITY_EPIC, 0, 19},
	{"fr_violetfire", CCSeason::CAT_FRAME, Localizable("Violet flame"), CCSeason::RARITY_EPIC, 0, 24},
	{"fr_goldfire", CCSeason::CAT_FRAME, Localizable("Golden fire"), CCSeason::RARITY_LEGENDARY, 0, 29},
	{"fr_golddust", CCSeason::CAT_FRAME, Localizable("Golden dust"), CCSeason::RARITY_LEGENDARY, 0, 36},
	{"fr_hellfire", CCSeason::CAT_FRAME, Localizable("Hellfire"), CCSeason::RARITY_LEGENDARY, 0, 50},
	// banners of the profile: they move too
	{"bn_dusk", CCSeason::CAT_BANNER, Localizable("Dusk"), CCSeason::RARITY_COMMON, 0, 0},
	{"bn_mint", CCSeason::CAT_BANNER, Localizable("Mint waves"), CCSeason::RARITY_COMMON, 0, 3},
	{"bn_ember", CCSeason::CAT_BANNER, Localizable("Ember glow"), CCSeason::RARITY_COMMON, 0, 6},
	{"bn_ocean", CCSeason::CAT_BANNER, Localizable("Deep ocean"), CCSeason::RARITY_RARE, 0, 10},
	{"bn_snowy", CCSeason::CAT_BANNER, Localizable("Snowy peaks"), CCSeason::RARITY_RARE, 9, 0},
	{"bn_aurora", CCSeason::CAT_BANNER, Localizable("Northern lights"), CCSeason::RARITY_EPIC, 42, 0},
	{"bn_cyber", CCSeason::CAT_BANNER, Localizable("Cyber grid"), CCSeason::RARITY_EPIC, 43, 0},
	{"bn_fireworks", CCSeason::CAT_BANNER, Localizable("Fireworks night"), CCSeason::RARITY_LEGENDARY, 45, 0},
	{"bn_galaxy", CCSeason::CAT_BANNER, Localizable("Crystal galaxy"), CCSeason::RARITY_LEGENDARY, 46, 0},
	{"bn_crystal", CCSeason::CAT_BANNER, Localizable("Ice cave"), CCSeason::RARITY_EPIC, 48, 0},
	{"bn_champion", CCSeason::CAT_BANNER, Localizable("Champion's sunburst"), CCSeason::RARITY_LEGENDARY, 50, 0},
	// the pictures of a clan that the pass opens: the leader chooses them for the clan
	{"ca_6", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: shield"), CCSeason::RARITY_RARE, 32, 0},
	{"ca_7", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: heart"), CCSeason::RARITY_RARE, 34, 0},
	{"ca_8", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: hook"), CCSeason::RARITY_EPIC, 36, 0},
	{"ca_9", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: skull"), CCSeason::RARITY_EPIC, 37, 0},
	{"ca_10", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: cross"), CCSeason::RARITY_EPIC, 38, 0},
	{"ca_11", CCSeason::CAT_CLAN_AVATAR, Localizable("Clan emblem: moon"), CCSeason::RARITY_LEGENDARY, 39, 0},
	{"cb_3", CCSeason::CAT_CLAN_BANNER, Localizable("Clan banner: amber waves"), CCSeason::RARITY_RARE, 41, 0},
	{"cb_4", CCSeason::CAT_CLAN_BANNER, Localizable("Clan banner: mint hexagons"), CCSeason::RARITY_EPIC, 44, 0},
	{"cb_5", CCSeason::CAT_CLAN_BANNER, Localizable("Clan banner: pink beams"), CCSeason::RARITY_LEGENDARY, 47, 0},
	// the wardrobe of the clans: they open with the level of your clan or with its tournament trophies
	{"p_clan_bronze", CCSeason::CAT_PAD, Localizable("Clan hall: bronze"), CCSeason::RARITY_COMMON, 0, 0, 2},
	{"p_clan_silver", CCSeason::CAT_PAD, Localizable("Clan hall: silver"), CCSeason::RARITY_RARE, 0, 0, 6},
	{"p_clan_gold", CCSeason::CAT_PAD, Localizable("Clan hall: gold"), CCSeason::RARITY_EPIC, 0, 0, 12},
	{"p_clan_diamond", CCSeason::CAT_PAD, Localizable("Clan hall: diamond"), CCSeason::RARITY_LEGENDARY, 0, 0, 22},
	{"p_clan_champion", CCSeason::CAT_PAD, Localizable("Champions' podium"), CCSeason::RARITY_LEGENDARY, 0, 0, 0, 1},
	{"n_clan_bronze", CCSeason::CAT_PLATE, Localizable("Clan plate: bronze"), CCSeason::RARITY_COMMON, 0, 0, 3},
	{"n_clan_silver", CCSeason::CAT_PLATE, Localizable("Clan plate: silver"), CCSeason::RARITY_RARE, 0, 0, 8},
	{"n_clan_gold", CCSeason::CAT_PLATE, Localizable("Clan plate: gold"), CCSeason::RARITY_EPIC, 0, 0, 14},
	{"n_clan_royal", CCSeason::CAT_PLATE, Localizable("Clan plate: royal"), CCSeason::RARITY_LEGENDARY, 0, 0, 26},
	{"n_clan_champion", CCSeason::CAT_PLATE, Localizable("Champions' plate"), CCSeason::RARITY_LEGENDARY, 0, 0, 0, 2},
	{"t_clan_member", CCSeason::CAT_TITLE, Localizable("Clan member"), CCSeason::RARITY_COMMON, 0, 0, 1},
	{"t_clan_veteran", CCSeason::CAT_TITLE, Localizable("Clan veteran"), CCSeason::RARITY_RARE, 0, 0, 10},
	{"t_clan_elite", CCSeason::CAT_TITLE, Localizable("Clan elite"), CCSeason::RARITY_EPIC, 0, 0, 18},
	{"t_clan_legend", CCSeason::CAT_TITLE, Localizable("Clan legend"), CCSeason::RARITY_LEGENDARY, 0, 0, 28},
	{"t_clan_champion", CCSeason::CAT_TITLE, Localizable("Clan champion"), CCSeason::RARITY_LEGENDARY, 0, 0, 0, 1},
	{"t_clan_dynasty", CCSeason::CAT_TITLE, Localizable("Dynasty"), CCSeason::RARITY_LEGENDARY, 0, 0, 0, 5},
};
static constexpr int s_NumItems = (int)(sizeof(s_aItems) / sizeof(s_aItems[0]));

int CCSeason::NumItems() { return s_NumItems; }
const SItem &CCSeason::ItemAt(int Index) { return s_aItems[std::clamp(Index, 0, s_NumItems - 1)]; }

const SItem *CCSeason::Find(const char *pId)
{
	for(const SItem &Item : s_aItems)
		if(str_comp(Item.m_pId, pId) == 0)
			return &Item;
	return nullptr;
}

const char *CCSeason::CategoryName(int Cat)
{
	switch(Cat)
	{
	case CAT_EMOTE: return Localizable("Emotes", "Locker");
	case CAT_PAD: return Localizable("Pads", "Locker");
	case CAT_PLATE: return Localizable("Plates", "Locker");
	case CAT_TITLE: return Localizable("Titles", "Locker");
	case CAT_HAT: return Localizable("Hats", "Locker");
	case CAT_FACE: return Localizable("Faces", "Locker");
	case CAT_ACC: return Localizable("Accessories", "Locker");
	case CAT_FRAME: return Localizable("Frames", "Locker");
	case CAT_BANNER: return Localizable("Banners", "Locker");
	case CAT_CLAN_AVATAR: return Localizable("Clan avatars", "Locker");
	case CAT_CLAN_BANNER: return Localizable("Clan banners", "Locker");
	}
	return "";
}

ColorRGBA CCSeason::RarityColor(int Rarity)
{
	switch(Rarity)
	{
	case RARITY_RARE: return ColorRGBA(0.42f, 0.74f, 1.0f, 1.0f);
	case RARITY_EPIC: return ColorRGBA(0.80f, 0.45f, 1.0f, 1.0f);
	case RARITY_LEGENDARY: return ColorRGBA(1.0f, 0.76f, 0.32f, 1.0f);
	}
	return ColorRGBA(0.72f, 0.69f, 0.78f, 1.0f);
}

const char *CCSeason::RarityName(int Rarity)
{
	switch(Rarity)
	{
	case RARITY_RARE: return Localizable("Rare");
	case RARITY_EPIC: return Localizable("Epic");
	case RARITY_LEGENDARY: return Localizable("Legendary");
	}
	return Localizable("Common");
}

const char *CCSeason::DefaultItem(int Cat)
{
	switch(Cat)
	{
	case CAT_EMOTE: return "e_wave";
	case CAT_PAD: return "p_neon";
	case CAT_PLATE: return "n_classic";
	case CAT_HAT: return "h_none";
	case CAT_FACE: return "f_none";
	case CAT_ACC: return "a_none";
	case CAT_FRAME: return "fr_none";
	case CAT_BANNER: return "bn_dusk";
	}
	return "t_none";
}

bool CCSeason::ClanAvatarOwned(int Preset) const
{
	char aId[16];
	str_format(aId, sizeof(aId), "ca_%d", Preset);
	const SItem *pItem = Find(aId);
	return !pItem || Owned(*pItem); // a preset without an item is free
}

bool CCSeason::ClanBannerOwned(int Preset) const
{
	char aId[16];
	str_format(aId, sizeof(aId), "cb_%d", Preset);
	const SItem *pItem = Find(aId);
	return !pItem || Owned(*pItem);
}

int CCSeason::ItemsOfTier(int Tier, const SItem **ppOut, int Max)
{
	int Num = 0;
	for(const SItem &Item : s_aItems)
		if(Item.m_Tier == Tier && Num < Max)
			ppOut[Num++] = &Item;
	return Num;
}

// ---------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------

int64_t CCSeason::Today()
{
	return CCDailyPick::DayOf(time_timestamp());
}

void CCSeason::OnInit()
{
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
		str_copy(m_aaEquipped[Cat], DefaultItem(Cat));
	Load();
	m_Loaded = true;
}

void CCSeason::OnShutdown()
{
	if(m_Dirty)
		Save();
}

void CCSeason::NewDay(int64_t Day)
{
	m_QuestDay = Day;
	m_SnapSeconds = GameClient()->m_CPlaytime.Total();
	m_SnapPoints = GameClient()->m_CPlaytime.Points();
	m_TodayFinishes = 0;
	m_TodayHard = 0;
	m_PaidMask = 0;
	m_Dirty = true;
}

CCSeason::EPhase CCSeason::Phase() const
{
	const int64_t Now = time_timestamp();
	if(Now < SeasonStart())
		return PHASE_BEFORE;
	if(Now >= SeasonEnd())
		return PHASE_ENDED;
	return PHASE_ACTIVE;
}

int64_t CCSeason::SecondsLeft() const
{
	const int64_t Now = time_timestamp();
	switch(Phase())
	{
	case PHASE_BEFORE: return SeasonStart() - Now;
	case PHASE_ACTIVE: return SeasonEnd() - Now;
	default: return 0;
	}
}

const char *CCSeason::SeasonName() const
{
	return Localize("New Year");
}

int64_t CCSeason::Sp() const
{
	if(m_BaseXp < 0 || Phase() == PHASE_BEFORE)
		return 0;
	return std::max<int64_t>(0, GameClient()->m_CDaily.Xp() - m_BaseXp) + m_Bonus;
}

int CCSeason::Tier() const
{
	return (int)std::min<int64_t>(NUM_TIERS, Sp() / SP_PER_TIER);
}

float CCSeason::TierProgress() const
{
	if(Tier() >= NUM_TIERS)
		return 1.0f;
	return std::clamp((float)(Sp() % SP_PER_TIER) / (float)SP_PER_TIER, 0.0f, 1.0f);
}

bool CCSeason::SnowOn() const
{
	return g_Config.m_CcSeasonSnow && Phase() == PHASE_ACTIVE;
}

bool CCSeason::Owned(const SItem &Item) const
{
	if(IsClanItem(Item))
	{
		const CCClan &Clan = GameClient()->m_CClan;
		return (Item.m_ClanLevel <= 0 || Clan.Level() >= Item.m_ClanLevel) && (Item.m_ClanTrophies <= 0 || Clan.Trophies() >= Item.m_ClanTrophies);
	}
	if(Item.m_Tier > 0)
		return Tier() >= Item.m_Tier;
	if(Item.m_Level > 0)
		return GameClient()->m_CDaily.Level() >= Item.m_Level;
	return true;
}

void CCSeason::UnlockText(const SItem &Item, char *pBuf, int BufSize) const
{
	if(IsClanItem(Item))
	{
		if(Item.m_ClanTrophies > 0)
			str_format(pBuf, BufSize, Localize("Clan with %d tournament trophies"), Item.m_ClanTrophies);
		else
			str_format(pBuf, BufSize, Localize("Clan level %d"), Item.m_ClanLevel);
	}
	else if(Item.m_Tier > 0)
		str_format(pBuf, BufSize, Localize("Battle pass tier %d"), Item.m_Tier);
	else if(Item.m_Level > 0)
		str_format(pBuf, BufSize, Localize("Client level %d"), Item.m_Level);
	else
		str_copy(pBuf, Localize("Free"), BufSize);
}

void CCSeason::DropUnowned()
{
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
	{
		const SItem *pItem = Find(m_aaEquipped[Cat]);
		if(pItem && IsClanItem(*pItem) && !Owned(*pItem))
		{
			str_copy(m_aaEquipped[Cat], DefaultItem(Cat), sizeof(m_aaEquipped[Cat]));
			m_Dirty = true;
		}
	}
}

void CCSeason::Equip(int Cat, const char *pId)
{
	const SItem *pItem = Find(pId);
	if(!pItem || pItem->m_Cat != Cat || Cat < 0 || Cat >= NUM_CATS || !Owned(*pItem))
		return;
	str_copy(m_aaEquipped[Cat], pId, sizeof(m_aaEquipped[Cat]));
	m_Dirty = true;
	Save();
}

// ---------------------------------------------------------------------------
// quests
// ---------------------------------------------------------------------------

CCSeason::SQuest CCSeason::Quest(int Index) const
{
	const int64_t Day = m_QuestDay >= 0 ? m_QuestDay : Today();
	const uint32_t Seed = CCDailyPick::Hash(CCDailyPick::DayString(Day) + "/quests");
	SQuest Quest;
	Quest.m_Type = (int)((Seed % NUM_QUEST_TYPES + Index) % NUM_QUEST_TYPES);
	const int Variant = (int)(((Seed >> 8) + Index) % 3);
	static const int s_aPlayGoals[3] = {20, 30, 45};
	static const int s_aPlayRewards[3] = {40, 60, 90};
	static const int s_aFinishGoals[3] = {1, 2, 3};
	static const int s_aFinishRewards[3] = {50, 80, 110};
	static const int s_aPointGoals[3] = {5, 10, 15};
	static const int s_aPointRewards[3] = {60, 90, 120};
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Quest.m_Goal = s_aPlayGoals[Variant];
		Quest.m_Reward = s_aPlayRewards[Variant];
		break;
	case QUEST_FINISH:
		Quest.m_Goal = s_aFinishGoals[Variant];
		Quest.m_Reward = s_aFinishRewards[Variant];
		break;
	case QUEST_POINTS:
		Quest.m_Goal = s_aPointGoals[Variant];
		Quest.m_Reward = s_aPointRewards[Variant];
		break;
	case QUEST_DAILY_MAP:
		Quest.m_Goal = 1;
		Quest.m_Reward = 100;
		break;
	default:
		Quest.m_Goal = 1;
		Quest.m_Reward = 90;
		break;
	}
	return Quest;
}

// ---------------------------------------------------------------------------
// the quests of the week
// ---------------------------------------------------------------------------

CCSeason::SQuest CCSeason::Weekly(int Index) const
{
	const int64_t Week = m_WeekIndex >= 0 ? m_WeekIndex : WeekOf(Today());
	char aSeed[48];
	str_format(aSeed, sizeof(aSeed), "week%lld/weekly", (long long)Week);
	const uint32_t Seed = CCDailyPick::Hash(aSeed);
	SQuest Quest;
	// five kinds, three of them each week: the steps of two never meet
	static const int s_aKinds[5] = {QUEST_PLAY, QUEST_FINISH, QUEST_POINTS, QUEST_HARD, QUEST_DAYS};
	Quest.m_Type = s_aKinds[(Seed % 5 + Index * 2) % 5];
	const int Variant = (int)(((Seed >> 8) + Index) % 3);
	static const int s_aPlayGoals[3] = {90, 150, 240};
	static const int s_aPlayRewards[3] = {250, 350, 500};
	static const int s_aFinishGoals[3] = {6, 10, 15};
	static const int s_aFinishRewards[3] = {250, 350, 450};
	static const int s_aPointGoals[3] = {30, 50, 80};
	static const int s_aPointRewards[3] = {280, 380, 500};
	static const int s_aHardGoals[3] = {2, 4, 6};
	static const int s_aHardRewards[3] = {250, 350, 450};
	static const int s_aDayGoals[3] = {3, 4, 5};
	static const int s_aDayRewards[3] = {300, 400, 500};
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Quest.m_Goal = s_aPlayGoals[Variant];
		Quest.m_Reward = s_aPlayRewards[Variant];
		break;
	case QUEST_FINISH:
		Quest.m_Goal = s_aFinishGoals[Variant];
		Quest.m_Reward = s_aFinishRewards[Variant];
		break;
	case QUEST_POINTS:
		Quest.m_Goal = s_aPointGoals[Variant];
		Quest.m_Reward = s_aPointRewards[Variant];
		break;
	case QUEST_HARD:
		Quest.m_Goal = s_aHardGoals[Variant];
		Quest.m_Reward = s_aHardRewards[Variant];
		break;
	default:
		Quest.m_Goal = s_aDayGoals[Variant];
		Quest.m_Reward = s_aDayRewards[Variant];
		break;
	}
	return Quest;
}

int CCSeason::WeeklyProgress(int Index) const
{
	const SQuest Quest = Weekly(Index);
	int Value = 0;
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Value = (int)std::max<int64_t>(0, (GameClient()->m_CPlaytime.Total() - m_WeekSnapSeconds) / 60);
		break;
	case QUEST_FINISH:
		Value = m_WeekFinishes;
		break;
	case QUEST_POINTS:
		Value = std::max(0, GameClient()->m_CPlaytime.Points() - m_WeekSnapPoints);
		break;
	case QUEST_HARD:
		Value = m_WeekHard;
		break;
	default:
		Value = m_WeekDays;
		break;
	}
	return std::min(Value, Quest.m_Goal);
}

bool CCSeason::WeeklyDone(int Index) const
{
	return WeeklyProgress(Index) >= Weekly(Index).m_Goal;
}

int CCSeason::SecondsToNewWeek() const
{
	const int64_t Next = WeekOf(Today()) + 1;
	// the first day of week W is the day D with (D + 3) / 7 == W, which is W * 7 - 3
	return (int)(((Next * 7 - 3) * 86400) - time_timestamp());
}

void CCSeason::NewWeek(int64_t Week)
{
	m_WeekIndex = Week;
	m_WeekSnapSeconds = GameClient()->m_CPlaytime.Total();
	m_WeekSnapPoints = GameClient()->m_CPlaytime.Points();
	m_WeekFinishes = 0;
	m_WeekHard = 0;
	m_WeekDays = 0;
	m_WeekDayCounted = -1;
	m_WeekPaidMask = 0;
	m_Dirty = true;
}

int CCSeason::QuestProgress(int Index) const
{
	const SQuest Quest = this->Quest(Index);
	int Value = 0;
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		Value = (int)std::max<int64_t>(0, (GameClient()->m_CPlaytime.Total() - m_SnapSeconds) / 60);
		break;
	case QUEST_FINISH:
		Value = m_TodayFinishes;
		break;
	case QUEST_POINTS:
		Value = std::max(0, GameClient()->m_CPlaytime.Points() - m_SnapPoints);
		break;
	case QUEST_DAILY_MAP:
		Value = GameClient()->m_CDaily.HasMap() && GameClient()->m_CDaily.MyBestMs() > 0 ? 1 : 0;
		break;
	default:
		Value = m_TodayHard;
		break;
	}
	return std::min(Value, Quest.m_Goal);
}

bool CCSeason::QuestDone(int Index) const
{
	return QuestProgress(Index) >= Quest(Index).m_Goal;
}

int CCSeason::SecondsToNewQuests() const
{
	return (int)(((Today() + 1) * 86400) - time_timestamp());
}

void CCSeason::QuestText(const SQuest &Quest, char *pBuf, int BufSize)
{
	switch(Quest.m_Type)
	{
	case QUEST_PLAY:
		str_format(pBuf, BufSize, Localize("Play %d minutes"), Quest.m_Goal);
		break;
	case QUEST_FINISH:
		str_format(pBuf, BufSize, Quest.m_Goal == 1 ? Localize("Finish %d map") : Localize("Finish %d maps"), Quest.m_Goal);
		break;
	case QUEST_POINTS:
		str_format(pBuf, BufSize, Localize("Earn %d KoG points on new maps"), Quest.m_Goal);
		break;
	case QUEST_DAILY_MAP:
		str_copy(pBuf, Localize("Finish the map of the day"), BufSize);
		break;
	case QUEST_DAYS:
		str_format(pBuf, BufSize, Localize("Do 3 daily quests on %d days"), Quest.m_Goal);
		break;
	default:
		str_format(pBuf, BufSize, Quest.m_Goal > 1 ? Localize("Finish %d maps of Hard or higher") : Localize("Finish a map of Hard or higher"), Quest.m_Goal);
		break;
	}
}

void CCSeason::OnFinish(int Category)
{
	if(m_QuestDay != Today())
		NewDay(Today());
	if(m_WeekIndex != WeekOf(Today()))
		NewWeek(WeekOf(Today()));
	m_TodayFinishes++;
	m_WeekFinishes++;
	if(Category == CCPlaytime::CAT_HARD || Category == CCPlaytime::CAT_INSANE || Category == CCPlaytime::CAT_EXTREME)
	{
		m_TodayHard++;
		m_WeekHard++;
	}
	m_Dirty = true;
	m_NextCheck = 0;
}

void CCSeason::ShowToast(const char *pText)
{
	str_copy(m_aToast, pText);
	m_ToastTime = time_get();
	if(Client()->State() == IClient::STATE_ONLINE)
		GameClient()->Echo(pText);
}

float CCSeason::ToastAlpha() const
{
	if(m_aToast[0] == '\0')
		return 0.0f;
	const float Age = (float)(time_get() - m_ToastTime) / (float)time_freq();
	if(Age < 4.0f)
		return std::min(1.0f, Age * 6.0f);
	return std::max(0.0f, 1.0f - (Age - 4.0f) * 2.0f);
}

void CCSeason::CheckQuests()
{
	for(int i = 0; i < NUM_QUESTS; i++)
	{
		if((m_PaidMask & (1 << i)) || !QuestDone(i))
			continue;
		m_PaidMask |= 1 << i;
		m_Dirty = true;
		if(Phase() != PHASE_ACTIVE)
			continue;
		const SQuest Quest = this->Quest(i);
		m_Bonus += Quest.m_Reward;
		char aText[96];
		str_format(aText, sizeof(aText), Localize("Quest done: +%d season points"), Quest.m_Reward);
		ShowToast(aText);
	}
}

void CCSeason::OnUpdate()
{
	if(!m_Loaded)
		return;
	const int64_t Now = time_get();
	if(Now < m_NextCheck)
		return;
	m_NextCheck = Now + time_freq();

	if(m_QuestDay != Today())
		NewDay(Today());
	if(m_WeekIndex != WeekOf(Today()))
		NewWeek(WeekOf(Today()));
	// the experience of the client when the season began for you
	if(Phase() != PHASE_BEFORE && m_BaseXp < 0)
	{
		m_BaseXp = GameClient()->m_CDaily.Xp();
		m_Dirty = true;
	}
	CheckQuests();
	if(m_Dirty && Now - m_LastSave > time_freq() * 10)
		Save();
}

// ---------------------------------------------------------------------------
// save and load
// ---------------------------------------------------------------------------

void CCSeason::Load()
{
	char *pFile = Storage()->ReadFileStr(s_pSeasonFile, IStorage::TYPE_SAVE);
	if(pFile)
	{
		char *pLine = pFile;
		while(pLine && *pLine)
		{
			char *pEnd = (char *)str_find(pLine, "\n");
			if(pEnd)
				*pEnd = '\0';
			if(str_startswith(pLine, "eq "))
			{
				const int Cat = str_toint(pLine + 3);
				const char *pId = str_find(pLine + 3, " ");
				const SItem *pItem = pId ? Find(pId + 1) : nullptr;
				if(pItem && Cat >= 0 && Cat < NUM_CATS && pItem->m_Cat == Cat)
					str_copy(m_aaEquipped[Cat], pItem->m_pId, sizeof(m_aaEquipped[Cat]));
			}
			else if(str_startswith(pLine, "base "))
				m_BaseXp = str_toint64_base(pLine + 5);
			else if(str_startswith(pLine, "bonus "))
				m_Bonus = str_toint64_base(pLine + 6);
			else if(str_startswith(pLine, "day "))
				m_QuestDay = str_toint64_base(pLine + 4);
			else if(str_startswith(pLine, "snap "))
			{
				m_SnapSeconds = str_toint64_base(pLine + 5);
				const char *pSpace = str_find(pLine + 5, " ");
				m_SnapPoints = pSpace ? str_toint(pSpace + 1) : 0;
			}
			else if(str_startswith(pLine, "today "))
			{
				m_TodayFinishes = str_toint(pLine + 6);
				const char *pSpace = str_find(pLine + 6, " ");
				m_TodayHard = pSpace ? str_toint(pSpace + 1) : 0;
			}
			else if(str_startswith(pLine, "paid "))
				m_PaidMask = str_toint(pLine + 5);
			else if(str_startswith(pLine, "week "))
				m_WeekIndex = str_toint64_base(pLine + 5);
			else if(str_startswith(pLine, "wsnap "))
			{
				m_WeekSnapSeconds = str_toint64_base(pLine + 6);
				const char *pSpace = str_find(pLine + 6, " ");
				m_WeekSnapPoints = pSpace ? str_toint(pSpace + 1) : 0;
			}
			else if(str_startswith(pLine, "wtoday "))
			{
				m_WeekFinishes = str_toint(pLine + 7);
				const char *pSpace = str_find(pLine + 7, " ");
				m_WeekHard = pSpace ? str_toint(pSpace + 1) : 0;
				const char *pSpace2 = pSpace ? str_find(pSpace + 1, " ") : nullptr;
				m_WeekDays = pSpace2 ? str_toint(pSpace2 + 1) : 0;
			}
			else if(str_startswith(pLine, "wcount "))
				m_WeekDayCounted = str_toint64_base(pLine + 7);
			else if(str_startswith(pLine, "wpaid "))
				m_WeekPaidMask = str_toint(pLine + 6);
			pLine = pEnd ? pEnd + 1 : nullptr;
		}
		free(pFile);
	}
	// a different day than the one that was saved: new quests
	if(m_QuestDay != Today())
		NewDay(Today());
	if(m_WeekIndex != WeekOf(Today()))
		NewWeek(WeekOf(Today()));
	// an item that is not yours any more (the level went back, a new install) is taken off
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
	{
		const SItem *pItem = Find(m_aaEquipped[Cat]);
		if(!pItem || !Owned(*pItem))
			str_copy(m_aaEquipped[Cat], DefaultItem(Cat), sizeof(m_aaEquipped[Cat]));
	}
}

void CCSeason::Save()
{
	m_LastSave = time_get();
	IOHANDLE File = Storage()->OpenFile(s_pSeasonFile, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	char aLine[160];
	for(int Cat = 0; Cat < NUM_CATS; Cat++)
	{
		str_format(aLine, sizeof(aLine), "eq %d %s\n", Cat, m_aaEquipped[Cat]);
		io_write(File, aLine, str_length(aLine));
	}
	str_format(aLine, sizeof(aLine), "base %lld\nbonus %lld\nday %lld\nsnap %lld %d\ntoday %d %d\npaid %d\n",
		(long long)m_BaseXp, (long long)m_Bonus, (long long)m_QuestDay, (long long)m_SnapSeconds, m_SnapPoints, m_TodayFinishes, m_TodayHard, m_PaidMask);
	io_write(File, aLine, str_length(aLine));
	str_format(aLine, sizeof(aLine), "week %lld\nwsnap %lld %d\nwtoday %d %d %d\nwcount %lld\nwpaid %d\n",
		(long long)m_WeekIndex, (long long)m_WeekSnapSeconds, m_WeekSnapPoints, m_WeekFinishes, m_WeekHard, m_WeekDays, (long long)m_WeekDayCounted, m_WeekPaidMask);
	io_write(File, aLine, str_length(aLine));
	io_close(File);
	m_Dirty = false;
}
