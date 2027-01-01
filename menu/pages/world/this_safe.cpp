#include "world/this_safe.hpp"

#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "teleport/locations.hpp"

using namespace ol;

namespace {

/* What a script passes along to say which data it wants. */
struct DataKind {
    uint8_t unknown[0x18];
    uint32_t name;
};

static_assert(offsetof(DataKind, name) == 0x18, "the kind must match the game");

struct CodeLock {
    const DataKind *kind;
    uint8_t unknown[0x10];
    SafeCode code; /* 0 when it takes none */
    uint8_t unknown2[0xc];
};

static_assert(sizeof(CodeLock) == 0x28, "a lock must match the game");

struct CodeDigits {
    static constexpr int32_t most = 8;

    const DataKind *kind;
    uint32_t unknown;
    int32_t digits[most];
    int32_t count;
};

static_assert(sizeof(CodeDigits) == 0x30, "the digits must match the game");

/* --- Finding it ------------------------------------------------------------------------------ */

struct NearLock {
    uintptr_t object = 0;
    float distanceSquared = 0.0F;
};

constexpr int32_t mostNear = 8; /* each one may use up a handle */

/* What can be opened or used around the player, the nearest first. */
FixedList<NearLock, mostNear> nearLocks;

void consider(uintptr_t object) {
    constexpr float floorHeight = 1.7F; /* metres */
    const Vec3 step = objectPosition(object) - Player::current().position();
    if (step.z > floorHeight || step.z < -floorHeight || dataOf(object, menu::addresses::objectLockPart) == 0) {
        return;
    }
    const NearLock found = {.object = object, .distanceSquared = step.dot(step)};
    int32_t place = nearLocks.size();
    while (place > 0 && nearLocks[place - 1].distanceSquared > found.distanceSquared) {
        place--;
    }
    if (nearLocks.isFull() && place < nearLocks.size()) {
        nearLocks.remove(nearLocks.size() - 1);
    }
    nearLocks.insert(place, found);
}

struct Safe {
    uintptr_t object = 0; /* 0 when there is none */
    SafeCode code = 0;
    CodeDigits digits = {};

    [[nodiscard]] bool hasCode() const { return digits.count > 0; }
};

bool readDigits(SafeCode code, CodeDigits &out) {
    out = {};
    return code != 0 && menu::natives::safeCodeDigits.call<bool>(code, &out) && out.count > 0 &&
           out.count <= CodeDigits::most;
}

/* False when it has no lock of the kind that safes have. */
bool readLock(uintptr_t object, CodeLock &out) {
    static constexpr DataKind safeLock = {.unknown = {}, .name = 0x5678d12f};
    out = {.kind = &safeLock, .unknown = {}, .code = 0, .unknown2 = {}};
    return menu::natives::objectLock.call<bool>(Entity::of(object), &out);
}

/* Other things have such locks too, but no code, so the nearest one with a code comes first. */
Safe findSafe() {
    constexpr float reach = 3.0F; /* metres */
    nearLocks.clear();
    eachObjectNear(EntityKind::Object, reach, consider);
    Safe nearest;
    for (const NearLock &near : nearLocks) {
        CodeLock lock = {};
        if (!readLock(near.object, lock)) {
            continue;
        }
        Safe safe = {.object = near.object, .code = lock.code};
        if (readDigits(lock.code, safe.digits)) {
            return safe;
        }
        if (nearest.object == 0) {
            nearest = safe;
        }
    }
    return nearest;
}

/* --- Keypads --------------------------------------------------------------------------------- */

/* One that runs a script, with what the script was told about it. */
struct ScriptedObject {
    uintptr_t kind;
    uintptr_t object; /* 0 for a free place */
    uintptr_t record;
    uint8_t unknown[8];
};

static_assert(sizeof(ScriptedObject) == 0x20, "a scripted object must match the game");

uintptr_t scriptedObjects() {
    constexpr uintptr_t listNumber = 17;
    constexpr uintptr_t listSize = 0x10;
    const uintptr_t lists = memory::readPointer(menu::addresses::objectScripts.get());
    return lists != 0 ? memory::readPointer(lists + (listNumber * listSize)) : 0;
}

/* Keeps the nearest one within reach. */
class NearestKeypad {
  public:
    /* Whether it would be the nearest so far. */
    [[nodiscard]] bool isNearer(uintptr_t object) const {
        constexpr float floorHeight = 1.7F; /* metres */
        const Vec3 step = objectPosition(object) - here_;
        return step.z <= floorHeight && step.z >= -floorHeight && step.dot(step) <= distanceSquared_;
    }

