#include "world/snow.hpp"

using namespace ol;

bool snowyGround;
int32_t snowfall;

namespace {

/* A number of the game and what we make of it. It is only changed when it is one of the two, so it also goes back when
 * the menu was loaded again in the meantime. */
struct Tuned {
    float usual;
    float ours;

    void set(uintptr_t address, bool on) const {
        if (memory::read<float>(address) == (on ? usual : ours)) {
            memory::write<float>(address, on ? ours : usual);
        }
    }
};

/* --- What falls ------------------------------------------------------------------------------ */

bool isFallingKnown; /* whether nothing of an earlier snowfall is left */

struct Snowfall {
    uint32_t drops; /* the game's name for what falls */
    float amount;
};

constexpr Snowfall snowfalls[] = {
    {.drops = textKeyOf("snow_heavy_drop"), .amount = 10.0F},
    {.drops = textKeyOf("snow_heavy_drop"), .amount = 28.0F},
    {.drops = textKeyOf("blizzard_drop"), .amount = 36.0F},
};
static_assert(count(snowfallNames) == count(snowfalls) + 2, "one name for each, and Natural");

/* What falls instead of what belongs to the weather. Less than 0 leaves it to the weather. */
struct Drops {
    float rain = -1.0F;
    float other = -1.0F;
    float hail = -1.0F;
    float amount = 1.0F;
    float rainBefore = -1.0F; /* the photo mode puts these two back */
    float otherBefore = -1.0F;
    int32_t kind = -1;
};

/* What the game has of each kind of drops. */
struct DropKind {
    uint32_t name;
    uint8_t isLoaded;
    uint8_t unknown[0x5b];
    uintptr_t speeds; /* over the life of a drop */
    uint8_t unknown2[0x1d8];
};
static_assert(sizeof(DropKind) == 0x240, "the size in the game");

/* And what the drawing has. */
struct DrawnKind {
    uint8_t unknown[0x18];
    float nearest; /* meters */
    float appearing;
    uint8_t unknown2[0xf0];
};
static_assert(sizeof(DrawnKind) == 0x110, "the size in the game");

/* The place of a kind in the game's table, or -1 when it is not there or not loaded. */
int32_t findDrops(uint32_t name) {
    constexpr int32_t most = 64;
    const uintptr_t table = memory::readPointer(menu::addresses::dropKinds.get());
    const auto kinds = memory::read<int32_t>(menu::addresses::dropKindCount.get());
    for (int32_t i = 0; table != 0 && i < kinds && i < most; i++) {
        const auto kind = memory::read<DropKind>(table + (sizeof(DropKind) * i));
        if (kind.name == name) {
            return kind.isLoaded == 1 ? i : -1;
        }
    }
    return -1;
}

/* The flakes of the game fall as fast as rain, and those near the camera are not drawn. */
void tuneFlakes(uint32_t name, bool on) {
    constexpr uint64_t speedOffset = 0x10;                   /* the lowest and the highest */
    constexpr Tuned slowest = {.usual = 5.0F, .ours = 0.7F}; /* meters per second */
    constexpr Tuned fastest = {.usual = 6.0F, .ours = 1.3F};
    constexpr Tuned nearest = {.usual = 1.0F, .ours = 0.3F};
    constexpr Tuned appearing = {.usual = 8388608.0F, .ours = 0.4F}; /* one divided by the meters it takes */

    const int32_t kind = findDrops(name);
    if (kind < 0) {
        return;
    }
    const uintptr_t kinds = memory::readPointer(menu::addresses::dropKinds.get());
    const uintptr_t speeds = memory::readPointer(kinds + (sizeof(DropKind) * kind) + offsetof(DropKind, speeds));
    if (speeds != 0) {
        slowest.set(speeds + speedOffset, on);
        fastest.set(speeds + speedOffset + sizeof(float), on);
    }
    if (const uintptr_t drawn = memory::follow(menu::addresses::dropsDrawn.get(), 0x18, sizeof(DrawnKind) * kind)) {
        nearest.set(drawn + offsetof(DrawnKind, nearest), on);
        appearing.set(drawn + offsetof(DrawnKind, appearing), on);
    }
}

void stopFalling() {
    memory::write<Drops>(menu::addresses::drops.get(), Drops{});
    memory::write<float>(menu::addresses::snowLevel.get(), -0.01F); /* by the weather */
    memory::write<float>(menu::addresses::dropsWetness.get(), 1.0F);
    for (const Snowfall &each : snowfalls) {
        tuneFlakes(each.drops, false);
    }
}

void keepFalling() {
    const Snowfall *const fall = snowfall != 0 ? &snowfalls[snowfall - 1] : nullptr;
    const int32_t kind = fall ? findDrops(fall->drops) : -1;
    if (kind < 0) {
        if (!isFallingKnown) {
            stopFalling();
            isFallingKnown = true;
        }
        return;
    }
    isFallingKnown = false;
    tuneFlakes(fall->drops, true);
    /* The flakes in the air change with the kind, so there are none for a frame. */
    const bool isNew = memory::read<Drops>(menu::addresses::drops.get()).kind != kind;
    memory::write<Drops>(menu::addresses::drops.get(), {
                                                           .rain = 0.0F,
                                                           .other = 1.0F,
                                                           .amount = isNew ? 0.0F : fall->amount,
                                                           .kind = kind,
                                                       });
    memory::write<float>(menu::addresses::snowLevel.get(), 1.0F);
    memory::write<float>(menu::addresses::dropsWetness.get(), 0.0F);
}

/* --- On the ground --------------------------------------------------------------------------- */

bool isGroundKnown; /* whether nothing of an earlier snow is left */

enum class Cover : int32_t {
    Sand = 0,
    Snow = 2,
};

/* How the sand or the snow is spread, near and further away. */
struct CoverSettings {
    struct Layer {
        float unknown;
        float scale; /* how much of it there is: scale * something of the place + bias, from 0 to 1 */
        float bias;
        float distance;
        float fade;
        float unknown2;
        float strength;
        float unknown3[6];

