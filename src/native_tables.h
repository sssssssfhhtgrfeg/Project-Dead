#pragma once
#include <stdint.h>
#include <stddef.h>

// Static data tables: names, model strings, weapon strings, teleport spots, scripts.
// Model/weapon/weather/input hashes are computed with joaat() at runtime from the
// canonical Rockstar names (verified against rdr3_discoveries).

struct NamedModel { const char *label; const char *model; };
struct TeleportSpot { const char *label; float x, y, z; };
struct NamedScript { const char *label; const char *script; };
struct NamedWeather { const char *label; const char *weather; };

#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

// ---- weapons (story + offline RDO) ----
static const char *const kWeaponNames[] = {
    "weapon_revolver_cattleman",
    "weapon_revolver_cattleman_mexican",
    "weapon_revolver_schofield",
    "weapon_revolver_doubleaction",
    "weapon_revolver_doubleaction_gambler",
    "weapon_revolver_lemat",
    "weapon_revolver_navy",
    "weapon_pistol_volcanic",
    "weapon_pistol_semiauto",
    "weapon_pistol_mauser",
    "weapon_pistol_m1899",
    "weapon_repeater_carbine",
    "weapon_repeater_winchester",
    "weapon_repeater_henry",
    "weapon_repeater_evans",
    "weapon_rifle_springfield",
    "weapon_rifle_boltaction",
    "weapon_rifle_varmint",
    "weapon_rifle_elephant",
    "weapon_sniperrifle_rollingblock",
    "weapon_sniperrifle_carcano",
    "weapon_shotgun_pump",
    "weapon_shotgun_doublebarrel",
    "weapon_shotgun_doublebarrel_exotic",
    "weapon_shotgun_sawedoff",
    "weapon_shotgun_repeating",
    "weapon_shotgun_semiauto",
    "weapon_bow",
    "weapon_bow_improved",
    "weapon_thrown_throwing_knives",
    "weapon_thrown_tomahawk",
    "weapon_thrown_dynamite",
    "weapon_thrown_molotov",
    "weapon_thrown_bolas",
    "weapon_thrown_poisonbottle",
    "weapon_melee_hatchet",
    "weapon_melee_hatchet_hunter",
    "weapon_melee_hatchet_double_bit",
    "weapon_melee_cleaver",
    "weapon_melee_machete",
    "weapon_melee_knife",
    "weapon_melee_knife_jawbone",
    "weapon_melee_torch",
    "weapon_melee_lantern",
};

// offline RDO-only additions (given by the RDO sandbox action)
static const char *const kRdoWeaponNames[] = {
    "weapon_revolver_navy",
    "weapon_rifle_elephant",
    "weapon_bow_improved",
    "weapon_thrown_bolas",
    "weapon_thrown_poisonbottle",
    "weapon_melee_cleaver",
    "weapon_melee_hatchet_hunter",
    "weapon_melee_lantern",
};

// ---- player models ----
static const NamedModel kStoryModels[] = {
    { "Arthur Morgan", "player_zero" },
    { "John Marston",  "cs_johnmarston" },
    { "Micah Bell",    "cs_micahbell" },
    { "Dutch van der Linde", "cs_dutch" },
    { "Sadie Adler",   "cs_mrsadler" },
    { "Charles Smith", "cs_charlessmith" },
    { "Jack Marston",  "cs_jackmarston" },
};
static const NamedModel kRdoModels[] = {
    { "RDO MP Male",   "mp_male" },
    { "RDO MP Female", "mp_female" },
};
static const NamedModel kAnimalModels[] = {
    { "Eagle",      "a_c_eagle_01" },
    { "Bear",       "a_c_bear_01" },
    { "Wolf",       "a_c_wolf_medium" },
    { "Cougar",     "a_c_cougar_01" },
    { "Panther",    "a_c_panther_01" },
    { "Alligator",  "a_c_alligator_03" },
    { "Skeleton",   "male_skeleton" },
    { "Vampire",    "cs_vampire" },
    { "Night Folk", "u_f_m_story_nightfolk_01" },
};

// ---- companions ----
struct CompanionDef { const char *label; const char *model; const char *horse; };
static const CompanionDef kCompanionDefs[] = {
    { "John Marston",   "cs_johnmarston",    "a_c_horse_gang_john" },
    { "Charles Smith",  "cs_charlessmith",   "a_c_horse_gang_charles" },
    { "Sadie Adler",    "cs_mrsadler",       "a_c_horse_gang_sadie" },
    { "Dutch van der Linde", "cs_dutch",     "a_c_horse_gang_dutch" },
    { "Micah Bell",     "cs_micahbell",      "a_c_horse_gang_micah" },
    { "Bill Williamson","cs_billwilliamson", "a_c_horse_gang_bill" },
    { "Javier Escuella","cs_javierescuella", "a_c_horse_gang_javier" },
    { "RDO Partner (Male)",   "mp_male",     "a_c_horse_arabian_white" },
    { "RDO Partner (Female)", "mp_female",   "a_c_horse_turkoman_gold" },
};
#define COMPANION_MAX 7

