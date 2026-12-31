#include "vehicle/registration.hpp"

using namespace ol;

bool registersAnyVehicle;

namespace {

/* The game does not let the player own some vehicles, such as the one-of-a-kind ones of its Progress menu. Its garage
 * script stops them in three places, the last two without a word:
 *
 *     the check     why a vehicle cannot be the player's own. It looks whether it is there and not broken, whether the
 *                   player owns it already, and then what is special about it.
 *     the lookup    whether the garage knows the vehicle, by its exact item
 *     the request   the vehicle, every part that it wears and its plate are asked for as items, all at once. When the
 *                   game refuses it, nothing is added.
 *
 * With this on, the check answers before it looks at what is special, the lookup also takes a related item, and the
 * request is for the vehicle only. The first two questions of the check stay, as a vehicle that is owned twice could
 * harm the save. This changes the script in memory only, never a file or the save, and a load brings it back. */

/* --- What changes ---------------------------------------------------------------------------- */

/* An instruction of the scripts is two bytes, and what it needs comes behind it. */
constexpr int32_t mostBytes = 64;
constexpr int32_t noCall = -1;

/* The end of the check. First it returns 0. Nothing reaches what is behind that any more, so there is room for two
 * functions, both with the 5 parameters of the searches of the game:
 *
 *     findVehicle   asks the search for the exact item, and when that finds nothing, the one for a related item
 *     findNothing   returns 0 */
constexpr uint32_t findVehicle = 0x4;
constexpr uint32_t findNothing = 0x32;
constexpr uint8_t specialInGame[] = {
    0xf6, 0xc2, 0x98, 0x34, 0xcf, 0x32, 0xb0, 0x17, 0xe0, 0x5e, 0x67, 0x67, 0x85, 0x57, 0x14, 0x1f, 0xcd, 0xd5, 0x31,
    0x13, 0xe8, 0x0b, 0xb5, 0x20, 0xa6, 0xea, 0x01, 0xd9, 0x85, 0x00, 0xd3, 0xce, 0x11, 0xc4, 0xf7, 0xf6, 0xc2, 0x98,
    0x34, 0xcf, 0x32, 0xb0, 0x17, 0xe0, 0x5e, 0x67, 0x67, 0x85, 0x1f, 0xcd, 0xd5, 0xc1, 0x13, 0xe8, 0xee, 0xb5, 0x20,
};
constexpr uint8_t specialMayBeOwned[] = {
    0xdd, 0x0b, 0x8d, 0xe6, 0x37, 0xab, 0x15, 0x7a, 0x08, 0xb7, 0x8c, 0xf4, 0x10, 0x31, 0x95, 0x6e, 0x19, 0xb1, 0xb3,
    0xe0, 0xb1, 0x4a, 0xe8, 0xc1, 0xd7, 0x32, 0x61, 0x7a, 0x08, 0xb7, 0x8c, 0xf4, 0x10, 0x31, 0x95, 0x6e, 0x19, 0xb1,
    0xb3, 0xe0, 0xf8, 0xa4, 0xf3, 0xc1, 0x8d, 0xe6, 0x1a, 0x90, 0x8d, 0xe6, 0x37, 0xab, 0x15, 0xdd, 0x0b, 0x8d, 0xe6,
};

/* Before the search, the script chooses one of its two. It has findVehicle now, and goes on when that found one. */
constexpr uint8_t lookupInGame[] = {
    0x19, 0xb7, 0x95, 0x71, 0xfd, 0x20, 0xa6, 0xef, 0x93, 0xbf, 0x19, 0xb7, 0x40, 0x0f, 0xad, 0xc4, 0xee, 0x37,
    0xaa, 0x22, 0x81, 0x3e, 0x5d, 0x4d, 0x3e, 0x5d, 0xa8, 0xdd, 0x0b, 0xb1, 0xb3, 0xe0, 0xb1, 0x4a, 0xe8, 0xc1,
};
constexpr uint8_t lookupOfAny[] = {
    0x93, 0xbf, 0x19, 0xb7, 0x40, 0x0f, 0xad, 0xc4, 0xee, 0x37, 0xaa, 0x22, 0x81, 0x3e, 0x5d, 0x4d, 0x3e, 0x5d,
    0xa8, 0xdd, 0x0b, 0xb1, 0xb3, 0x85, 0x00, 0x00, 0x00, 0xc1, 0xd7, 0x32, 0xaa, 0x50, 0x62, 0x69, 0x19, 0xe6,
};

/* "while (i < parts.length)", which jumps back to ask for the next part. Now it goes on with what comes behind it, so
 * that no part is asked for. The list of the parts itself has to stay, or the game crashes. */
constexpr uint8_t partsInGame[] = {0x15, 0x90, 0xe2, 0x0f, 0x3c, 0x2d};
constexpr uint8_t noParts[] = {0x15, 0x90, 0x11, 0x94, 0xa7, 0xb6};

/* What asks whether the plate is an item too. */
constexpr uint8_t plateInGame[] = {0xb1, 0xb3, 0xe0, 0xe9, 0xb2, 0x45, 0xc1};
constexpr uint8_t noPlate[] = {0xb1, 0xb3, 0x85, 0x00, 0x00, 0x00, 0xc1};

/* Whether the vehicle keeps its plate: parameter 13. The one before it is always 0 here. */
constexpr uint8_t keepsPlate[] = {0x3d, 0x84, 0xa4};
constexpr uint8_t usualPlate[] = {0x3d, 0x84, 0x39};

struct Change {
    ValueId start;
    uint32_t distance; /* from there */
    List<const uint8_t> inGame;
    List<const uint8_t> changed;
    int32_t callAt = noCall; /* where the address of one of the functions above goes */
    uint32_t function = 0;
};

/* The functions come first, before what calls them. */
constexpr Change changes[] = {
    {.start = menu::values::garageCheckSpecial, .distance = 0, .inGame = specialInGame, .changed = specialMayBeOwned},
    {.start = menu::values::garageRequest,
     .distance = 0,
     .inGame = lookupInGame,
     .changed = lookupOfAny,
     .callAt = 24,
     .function = findVehicle},
    {.start = menu::values::garageRequest,
     .distance = 0xcb,
     .inGame = plateInGame,
     .changed = noPlate,
     .callAt = 3,
     .function = findNothing},
    {.start = menu::values::garageRequest, .distance = 0xe1, .inGame = keepsPlate, .changed = usualPlate},
    {.start = menu::values::garageRequest, .distance = 0x136, .inGame = keepsPlate, .changed = usualPlate},
    {.start = menu::values::garageRequest, .distance = 0x199, .inGame = keepsPlate, .changed = usualPlate},
    {.start = menu::values::garageRequest, .distance = 0xa1, .inGame = partsInGame, .changed = noParts},
};

/* --- Changing it ----------------------------------------------------------------------------- */

struct Bytes {
    uint8_t all[mostBytes] = {};
};

/* The scripts keep the address in a call disguised, each byte in another way: (byte ^ key) * 147 + 19 undoes it. */
void writeAddress(uint8_t *out, uint32_t address) {
    constexpr uint8_t keys[] = {235, 216, 201};
    constexpr uint32_t undoes147 = 155; /* 147 * 155 is 1 in a byte */
    for (int32_t i = 0; i < count(keys); i++) {
        const uint32_t byte = address >> (8U * static_cast<uint32_t>(i));
        out[i] = static_cast<uint8_t>(((byte - 19U) * undoes147) ^ keys[i]);
    }
}

Bytes bytesOf(const Change &change, bool isOn) {
    const List<const uint8_t> from = isOn ? change.changed : change.inGame;
    Bytes bytes;
    for (int32_t i = 0; i < from.size(); i++) {
        bytes.all[i] = from[i];
    }
    if (isOn && change.callAt != noCall) {
        writeAddress(bytes.all + change.callAt,
                     static_cast<uint32_t>(menu::values::garageCheckSpecial.get()) + change.function);
    }
    return bytes;
}

bool isThere(uintptr_t code, const Change &change, bool isOn) {
    const Bytes wanted = bytesOf(change, isOn);
    Bytes now;
    return memory::readBytes(code + change.start.get() + change.distance, now.all,
                             static_cast<size_t>(change.inGame.size())) &&
           __builtin_memcmp(now.all, wanted.all, static_cast<size_t>(change.inGame.size())) == 0;
}

bool isAsExpected(uintptr_t code) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Change &change : changes) {
        if (!isThere(code, change, false) && !isThere(code, change, true)) {
            return false;
        }
    }
    return true;
}

