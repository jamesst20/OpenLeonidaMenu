#include "common/shapes.hpp"

using namespace ol;

namespace {

/* A person has a list of components, and a table that leads from the number of a kind to its place in that list. */
constexpr uintptr_t personComponents = 0xd8;
constexpr uintptr_t componentList = 0x10;
constexpr uintptr_t componentPlaces = 0xc0;
constexpr uint8_t noComponent = 0xff;

constexpr uintptr_t shapeNames = 0x20;
constexpr uintptr_t shapeCount = 0x50;
constexpr uintptr_t shapeValues = 0x68;
constexpr uint32_t mostShapes = 0x1000;
constexpr uint32_t kindShape = 0x2deefadd;

struct ShapeName {
    uint32_t name;
    uint32_t kind;
    uint16_t unused;
    uint16_t place; /* among the values */
};

} // namespace

BodyShapes::BodyShapes(const Person &person) {
    const uintptr_t object = person.object();
    const uintptr_t components = object ? memory::readPointer(object + personComponents) : 0;
    if (components == 0 || !menu::addresses::personShapes.isKnown()) {
        return;
    }
    const auto number = memory::read<uint8_t>(menu::addresses::personShapes.get());
    const auto place = memory::read<uint8_t>(components + componentPlaces + number);
    if (place != noComponent) {
        address_ = memory::readPointer(components + componentList + (place * sizeof(uintptr_t)));
    }
}

bool BodyShapes::get(uint32_t name, float &out) const {
    const uintptr_t names = memory::readPointer(address_ + shapeNames);
    const uintptr_t values = memory::readPointer(address_ + shapeValues);
    const auto count = memory::read<uint32_t>(address_ + shapeCount);
    if (names == 0 || values == 0 || count > mostShapes) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        const auto shape = memory::read<ShapeName>(names + (i * sizeof(ShapeName)));
        if (shape.name == name && shape.kind == kindShape) {
            return memory::readBytes(values + (shape.place * sizeof out), &out, sizeof out);
        }
    }
    return false;
}

void BodyShapes::set(uint32_t name, float value) const {
    using Set = void(uintptr_t shapes, uint32_t name, float value);
    if (Set *set = menu::addresses::shapeSet.function<Set>()) {
        set(address_, name, value);
    }
}
