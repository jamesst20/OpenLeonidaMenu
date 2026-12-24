#include "misc/wireframe.hpp"

using namespace ol;

namespace {

enum class Fill : uint8_t { Lines = 2, Solid = 3 };

/* How triangles are drawn. The game keeps every way it uses, and refers to it by its number. */
struct RasterState {
    Fill fill;
    uint8_t others[15];
};

constexpr uintptr_t pointersField = 0x10;
constexpr uintptr_t statesField = 0x36c;

RasterState stateAt(uint8_t number) {
    return memory::read<RasterState>(menu::addresses::rasterStates.get() + statesField +
                                     (number * sizeof(RasterState)));
}

bool isMade(uint8_t number) {
    return memory::readPointer(menu::addresses::rasterStates.get() + pointersField + (number * sizeof(uintptr_t))) != 0;
}

/* Draws the world with this fill, in the way that is the same in everything else. */
void setFill(Fill fill) {
    constexpr uint8_t mostStates = 32;
    const uintptr_t selected = menu::addresses::worldRasterState.get();
    RasterState wanted = stateAt(memory::read<uint8_t>(selected));
    if (wanted.fill == fill || (wanted.fill != Fill::Lines && wanted.fill != Fill::Solid)) {
        return;
    }
    wanted.fill = fill;
    for (uint8_t i = 0; i < mostStates && isMade(i); i++) {
        const RasterState state = stateAt(i);
        if (sameBytes(&state, &wanted, sizeof wanted)) {
            memory::write<uint8_t>(selected, i);
            return;
        }
    }
}

/* Also when it is off, because it may still be on from when the menu was loaded before. */
void frame() {
    if (areKnown(wireframeNeeds)) {
        setFill(wireframe ? Fill::Lines : Fill::Solid);
    }
}

} // namespace

bool wireframe;

const Feature wireframeFeature = {.frame = frame};
