#include "common/arrow.hpp"

#include "common/entity_box.hpp"
#include "common/fixed_list.hpp"

using namespace ol;

namespace {

/* What the game takes for a shape in the world. */
struct Marker {
    Vec3 place;
    Vec3 direction;
    Vec3 turn; /* radians */
    Vec3 size; /* metres */
    Vec3 unknown;
    uint32_t shape = 0;
    uint32_t color = 0; /* red in the lowest byte, how solid it is in the highest */
    uint64_t unknown2 = 0;
    uint32_t noPicture[2] = {0x3fffff, 0xffffffff};
    bool bounces = false;
    bool spins = false;
    bool facesCamera = false;
};

static_assert(offsetof(Marker, shape) == 0x50, "a marker must match the game");
static_assert(offsetof(Marker, noPicture) == 0x60, "a marker must match the game");
static_assert(offsetof(Marker, facesCamera) == 0x6a, "a marker must match the game");

constexpr uint32_t arrowShape = 0x0c5b4035; /* points up */

uint32_t markerColor(uint32_t color) {
    constexpr uint32_t opacity = 230;
    return (opacity << 24U) | ((color & 0xFFU) << 16U) | (color & 0xFF00U) | (color >> 16U);
}

/* The middle of the top of the box around it, however it is turned. */
Vec3 topOf(const Entity &entity) {
    const auto [min, max] = propBounds(entity);
    Vec3 top = objectPosition(entity.object());
    const auto addSide = [&top](const Vec3 &side, float from, float to) {
        top += side * ((from + to) * 0.5F);
        top.z += __builtin_fabsf(side.z) * (to - from) * 0.5F;
    };
    addSide(entity.right(), min.x, max.x);
    addSide(entity.forward(), min.y, max.y);
    addSide(upOf(entity), min.z, max.z);
    return top;
}

struct Raised {
    Entity entity;
    float height = 0.0F;
};

FixedList<Raised, 32> raised;

/* Who sits in a vehicle has the arrow above its roof. */
Vec3 placeAbove(const Entity &entity) {
    Vec3 top = topOf(entity);
    const Person person = entity.asPerson();
    if (const Vehicle vehicle = person ? person.vehicle() : Vehicle()) {
        const float roof = topOf(vehicle).z;
        top.z = roof > top.z ? roof : top.z;
    }
    for (const Raised &each : raised) {
        if (each.entity == entity && each.height > top.z) {
            top.z = each.height;
        }
    }
    return top;
}

/* From some distance on it grows, so that it does not look smaller any more. */
float sizeAt(const Vec3 &place) {
    constexpr float normalSize = 0.45F;  /* metres */
    constexpr float growsBeyond = 25.0F; /* metres */
    const float distance = place.distance(Player::current().position());
    return distance > growsBeyond ? normalSize * distance / growsBeyond : normalSize;
}

} // namespace

void raiseArrow(const Entity &entity, float height) {
    raised.add({.entity = entity, .height = height});
}

void lowerArrows() {
    raised.clear();
}

void showArrow(const Entity &entity, Arrow arrow) {
    constexpr uint32_t white = 0xFFFFFF;
    auto *const show = menu::addresses::markerShow.function<void(const Marker *marker)>();
    if (!show || !entity) {
        return;
    }
    const Vec3 top = placeAbove(entity);
    const float size = sizeAt(top);
    const Marker marker = {
        .place = top + Vec3{.z = size},
        .turn = {.x = pi},
        .size = {.x = size, .y = size, .z = size},
        .shape = arrowShape,
        .color = markerColor(arrow == Arrow::Chosen ? colorOf(config.theme, ColoredPart::Controls) : white),
        .bounces = true,
        .spins = true,
    };
    show(&marker);
}
