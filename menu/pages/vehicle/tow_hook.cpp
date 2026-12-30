#include "vehicle/tow_hook.hpp"

using namespace ol;

bool holdsTow;

namespace {

/* A value of the game that the menu holds, and gives back as it was unless the game has changed it since. */
template <typename T> class HeldValue {
  public:
    constexpr HeldValue(uintptr_t place, const T &wanted) : place_(place), wanted_(wanted) {}

    void hold(uintptr_t data) {
        const T now = memory::read<T>(data + place_);
        if (now != wanted_) {
            before_ = now;
            isHeld_ = memory::write<T>(data + place_, wanted_);
        }
    }

    void release(uintptr_t data) {
        if (isHeld_ && memory::read<T>(data + place_) == wanted_) {
            memory::write<T>(data + place_, before_);
        }
        isHeld_ = false;
    }

    /* For what is gone. */
    void forget() { isHeld_ = false; }

  private:
    uintptr_t place_;
    T wanted_;
    T before_ = {};
    bool isHeld_ = false;
};

/* The game lets go of a trailer that tips over, unless one of its missions put it there. */
HeldValue<uint8_t> trailerStays(Towing::trailerStays, 1);

/* The game lets go of what hangs on a hook after an impact, near an explosion, and when it swings too far. */
HeldValue<uint8_t> impactFrees(0x122, 0);
HeldValue<uint8_t> staysInExplosions(0x123, 1);
HeldValue<float> farthestSwing(0xb8, 0.0F); /* 0 for any */

Vehicle holder;
Towing held;

void release() {
    const Towing now = Towing::of(holder);
    if (held.hitch && held.hitch == now.hitch) {
        trailerStays.release(held.hitch);
    }
    if (held.hook && held.hook == now.hook) {
        impactFrees.release(held.hook);
        staysInExplosions.release(held.hook);
        farthestSwing.release(held.hook);
    }
    trailerStays.forget();
    impactFrees.forget();
    staysInExplosions.forget();
    farthestSwing.forget();
    holder = {};
    held = {};
}

void frame() {
    constexpr float highestOnGround = 4.0F; /* metres, also for a truck on its side */
    /* A teleport unhooks the trailer, and gives the hitch back as it was. */
    if (Player::isTeleporting()) {
        return;
    }
    const Vehicle vehicle = holdsTow ? Player::current().vehicle() : Vehicle();
    const Towing gear = Towing::of(vehicle);
    if (holder.handle() && (holder != vehicle || held != gear)) {
        release();
    }
    if (!vehicle) {
        return;
    }
    holder = vehicle;
    held = gear;
    if (gear.hitch) {
        /* In the air the value pins the trailer where it is, and the vehicle hangs from it. */
        if (vehicle.height() < highestOnGround) {
            trailerStays.hold(gear.hitch);
        } else {
            trailerStays.release(gear.hitch);
        }
    }
    if (gear.hook) {
        impactFrees.hold(gear.hook);
        staysInExplosions.hold(gear.hook);
        farthestSwing.hold(gear.hook);
    }
}

constexpr Setting settings[] = {{"tow_hook_holds", holdsTow, false}};

} // namespace

const Feature towHookFeature = {.settings = settings, .frame = frame};
