#include "self/self.hpp"

#include "self/others_dresser.hpp"

using namespace ol;

namespace {

bool godMode;
bool partnerGodMode;
bool isProtected;

/* Jason or Lucia, whoever is not played, or nobody while they are not there. */
Person partnerNow() {
    const Person partner = menu::natives::partnerPed.isKnown() ? menu::natives::partnerPed.call<Person>() : Person();
    return partner == Player::current() ? Person() : partner;
}

/* The player changes between the two. Then the one who loses it from one switch may have it from the other. */
void protect(const Entity &who, bool on) {
    const bool hasItFromTheOther = (isProtected && who == Player::current()) || (partnerGodMode && who == partnerNow());
    if (on || !hasItFromTheOther) {
        who.setInvincible(on);
    }
}

EntitySwitch protection(isProtected, protect);
EntitySwitch partnerProtection(partnerGodMode, protect);

void frame() {
    isProtected = isPlayerProtected();
    protection.update(Player::current());
    partnerProtection.update(partnerGodMode ? partnerNow() : Person());
}

/* --- Armour ---------------------------------------------------------------------------------- */

/* What the game itself gives the two characters. */
constexpr uint32_t blackVestForMen = textKeyOf("garment_s01_armortorsomilitary_mr1_000_001");
constexpr uint32_t blackVestForWomen = textKeyOf("garment_s01_armortorsomilitary_fr1_000_001");

Task filling;

/* The game takes off only their own one in its inventory, so everybody who can own one gets it. */
ClothesPiece armourFor(const Player &player) {
    static ClothesPiece room[1];
    const OwnArmour own(player);
    if (const ClothesPiece piece = own.piece()) {
        return piece;
    }
    const MadeFor wearer = fitOf(player);
    const ClothesPiece usual = pieceOf(wearer == MadeFor::Women ? blackVestForWomen : blackVestForMen);
    if (usual && wearer != MadeFor::Anyone) {
        own.give(usual);
        return usual;
    }
    const List<ClothesPiece> found = clothesFor(ClothesSlot::BodyArmour, wearer, room);
    return found.size() > 0 ? found[0] : ClothesPiece();
}

bool putOnArmour(const Player &player) {
    if (Clothes::isChanging()) {
        return false;
    }
    const ClothesPiece armour = armourFor(player);
    return armour && player.clothes().putOn(armour);
}

/* Without this, the game's inventory shows the armour as worn, but does not take it off. */
void markArmourWorn(const Player &player) {
    OwnArmour(player).markWorn(player.clothes().pieceIn(ClothesSlot::BodyArmour));
}

/* The armour is there some frames after the clothes changed. */
void fillWhenWorn() {
    constexpr int32_t mostTries = 30;
    static int32_t tries;
    tries = 0;
    filling.cancel();
    filling = Scheduler::every({.frames = 10}, [] {
        const Player player = Player::current();
        if (!Clothes::isChanging() && player.refillArmour()) {
            markArmourWorn(player);
            filling.cancel();
        } else if (++tries == mostTries) {
            filling.cancel();
            showProblem("The game did not fill this armour.");
        }
    });
}

void refillArmour() {
    const Player player = Player::current();
    if (player.refillArmour()) {
        markArmourWorn(player);
        return;
    }
    if (putOnArmour(player)) {
        fillWhenWorn();
    } else {
        showProblem("You cannot put on armour now.");
    }
}

constexpr Setting settings[] = {
    {"god_mode", godMode, false},
    {"god_mode_partner", partnerGodMode, false},
};

constexpr Item healItems[] = {
    Toggle("God mode", godMode).needs(needs<Entity::invincibleNeeds>).about("Nothing can hurt you"),
    Toggle("God mode for my partner", partnerGodMode)
        .foundBy("jason lucia invincible")
        .needs(needs<Entity::invincibleNeeds, menu::natives::partnerPed>)
        .about("Nothing can hurt Jason or Lucia, whoever you do not play, and nothing throws them off a seat"),
    Action("Full heal", [] { Player::current().heal(); }).needs(needs<Person::healthNeeds>).about("Fills your health"),
    Action("Refill armour", refillArmour)
        .needs(needs<Person::armourNeeds, Clothes::needs, OwnArmour::needs>)
        .about("Fills your body armour, and puts one on first if you wear none"),
};

} // namespace

bool isPlayerProtected() {
    return godMode || hulk;
}

const Feature selfFeature = {.settings = settings, .frame = frame};

const Rows healRows = healItems;
