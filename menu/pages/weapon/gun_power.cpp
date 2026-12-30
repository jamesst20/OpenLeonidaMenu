#include "weapon/gun_power.hpp"

using namespace ol;

namespace {

uintptr_t pointerIn(uintptr_t object, uintptr_t place) {
    return object ? memory::readPointer(object + place) : 0;
}

/* Where the game keeps what it knows about a weapon. */
class GunData {
  public:
    explicit GunData(Weapon weapon) {
        constexpr uintptr_t itemPlace = 0x10;
        auto *const find = menu::addresses::weaponFind.function<uintptr_t(Weapon weapon)>();
        const uintptr_t asset = find ? find(weapon) : 0;
        item_ = pointerIn(asset, itemPlace);
        kind_ = pointerIn(asset, menu::values::weaponKind.get());
        data_ = pointerIn(kind_, menu::values::weaponKindData.get());
    }

    explicit operator bool() const { return item_ && data_; }

    [[nodiscard]] uintptr_t kind() const { return kind_; }
    [[nodiscard]] uintptr_t data() const { return data_; }
    [[nodiscard]] uintptr_t item() const { return item_; }

    /* Some are with the weapon, and others with its item. */
    template <typename T> [[nodiscard]] T get(Statistic statistic, T otherwise) const {
        const Statistics ofItem(item_ + 0x74, item_ + 0x78);
        const Statistics ofWeapon(data_ + 0x434, data_ + 0x438);
        return ofWeapon.get(statistic, ofItem.get(statistic, otherwise));
    }

    /* What the trigger does first: a gun may have others, such as bursts. */
    [[nodiscard]] uintptr_t firstMode() const {
        constexpr uintptr_t modeList = 0x108;
        constexpr uintptr_t modeCount = 0x110;
        return memory::read<uint16_t>(kind_ + modeCount) > 0 ? pointerIn(pointerIn(kind_, modeList), 0) : 0;
    }

  private:
    uintptr_t item_ = 0;
    uintptr_t kind_ = 0;
    uintptr_t data_ = 0;
};

/* How many of its pellets the game expects to hit. */
int32_t hitsOf(uintptr_t mode) {
    constexpr uintptr_t ammoPlace = 0x30;
    constexpr uintptr_t ammoDataPlace = 0x10;
    constexpr uintptr_t pelletsPlace = 0x4c;
    const uintptr_t ammo = pointerIn(pointerIn(mode, ammoPlace), ammoDataPlace);
    const int32_t pellets = ammo ? memory::read<int32_t>(ammo + pelletsPlace) : 1;
    return pellets > 1 ? ((pellets - 1) / 2) + 1 : 1;
}

/* A bullet loses its power in steps, and flies no further than `reach`. */
float rangeOf(const GunData &gun, uintptr_t mode) {
    constexpr uintptr_t scalePlace = 0x24;
    constexpr uintptr_t usualLossPlace = 0x80;
    constexpr uintptr_t lossPlace = 0x58;
    constexpr uintptr_t lossDataPlace = 0x10;
    constexpr uintptr_t stepList = 0x10;
    constexpr uintptr_t stepCount = 0x18;
    constexpr uintptr_t reachPlace = 0x1a4;
    constexpr int32_t mostSteps = 16;
    constexpr float longest = 300.0F; /* metres */
    struct Step {
        float from; /* metres */
        float left;
    };

    const uintptr_t own = pointerIn(mode, lossPlace);
    const uintptr_t loss = pointerIn(own ? own : pointerIn(gun.kind(), usualLossPlace), lossDataPlace);
    const uintptr_t steps = pointerIn(loss, stepList);
    const int32_t used = steps ? memory::read<uint16_t>(loss + stepCount) : 0;
    const float scale = memory::read<float>(gun.kind() + scalePlace) * gun.get(Statistic::RangeFactor, 1.0F);
    const float end = clamp(memory::read<float>(gun.data() + reachPlace), 0.0F, longest);
    float sum = 0.0F;
    float from = 0.0F;
    float left = 1.0F;
    for (int32_t i = 0; i < used && i < mostSteps; i++) {
        const auto step = memory::read<Step>(steps + (static_cast<uintptr_t>(i) * sizeof(Step)));
        const float next = clamp(step.from * scale, from, end);
        sum += left * (next - from);
        from = next;
        left = clamp(step.left, 0.0F, 1.0F); /* one gun hits harder up close, which says nothing about its range */
    }
    return (sum + (left * (end - from))) / longest;
}

/* Each shot moves the aim a part of the way to its worst. */
float stabilityOf(const GunData &gun) {
    constexpr uintptr_t aimPlace = 0x60;
    constexpr uintptr_t shakePlace = 0x58;
    constexpr float mostShots = 6.0F; /* a bit more than the steadiest gun has */
    const uintptr_t aim = pointerIn(gun.kind(), aimPlace);
    const float shake = aim ? memory::read<float>(aim + shakePlace) : 0.0F;
    return shake > 0.0F ? clamp(1.0F / shake / mostShots, 0.0F, 1.0F) : 0.0F;
}

} // namespace

GunPower GunPower::of(Weapon weapon) {
    constexpr uintptr_t shotPlace = 0x10;
    constexpr uintptr_t shotDamage = 0x18;
    constexpr uintptr_t shotKind = 0x1c;
    constexpr uint32_t bullets = 4;

    const GunData gun(weapon);
    const uintptr_t mode = gun ? gun.firstMode() : 0;
    const uintptr_t shot = pointerIn(mode, shotPlace);
    if (!shot || memory::read<uint32_t>(shot + shotKind) != bullets) {
        return {};
    }
    const float factor = gun.get(Statistic::DamageFactor, 1.0F);
    return {
        .damage = memory::read<float>(shot + shotDamage) * static_cast<float>(hitsOf(mode)) * factor,
        .range = rangeOf(gun, mode),
        .stability = stabilityOf(gun),
        .weight = gun.get(Statistic::Weight, 0.0F),
    };
}

int32_t roundsOf(Weapon weapon) {
    constexpr uintptr_t partCount = 0x50;
    constexpr uintptr_t partList = 0x58;
    constexpr uint32_t mostParts = 256;
    const GunData gun(weapon);
    if (!gun) {
        return 0;
    }
    if (const auto fixed = gun.get<int32_t>(Statistic::Rounds, 0); fixed > 0) {
        return fixed;
    }
    /* The first magazine that fits is the usual one. */
    const uintptr_t parts = pointerIn(gun.item(), partList);
    const uint32_t used = parts ? memory::read<uint32_t>(gun.item() + partCount) : 0;
    for (uint32_t i = 0; i < used && i < mostParts; i++) {
        const auto id = memory::read<uint32_t>(parts + (i * sizeof(uint32_t)));
        if (const int32_t rounds = roundsIn({.id = id}); rounds > 0) {
            return rounds;
        }
    }
    return 0;
}
