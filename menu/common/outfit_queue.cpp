#include "common/outfit_queue.hpp"

#include "self/outfits.hpp"

using namespace ol;

namespace {

/* The names for missions end in "00" or in three digits. */
constexpr bool isForMission(const char *name) {
    int32_t length = 0;
    int32_t digits = 0;
    for (; name[length] != '\0'; length++) {
        digits = name[length] >= '0' && name[length] <= '9' ? digits + 1 : 0;
    }
    return digits >= 3 || (digits == 2 && name[length - 2] == '0' && name[length - 1] == '0');
}
static_assert(isForMission("Breakfast Run 010") && isForMission("Advanced Skunk Apeonomics 00"));
static_assert(!isForMission("Outfit 02") && !isForMission("Accomplice"));

/* Any of the everyday clothes that the game has for a model, or 0. */
uint32_t randomVariant(uint64_t model) {
    uint32_t chosen = 0;
    int32_t found = 0;
    for (const OutfitName &name : outfitNames) {
        if (!isForMission(name.name) && Outfit::exists(model, name.variant) && randomBelow(++found) == 0) {
            chosen = name.variant;
        }
    }
    return chosen;
}

} // namespace

bool isEverydayOutfit(const char *name) {
    return !isForMission(name);
}

void OutfitQueue::update() {
    constexpr uint32_t mostFrames = 300;
    if (!loading_) {
        startNext();
        return;
    }
    if (loading_.isLoaded()) {
        if (person_ && person_.isAlive()) {
            person_.wear(loading_);
        }
    } else if (frameNumber() - since_ < mostFrames) {
        return;
    }
    loading_.release();
    loading_ = {};
}

void OutfitQueue::startNext() {
    if (waiting_.isEmpty()) {
        return;
    }
    const Order order = waiting_[0];
    waiting_.remove(0);
    person_ = order.person;
    since_ = frameNumber();
    if (!person_) {
        return;
    }
    if (order.outfit) {
        order.outfit.load();
        loading_ = order.outfit;
        return;
    }
    const uint32_t variant = order.variant == anyVariant ? randomVariant(person_.model()) : order.variant;
    if (variant != 0 && Outfit::exists(person_.model(), variant)) {
        loading_ = Outfit::startLoading(person_.model(), variant);
    } else if (!order.isQuiet) {
        showProblem("There are no other clothes for this one.");
    }
}