    void take(const Safe &keypad) {
        const Vec3 step = objectPosition(keypad.object) - here_;
        distanceSquared_ = step.dot(step);
        keypad_ = keypad;
    }

    [[nodiscard]] const Safe &keypad() const { return keypad_; }

  private:
    static constexpr float reach = 3.0F; /* metres */

    Vec3 here_ = Player::current().position();
    float distanceSquared_ = reach * reach;
    Safe keypad_;
};

/* Those whose code is one of the game's own, which can be learned. */
void findKnownKeypads(NearestKeypad &nearest) {
    constexpr uintptr_t mostObjects = 1024; /* the list had 184 places */
    constexpr uintptr_t codeField = 0xb8;
    const uintptr_t list = scriptedObjects();
    for (uintptr_t i = 0; list != 0 && i < mostObjects; i++) {
        const auto place = memory::read<ScriptedObject>(list + (i * sizeof(ScriptedObject)));
        if (place.kind != menu::addresses::objectScript.get()) {
            break; /* behind the end */
        }
        if (place.object == 0 || place.record == 0 ||
            memory::readPointer(place.record) != menu::addresses::keypadRecord.get() ||
            !nearest.isNearer(place.object)) {
            continue;
        }
        Safe keypad = {.object = place.object, .code = memory::read<SafeCode>(place.record + codeField)};
        if (readDigits(keypad.code, keypad.digits)) {
            nearest.take(keypad);
        }
    }
}

/* --- Keypads of the story -------------------------------------------------------------------- */

/* A list as the scripts keep it, with its items behind it. */
struct ScriptList {
    uintptr_t kind;
    uint32_t count;
    uint32_t room;
    uint32_t itemSize;
    uint32_t unknown[3];
    uintptr_t itemKind;
};

static_assert(sizeof(ScriptList) == 0x28, "a list of the scripts must match the game");

/* Empty when there is no such list. */
ScriptList readScriptList(uintptr_t address, uint32_t itemSize) {
    const auto list = address != 0 ? memory::read<ScriptList>(address) : ScriptList{};
    return list.kind == menu::addresses::scriptListClass.get() && list.itemSize == itemSize ? list : ScriptList{};
}

/* An item of a list of objects, or 0. */
uintptr_t scriptItem(uintptr_t list, uint32_t number) {
    const bool isThere = number < readScriptList(list, sizeof(uintptr_t)).count;
    return isThere ? memory::readPointer(list + sizeof(ScriptList) + (number * sizeof(uintptr_t))) : 0;
}

/* The part of the game's scripts that has the keypads around the player, or 0. */
uintptr_t keypadScripts() {
    constexpr uintptr_t tableField = 0x15a8;
    constexpr uintptr_t pointerBits = 0xffffffffffffff; /* the highest byte is something else */
    constexpr uintptr_t mostObjects = 256;              /* it was the 19th each time */
    constexpr uintptr_t partsField = 0x20;
    constexpr uint32_t keypadPart = 38;
    const uintptr_t objects = memory::readPointer(menu::addresses::scriptObjects.get());
    const uintptr_t table = objects != 0 ? memory::readPointer(objects + tableField) : 0;
    for (uintptr_t i = 0; table != 0 && i < mostObjects; i++) {
        const uintptr_t object = memory::read<uint64_t>(table + (i * sizeof(uint64_t))) & pointerBits;
        if (object == 0 || memory::readPointer(object) != menu::addresses::scriptServicesClass.get()) {
            continue;
        }
        if (const uintptr_t part = scriptItem(memory::readPointer(object + partsField), keypadPart)) {
            return part;
        }
    }
    return 0;
}

bool readScriptDigits(uintptr_t address, CodeDigits &out) {
    constexpr uint8_t highestDigit = 9;
    const ScriptList list = readScriptList(address, sizeof(uint8_t));
    out = {};
    if (list.itemKind != menu::addresses::scriptDigitClass.get() || list.count > CodeDigits::most) {
        return false;
    }
    for (uint32_t i = 0; i < list.count; i++) {
        const auto digit = memory::read<uint8_t>(address + sizeof(ScriptList) + i);
        if (digit > highestDigit) {
            return false;
        }
        out.digits[i] = digit;
    }
    out.count = static_cast<int32_t>(list.count);
    return out.count > 0;
}

/* Those of each keypad that has a script now. The story ones have no code that could be learned, only digits. Ones from
 * before stay in the list, so each is looked for where its object is. */
void findScriptKeypads(NearestKeypad &nearest) {
    constexpr uintptr_t keypadsField = 0x20;
    constexpr uintptr_t listField = 0x8;
    constexpr uintptr_t scriptField = 0x18;
    constexpr uintptr_t handleField = 0xdc;
    constexpr uintptr_t digitsField = 0xf0;
    constexpr uint32_t mostKeypads = 64;
    const uintptr_t part = keypadScripts();
    const uintptr_t keypads = part != 0 ? memory::readPointer(part + keypadsField) : 0;
    const uintptr_t list = keypads != 0 ? memory::readPointer(keypads + listField) : 0;
    const uint32_t count = readScriptList(list, sizeof(uintptr_t)).count;
    for (uint32_t i = 0; i < count && i < mostKeypads; i++) {
        const uintptr_t item = scriptItem(list, i);
        const uintptr_t script = item != 0 ? memory::readPointer(item + scriptField) : 0;
        if (script == 0) {
            continue;
        }
        Safe keypad = {.object = Entity(memory::read<Handle>(script + handleField)).object()};
        if (keypad.object != 0 && nearest.isNearer(keypad.object) &&
            readScriptDigits(memory::readPointer(script + digitsField), keypad.digits)) {
            nearest.take(keypad);
        }
    }
}

/* The code is 0 for one of the story. */
Safe findKeypad() {
    NearestKeypad nearest;
    findScriptKeypads(nearest);
    findKnownKeypads(nearest); /* comes last, so that one that is in both can be learned */
    return nearest.keypad();
}

/* --- Learning it ----------------------------------------------------------------------------- */

void tell(const Safe &safe, const char *name, const char *news) {
    char code[16];
    TextWriter digits(code);
    for (int32_t i = 0; i < safe.digits.count; i++) {
        digits.append(safe.digits.digits[i]);
    }
    showHelp([&](TextWriter &out) {
        out.append(name ? name : "", name ? ": " : "").write("The code is {1}.", code).append(" ", MenuText{news});
    });
}

constexpr const char *typeItIn = "Type it in yourself.";

/* The name is that of the place, or null. */
void learn(const Safe &safe, const char *name) {
    const Handle player = Player::current().handle();
    if (isFromMission(safe.object)) {
        showProblem("This one belongs to a mission.");
    } else if (!safe.hasCode()) {
        showProblem("This one has no code.");
    } else if (knowsSafeCode(safe.code, player)) {
        tell(safe, name, "You know it already.");
    } else if (teachSafeCode(safe.code, player)) {
        tell(safe, name, "You know it now.");
    } else {
        showProblem("You cannot learn it now.");
    }
}

} // namespace

