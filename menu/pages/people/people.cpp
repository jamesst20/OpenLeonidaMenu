#include "people/people.hpp"

#include "common/common.hpp"
#include "people/model_list.hpp"

using namespace ol;

namespace {

enum Role : int32_t { Bystander, Bodyguard, Enemy };

constexpr const char *roleNames[] = {"Bystander", "Bodyguard", "Enemy", nullptr};
constexpr const char *weaponNames[] = {"None", "Pistol", "Assault rifle", "Shotgun", "Crowbar", nullptr};
constexpr Weapon weapons[] = {Weapon::None, Weapon::GirardiES9, Weapon::ArcadeAssaultRifle, Weapon::ArcadeShotgun,
                              Weapon::Crowbar};
static_assert(count(weapons) == count(weaponNames) - 1);

int32_t role;
int32_t weapon;
bool guardsAreSafe;

constexpr int32_t mostGuards = 7;
Person guards[mostGuards];
Role newRole; /* of the one that is being made */

int32_t guardCount() {
    int32_t found = 0;
    for (const Person &guard : guards) {
        found += guard && guard.isAlive() ? 1 : 0;
    }
    return found;
}

void addGuard(const Person &person) {
    for (Person &guard : guards) {
        if (!guard || !guard.isAlive()) {
            guard = person;
            break;
        }
    }
    person.setAccuracy(80);
    person.followPlayer();
    if (guardsAreSafe) {
        person.setInvincible(true);
    }
}

void useNew(const Person &person) {
    if (!person) {
        showHelp("The game could not make this one.");
        return;
    }
    if (!person.isAnimal() && weapons[weapon] != Weapon::None) {
        person.inventory().giveWeapon(weapons[weapon]);
        Scheduler::later({.seconds = 1.0F}, [person, given = weapons[weapon]] { person.inventory().equip(given); });
    }
    if (newRole == Bodyguard) {
        addGuard(person);
    } else if (newRole == Enemy) {
        person.attack(Player::current());
    }
}

void make(uint64_t model, Role as) {
    constexpr float ahead = 3.0F;
    const Player player = Player::current();
    const Vec3 forward = player.forward().horizontal().normalized();
    if (as == Bodyguard && guardCount() >= mostGuards) {
        showHelp("You have as many bodyguards as the game allows.");
        return;
    }
    const PersonRequest request = {
        .model = model,
        .position = alongGround(player.position(), forward * ahead) + Vec3{.z = 1.0F},
        .forward = forward * -1.0F,
    };
    if (!requestPerson(request, useNew)) {
        showHelp("Wait for the last one to appear.");
        return;
    }
    newRole = as;
}

void dismissGuards() {
    for (Person &guard : guards) {
        if (guard) {
            guard.stopFollowing();
            guard.setInvincible(false);
            guard.remove();
        }
        guard = {};
    }
}

void changeSafety() {
    for (const Person &guard : guards) {
        if (guard) {
            guard.setInvincible(guardsAreSafe);
        }
    }
}

void removeMade() {
    for (const Entity &entity : madeEntities()) {
        if (entity.kind() == EntityKind::Person) {
            entity.remove();
        }
    }
}

extern Page modelsPage;

void openModels(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = modelGroups,
        .choose = [](const CatalogEntry &entry) { make(entry.id, static_cast<Role>(role)); },
        .needs = needs<personNeeds>,
    };
    catalog.open(modelsPage);
}

Page modelsPage = {.title = "People and animals", .opened = openModels};

constexpr Setting settings[] = {
    {"people_role", role, roleNames, Bystander},
    {"people_weapon", weapon, weaponNames, 1},
    {"people_safe_guards", guardsAreSafe, false},
};

constexpr Item items[] = {
    Section("Bodyguards"),
    Action("Call a bodyguard", [] { make(Player::current().model(), Bodyguard); })
        .icon(icons::people)
        .about("Somebody who looks like you, follows you and gets into your vehicle. Up to seven.")
        .needs(needs<personNeeds, Person::followNeeds>),
    Info("Bodyguards", [](TextWriter &out) { out.append(guardCount(), " / ", mostGuards); }),
    Toggle("Bodyguards cannot be hurt", guardsAreSafe)
        .onChange(changeSafety)
        .needs(needs<Entity::invincibleNeeds>),
    Action("Send all bodyguards away", dismissGuards).needs(needs<Entity::removeNeeds, Person::followNeeds>),
    Section("Get somebody"),
    Submenu("People and animals", modelsPage).icon(icons::person),
    Choice("They come as", role, roleNames),
    Choice("Weapon", weapon, weaponNames).about("For bodyguards too."),
    Action("Remove everybody I got", removeMade).needs(needs<Entity::removeNeeds>),
};

} // namespace

const Feature peopleFeature = {.settings = settings};

const Page peoplePage = {.title = "People", .items = items};
