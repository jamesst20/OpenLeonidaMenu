#include "misc/mission_conditions.hpp"

using namespace ol;

namespace {

constexpr uint32_t jason = textKeyOf("jason");
constexpr uint32_t lucia = textKeyOf("lucia");

/* 0 when it is somebody else. */
uint32_t currentCharacter() {
    struct Character {
        uint32_t unknown;
        uint32_t name;
    };
    const uintptr_t ped = memory::readPointer(addresses::playerPed.get());
    const Character *const character =
        ped != 0 ? menu::addresses::characterOf.function<const Character *(uintptr_t ped)>()(ped) : nullptr;
    return character ? character->name : 0;
}

} // namespace

MissionConditions MissionConditions::of(const MissionPart &part) {
    MissionConditions found;
    for (const uintptr_t condition : findConditions(part)) {
        const uintptr_t kind = memory::readPointer(condition);
        if (kind == menu::addresses::missionNeedsCharacter.get()) {
            found.readCharacters(condition);
        } else if (kind == menu::addresses::missionNeedsHour.get()) {
            found.readHours(condition);
        }
    }
    return found;
}

void MissionConditions::readCharacters(uintptr_t condition) {
    constexpr uintptr_t countField = 0x14;
    constexpr uintptr_t listField = 0x18;
    constexpr uint32_t most = 8;
    struct Allowed {
        uint32_t name;
        uint8_t when;
    };
    constexpr uint8_t onlyTogether = 2; /* not for a player who comes alone */
    const uintptr_t list = memory::readPointer(condition + listField);
    const auto count = memory::read<uint32_t>(condition + countField);
    bool hasJason = false;
    bool hasLucia = false;
    for (uint32_t i = 0; i < count && i < most; i++) {
        const auto allowed = memory::read<Allowed>(list + (i * sizeof(Allowed)));
        hasJason = hasJason || (allowed.name == jason && allowed.when != onlyTogether);
        hasLucia = hasLucia || (allowed.name == lucia && allowed.when != onlyTogether);
    }
    if (hasJason || hasLucia) {
        allowsJason_ = allowsJason_ && hasJason;
        allowsLucia_ = allowsLucia_ && hasLucia;
    }
}

void MissionConditions::readHours(uintptr_t condition) {
    constexpr uintptr_t hoursField = 0xc;
    constexpr int32_t hoursInDay = 24;
    struct Hours {
        int32_t first;
        int32_t end;
    };
    const auto hours = memory::read<Hours>(condition + hoursField);
    if (hours.first >= 0 && hours.first < hoursInDay && hours.end >= 0 && hours.end <= hoursInDay) {
        hasHours_ = true;
        firstHour_ = hours.first;
        endHour_ = hours.end;
    }
}

bool MissionConditions::fitsHour() const {
    if (!hasHours_) {
        return true;
    }
    const int32_t hour = World::time().hour;
    return firstHour_ < endHour_ ? hour >= firstHour_ && hour < endHour_ : hour >= firstHour_ || hour < endHour_;
}

bool MissionConditions::fitsCharacter() const {
    if (allowsJason_ && allowsLucia_) {
        return true;
    }
    const uint32_t character = currentCharacter();
    return character == 0 || (character == jason && allowsJason_) || (character == lucia && allowsLucia_);
}

/* nullptr when it does not matter. */
const char *MissionConditions::onlyCharacter() const {
    if (allowsJason_ == allowsLucia_) {
        return nullptr;
    }
    return allowsJason_ ? "Jason" : "Lucia";
}

void MissionConditions::write(TextWriter &out) const {
    const char *const character = onlyCharacter();
    if (character) {
        out.append(character);
    }
    if (hasHours_) {
        out.append(character ? ", " : "").write("{1}:00 to {2}:00", firstHour_, endHour_);
    }
}

void MissionConditions::writeProblem(TextWriter &out) const {
    const char *const character = fitsCharacter() ? nullptr : onlyCharacter();
    if (character) {
        out.write("needs {1}", character);
    }
    if (!fitsHour()) {
        out.append(character ? ", " : "").write("opens at {1}:00", firstHour_);
    }
}
