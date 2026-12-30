#include "world/this_safe.hpp"

#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "teleport/locations.hpp"

using namespace ol;

namespace {

using CodeName = uint32_t;

/* What a script passes along to say which data it wants. */
struct DataKind {
    uint8_t unknown[0x18];
    uint32_t name;
};

static_assert(offsetof(DataKind, name) == 0x18, "the kind must match the game");

struct CodeLock {
    const DataKind *kind;
    uint8_t unknown[0x10];
    CodeName code; /* 0 when it takes none */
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
    CodeName code = 0;
    CodeDigits digits = {};

    [[nodiscard]] bool hasCode() const { return digits.count > 0; }
};

bool readDigits(CodeName code, CodeDigits &out) {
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

/* --- Learning it ----------------------------------------------------------------------------- */

bool isKnown(CodeName code) {
    return menu::natives::safeCodeKnown.call<bool>(code, Player::current());
}

/* The game keeps what a character knows. What only a person knows is not in the save. */
bool teach(CodeName code) {
    constexpr bool isKept = true;
    const auto character = menu::natives::pedCharacter.call<Handle>(Player::current());
    if (!character) {
        return false;
    }
    menu::natives::safeCodeTeach.call(code, character, isKept, true, true);
    return isKnown(code);
}

void tell(const Safe &safe, const char *news) {
    const char *const name = nameOfSafeAt(objectPosition(safe.object));
    char code[16];
    TextWriter digits(code);
    for (int32_t i = 0; i < safe.digits.count; i++) {
        digits.append(safe.digits.digits[i]);
    }
    showHelp([&](TextWriter &out) {
        out.append(name ? name : "", name ? ": " : "").write("The code is {1}.", code).append(" ", MenuText{news});
    });
}

} // namespace

void learnThisSafe() {
    const Safe safe = findSafe();
    if (safe.object == 0) {
        showProblem("There is no safe near you.");
    } else if (isFromMission(safe.object)) {
        showProblem("This one belongs to a mission.");
    } else if (!safe.hasCode()) {
        showProblem("This one has no code.");
    } else if (isKnown(safe.code)) {
        tell(safe, "You know it already.");
    } else if (teach(safe.code)) {
        tell(safe, "You know it now.");
    } else {
        showProblem("You cannot learn it now.");
    }
}
