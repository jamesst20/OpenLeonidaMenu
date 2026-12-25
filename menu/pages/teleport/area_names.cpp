#include "teleport/teleport.hpp"

using namespace ol;

bool showsAreaNames;

namespace {

/* What the game keeps about where somebody is. */
struct AreaList {
    uintptr_t slots;
    uint32_t stride;
    uint32_t count;
};

struct Area {
    uint32_t name; /* the key of its text, or 0 */
    uint8_t unknown1[0x14];
    uint8_t isHidden;
    uint8_t unknown2[0x7];
};

static_assert(offsetof(Area, isHidden) == 0x18, "an area must match the game");
static_assert(sizeof(Area) == 0x20, "an area must match the game");

/* 0 when the game does not know. */
uintptr_t findPlayerAreas() {
    constexpr uintptr_t ownerField = 0x8;
    constexpr uintptr_t ownerFlags = 0xf;
    auto *const find = menu::addresses::personAreaPlace.function<bool(uint32_t entity, uint32_t *place)>();
    const uintptr_t player = Player::current().object();
    uint32_t place = 0;
    if (!find || !player || !find(memory::read<uint32_t>(player + values::entityId.get()), &place)) {
        return 0;
    }
    const auto list = memory::read<AreaList>(memory::readPointer(menu::addresses::personAreas.get()));
    if (list.slots == 0 || place >= list.count) {
        return 0;
    }
    const uintptr_t slot = list.slots + (static_cast<uintptr_t>(place) * list.stride);
    return (memory::readPointer(slot + ownerField) & ~ownerFlags) == player ? slot : 0;
}

/* The key of the name for where the player is, or 0. The game picks it in the same order. */
uint32_t findAreaName() {
    constexpr uint8_t water = 7;
    constexpr uint8_t kinds[] = {9, 11, 8, water, 6, 5, 4, 3, 2, 1, 0};
    const uintptr_t areas = findPlayerAreas();
    if (!areas) {
        return 0;
    }
    const bool isOnWater = (memory::read<uint8_t>(areas + menu::values::areaOnWater.get()) & 1U) != 0;
    for (const uint8_t kind : kinds) {
        const auto area = memory::read<Area>(areas + menu::values::areaNames.get() + (kind * sizeof(Area)));
        if (area.name != 0 && area.isHidden == 0 && (kind != water || isOnWater) && gameText(area.name)) {
            return area.name;
        }
    }
    return 0;
}

class Announcer {
  public:
    void update() {
        constexpr float settleSeconds = 1.0F;     /* or it flickers along a border */
        constexpr uint64_t shownTime = 4'000'000; /* microseconds, so that slow motion does not make it longer */
        constexpr uint32_t framesBetween = 15;    /* the name is searched for in all texts of the game */
        if (frameNumber() % framesBetween == 0) {
            look();
        }
        stayed_ += frameSeconds();
        if (seen_ != 0 && seen_ != announced_ && stayed_ >= settleSeconds) {
            announced_ = seen_;
            if (const char *const text = gameText(announced_)) {
                TextWriter(text_).append(text);
                shownAt_ = clockMicroseconds();
                isShown_ = true;
            }
        }
        isShown_ = isShown_ && clockMicroseconds() - shownAt_ < shownTime;
        if (isShown_) {
            show();
        }
    }

  private:
    void look() {
        const uint32_t name = findAreaName();
        if (name != seen_) {
            seen_ = name;
            stayed_ = 0.0F;
        }
    }

    void show() const {
        constexpr TextBox box = {.x = 920.0F, .y = 190.0F, .width = 2000.0F, .height = 130.0F, .align = Align::Center};
        constexpr int32_t size = 96;
        constexpr uint32_t white = 0xFFFFFF;
        const TextSpan spans[] = {{.text = text_, .size = size, .color = white}};
        showOverlayText(box, spans);
    }

    uint32_t seen_ = 0;
    uint32_t announced_ = 0;
    char text_[96] = {};
    float stayed_ = 0.0F;
    uint64_t shownAt_ = 0; /* microseconds */
    bool isShown_ = false;
};

Announcer announcer;

void frame() {
    if (showsAreaNames && areKnown(needs<areaNamesNeeds>)) {
        announcer.update();
    } else {
        announcer = {};
    }
}

constexpr Setting settings[] = {
    {"area_names", showsAreaNames, false},
};

} // namespace

const Feature areaNamesFeature = {
    .settings = settings,
    .init = [] { announcer = {}; },
    .frame = frame,
};
