#include "weapon/quiet_explosions.hpp"

using namespace ol;

bool noExplosionEffects;
bool noExplosionShake;

namespace {

/* A number that each kind of explosion has, and that is 0 while the switch is on. */
class ClearedField {
  public:
    constexpr ClearedField(const bool &on, ValueId field) : on_(on), field_(field) {}

    void update() {
        constexpr uint32_t repeatFrames = 30;
        const bool isRepeat = on_ && frameNumber() % repeatFrames == 0;
        if (on_ == applied_ && !isRepeat) {
            return;
        }
        const uintptr_t kinds = menu::addresses::explosionKinds.get();
        const uintptr_t table = memory::readPointer(kinds);
        const uint32_t size = table ? memory::read<uint16_t>(kinds + sizeof(uintptr_t)) : 0;
        if (table != table_) {
            table_ = table;
            for (uint32_t &own : own_) {
                own = 0;
            }
        }
        for (uint32_t i = 0; i < size && i < mostKinds; i++) {
            change(table + (i * menu::values::explosionSize.get()) + field_.get(), own_[i]);
        }
        applied_ = on_;
    }

  private:
    static constexpr uint32_t mostKinds = 80;

    /* The game may load them again, and then this is not 0 any more. */
    void change(uintptr_t place, uint32_t &own) const {
        const auto now = memory::read<uint32_t>(place);
        if (on_ && now != 0) {
            own = now;
            memory::write<uint32_t>(place, 0);
        } else if (!on_ && now == 0 && own != 0) {
            memory::write<uint32_t>(place, own);
        }
    }

    const bool &on_;
    ValueId field_;
    bool applied_ = false;
    uintptr_t table_ = 0;
    uint32_t own_[mostKinds] = {}; /* what the game had there */
};

ClearedField fields[] = {
    {noExplosionEffects, menu::values::explosionEffect},
    {noExplosionShake, menu::values::explosionShake},
};

void frame() {
    for (ClearedField &each : fields) {
        each.update();
    }
}

constexpr Setting settings[] = {
    {"no_explosion_effects", noExplosionEffects, false},
    {"no_explosion_shake", noExplosionShake, false},
};

} // namespace

const Feature quietExplosionsFeature = {.settings = settings, .frame = frame};