static const char *const kLoadoutLabels[] = {
    "Repeater", "Dual Revolvers", "Shotgun", "Sniper", "Bow",
};
// one primary weapon per loadout (dual revolvers gives two sidearms as a bonus)
static const char *const kLoadoutWeapons[] = {
    "weapon_repeater_winchester",
    "weapon_revolver_schofield",
    "weapon_shotgun_pump",
    "weapon_sniperrifle_rollingblock",
    "weapon_bow",
};

// ---- rare horses ----
static const NamedModel kRareHorses[] = {
    { "White Arabian",            "a_c_horse_arabian_white" },
    { "Rose Grey Bay Arabian",    "a_c_horse_arabian_rosegreybay" },
    { "Black Arabian",            "a_c_horse_arabian_black" },
    { "Missouri Fox Trotter",     "a_c_horse_missourifoxtrotter_silverdapplepinto" },
    { "Turkoman",                 "a_c_horse_turkoman_gold" },
    { "Norfolk Roadster",         "a_c_horse_norfolkroadster_black" },
    { "Breton",                   "a_c_horse_breton_steelgrey" },
    { "Kladruber",                "a_c_horse_kladruber_white" },
    { "Buell",                    "a_c_horse_buell_warvets" },
    { "Tiger Striped Mustang",    "a_c_horse_mustang_tigerstripedbay" },
};

// ---- vehicles / wagons ----
static const NamedModel kVehicles[] = {
    { "Stagecoach",            "stagecoach001x" },
    { "Gatling Gun Maxim Wagon", "policeWagongatling01x" },
    { "War Wagon",             "wagonarmoured01x" },
    { "Prison Wagon",          "wagonPrison01x" },
    { "Oil Wagon",             "oilWagon01x" },
    { "Bounty Hunter Wagon",   "bountywagon01x" },
    { "Hunting Wagon",         "huntercart01" },
    { "Hot Air Balloon",       "hotAirBalloon01" },
    { "Steamboat",             "boatsteam02x" },
    { "Rowboat",               "rowboat" },
    { "Canoe",                 "canoe" },
    { "Train Handcar",         "handcart" },
};

// ---- legendary animals (base models; legendary variants share the species model) ----
static const NamedModel kLegendaryAnimals[] = {
    { "Legendary Bear",   "a_c_bear_01" },
    { "Bull Gator",       "a_c_alligator_03" },
    { "White Bison",      "a_c_buffalo_01" },
    { "Legendary Panther","a_c_panther_01" },
    { "Legendary Cougar", "a_c_cougar_01" },
    { "Legendary Wolf",   "a_c_wolf_medium" },
    { "Legendary Buck",   "a_c_buck_01" },
    { "Legendary Elk",    "a_c_elk_01" },
    { "Legendary Moose",  "a_c_moose_01" },
    { "Legendary Fox",    "a_c_fox_01" },
    { "Legendary Beaver", "a_c_beaver_01" },
    { "Legendary Boar",   "a_c_boarlegendary_01" },
};

// ---- story / RDO NPC models ----
static const NamedModel kNpcModels[] = {
    { "Lawman",         "mp_u_m_m_lawcamp_lawman_01" },
    { "Bounty Hunter",  "cs_mp_bountyhunter" },
    { "O'Driscoll",     "u_m_m_odriscollbrawler_01" },
    { "Pinkerton",      "cs_pinkertongoon" },
    { "Army Soldier",   "s_m_y_army_01" },
    { "RDO Male",       "mp_male" },
    { "RDO Female",     "mp_female" },
    { "Vampire",        "cs_vampire" },
};
static const char *const kNpcWeaponLabels[] = {
    "Repeater", "Revolver", "Shotgun", "Sniper", "Rifle", "Bow",
};
static const char *const kNpcWeapons[] = {
    "weapon_repeater_winchester",
    "weapon_revolver_schofield",
    "weapon_shotgun_pump",
    "weapon_sniperrifle_rollingblock",
    "weapon_rifle_boltaction",
    "weapon_bow",
};
static const char *const kNpcBehaviorLabels[] = {
    "Friendly", "Bodyguard", "Hostile",
};

