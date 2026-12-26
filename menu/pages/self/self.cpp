#include "self/self.hpp"

#include "quick/quick.hpp"
#include "self/model.hpp"

using namespace ol;

namespace {

bool godMode;
bool isProtected;

EntitySwitch protection(isProtected, [](const Entity &player, bool on) { player.setInvincible(on); });

void frame() {
    isProtected = isPlayerProtected();
    protection.update(Player::current());
}

/* --- Armour ---------------------------------------------------------------------------------- */

Task filling;

/* Puts on the first one that the shops have for the player. */
bool putOnArmour(const Player &player) {
    static ClothesPiece room[1];
    const Clothes clothes = player.clothes();
    const List<ClothesPiece> found = clothesFor(ClothesSlot::BodyArmour, clothes.madeFor(), room);
    return found.size() > 0 && clothes.putOn(found[0]);
}

/* The armour is there some frames after the clothes changed. */
void fillWhenWorn() {
    constexpr int32_t mostTries = 30;
    static int32_t tries;
    tries = 0;
    filling.cancel();
    filling = Scheduler::every({.frames = 10}, [] {
        if (!Clothes::isChanging() && Player::current().refillArmour()) {
            filling.cancel();
        } else if (++tries == mostTries) {
            filling.cancel();
            showHelp("The game did not fill this armour.");
        }
    });
}

void refillArmour() {
    const Player player = Player::current();
    if (player.refillArmour()) {
        return;
    }
    if (putOnArmour(player)) {
        fillWhenWorn();
    } else {
        showHelp("You cannot put on armour now.");
    }
}

constexpr Setting settings[] = {
    {"god_mode", godMode, false},
};

constexpr Item items[] = {
    Toggle("God mode", godMode).needs(needs<Entity::invincibleNeeds>).about("Nothing can hurt you"),
    Action("Full heal", [] { Player::current().heal(); }).needs(needs<Person::healthNeeds>),
    Action("Refill armour", refillArmour)
        .needs(needs<Person::armourNeeds, Clothes::needs>)
        .about("Fills your body armour, and puts one on first if you wear none"),
    Section("Menus"),
    Submenu("Health & body", bodyPage).icon(icons::heartPlain),
    Submenu("Consumables Menu", consumablesPage),
    Submenu("Movement", movementPage),
    Submenu("Abilities", abilitiesPage),
    Submenu("Stealth & invisibility", stealthPage),
    Submenu("Forcefield", forcefieldPage),
    Submenu("Possess and clone", possessPage).about("Become somebody nearby, or make copies of yourself"),
    Submenu("Player Model Menu", modelPage).icon(icons::people),
};

} // namespace

bool isPlayerProtected() {
    return godMode || hulk || easyMode;
}

const Feature selfFeature = {.settings = settings, .frame = frame};

const Page selfPage = {.title = "Self Menu", .items = items};
