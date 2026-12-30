#include "vehicle/plate.hpp"

#include "common/fixed_list.hpp"

using namespace ol;

namespace {

constexpr int32_t characters = 8;

/* The pieces that a vehicle is drawn with. */
constexpr uintptr_t groupCount = 0x844;
constexpr uintptr_t groupList = 0x848;
constexpr uintptr_t groupFlags = 0x9b;
constexpr uint8_t hasPlate = 2;
constexpr uintptr_t pieceCount = 0x14;
constexpr uintptr_t pieceList = 0x18;
constexpr int32_t plateKind = 9;

/* In a piece that shows a plate. The first one also has the plate itself. */
constexpr uintptr_t shownGlyphs = 0x1e8;
constexpr uintptr_t plateFont = 0x148 + 0x88;

/* In what a vehicle wears. The game makes the plate from this text whenever it draws the vehicle anew. When there is
 * none, it writes the one that it makes up here. */
constexpr uintptr_t keptText = 0x508;
constexpr uintptr_t lookFlags = 0x510;
constexpr uint8_t hasNewText = 1;

/* Without a zero at its end when it has eight letters. */
struct KeptText {
    char letters[characters];
};

/* Which picture each character has. */
struct Font {
    uint8_t firstDigit;
    uint8_t firstLetter;
    uint8_t space;
};

/* The game keeps them as two numbers, with the first character on top. */
struct Glyphs {
    uint32_t halves[2];
};

uint8_t glyphOf(const Font &font, char character) {
    if (character >= '0' && character <= '9') {
        return static_cast<uint8_t>(font.firstDigit + (character - '0'));
    }
    if (character >= 'A' && character <= 'Z') {
        return static_cast<uint8_t>(font.firstLetter + (character - 'A'));
    }
    return font.space;
}

Glyphs glyphsOf(const Font &font, const char *text) {
    const auto length = static_cast<int32_t>(textLength(text));
    const int32_t before = length < characters ? (characters - length) / 2 : 0;
    Glyphs glyphs = {};
    for (int32_t i = 0; i < characters; i++) {
        const int32_t at = i - before;
        uint32_t &half = glyphs.halves[i / 4];
        half = (half << 8U) | glyphOf(font, at >= 0 && at < length ? text[at] : ' ');
    }
    return glyphs;
}

/* 0 when it has none, or a plain one without a font. */
uintptr_t fontOf(uintptr_t piece) {
    const uintptr_t font = memory::follow(piece + plateFont, 0x10);
    const uintptr_t data = font ? memory::readPointer(font) : 0;
    return data && memory::read<uint16_t>(data + 0x18) != 0 ? data + 0x54 : 0;
}

/* Calls it for each piece in the groups with plates, until it returns false. */
template <typename Visit> void eachPlatePiece(uintptr_t drawing, Visit visit) {
    constexpr uint32_t most = 256;
    const auto groups = memory::read<uint32_t>(drawing + groupCount);
    const uintptr_t list = memory::readPointer(drawing + groupList);
    for (uint32_t i = 0; list && i < groups && groups <= most; i++) {
        const uintptr_t group = memory::readPointer(list + (i * sizeof(uintptr_t)));
        if (!group || (memory::read<uint8_t>(group + groupFlags) & hasPlate) == 0) {
            continue;
        }
        const auto pieces = memory::read<uint32_t>(group + pieceCount);
        for (uint32_t j = 0; j < pieces && pieces <= most; j++) {
            const uintptr_t piece = memory::readPointer(group + pieceList + (j * sizeof(uintptr_t)));
            if (piece && !visit(piece)) {
                return;
            }
        }
    }
}

/* What the game keeps about a vehicle in one of its lists, or 0. */
uintptr_t findFor(const Vehicle &vehicle, uintptr_t (*find)(uint32_t number)) {
    const uintptr_t object = vehicle.object();
    return find && object ? find(memory::read<uint32_t>(object + ol::values::entityId.get())) : 0;
}

uintptr_t lookOf(const Vehicle &vehicle) {
    return findFor(vehicle, addresses::vehicleLook.function<uintptr_t(uint32_t number)>());
}

uintptr_t drawingOf(const Vehicle &vehicle) {
    constexpr uintptr_t flagBits = 0xf;
    const uintptr_t data = findFor(vehicle, menu::addresses::vehicleDrawing.function<uintptr_t(uint32_t number)>());
    const uintptr_t owner = data ? memory::read<uintptr_t>(data + 8) & ~flagBits : 0;
    return owner ? memory::readPointer(owner + 0x28) : 0;
}

/* 0 for a drawing without a plate. */
uintptr_t fontIn(uintptr_t drawing) {
    uintptr_t font = 0;
    if (drawing) {
        eachPlatePiece(drawing, [&font](uintptr_t piece) {
            const uintptr_t kind = memory::readPointer(piece);
            if (kind && memory::read<int32_t>(kind - 0x14) == plateKind) {
                font = fontOf(piece);
            }
            return font == 0;
        });
    }
    return font;
}

/* Only what a plate can show. A letter that it does not have becomes a space. */
plate::Text fitToPlate(const char *text) {
    plate::Text fitting;
    int32_t used = 0;
    for (; *text != '\0' && used < characters; text++) {
        const char letter = *text >= 'a' && *text <= 'z' ? static_cast<char>(*text - 'a' + 'A') : *text;
        const bool isShown = (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z');
        const bool isInsideLetter = (static_cast<uint8_t>(letter) & 0xC0U) == 0x80U;
        if (!isInsideLetter) {
            fitting.letters[used++] = isShown ? letter : ' ';
        }
    }
    return fitting;
}

plate::Text ownText;

void useText(const char *text) {
    if (!plate::write(Player::current().lastVehicle(), text)) {
        showProblem("There is no vehicle with a license plate.");
    }
}

/* --- New vehicles ---------------------------------------------------------------------------- */

struct Waiting {
    Vehicle vehicle;
    plate::Text text;
    uint32_t since = 0; /* a paced frame */
};

constexpr int32_t mostWaiting = 8;
FixedList<Waiting, mostWaiting> waiting;

/* A part may bring a text of its own, and the game needs a moment to show it. */
bool isOver(const Waiting &one) {
    constexpr uint32_t framesForParts = 10;
    constexpr uint32_t patience = 300;
    const uint32_t frames = pacedFrames() - one.since;
    if (!one.vehicle || frames > patience) {
        return true;
    }
    return frames >= framesForParts && plate::write(one.vehicle, one.text.letters);
}

void frame() {
    for (int32_t i = waiting.size() - 1; i >= 0; i--) {
        if (isOver(waiting[i])) {
            waiting.remove(i);
        }
    }
}

constexpr Setting settings[] = {
    {"own_plate", ownText.letters},
};

} // namespace

namespace plate {

int32_t choice;
/* The texts here are the same in every language. */
const char *const texts[] = {
    "HELLO",  "BOSS",     "KING",    "QUEEN",    "TURBO",    "DRIFT",    "TOO FAST",
    "SLOW",   "LATE",     "LUCKY 7", "NUMBER 1", "SUNSHINE", "BEACH",    "HOLIDAY",
    "4 SALE", "NOT MINE", "OOPS",    "BYE BYE",  "NO PLATE", "00000000", nullptr,
};

Text textOf(const Vehicle &vehicle) {
    Text text;
    if (const uintptr_t look = lookOf(vehicle)) {
        const auto kept = memory::read<KeptText>(look + keptText);
        for (int32_t i = 0; i < characters && kept.letters[i] != '\0'; i++) {
            text.letters[i] = kept.letters[i];
        }
    }
    return text;
}

bool write(const Vehicle &vehicle, const char *text) {
    const uintptr_t look = lookOf(vehicle);
    const uintptr_t drawing = drawingOf(vehicle);
    const uintptr_t font = fontIn(drawing);
    if (!look || !font) {
        return false;
    }
    const Text fitting = fitToPlate(text);
    if (fitting.isEmpty() || textOf(vehicle) == fitting) {
        return true;
    }
    menu::natives::vehicleRandomPlate.call(vehicle); /* takes off a part with a text of its own, which would win */
    KeptText kept = {};
    for (int32_t i = 0; i < characters; i++) {
        kept.letters[i] = fitting.letters[i];
    }
    memory::write<KeptText>(look + keptText, kept);
    memory::write<uint8_t>(look + lookFlags, memory::read<uint8_t>(look + lookFlags) | hasNewText);
    const Glyphs glyphs = glyphsOf(memory::read<Font>(font), fitting.letters);
    eachPlatePiece(drawing, [&glyphs](uintptr_t piece) { return memory::write<Glyphs>(piece + shownGlyphs, glyphs); });
    return true;
}

void writeWhenReady(const Vehicle &vehicle, const Text &text) {
    if (text.isEmpty() || !vehicle) {
        return;
    }
    if (waiting.isFull()) {
        waiting.remove(0);
    }
    waiting.add({.vehicle = vehicle, .text = text, .since = pacedFrames()});
}

void useChoice() {
    useText(texts[choice]);
}

void typeOwn() {
    typeText("License plate", ownText.letters, [](const char *text) {
        ownText = fitToPlate(text);
        useText(ownText.letters);
    });
}

void useRandom() {
    menu::natives::vehicleRandomPlate.call(Player::current().lastVehicle());
}

} // namespace plate

const Feature plateFeature = {.settings = settings, .init = [] { waiting.clear(); }, .frame = frame};