        friend bool operator==(const Layer &a, const Layer &b) = default;
    };

    Layer layers[2];

    friend bool operator==(const CoverSettings &a, const CoverSettings &b) = default;
};
static_assert(sizeof(CoverSettings) == 0x68, "the size in the game");

/* The usual snow is only on some places. Ours is everywhere, and as far as the sand. */
CoverSettings snowEverywhere() {
    auto settings = memory::read<CoverSettings>(menu::addresses::groundCoverSnow.get());
    const auto sand = memory::read<CoverSettings>(menu::addresses::groundCoverSand.get());
    for (int32_t i = 0; i < count(settings.layers); i++) {
        CoverSettings::Layer &layer = settings.layers[i];
        layer.scale = 0.0F;
        layer.bias = 0.98F;
        layer.distance = sand.layers[i].distance;
        layer.fade = sand.layers[i].fade;
        layer.strength = 1.0F;
    }
    return settings;
}

void spreadSnow(uintptr_t cover, bool everywhere) {
    const uintptr_t snow = memory::readPointer(cover + menu::values::coverSnowSettings.get());
    const uintptr_t used = snow != 0 ? memory::readPointer(snow + 0x18) : 0;
    if (used == 0) {
        return;
    }
    const auto usual = memory::read<CoverSettings>(menu::addresses::groundCoverSnow.get());
    const CoverSettings ours = snowEverywhere();
    if (memory::read<CoverSettings>(used) == (everywhere ? usual : ours)) {
        memory::write<CoverSettings>(used, everywhere ? ours : usual);
    }
}

void setCover(uintptr_t cover, Cover kind) {
    struct Position {
        float x, y, z, w;
    };
    memory::write<uint8_t>(cover + menu::values::coverIsFull.get(), kind == Cover::Snow ? 1 : 0);
    memory::write<Cover>(cover + menu::values::coverKind.get(), kind);
    memory::write<Position>(cover + menu::values::coverCenter.get(), Position{}); /* so that it is worked out again */
}

Cover coverOf(uintptr_t cover) {
    return memory::read<Cover>(cover + menu::values::coverKind.get());
}

void coverGround(uintptr_t cover) {
    const auto passes = memory::read<uint16_t>(cover + menu::values::coverSnowPasses.get());
    if ((passes & 0xffU) == 0xffU || (passes >> 8U) == 0xffU) {
        return;
    }
    isGroundKnown = false;
    if (coverOf(cover) != Cover::Snow) {
        setCover(cover, Cover::Snow);
        return;
    }
    /* The game has no texture of its own for the snow. */
    const uintptr_t texture = menu::addresses::groundCoverTexture.get();
    const bool isLoaded = memory::read<uint64_t>(cover + menu::values::coverResource.get()) != 0;
    if (isLoaded && memory::read<uint64_t>(texture) == 0) {
        memory::write<uint64_t>(texture, memory::readPointer(menu::addresses::groundNoiseTexture.get()));
    }
    if (memory::read<uint64_t>(cover + menu::values::coverPicture.get()) != 0) {
        spreadSnow(cover, true);
    }
}

void uncoverGround(uintptr_t cover) {
    spreadSnow(cover, false);
    const uintptr_t texture = menu::addresses::groundCoverTexture.get();
    if (memory::read<uint64_t>(texture) == memory::read<uint64_t>(menu::addresses::groundNoiseTexture.get())) {
        memory::write<uint64_t>(texture, 0);
    }
    if (coverOf(cover) == Cover::Snow) {
        setCover(cover, Cover::Sand);
    }
    isGroundKnown = true;
}

void keepGroundCover() {
    if (isGroundKnown && !snowyGround) {
        return;
    }
    const uintptr_t cover = memory::readPointer(menu::addresses::groundCover.get());
    if (cover == 0) {
        return;
    }
    if (snowyGround) {
        coverGround(cover);
    } else {
        uncoverGround(cover);
    }
}

/* --- Both ------------------------------------------------------------------------------------ */

constexpr Setting settings[] = {
    {"snowy_ground", snowyGround, false},
    {"snowfall", snowfall, snowfallNames, 0},
};

} // namespace

const Feature snowFeature = {
    .settings = settings,
    .init = [] { isFallingKnown = isGroundKnown = false; },
    .frame =
        [] {
            if (areKnown(needs<snowfallNeeds>)) {
                keepFalling();
            }
            if (areKnown(needs<snowyGroundNeeds>)) {
                keepGroundCover();
            }
        },
};
