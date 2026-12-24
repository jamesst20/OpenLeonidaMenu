#include "vehicle/tyre_smoke.hpp"

using namespace ol;

int32_t tyreSmoke::color;

namespace {

struct Color {
    float red, green, blue;
    float brightness = 1.5F; /* what the game has for smoke with a colour */
};

constexpr Color natural = {.red = 1.0F, .green = 1.0F, .blue = 1.0F, .brightness = 1.0F};

constexpr Color shades[] = {
    {.red = 1.0F, .green = 0.05F, .blue = 0.05F},  {.red = 1.0F, .green = 0.35F, .blue = 0.02F},
    {.red = 1.0F, .green = 0.85F, .blue = 0.05F},  {.red = 0.05F, .green = 0.9F, .blue = 0.1F},
    {.red = 0.05F, .green = 0.9F, .blue = 0.9F},   {.red = 0.05F, .green = 0.2F, .blue = 1.0F},
    {.red = 0.5F, .green = 0.05F, .blue = 1.0F},   {.red = 1.0F, .green = 0.2F, .blue = 0.6F},
    {.red = 0.02F, .green = 0.02F, .blue = 0.02F},
};
static_assert(count(tyreSmoke::colorNames) == count(shades) + 3, "one name for each, Natural and Rainbow");

/* From 0 to 1 and back, one third of the way behind the part before it. */
float rainbow(uint32_t part) {
    constexpr uint32_t partFrames = 60;
    const uint32_t frame = (frameNumber() + (part * partFrames)) % (3 * partFrames);
    const float way = static_cast<float>(frame) / static_cast<float>(partFrames);
    if (way >= 2.0F) {
        return 0.0F;
    }
    return way > 1.0F ? 2.0F - way : way;
}

Color chosen() {
    if (tyreSmoke::color == 0) {
        return natural;
    }
    const int32_t shade = tyreSmoke::color - 1;
    return shade < count(shades) ? shades[shade] : Color{.red = rainbow(0), .green = rainbow(1), .blue = rainbow(2)};
}

/* All effects that go on. A number tells the place of one in its lower half, and how often the place was used before
 * in the other. */
class Effects {
  public:
    Effects() : list_(memory::read<List>(menu::addresses::effects.get())) {}

    /* Where it is, or 0 when it is over. */
    [[nodiscard]] uintptr_t find(uint32_t number) const {
        constexpr uint32_t most = 512;
        constexpr uint64_t size = 0x10a0;
        const uint32_t place = number & 0xffffU;
        const uint32_t uses = number >> 16U;
        if (list_.uses == 0 || list_.items == 0 || uses == 0 || place >= most ||
            memory::read<uint16_t>(list_.uses + (sizeof(uint16_t) * place)) != uses) {
            return 0;
        }
        return list_.items + (size * place);
    }

  private:
    struct List {
        uintptr_t uses;
        uint64_t unknown[2];
        uintptr_t items;
    };

    List list_;
};

/* What the game remembers to find an effect again in the next frame. */
struct OwnedEffect {
    uint32_t owner;
    uint32_t unknown;
    uintptr_t wheel;
    uint64_t kind;
    uint32_t number;
    uint32_t unknown2;

    [[nodiscard]] bool isOfWheel(uint32_t vehicle) const {
        constexpr uint64_t kinds = 6;
        return owner == vehicle && wheel != 0 && kind < kinds;
    }
};
static_assert(sizeof(OwnedEffect) == 0x20, "the size in the game");

/* The game keeps the colour as long as an effect goes on, and starts new ones without. */
void paint(const Vehicle &vehicle, const Color &color) {
    struct List {
        uintptr_t items;
        uint32_t count;
        uint32_t stride;
    };
    constexpr uint32_t most = 1024;
    const auto list = memory::read<List>(menu::addresses::effectsByOwner.get());
    const uintptr_t object = vehicle.object();
    if (object == 0 || list.items == 0 || list.count > most || list.stride != sizeof(OwnedEffect)) {
        return;
    }
    const auto id = memory::read<uint32_t>(object + values::entityId.get());
    const Effects effects;
    for (uint32_t i = 0; i < list.count; i++) {
        const auto owned = memory::read<OwnedEffect>(list.items + (sizeof(OwnedEffect) * i));
        const uintptr_t effect = owned.isOfWheel(id) ? effects.find(owned.number) : 0;
        if (effect != 0) {
            memory::write<Color>(effect + menu::values::effectColor.get(), color);
        }
    }
}

bool isNatural; /* whether nothing has a colour from us */

void frame() {
    const bool wasNatural = isNatural;
    isNatural = tyreSmoke::color == 0;
    if ((!isNatural || !wasNatural) && areKnown(needs<tyreSmoke::needed>)) {
        paint(Player::current().lastVehicle(), chosen());
    }
}

constexpr Setting settings[] = {
    {"tyre_smoke", tyreSmoke::color, tyreSmoke::colorNames, 0},
};

} // namespace

const Feature tyreSmokeFeature = {.settings = settings, .init = [] { isNatural = false; }, .frame = frame};