// ---- weather ----
static const NamedWeather kWeathers[] = {
    { "Sunny",          "SUNNY" },
    { "Clear",          "CLEAR" },
    { "Clouds",         "CLOUDS" },
    { "Overcast",       "OVERCAST" },
    { "Rain",           "RAIN" },
    { "Thunderstorm",   "THUNDERSTORM" },
    { "Snow",           "SNOW" },
    { "Blizzard",       "BLIZZARD" },
    { "Fog",            "FOG" },
    { "Misty",          "MISTY" },
    { "Sandstorm",      "SANDSTORM" },
    { "Hurricane",      "HURRICANE" },
    { "Drizzle",        "DRIZZLE" },
    { "Hail",           "HAIL" },
    { "Snow Light",     "SNOWLIGHT" },
    { "Whiteout",       "WHITEOUT" },
    { "Overcast Dark",  "OVERCASTDARK" },
    { "Ground Blizzard","GROUNDBLIZZARD" },
};

static const char *const kGravityLabels[] = { "Normal", "Low / Moon", "Zero" };
static const char *const kThemeLabels[] = {
    "Outlaw Red", "GoldHEN Gold", "Midnight Blue", "Classic Monochrome",
};
static const char *const kMoneyLabels[] = { "$100", "$1,000", "$10,000", "$100,000" };
static const int kMoneyAmounts[] = { 100, 1000, 10000, 100000 };

// ---- teleport presets ----
static const TeleportSpot kTeleports[] = {
    { "Valentine",            -231.3357f,   703.2683f,  113.7415f },
    { "Saint Denis",          2328.742f,  -1096.286f,    44.7446f },
    { "Rhodes",               1232.205f,  -1251.088f,    73.67763f },
    { "Strawberry",          -1731.426f,   -412.8995f,  154.8678f },
    { "Blackwater",           -798.9842f, -1247.722f,    43.42519f },
    { "Tumbleweed",          -5517.375f,  -2936.821f,    -2.219434f },
    { "Armadillo",           -3665.947f,  -2612.442f,   -14.08434f },
    { "Annesburg",            2904.366f,   1248.808f,    44.87448f },
    { "Van Horn",             2983.451f,    430.152f,    51.17512f },
    { "Guarma Island",        1997.57f,   -4499.807f,    41.77455f },
    { "Sisika Penitentiary",  3136.868f,   -767.7388f,   44.81798f },
    { "Tempest Rim (approx)", -490.0f,     2550.0f,    350.0f },
    { "Mount Hagen Peak",    -1504.352f,   1246.987f,   313.6848f },
    { "Beecher's Hope",      -1641.797f,  -1399.678f,    82.80418f },
    { "Horseshoe Overlook",    -69.79318f,  109.2834f,   89.52379f },
    { "Clemens Point",         843.9913f, -1029.49f,     51.98533f },
    { "Shady Belle",          1763.23f,   -1772.336f,    50.68247f },
    { "Beaver Hollow",        2401.964f,   1237.943f,   102.5372f },
};

// ---- mission / RDO scripts (names from the RDR2 script list) ----
static const NamedScript kStoryScripts[] = {
    { "Ch1: winter1",        "winter1" },
    { "Ch1: winter2",        "winter2" },
    { "Ch1: winter4",        "winter4" },
    { "Ch1: cornwall1",      "cornwall1" },
    { "Ch2: feud1",          "feud1" },
    { "Ch2: laramie1",       "laramie1" },
    { "Ch3: braithwaites1",  "braithwaites1" },
    { "Ch3: braithwaites2",  "braithwaites2" },
    { "Ch3: braithwaites3",  "braithwaites3" },
    { "Ch?: abigail2_1",     "abigail2_1" },
    { "Ch?: industry1_intro","industry1_intro" },
    { "Epilogue: beechers2_2","beechers2_2" },
    { "Finale: finale1",     "finale1" },
};
static const NamedScript kRdoOfflineScripts[] = {
    { "RDO Offline: Dead Drop",        "fme_dead_drop_offline" },
    { "RDO Offline: Escaped Convicts", "fme_escaped_convicts_offline" },
    { "RDO Offline: Golden Hat",       "fme_golden_hat_offline" },
    { "RDO Offline: Hot Property",     "fme_hot_property_offline" },
    { "RDO Offline: King of the Castle","fme_king_of_the_castle_offline" },
    { "RDO Offline: King of the Rails", "fme_king_of_the_rails_offline" },
    { "RDO Offline: Protect Legendary", "fme_protect_legendary_animal_offline" },
    { "RDO Offline: Round Up",         "fme_round_up_offline" },
    { "RDO Offline: Supply Train",     "fme_supply_train_offline" },
    { "RDO Offline: Treasure Hunt",    "fme_treasure_hunt_offline" },
    { "RDO Offline: Wildlife Photo",   "fme_wildlife_photographer_offline" },
    { "RDO Offline: Wreckage",         "fme_wreckage_offline" },
};
