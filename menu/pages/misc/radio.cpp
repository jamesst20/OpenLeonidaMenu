#include "misc/misc.hpp"

using namespace ol;

namespace {

/* The keys of their names, which are also what the game calls them. In the order of the game. */
constexpr uint32_t stations[] = {
    0xf3992334, 0xf2082835, 0x5869fb39, 0xe3d4f136, 0xa9a65866, 0xcbc02b72, 0x6c585bec, 0x89290e4e,
    0xbd3ee99f, 0xbd4f1e73, 0xef31c3e4, 0x0d1d1def, 0x1e46dd6f, 0x2d31ab60, 0xcbecb4f9, 0x52d5c2c4,
    0xcbca9aa8, 0xa7e557a1, 0xf7aa5da0, 0xc93a6878, 0x8aa15692, 0xacbc6409,
};

/* What a radio should do, as the scripts of the game ask for it. */
struct Request {
    enum class Power : uint32_t { On = 1, Off = 2 };

    uint64_t scriptHeader = 0;
    uint32_t priority = 4; /* the same as a choice on the radio wheel, so that the wheel still works */
    uint32_t station = 0;  /* 0 for the one that was on last */
    uint32_t tracks = 0;
    uint32_t source = 0;
    uint32_t track = 0;
    Power power = Power::On;
    Power sound = Power::On;
    int32_t unknown1 = -1;
    int32_t unknown2 = -1;
    bool flags[6] = {true, false, false, true, true, false}; /* as the game sets them */
    uint8_t unknown3[2] = {};
};

static_assert(offsetof(Request, flags) == 0x2c, "it must match the game");

int32_t stationChoice;
const char *stationNames[count(stations) + 1] = {"-", nullptr};

void ask(Request request) {
    const bool isDriving = static_cast<bool>(Player::current().vehicle());
    const bool isDone = isDriving ? menu::natives::radioRequest.call<bool>(&request)
                                  : menu::natives::headphonesRequest.call<bool>(&request);
    if (!isDone) {
        showHelp("There is no radio to use now.");
    }
}

void tune() {
    ask({.station = stations[stationChoice]});
}

/* From the one that is on, so that it also follows the radio wheel. */
void tuneBeside(int32_t step) {
    const auto now = menu::natives::radioStation.call<int32_t>();
    const int32_t from = now >= 0 && now < count(stations) ? now : stationChoice;
    stationChoice = (from + step + count(stations)) % count(stations);
    tune();
}

void switchOff() {
    ask({.power = Request::Power::Off, .sound = Request::Power::Off});
}

void readStations() {
    for (int32_t i = 0; i < count(stations); i++) {
        const char *name = gameText(stations[i]);
        stationNames[i] = name ? name : "-";
    }
    const auto now = menu::natives::radioStation.call<int32_t>();
    stationChoice = now >= 0 && now < count(stations) ? now : stationChoice;
}

constexpr const OffsetId *radioNeeds = needs<menu::natives::radioRequest, menu::natives::headphonesRequest,
                                             menu::natives::radioStation, natives::pedVehicle>;

constexpr Item items[] = {
    Choice("Station", stationChoice, stationNames).onChange(tune).onConfirm(tune).needs(radioNeeds),
    Action("Next station", [] { tuneBeside(1); }).needs(radioNeeds),
    Action("Previous station", [] { tuneBeside(-1); }).needs(radioNeeds),
    Action("Radio off", switchOff).needs(radioNeeds),
};

} // namespace

const Page radioPage = {
    .title = "Radio Menu",
    .items = items,
    .opened = [](const Page & /*page*/) { readStations(); },
};
