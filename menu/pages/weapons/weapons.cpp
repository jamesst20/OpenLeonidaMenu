#include "weapons/weapons.hpp"

#include "common/common.hpp"

using namespace ol;

namespace {

constexpr int32_t thrownAmount = 25;

bool endlessAmmo;
bool neverReloads;
int32_t explosion; /* the first one is "Off" */

EntitySwitch ammo(endlessAmmo, [](const Entity &entity, bool on) { menu::natives::pedInfiniteAmmo.call(entity, on); });
EntitySwitch clip(neverReloads, [](const Entity &entity, bool on) { menu::natives::pedInfiniteClip.call(entity, on); });

/* An explosion where the camera looks, with each shot that is aimed. */
void explodeAim() {
    constexpr float reach = 300.0F;
    constexpr float nearest = 6.0F; /* so that the player is not in it */
    const Input &pad = padInput();
    if (explosion == 0 || isMenuOpen() || !pad.isHeld(buttons::l2) || !pad.isPressed(buttons::r2) || currentVehicle()) {
        return;
    }
    RayEnd end;
    if (cameraRay(reach, end) && end.hit && Player::current().distanceTo(end.position) > nearest) {
        explodeAt(end.position, chosenExplosion(explosion), 1.0F);
    }
}

void frame() {
    const Player player = Player::current();
    ammo.update(player);
    clip.update(player);
    explodeAim();
}

int32_t amountFor(const WeaponInfo &info) {
    return info.kind == WeaponKind::Thrown ? thrownAmount : 0;
}

void give(const WeaponInfo &info) {
    const Inventory inventory = Player::current().inventory();
    if (info.kind != WeaponKind::Thrown && inventory.hasWeapon(info.weapon)) {
        inventory.equip(info.weapon);
        return;
    }
    if (!inventory.giveWeapon(info.weapon, amountFor(info))) {
        showHelp("The game refused it. There may be no room for it.");
        return;
    }
    Scheduler::later({.seconds = 0.5F}, [weapon = info.weapon] { Player::current().inventory().equip(weapon); });
}

/* One weapon at a time, so that the game keeps up. */
class GivesAll {
  public:
    void start(bool gunsOnly) {
        if (task_) {
            return;
        }
        next_ = 0;
        given_ = 0;
        gunsOnly_ = gunsOnly;
        task_ = Scheduler::every({.frames = 3}, [] { giver.step(); });
    }

  private:
    static bool isGun(const WeaponInfo &info) { return info.kind <= WeaponKind::Thrown; }

    void step() {
        const List<const WeaponInfo> all = allWeapons();
        const Inventory inventory = Player::current().inventory();
        while (next_ < all.size()) {
            const WeaponInfo &info = all[next_++];
            if ((gunsOnly_ && !isGun(info)) || inventory.hasWeapon(info.weapon)) {
                continue;
            }
            given_ += inventory.giveWeapon(info.weapon, amountFor(info)) ? 1 : 0;
            return;
        }
        task_.cancel();
        static char text[48];
        showHelp(TextWriter(text).append("Weapons added: ", given_).text());
    }

    static GivesAll giver;
    Task task_;
    int32_t next_ = 0;
    int32_t given_ = 0;
    bool gunsOnly_ = false;

  public:
    static GivesAll &all() { return giver; }
};

constinit GivesAll GivesAll::giver;

void fillAmmo() {
    /* The kinds of ammo that LeonidaX knows. */
    constexpr uint32_t kinds[] = {0x743d4f54, 0x64356159, 0x6c7d23b8, 0x0d05319f, 0x6aa1343f, 0x90083d3b,
                                  0x4c98087b, 0x7bcb8955, 0x9fc5c882, 0x5633f9d5, 0x7e2caa45};
    constexpr int32_t plenty = 9999;
    const Player player = Player::current();
    for (const uint32_t kind : kinds) {
        menu::natives::pedSetAmmo.call(player, kind, plenty, 0);
    }
    menu::natives::pedRefillClip.call(player);
}

/* --- The list of weapons ----------------------------------------------------------------------- */

constexpr int32_t mostWeapons = 200;
CatalogEntry entries[mostWeapons];
CatalogGroup groups[weaponKinds];

const WeaponInfo *infoOf(const CatalogEntry &entry) {
    return ol::infoOf(static_cast<Weapon>(entry.id));
}

void choose(const CatalogEntry &entry) {
    if (const WeaponInfo *info = infoOf(entry)) {
        give(*info);
    }
}

const char *gameNameOf(const CatalogEntry &entry) {
    const WeaponInfo *info = infoOf(entry);
    return info ? nameOf(*info) : nullptr;
}

extern Page listPage;

void openList(const Page & /*page*/) {
    static Catalog catalog;
    int32_t used = 0;
    for (int32_t kind = 0; kind < weaponKinds; kind++) {
        const int32_t first = used;
        for (const WeaponInfo &info : weaponsOf(static_cast<WeaponKind>(kind))) {
            if (used < mostWeapons) {
                entries[used++] = {
                    .name = info.englishName, .id = static_cast<uint64_t>(info.weapon), .picture = info.picture};
            }
        }
        groups[kind] = {
            .name = nameOf(static_cast<WeaponKind>(kind)), .icon = icons::gun, .entries = {&entries[first], used - first}};
    }
    catalog = {.groups = groups, .choose = choose, .needs = needs<Inventory::weaponNeeds>, .gameNameOf = gameNameOf};
    catalog.open(listPage);
}

Page listPage = {.title = "All weapons", .opened = openList};

/* --- The page ---------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"weapon_ammo", endlessAmmo, false},
    {"weapon_clip", neverReloads, false},
    {"weapon_explosion", explosion, explosionNames, 0},
};

constexpr Item items[] = {
    Section("Get weapons"),
    Submenu("All weapons", listPage).icon(icons::gunCabinet).about("Cross gives you one, or takes it in your hands."),
    Action("Give all guns", [] { GivesAll::all().start(true); }).needs(needs<Inventory::weaponNeeds>),
    Action("Give all guns and tools", [] { GivesAll::all().start(false); }).needs(needs<Inventory::weaponNeeds>),
    Action("Give a parachute", [] { Player::current().inventory().giveItem(ItemId::Parachute); })
        .needs(needs<Inventory::itemNeeds>),
    Section("Aiming"),
    Submenu("Aimbot and recoil", aimbotPage).icon(icons::crosshair),
    Section("Ammo"),
    Toggle("Endless ammo", endlessAmmo).icon(icons::gunSmall).needs(needs<menu::natives::pedInfiniteAmmo>),
    Toggle("Never reload", neverReloads).needs(needs<menu::natives::pedInfiniteClip>),
    Action("Fill up all ammo", fillAmmo).needs(needs<menu::natives::pedSetAmmo, menu::natives::pedRefillClip>),
    Section("Extras"),
    Choice("Explosive shots", explosion, explosionNames)
        .icon(icons::bomb)
        .about("Hold L2 and press R2 on foot.")
        .needs(needs<natives::pedExplosion, cameraRayNeeds>),
};

} // namespace

bool isGun(Weapon weapon) {
    const WeaponInfo *const info = ol::infoOf(weapon);
    return info && info->kind < WeaponKind::Thrown;
}

bool isPlayerShooting() {
    return (menu::natives::pedShooting.call<uint32_t>(Player::current()) & 1U) != 0;
}

const Feature weaponsFeature = {.settings = settings, .frame = frame};

const Page weaponsPage = {.title = "Weapons", .items = items};