/* Returns whether there was something to do. */
bool changeScript(uintptr_t code, bool isOn) {
    bool isAny = false;
    for (int32_t i = 0; i < count(changes); i++) {
        const Change &change = changes[isOn ? i : count(changes) - 1 - i];
        if (!isThere(code, change, isOn)) {
            const Bytes bytes = bytesOf(change, isOn);
            memory::writeBytes(code + change.start.get() + change.distance, bytes.all,
                               static_cast<size_t>(change.inGame.size()));
            isAny = true;
        }
    }
    return isAny;
}

bool mayBeChanged = true; /* also by the menu that was there before this one */

void frame() {
    constexpr uint32_t framesBetween = 30; /* a load brings the script back as it was */
    if ((!registersAnyVehicle && !mayBeChanged) || frameNumber() % framesBetween != 0 ||
        !areKnown(needs<registrationNeeds>)) {
        return;
    }
    const uintptr_t check = vehicleCheckCode();
    if (check == 0) {
        return; /* no story yet */
    }
    const uintptr_t code = check - menu::values::garageCheck.get();
    if (!isAsExpected(code)) {
        if (registersAnyVehicle) {
            showProblem("The garage is not as expected. Nothing was changed.");
        }
        registersAnyVehicle = false;
        mayBeChanged = false;
        return;
    }
    if (changeScript(code, registersAnyVehicle)) {
        log(registersAnyVehicle ? "registration: any vehicle may be owned" : "registration: as the game has it");
    }
    mayBeChanged = registersAnyVehicle;
}

constexpr Setting settings[] = {
    {"register_any_vehicle", registersAnyVehicle, false},
};

} // namespace

const Item registrationRow =
    Toggle("Bypass vehicle registration restrictions", registersAnyVehicle)
        .foundBy("standout story car own")
        .needs(needs<registrationNeeds>)
        .about("Your garage also takes vehicles that the game keeps for itself, such as standout ones");

const Feature registrationFeature = {.settings = settings, .frame = frame};
