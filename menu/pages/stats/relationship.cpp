#include "stats/relationship.hpp"

using namespace ol;

namespace {

struct Tier {
    int32_t start;  /* in points */
    int32_t points; /* for who chooses it */
};

constexpr Tier tiers[] = {
    {.start = 0, .points = 10},
    {.start = 21, .points = 40},
    {.start = 61, .points = 73},
    {.start = 86, .points = 100},
};

int32_t tierOf(int32_t points) {
    int32_t tier = 0;
    while (tier + 1 < count(tiers) && points >= tiers[tier + 1].start) {
        tier++;
    }
    return tier;
}

/* What the game keeps about it. The story keeps the points between two limits, and sometimes does not let them change
 * at all. */
class GameRelationship {
  public:
    explicit operator bool() const { return object_ != 0; }

    [[nodiscard]] bool isStoryBlocked() const { return memory::read<uint8_t>(object_ + disabledPlace) != 0; }

    void setPoints(int32_t points) const {
        const auto max = memory::read<int32_t>(object_ + maxPlace);
        const auto min = memory::read<int32_t>(object_ + minPlace);
        const bool isOutside = points > max || points < min;
        if (isOutside) {
            setLimits(relationship::pointRange.min, relationship::pointRange.max);
        }
        callUnlocked(menu::natives::relationshipSetPoints, points);
        if (isOutside) {
            setLimits(min, max);
        }
    }

    void setTier(int32_t tier) const { callUnlocked(menu::natives::relationshipSetTier, tier); }

    void nudgeIntimacy() const {
        constexpr uint32_t gainEvent = 0xf756ec32;
        constexpr uint32_t gainSource = 0x867fb4d5;
        const auto locked = memory::read<uint8_t>(object_ + lockedPlace);
        const auto max = memory::read<int32_t>(object_ + maxPlace);
        memory::write<uint8_t>(object_ + lockedPlace, 0);
        memory::write<int32_t>(object_ + maxPlace, relationship::pointRange.max);
        menu::natives::relationshipGain.call(gainEvent, gainSource);
        memory::write<uint8_t>(object_ + lockedPlace, locked);
        memory::write<int32_t>(object_ + maxPlace, max);
    }

  private:
    static constexpr uintptr_t maxPlace = 0x188;
    static constexpr uintptr_t minPlace = 0x18c;
    static constexpr uintptr_t disabledPlace = 0x190;
    static constexpr uintptr_t lockedPlace = 0x191;

    static void setLimits(int32_t min, int32_t max) {
        menu::natives::relationshipSetMax.call(max, 0);
        menu::natives::relationshipSetMin.call(min, 0);
    }

    void callUnlocked(const NativeId &native, int32_t value) const {
        const auto locked = memory::read<uint8_t>(object_ + lockedPlace);
        memory::write<uint8_t>(object_ + lockedPlace, 0);
        native.call(value, 0);
        memory::write<uint8_t>(object_ + lockedPlace, locked);
    }

    uintptr_t object_ = memory::readPointer(menu::addresses::relationship.get());
};

void setTier() {
    if (const GameRelationship game; game) {
        game.setTier(relationship::tier);
    }
}

/* The tier follows the points a moment later. */
Task settling;

void setPoints() {
    const GameRelationship game;
    if (!game) {
        showProblem("The game has no relationship to change yet.");
        return;
    }
    game.setPoints(relationship::points);
    settling.cancel();
    settling = Scheduler::later({.frames = 10}, setTier);
}

/* Prepares the home route and nudges the game's intimacy gain once Jason and Lucia are together. */
class IntimacyHelper {
  public:
    [[nodiscard]] static Vec3 findHome() {
        constexpr uint32_t storyClosed = 23145915;
        constexpr uint32_t homeKind = 0xa695cd84;
        const GameRelationship game;
        const Player player = Player::current();
        if (!game || game.isStoryBlocked() || !player || menu::natives::conditionActive.call<bool>(storyClosed)) {
            return {};
        }
        const auto blip =
            menu::natives::locationClosest.call<uint32_t>(player.position(), __builtin_huge_valf(), homeKind, 1);
        return blip != 0 ? menu::natives::locationPlace.call<Vec3>(blip, 0) : Vec3{};
    }

