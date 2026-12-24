#include "ol/weapon_list.hpp"

#include "core/list.hpp"
#include "core/name.hpp"
#include "ol/game_text.hpp"
#include "ol/hash.hpp"

namespace ol {

namespace {

/* The hash of a weapon is also the key of its text. */
struct Entry : WeaponInfo {
    constexpr Entry(Weapon weapon, WeaponKind kind, const char *englishName, const char *picture)
        : WeaponInfo{
              .englishName = englishName,
              .picture = {.name = hashOf(Name("weaponspec_", picture).text)},
              .weapon = weapon,
              .textKey = static_cast<uint32_t>(weapon),
              .kind = kind,
          } {}

    [[nodiscard]] constexpr Entry square() const {
        Entry copy = *this;
        copy.picture.square = true;
        return copy;
    }

    /* Where the game has no name, or the same one for several. */
    [[nodiscard]] constexpr Entry withoutText() const {
        Entry copy = *this;
        copy.textKey = 0;
        return copy;
    }
};

constexpr WeaponInfo weapons[] = {
    Entry(Weapon::ArcadePistol, WeaponKind::Pistol, "Arcade Pistol", "pistol_fiftycal_default").square().withoutText(),
    Entry(Weapon::ArrasFlasher, WeaponKind::Pistol, "Arras Flasher", "special_flaregun_default").square(),
    Entry(Weapon::CoilShocker, WeaponKind::Pistol, "Coil Shocker", "special_stungun_default").square(),
    Entry(Weapon::Duke1922, WeaponKind::Pistol, "Duke 1922", "pistol_service_default").square(),
    Entry(Weapon::FairviewKalinga50, WeaponKind::Pistol, "Fairview Kalinga .50", "pistol_fiftycal_default").square(),
    Entry(Weapon::GirardiES18, WeaponKind::Pistol, "Girardi ES18", "pistol_military_burst").square(),
    Entry(Weapon::GirardiES9, WeaponKind::Pistol, "Girardi ES9", "pistol_military_default").square(),
    Entry(Weapon::KloseK17, WeaponKind::Pistol, "Klose K17", "pistol_polymer_default").square(),
    Entry(Weapon::KloseK17MCD, WeaponKind::Pistol, "Klose K17 MCD", "pistol_polymer_auto").square(),
    Entry(Weapon::SchlammDRX, WeaponKind::Pistol, "Schlamm DRX", "pistol_tactical_default").square(),
    Entry(Weapon::ScorpioNipper38, WeaponKind::Pistol, "Scorpio Nipper .38", "pistol_civilian_default").square(),
    Entry(Weapon::DukeMustang357, WeaponKind::Revolver, "Duke Mustang .357", "revolver_magnum_default").square(),
    Entry(Weapon::HawkAndLittle38, WeaponKind::Revolver, "Hawk & Little .38", "revolver_civilian_default").square(),
    Entry(Weapon::HawkAndLittleMorgan, WeaponKind::Revolver, "Hawk & Little Morgan", "revolver_long_default").square(),
    Entry(Weapon::ScorpioAkulus, WeaponKind::Revolver, "Scorpio Akulus", "revolver_heavy_default").square(),
    Entry(Weapon::WorthamWCR1, WeaponKind::Revolver, "Wortham WCR1", "revolver_compact_default").square(),
    Entry(Weapon::AdBPD90, WeaponKind::SubmachineGun, "AdB PD-90", "smg_assault_default"),
    Entry(Weapon::BZIVatra, WeaponKind::SubmachineGun, "BZI Vatra", "smg_heavy_default"),
    Entry(Weapon::DeeverTechDSG, WeaponKind::SubmachineGun, "Deever Tech DSG", "smg_tactical_default"),
    Entry(Weapon::SchlammDW9, WeaponKind::SubmachineGun, "Schlamm DW-9", "smg_combatpdw_default"),
    Entry(Weapon::VomFeuerVF5, WeaponKind::SubmachineGun, "Vom Feuer VF5", "smg_compact_default"),
    Entry(Weapon::VomFeuerVF5C, WeaponKind::SubmachineGun, "Vom Feuer VF5C", "smg_compact_short"),
    Entry(Weapon::WorthamW10, WeaponKind::SubmachineGun, "Wortham W-10", "smg_micro_default"),
    Entry(Weapon::ZhangWuType9, WeaponKind::SubmachineGun, "Zhang Wu Type 9", "smg_machine_default"),
    Entry(Weapon::ArcadeShotgun, WeaponKind::Shotgun, "Arcade Shotgun", "shotgun_assault_default").withoutText(),
    Entry(Weapon::FortuneAndSonGorse425, WeaponKind::Shotgun, "Fortune & Son Gorse 425", "shotgun_pumpaction_short"),
    Entry(Weapon::FortuneAndSonMoreland850, WeaponKind::Shotgun, "Fortune & Son Moreland 850",
          "shotgun_pumpaction_default"),
    Entry(Weapon::GirardiAZ1200, WeaponKind::Shotgun, "Girardi AZ1200", "shotgun_semiauto_default"),
    Entry(Weapon::GirardiSuper400, WeaponKind::Shotgun, "Girardi Super400", "shotgun_combat_default"),
    Entry(Weapon::GirardiVerro, WeaponKind::Shotgun, "Girardi Verro", "shotgun_semiauto_short"),
    Entry(Weapon::GoodwinComshot12, WeaponKind::Shotgun, "Goodwin Comshot 12", "shotgun_assault_default"),
    Entry(Weapon::KozlovKVGA12, WeaponKind::Shotgun, "Kozlov KVGA-12", "shotgun_auto_default"),
    Entry(Weapon::MasonAndKeenLongshot, WeaponKind::Shotgun, "Mason & Keen Longshot", "shotgun_double_default"),
    Entry(Weapon::MasonAndKeenShortstraw, WeaponKind::Shotgun, "Mason & Keen Shortstraw", "shotgun_double_short"),
    Entry(Weapon::ShrewsburyDrifter, WeaponKind::Shotgun, "Shrewsbury Drifter", "shotgun_sbs_default"),
    Entry(Weapon::ShrewsburyHobo, WeaponKind::Shotgun, "Shrewsbury Hobo", "shotgun_sbs_short"),
    Entry(Weapon::AdBFRA, WeaponKind::AssaultRifle, "AdB FRA", "autorifle_battle_default"),
    Entry(Weapon::ArcadeAssaultRifle, WeaponKind::AssaultRifle, "Arcade Assault Rifle", "autorifle_special_default")
        .withoutText(),
    Entry(Weapon::Duke556, WeaponKind::AssaultRifle, "Duke 556", "autorifle_carbine_default"),
    Entry(Weapon::HillingerHeathen, WeaponKind::AssaultRifle, "Hillinger Heathen", "autorifle_bullpup_default"),
    Entry(Weapon::KozlovHind, WeaponKind::AssaultRifle, "Kozlov Hind", "autorifle_assault_short"),
    Entry(Weapon::KozlovKZ59, WeaponKind::AssaultRifle, "Kozlov KZ-59", "autorifle_assault_default"),
    Entry(Weapon::VomFeuerVFG1, WeaponKind::AssaultRifle, "Vom Feuer VF-G1", "autorifle_special_default"),
    Entry(Weapon::HawkAndLittleMediator, WeaponKind::TacticalRifle, "Hawk & Little Mediator",
          "tacrifle_carbine_default"),
    Entry(Weapon::HillingerM306, WeaponKind::TacticalRifle, "Hillinger M306", "tacrifle_marksman_default"),
    Entry(Weapon::HillingerM306TMR, WeaponKind::TacticalRifle, "Hillinger M306 TMR", "tacrifle_marksman_adv"),
    Entry(Weapon::WorthamW14, WeaponKind::TacticalRifle, "Wortham W-14", "tacrifle_hunting_default"),
    Entry(Weapon::WorthamW22, WeaponKind::TacticalRifle, "Wortham W-22", "tacrifle_sporting_default"),
    Entry(Weapon::FairviewFF50, WeaponKind::SniperRifle, "Fairview FF-50", "sniper_heavy_default"),
    Entry(Weapon::FairviewFFSR, WeaponKind::SniperRifle, "Fairview FF-SR", "sniper_service_default"),
    Entry(Weapon::FortuneAndSonLaird350, WeaponKind::SniperRifle, "Fortune & Son Laird 350", "sniper_country_default"),
    Entry(Weapon::ShrewsburySM69, WeaponKind::SniperRifle, "Shrewsbury SM-69", "sniper_hunter_default"),
    Entry(Weapon::ShrewsburySMS01, WeaponKind::SniperRifle, "Shrewsbury SMS-01", "sniper_hunter_adv"),
    Entry(Weapon::AdBM350, WeaponKind::MachineGun, "AdB M350", "heavy_combatmg_default"),
    Entry(Weapon::GoodwinLMG6, WeaponKind::MachineGun, "Goodwin LMG 6", "heavy_gpmg_default"),
    Entry(Weapon::ArrasBullhead, WeaponKind::Launcher, "Arras Bullhead", "launched_speargun_default"),
    Entry(Weapon::DeeverTechGLR40, WeaponKind::Launcher, "Deever Tech GLR40", "launched_grenade_default"),
    Entry(Weapon::HaunersHAT, WeaponKind::Launcher, "Hauners H-AT", "launched_rpg_default"),
    Entry(Weapon::HaunersHATHoming, WeaponKind::Launcher, "Hauners H-AT Homing", "launched_rpg_default").withoutText(),
    Entry(Weapon::HillingerBoomer, WeaponKind::Launcher, "Hillinger Boomer", "launched_compactgl_default"),
    Entry(Weapon::FlashGrenade, WeaponKind::Thrown, "Flash Grenade", "thrown_flashbang_default").square(),
    Entry(Weapon::FragGrenade, WeaponKind::Thrown, "Frag Grenade", "thrown_grenade_default").square(),
    Entry(Weapon::Molotov, WeaponKind::Thrown, "Molotov", "thrown_molotov_default").square(),
    Entry(Weapon::StickyBomb, WeaponKind::Thrown, "Sticky Bomb", "thrown_bomb_default").square(),
    Entry(Weapon::AluminumBat, WeaponKind::Melee, "Aluminum Bat", "melee_bat_metal"),
    Entry(Weapon::BaseballBat, WeaponKind::Melee, "Baseball Bat", "melee_bat_default"),
    Entry(Weapon::Baton, WeaponKind::Melee, "Baton", "melee_baton_default"),
    Entry(Weapon::BrassKnuckles, WeaponKind::Melee, "Brass Knuckles", "melee_knuckle_default").square(),
    Entry(Weapon::BushcraftKnife, WeaponKind::Melee, "Bushcraft Knife", "melee_knife_fixed").square(),
    Entry(Weapon::ChefsKnife, WeaponKind::Melee, "Chef's Knife", "melee_knife_chef_01a").square(),
    Entry(Weapon::ClawHammer, WeaponKind::Melee, "Claw Hammer", "melee_hammer_01a").square(),
    Entry(Weapon::ClawHammer2, WeaponKind::Melee, "Claw Hammer 2", "melee_hammer_03a").square().withoutText(),
    Entry(Weapon::ClawHammer3, WeaponKind::Melee, "Claw Hammer 3", "melee_hammer_01a").square().withoutText(),
    Entry(Weapon::Cleaver, WeaponKind::Melee, "Cleaver", "melee_cleaver_01a").square(),
    Entry(Weapon::ClubHammer, WeaponKind::Melee, "Club Hammer", "melee_toolhammer_02a").square(),
    Entry(Weapon::CombatKnife, WeaponKind::Melee, "Combat Knife", "melee_knife_combat").square(),
    Entry(Weapon::Crowbar, WeaponKind::Melee, "Crowbar", "melee_crowbar_01a"),
    Entry(Weapon::DivingKnife, WeaponKind::Melee, "Diving Knife", "melee_knife_diver").square(),
    Entry(Weapon::EDCKnife, WeaponKind::Melee, "EDC Knife", "melee_knife_edc").square(),
    Entry(Weapon::FilletKnife, WeaponKind::Melee, "Fillet Knife", "melee_knife_fillet").square(),
    Entry(Weapon::HuntingKnife, WeaponKind::Melee, "Hunting Knife", "melee_knife_default").square(),
    Entry(Weapon::Machete, WeaponKind::Melee, "Machete", "melee_machete_default"),
    Entry(Weapon::Mallet, WeaponKind::Melee, "Mallet", "melee_mallethammer_01a").square(),
    Entry(Weapon::Pipe, WeaponKind::Melee, "Pipe", "melee_pipe_01a"),
    Entry(Weapon::PipeWrench, WeaponKind::Melee, "Pipe Wrench", "melee_wrench_01a").square(),
    Entry(Weapon::PipeWrench2, WeaponKind::Melee, "Pipe Wrench 2", "melee_wrench_01b").square().withoutText(),
    Entry(Weapon::PoolCue, WeaponKind::Melee, "Pool Cue", "melee_poolcue_default"),
    Entry(Weapon::Shovel, WeaponKind::Melee, "Shovel", "melee_shovel_01a"),
    Entry(Weapon::Shovel2, WeaponKind::Melee, "Shovel 2", "melee_shovel_02a").withoutText(),
    Entry(Weapon::Sledgehammer, WeaponKind::Melee, "Sledgehammer", "melee_sledgehammer_01a"),
    Entry(Weapon::Spade, WeaponKind::Melee, "Spade", "melee_spade_01a"),
    Entry(Weapon::Spade2, WeaponKind::Melee, "Spade 2", "melee_spade_02a").withoutText(),
    Entry(Weapon::SurvivalKnife, WeaponKind::Melee, "Survival Knife", "melee_knife_survival").square(),
    Entry(Weapon::Switchblade, WeaponKind::Melee, "Switchblade", "melee_knife_switchblade").square(),
    Entry(Weapon::TorqueWrench, WeaponKind::Melee, "Torque Wrench", "melee_torquewrench_01a").square(),
    Entry(Weapon::VegetableKnife, WeaponKind::Melee, "Vegetable Knife", "melee_knife_vegetable_01a").square(),
    Entry(Weapon::Wrench, WeaponKind::Melee, "Wrench", "melee_spanner_04a").square(),
    Entry(Weapon::Wrench2, WeaponKind::Melee, "Wrench 2", "melee_spanner_04b").square().withoutText(),
    Entry(Weapon::Basketball, WeaponKind::Sports, "Basketball", "sports_basketball_default").square(),
    Entry(Weapon::EasterEgg, WeaponKind::Sports, "Easter Egg", "sports_american_football_egg").square(),
    Entry(Weapon::FishingRod, WeaponKind::Sports, "Fishing Rod", "sports_fishingrod_default"),
    Entry(Weapon::Football, WeaponKind::Sports, "Football", "sports_american_football_default").square(),
    Entry(Weapon::GolfDriver, WeaponKind::Sports, "Golf Club (Driver)", "sports_golf_driver_default").withoutText(),
    Entry(Weapon::GolfIron, WeaponKind::Sports, "Golf Club (Iron)", "sports_golf_iron_default").withoutText(),
    Entry(Weapon::MiniGolfPutter, WeaponKind::Sports, "Golf Club (Mini Putter)", "sports_golf_putter_mini")
        .withoutText(),
    Entry(Weapon::GolfPutter, WeaponKind::Sports, "Golf Club (Putter)", "sports_golf_putter_default").withoutText(),
    Entry(Weapon::GolfWedge, WeaponKind::Sports, "Golf Club (Wedge)", "sports_golf_wedge_default").withoutText(),
    Entry(Weapon::MiniFootball, WeaponKind::Sports, "Mini Football", "sports_american_football_mini").square(),
    Entry(Weapon::TennisRacket, WeaponKind::Sports, "Tennis Racket", "sports_tennis_racket_default"),
    Entry(Weapon::Volleyball, WeaponKind::Sports, "Volleyball", "sports_volleyball_default").square(),
    Entry(Weapon::WheeeDisc, WeaponKind::Sports, "Wheee Disc", "sports_flying_disc_default").square(),
    Entry(Weapon::Binoculars, WeaponKind::Tool, "Binoculars", "tool_binoculars_hightech").square(),
    Entry(Weapon::Camera, WeaponKind::Tool, "Camera", "tool_camera_default").square(),
    Entry(Weapon::Flashlight, WeaponKind::Tool, "Flashlight", "tool_flashlight_default").square(),
    Entry(Weapon::GasCan, WeaponKind::Tool, "Gas Can", "tool_fuelcan_default").square(),
    Entry(Weapon::HighTechBinoculars, WeaponKind::Tool, "High-Tech Binoculars", "tool_binoculars_hightech")
        .square()
        .withoutText(),
    Entry(Weapon::MetalDetector, WeaponKind::Tool, "Metal Detector", "tool_detector_default"),
};

constexpr const char *kindNames[] = {
    "Pistols",      "Revolvers", "Submachine guns", "Shotguns", "Assault rifles", "Tactical rifles", "Sniper rifles",
    "Machine guns", "Launchers", "Thrown",          "Melee",    "Sports",         "Tools",
};

static_assert(count(kindNames) == weaponKinds);

} // namespace

List<const WeaponInfo> allWeapons() {
    return weapons;
}

List<const WeaponInfo> weaponsOf(WeaponKind kind) {
    return partOf(List<const WeaponInfo>(weapons), kind);
}

const WeaponInfo *infoOf(Weapon weapon) {
    for (const WeaponInfo &info : weapons) {
        if (info.weapon == weapon) {
            return &info;
        }
    }
    return nullptr;
}

const char *nameOf(const WeaponInfo &info) {
    const char *text = gameText(info.textKey);
    return text ? text : info.englishName;
}

const char *nameOf(WeaponKind kind) {
    return kindNames[static_cast<int32_t>(kind)];
}

} // namespace ol
