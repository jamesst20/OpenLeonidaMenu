#include "weapon/no_limits.hpp"

#include "weapon/weapon.hpp"

using namespace ol;

namespace {

/* --- Shoot anywhere -------------------------------------------------------------------------- */

/* Takes away what stops the player from using weapons in some places, and brings it back. */
class Permission {
  public:
    void update(const Player &player) {
        constexpr uint32_t framesBetween = 15;
        if (person_.handle() && (!shootAnywhere || person_ != player)) {
            giveBack();
        }
        if (!shootAnywhere || !player || (person_ == player && frameNumber() % framesBetween != 0)) {
            return;
        }
        person_ = player;
        /* While the game moves the player, a scene may need them without a gun. */
        if (menu::natives::playerHasControl.call<bool>(0)) {
            allow();
        }
    }

    void forget() {
        person_ = {};
        isFlagChanged_[0] = isFlagChanged_[1] = isFlagChanged_[2] = false;
        wasForbidden_ = false;
    }

  private:
    struct Flag {
        int32_t number;
        bool wanted;
        bool isOfPlace; /* the game sets it when the player goes in somewhere */
    };

    static constexpr Flag flags[] = {
        {.number = 0xd6, .wanted = true, .isOfPlace = false},
        {.number = 0x21, .wanted = true, .isOfPlace = false},
        {.number = 0xc5, .wanted = false, .isOfPlace = true},
    };

    static int32_t interiorOf(const Person &person) {
        return menu::natives::interiorAt.call<int32_t>(person.position());
    }

    void allow() {
        for (int32_t i = 0; i < count(flags); i++) {
            if (menu::natives::pedFlag.call<bool>(person_, flags[i].number) != flags[i].wanted) {
                natives::pedSetFlag.call(person_, flags[i].number, flags[i].wanted);
                isFlagChanged_[i] = true;
                noticePlace(flags[i].isOfPlace);
            }
        }
        if (menu::natives::pedWeaponsForbidden.call<bool>(person_, 0)) {
            menu::natives::pedAllowWeapons.call(person_, 0);
            wasForbidden_ = true;
            noticePlace(true);
        }
    }

    void noticePlace(bool isOfPlace) {
        if (isOfPlace) {
            interior_ = interiorOf(person_);
        }
    }

    /* Once the player has left, the game does not lift the rules of a place any more. So they only come back there. */
    void giveBack() {
        if (person_) {
            const bool isStillThere = interior_ != 0 && interior_ == interiorOf(person_);
            for (int32_t i = 0; i < count(flags); i++) {
                if (isFlagChanged_[i] && (!flags[i].isOfPlace || isStillThere)) {
                    natives::pedSetFlag.call(person_, flags[i].number, !flags[i].wanted);
                }
            }
            if (wasForbidden_ && isStillThere) {
                menu::natives::pedForbidWeapons.call(person_, 0, 0);
            }
        }
        interior_ = 0;
        forget();
    }

    Person person_;
    bool isFlagChanged_[count(flags)] = {};
    bool wasForbidden_ = false;
    int32_t interior_ = 0; /* where the rules were lifted */
};

Permission permission;

/* The game works out for everybody what they may not do where they are, over and over. */
const CodeHook placeRules(menu::addresses::placeRules, {0x48, 0x8b, 0x45, 0xc0, 0x49, 0x33, 0x04, 0x24},
                          [](Registers &registers) {
                              struct Rules {
                                  uint32_t forbidden[3]; /* a bit for each thing */
                              };
                              constexpr uint32_t kept = 0x80000004; /* not about weapons */
                              constexpr uintptr_t personBefore = 0x10;
                              const uintptr_t place = registers.r12;
                              if (shootAnywhere && memory::read<uintptr_t>(place - personBefore) ==
                                                       memory::readPointer(addresses::playerPed.get())) {
                                  const auto rules = memory::read<Rules>(place);
                                  memory::write<Rules>(place, {.forbidden = {rules.forbidden[0] & kept, 0, 0}});
                              }
                              return CodeHook::Next::GoOn;
                          });

const CodeHook aimRules(menu::addresses::aimRules, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, [](Registers &registers) {
    constexpr uintptr_t personAt = 0x8;
    const bool isPlayer =
        memory::read<uintptr_t>(registers.rdi + personAt) == memory::readPointer(addresses::playerPed.get());
    return shootAnywhere && isPlayer ? CodeHook::Next::Return : CodeHook::Next::GoOn;
});

/* --- Hurt protected people ------------------------------------------------------------------- */

/* Takes the protection from the last few that the player aimed at. */
class Unprotected {
  public:
    void add(const Entity &entity) {
        const bool canBeHurt = menu::natives::entityVulnerable.call<bool>(entity);
        const auto proofs = menu::natives::entityProofs.call<uint32_t>(entity);
        if (canBeHurt && proofs == 0) {
            return;
        }
        /* One that the game protected again keeps what was remembered first. */
        if (!knows(entity)) {
            Target &target = targets_[next_];
            protect(target);
            target = {.entity = entity, .proofs = proofs, .canBeHurt = canBeHurt};
            next_ = (next_ + 1) % count(targets_);
        }
        set(entity, 0, true);
    }

    void protectAll() {
        for (Target &target : targets_) {
            protect(target);
        }
    }

    void forget() {
        for (Target &target : targets_) {
            target = {};
        }
    }

  private:
    struct Target {
        Entity entity;
        uint32_t proofs = 0;
        bool canBeHurt = true;
    };

    [[nodiscard]] bool knows(const Entity &entity) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Target &target : targets_) {
            if (target.entity == entity) {
                return true;
            }
        }
        return false;
    }

    static void set(const Entity &entity, uint32_t proofs, bool canBeHurt) {
        menu::natives::entitySetProofs.call(entity, proofs, 0);
        menu::natives::entitySetVulnerable.call(entity, canBeHurt);
    }

    static void protect(Target &target) {
        if (target.entity.handle() && target.entity && target.entity.health() > 0) {
            set(target.entity, target.proofs, target.canBeHurt);
        }
        target = {};
    }

    Target targets_[8];
    int32_t next_ = 0;
};

Unprotected unprotected;

/* While aiming already, so that the first shot counts. */
void unprotectTarget(const Player &player) {
    constexpr float reach = 250.0F; /* metres */
    constexpr uint32_t framesBetween = 4;
    static bool wasOn;
    if (!hurtProtected) {
        if (wasOn) {
            unprotected.protectAll();
        }
        wasOn = false;
        return;
    }
    wasOn = true;
    const bool isAiming = padInput().isHeld(buttons::l2) && !player.vehicle();
    const bool looksNow = isAiming && frameNumber() % framesBetween == 0;
    RayEnd end;
    if ((looksNow || isPlayerShooting()) && cameraRay(reach, end) &&
        (end.entity.asPerson() || end.entity.asVehicle())) {
        unprotected.add(end.entity);
    }
}

void frame() {
    const Player player = Player::current();
    permission.update(player);
    if (shootAnywhere) {
        placeRules.install();
        aimRules.install();
    }
    unprotectTarget(player);
}

const Setting settings[] = {
    {"shoot_anywhere", shootAnywhere, false},
    {"hurt_protected", hurtProtected, false},
};

void reset() {
    permission.forget();
    unprotected.forget();
}

} // namespace

bool shootAnywhere;
bool hurtProtected;

void takeProtection(const Entity &target) {
    if (hurtProtected) {
        unprotected.add(target);
    }
}

const Feature noLimitsFeature = {.settings = settings, .init = reset, .frame = frame};