bool knowsSafeCode(SafeCode code, const Handle &person) {
    return menu::natives::safeCodeKnown.call<bool>(code, person);
}

bool teachSafeCode(SafeCode code, const Handle &person) {
    constexpr bool isKept = true;
    const auto character = menu::natives::pedCharacter.call<Handle>(person);
    if (!character) {
        return false;
    }
    menu::natives::safeCodeTeach.call(code, character, isKept, true, true);
    return knowsSafeCode(code, person);
}

void learnThisSafe() {
    const Safe safe = findSafe();
    if (safe.object == 0) {
        showProblem("There is no safe near you.");
    } else {
        learn(safe, nameOfSafeAt(objectPosition(safe.object)));
    }
}

void learnThisKeypad() {
    const Safe keypad = findKeypad();
    if (keypad.object == 0) {
        showProblem("There is no keypad with a code near you.");
    } else if (keypad.code == 0) {
        tell(keypad, nullptr, typeItIn);
    } else {
        learn(keypad, nullptr);
    }
}

void showStoryKeypad() {
    constexpr uint32_t framesBetween = 15;
    static Handle shown;
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    const Safe keypad = findKeypad();
    const bool isOfStory = keypad.object != 0 && keypad.code == 0;
    const Handle handle = isOfStory ? Entity::of(keypad.object).handle() : Handle{};
    if (isOfStory && handle != shown) {
        tell(keypad, nullptr, typeItIn);
    }
    shown = handle;
}
