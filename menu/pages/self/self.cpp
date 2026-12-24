#include "self/self.hpp"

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

constexpr Setting settings[] = {
    {"god_mode", godMode, false},
};

constexpr Item items[] = {
    Toggle("God mode", godMode).needs(needs<Entity::invincibleNeeds>),
    Action("Full heal", [] { Player::current().heal(); }).needs(needs<Person::healthNeeds>),
    Action("Refill armour", [] { Player::current().refillArmour(); }).needs(needs<Person::armourNeeds>),
    Section("Menus"),
    Submenu("Health & body", bodyPage).icon(icons::heartPlain),
    Submenu("Consumables Menu", consumablesPage),
    Submenu("Movement", movementPage),
    Submenu("Abilities", abilitiesPage),
    Submenu("Stealth & invisibility", stealthPage),
    Submenu("Forcefield", forcefieldPage),
    Submenu("Possess and clone", possessPage),
    Submenu("Player Model Menu", modelPage).icon(icons::people),
};

} // namespace

bool isPlayerProtected() {
    return godMode || hulk;
}

const Feature selfFeature = {.settings = settings, .frame = frame};

const Page selfPage = {.title = "Self Menu", .items = items};
