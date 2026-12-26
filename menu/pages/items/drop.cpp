#include "items/item_pickups.hpp"

using namespace ol;

int32_t pickupWay;
const char *const pickupWayNames[] = {"A: model only", "B: with the item", "C: item in the other place", nullptr};

namespace {

/* One at a time: its model must be loaded first. */
class Dropper {
  public:
    void start(const ItemPickup &pickup) {
        if (task_) {
            showHelp("Wait for the last one to appear.");
            return;
        }
        next_ = pickup;
        checks_ = 0;
        requestModel(next_.model);
        task_ = Scheduler::every({.frames = 5}, [] { dropper.step(); });
    }

  private:
    void step() {
        constexpr int32_t mostChecks = 60; /* about 10 seconds at 30 FPS */
        const bool isLoaded = isModelLoaded(next_.model);
        if (!isLoaded && ++checks_ < mostChecks) {
            return;
        }
        task_.cancel();
        if (!isLoaded) {
            showHelp("The game could not load it. Try again.");
        } else {
            create();
        }
        releaseModel(next_.model);
    }

    void create() const {
        constexpr float ahead = 1.8F; /* metres, so that it is not picked up at once */
        constexpr float above = 0.4F;
        constexpr int32_t usualPlacement = 0;
        constexpr int32_t amount = 1;
        constexpr float noTime = 0.0F;
        const Player player = Player::current();
        const Vec3 place = alongGround(player.position(), player.forward().horizontal().normalized() * ahead);
        const uint32_t last = pickupWay == 1 ? next_.item : 0;
        const uint32_t middle = pickupWay == 2 ? next_.item : 0;
        const auto made = menu::natives::pickupCreate.call<Handle>(next_.pickup, place + Vec3{.z = above}, usualPlacement,
                                                                   amount, false, next_.model, middle, noTime, Vec3{},
                                                                   last);
        showHelp(made ? "It is in front of you. Pick it up and check your backpack." : "The game refused this pickup.");
    }

    static Dropper dropper;
    Task task_;
    ItemPickup next_;
    int32_t checks_ = 0;

  public:
    static Dropper &one() { return dropper; }
};

constinit Dropper Dropper::dropper;

const ItemPickup *find(uint32_t item) {
    for (const ItemPickup &each : itemPickups) {
        if (each.item == item) {
            return &each;
        }
    }
    return nullptr;
}

} // namespace

void dropItem(uint32_t item) {
    if (const ItemPickup *const pickup = find(item)) {
        Dropper::one().start(*pickup);
    } else {
        showHelp("The game has no object for this one.");
    }
}
