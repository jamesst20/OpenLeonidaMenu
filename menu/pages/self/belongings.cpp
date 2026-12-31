#include "self/belongings.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

struct Plate {
    float left = 0.0F;
    float most = 0.0F;
};

Plate plateOf(const Person &person, int32_t place) {
    constexpr uintptr_t platesInPart = 0x20;
    constexpr uintptr_t firstPlate = 0x188;
    constexpr uintptr_t plateSize = 0x18;
    if (!menu::addresses::personPlates.isKnown() || !person) {
        return {};
    }
    const uintptr_t part = dataOf(person, menu::addresses::personPlates);
    const uintptr_t plates = part ? memory::readPointer(part + platesInPart) : 0;
    return plates ? memory::read<Plate>(plates + firstPlate + (static_cast<uintptr_t>(place) * plateSize)) : Plate();
}

} // namespace

Belongings Belongings::of(const Person &person) {
    Belongings found;
    const int32_t most = person.maxHealth();
    found.health_ = most > 0 ? static_cast<float>(person.health()) / static_cast<float>(most) : 0.0F;
    for (int32_t i = 0; i < plateCount; i++) {
        List<float>(found.armour_)[i] = plateOf(person, i).left;
    }
    return found;
}

void Belongings::giveArmourTo(const Person &person) const {
    for (int32_t i = 0; i < plateCount; i++) {
        const Plate plate = plateOf(person, i);
        const float before = List<const float>(armour_)[i];
        const float wanted = before < plate.most ? before : plate.most;
        if (wanted > plate.left) {
            natives::pedSetArmour.call(person, wanted, i);
        }
    }
}

void Belongings::giveHealthTo(const Person &person) const {
    const auto points = static_cast<int32_t>(health_ * static_cast<float>(person.maxHealth()));
    if (points > 0) {
        person.setHealth(points);
    }
}