    void start() {
        cancel();
        const Vec3 home = findHome();
        if (home.x == 0.0F && home.y == 0.0F) {
            showProblem("The story does not allow this right now.");
            return;
        }
        const Player player = Player::current();
        const auto partner = menu::natives::partnerPed.call<Person>();
        soberBoth(player, partner);
        clearCooldowns();
        raiseIfLow();
        menu::natives::setWaypoint.call(home.x, home.y, home.z, 0);

        if (isTogether(player, partner, home)) {
            nudgesLeft_ = 2;
            scheduleNudge();
            showHelp("A route home is on the map. Head back together and talk to your partner until "
                     "~BLIP_EMOJI_INTIMACY_ACTION_01_STATIC~ appears.");
        } else {
            watchTicksLeft_ = 300;
            task_ = Scheduler::every({.seconds = 1.0F}, [this] { watchForPartner(); });
            showHelp("A route home is on the map. Call or meet your partner first, then head back together.");
        }
    }

    void cancel() {
        task_.cancel();
        nudgesLeft_ = 0;
        watchTicksLeft_ = 0;
    }

  private:
    static constexpr uint32_t hangoutStatMode = 0x99b527cc;

    static void soberBoth(const Player &player, const Person &partner) {
        menu::natives::pedClearDrunk.call(player);
        if (partner) {
            menu::natives::pedClearDrunk.call(partner);
        }
    }

    static void clearCooldowns() {
        constexpr uint32_t cooldowns[] = {0x710bcfe7, 0xf2e0c313, 0x0ddbb4f5, 0x954f931d};
        for (const uint32_t condition : cooldowns) {
            if (menu::natives::conditionActive.call<bool>(condition)) {
                menu::natives::conditionClear.call(condition);
            }
        }
    }

    static void raiseIfLow() {
        if (menu::natives::relationshipState.call<int32_t>() <= 1) {
            relationship::points = relationship::pointRange.max;
            relationship::tier = tierOf(relationship::points);
            setPoints();
        }
    }

    static bool isTogether(const Player &player, const Person &partner, const Vec3 &home) {
        constexpr float nearPartner = 35.0F; /* metres */
        constexpr float nearHome = 80.0F;    /* metres */
        if (menu::natives::statModeActive.call<bool>(hangoutStatMode)) {
            return true;
        }
        const Vec3 place = player.position();
        return partner && (place - partner.position()).horizontalLength() <= nearPartner &&
               (place - home).horizontalLength() <= nearHome;
    }

    void scheduleNudge() {
        task_ = Scheduler::later({.seconds = 1.0F}, [this] {
            if (const GameRelationship game; game) {
                game.nudgeIntimacy();
            }
            if (--nudgesLeft_ > 0) {
                scheduleNudge();
            }
        });
    }

    void watchForPartner() {
        if (menu::natives::statModeActive.call<bool>(hangoutStatMode)) {
            start();
        } else if (--watchTicksLeft_ <= 0) {
            cancel();
        }
    }

    Task task_;
    int32_t nudgesLeft_ = 0;
    int32_t watchTicksLeft_ = 0;
};

IntimacyHelper intimacy;

} // namespace

namespace relationship {

int32_t points;
int32_t tier;

const char *const tierNames[] = {
    "Running on Empty", "Partners in Crime", "Crazy in Love", "Hot Together", nullptr,
};
static_assert(count(tierNames) == count(tiers) + 1, "one name for each tier");

const Icon tierIcons[] = {
    {.texture = icons::arrowDown},
    {.texture = icons::people},
    {.texture = icons::heart},
    {.texture = icons::lettersJl},
};
static_assert(count(tierIcons) == count(tiers), "one icon for each tier");

void changePoints() {
    tier = tierOf(points);
    setPoints();
}

void changeTier() {
    points = tiers[tier].points;
    setPoints();
}

void askIntimacyReady() {
    const Vec3 home = IntimacyHelper::findHome();
    if (home.x == 0.0F && home.y == 0.0F) {
        showProblem("The story does not allow this right now.");
        return;
    }
    ask("Make intimacy ready?",
        "This clears story cooldowns, may raise the relationship to its maximum, sobers both characters and sets a "
        "route home.",
        [] { intimacy.start(); });
}

void update() {
    constexpr uint32_t refreshFrames = 30;
    if (!settling && isMenuOpen() && frameNumber() % refreshFrames == 0 &&
        menu::natives::relationshipPoints.isKnown()) {
        points = static_cast<int32_t>(menu::natives::relationshipPoints.call<float>() + 0.5F);
        tier = tierOf(points);
    }
}

void reset() {
    settling.cancel();
    intimacy.cancel();
}

} // namespace relationship
