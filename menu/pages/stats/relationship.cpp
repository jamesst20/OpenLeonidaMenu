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

  private:
    static constexpr uintptr_t maxPlace = 0x188;
    static constexpr uintptr_t minPlace = 0x18c;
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

/* The tier follows the points a moment later. */
bool isSettling;
uint32_t changedAt;

void setPoints() {
    const GameRelationship game;
    if (!game) {
        showHelp("The game has no relationship to change yet.");
        return;
    }
    game.setPoints(relationship::points);
    isSettling = true;
    changedAt = frameNumber();
}

void settle() {
    constexpr uint32_t settleFrames = 10;
    if (frameNumber() - changedAt < settleFrames) {
        return;
    }
    isSettling = false;
    if (const GameRelationship game; game) {
        game.setTier(relationship::tier);
    }
}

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

void update() {
    constexpr uint32_t refreshFrames = 30;
    if (isSettling) {
        settle();
    } else if (isMenuOpen() && frameNumber() % refreshFrames == 0 && menu::natives::relationshipPoints.isKnown()) {
        points = static_cast<int32_t>(menu::natives::relationshipPoints.call<float>() + 0.5F);
        tier = tierOf(points);
    }
}

} // namespace relationship
