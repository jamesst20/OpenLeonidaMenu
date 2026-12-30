#include "weapon/sleep_bullets.hpp"

using namespace ol;

bool sleepBullets;

namespace {

/* The kinds of damage that bullets do: ordinary ones, of special ammo, of the heaviest rifle. */
constexpr uint32_t bulletKinds[] = {4, 5, 6};

/* The game keeps rules for the damage that a person does, one for each kind of it. */
class HarmlessShooter {
  public:
    void update(const Player &player) {
        if (person_.handle() && (!sleepBullets || person_ != player)) {
            setSparing(existingRules(person_), false);
            person_ = {};
        }
        if (sleepBullets && player) {
            person_ = player;
            setSparing(rules(player), true);
        }
    }

    void forget() { person_ = {}; }

  private:
    static uintptr_t existingRules(const Person &person) {
        const uintptr_t damage = dataOf(person, menu::addresses::personDamage);
        return damage ? memory::readPointer(damage + menu::values::damageRules.get()) : 0;
    }

    /* Most people have none until something needs them. */
    static uintptr_t rules(const Person &person) {
        if (const uintptr_t existing = existingRules(person)) {
            return existing;
        }
        const uintptr_t damage = dataOf(person, menu::addresses::personDamage);
        auto *const make = menu::addresses::damageRulesMake.function<uintptr_t(uintptr_t damage)>();
        return damage && make ? make(damage) : 0;
    }

    /* The game has a switch for this in each rule, but never uses it. People keep a third of their health, and would
     * stay on their feet. */
    static void setSparing(uintptr_t rules, bool on) {
        constexpr uintptr_t ruleSize = 12;
        constexpr uint32_t sparing = 0x8;
        if (!rules) {
            return;
        }
        for (const uint32_t kind : bulletKinds) {
            const uintptr_t place = rules + menu::values::damageRuleFlags.get() + (kind * ruleSize);
            const uint32_t flags = memory::read<uint8_t>(place);
            const uint32_t wanted = on ? flags | sparing : flags & ~sparing;
            if (flags != wanted) {
                memory::write<uint8_t>(place, static_cast<uint8_t>(wanted));
            }
        }
    }

    Person person_; /* whose bullets spare people */
};

/* Puts those to sleep whom the player hits. */
class SleepGiver {
  public:
    void update(const Player &player) {
        const auto now = memory::read<uint32_t>(menu::addresses::gameTime.get());
        if (!sleepBullets || !player || !isWatching_ || now < seenUntil_) {
            isWatching_ = sleepBullets && player;
            seenUntil_ = now;
            return;
        }
        /* As long as the time stands still, the same hits would count again and again. */
        if (now == seenUntil_) {
            return;
        }
        const uintptr_t shooter = player.object();
        for (const uintptr_t object : EntityList(EntityKind::Person)) {
            if (object != shooter && wasShotBy(object, shooter)) {
                knockOut(Entity::of(object).asPerson());
            }
        }
        seenUntil_ = now;
    }

    void forget() { isWatching_ = false; }

  private:
    /* What the game remembers of a hit. */
    struct Hit {
        uint8_t unknown[8];
        uintptr_t attacker;
        uint8_t unknown2[8];
        uint32_t mode;
        uint32_t weapon;
        uint8_t unknown3[0x10];
        uint32_t time;
        uint8_t unknown4[0x24];
    };
    static_assert(sizeof(Hit) == 0x58);

    /* Since the last frame. */
    [[nodiscard]] bool wasShotBy(uintptr_t object, uintptr_t shooter) const {
        constexpr int32_t mostHits = 10;
        const uintptr_t history = dataOf(object, menu::addresses::damageHistory);
        const uintptr_t hits = history ? memory::readPointer(history + menu::values::damageHits.get()) : 0;
        const auto count = hits ? memory::read<int32_t>(hits + menu::values::damageHitCount.get()) : 0;
        for (int32_t i = 0; i < count && i < mostHits; i++) {
            const auto hit = memory::read<Hit>(hits + (static_cast<uintptr_t>(i) * sizeof(Hit)));
            if (hit.attacker == shooter && hit.time >= seenUntil_ && isBullet(hit)) {
                return true;
            }
        }
        return false;
    }

    static bool isBullet(const Hit &hit) {
        auto *const kindOf =
            menu::addresses::damageKind
                .function<uint32_t(uint32_t mode, uint32_t weapon, uint32_t otherwise, uint32_t flags)>();
        const uint32_t kind = kindOf ? kindOf(hit.mode, hit.weapon, 0, 0) : 0;
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const uint32_t bullet : bulletKinds) {
            if (kind == bullet) {
                return true;
            }
        }
        return false;
    }

    /* Not forever, so that nobody is left lying around after the switch is off. */
    static void knockOut(const Person &person) {
        constexpr int32_t extraTime = 5 * 60 * 1000; /* milliseconds, after the 45 to 55 seconds of the game */
        constexpr bool forever = false;
        const bool isAsleep = (menu::natives::pedIsKnockedOut.call<uint32_t>(person) & 1U) != 0;
        if (person && person.isAlive() && !person.isAnimal() && !isAsleep) {
            menu::natives::pedKnockOut.call(person, extraTime, forever);
        }
    }

    uint32_t seenUntil_ = 0; /* in the time of the game */
    bool isWatching_ = false;
};

HarmlessShooter shooter;
SleepGiver sleepGiver;

constexpr Setting settings[] = {
    {"sleep_bullets", sleepBullets, false},
};

} // namespace

const Feature sleepBulletsFeature = {
    .settings = settings,
    .init =
        [] {
            shooter.forget();
            sleepGiver.forget();
        },
    .frame =
        [] {
            const Player player = Player::current();
            shooter.update(player);
            sleepGiver.update(player);
        },
};
