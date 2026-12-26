#include "fitness/records.hpp"

using namespace ol;

namespace fitness {

namespace {

/* --- The memory of the scripts ----------------------------------------------------------------- */

struct ScriptMemory {
    uintptr_t start = 0;
    uint64_t size = 0;

    [[nodiscard]] bool contains(uintptr_t address, uint64_t length) const {
        return address >= start && address - start < size && length <= size - (address - start);
    }
};

ScriptMemory scriptMemory() {
    constexpr uint64_t least = 0x1000;
    constexpr uint64_t most = 0x4000000;
    const uintptr_t start = memory::readPointer(menu::addresses::scriptMemory.get());
    const auto size = memory::read<uint64_t>(menu::addresses::scriptMemorySize.get());
    if (start % sizeof(uint64_t) != 0 || size < least || size > most || !memory::isReadable(start, size)) {
        return {};
    }
    return {.start = start, .size = size};
}

/* Fields of the object that belongs to a person. */
constexpr uint64_t objectName = 0x0c;
constexpr uint64_t objectPerson = 0x14;
constexpr uint64_t objectRecord = 0x50; /* the record is 8 bytes into what this points to */
constexpr uint64_t objectClock = 0x60;
constexpr uint64_t objectSize = 0x68;

/* Fields of the record. */
constexpr uint64_t recordSize = 0x70;
constexpr uint64_t recordTimes = 0x68;
constexpr uint64_t levelOf[skills] = {0x14, 0x20, 0x2c};
constexpr uint64_t partOf[skills] = {0x18, 0x24, 0};
constexpr uint64_t weeksOf[skills] = {0x1c, 0x28, 0};
constexpr uint64_t pointsOf[skills] = {0x18, 0x24, 0x30}; /* the sum of the amounts */
constexpr uint64_t amountsOf[skills] = {0x50, 0x58, 0x60};

struct Names {
    uint32_t name;
    uint32_t person;
};
constexpr Names namesOf[people] = {
    {.name = textKeyOf("player_lucia"), .person = 0xb3634b85},
    {.name = textKeyOf("player_jason"), .person = 0x25350e5c},
};

uintptr_t objects[people]; /* where they were found last */

uintptr_t recordOf(const ScriptMemory &scripts, uintptr_t object, const Names &names) {
    if (!scripts.contains(object, objectSize) || memory::read<uint32_t>(object + objectName) != names.name ||
        memory::read<uint32_t>(object + objectPerson) != names.person) {
        return 0;
    }
    const auto holder = memory::read<uintptr_t>(object + objectRecord);
    if (!scripts.contains(holder, sizeof(uint64_t) + recordSize)) {
        return 0;
    }
    const uintptr_t record = holder + sizeof(uint64_t);
    if (memory::read<uint32_t>(record) != names.name) {
        return 0;
    }
    for (const uint64_t level : levelOf) {
        if (memory::read<uint32_t>(record + level) >= static_cast<uint32_t>(mostLevel)) {
            return 0;
        }
    }
    return record;
}

/* Looks through all of it, which takes some milliseconds, so not more often than every two seconds. */
void findObjects(const ScriptMemory &scripts) {
    constexpr uint32_t pause = 60; /* frames */
    static uint32_t lookedAt;
    if (lookedAt != 0 && frameNumber() - lookedAt < pause) {
        return;
    }
    lookedAt = frameNumber() | 1U;
    for (uint64_t at = 0; at + objectSize <= scripts.size; at += sizeof(uint64_t)) {
        const uintptr_t object = scripts.start + at;
        const uint32_t name = *reinterpret_cast<const volatile uint32_t *>(object + objectName);
        for (int32_t i = 0; i < people; i++) {
            if (name == namesOf[i].name && recordOf(scripts, object, namesOf[i]) != 0) {
                objects[i] = object;
            }
        }
    }
}

/* A list in the memory of the scripts, of pairs of a time or amount and what it is for. */
struct PairList {
    uintptr_t first = 0;
    int32_t count = 0;
    int32_t room = 0;
    uintptr_t countAt = 0; /* 0 when it does not look like a list */
};

PairList pairsAt(uintptr_t field) {
    constexpr uint32_t most = 0x1000;
    constexpr uint64_t header = 0x28;
    constexpr uint64_t pairSize = 8;
    const ScriptMemory scripts = scriptMemory();
    const auto list = memory::read<uintptr_t>(field);
    if (!scripts.contains(list, 0x18)) {
        return {};
    }
    const auto data = memory::read<uintptr_t>(list + 0x8);
    const auto count = memory::read<uint32_t>(list + 0x10);
    if (!scripts.contains(data, header)) {
        return {};
    }
    const auto room = memory::read<uint32_t>(data + 0x8);
    if (count > room || room > most || !scripts.contains(data, header + (count * pairSize))) {
        return {};
    }
    const bool isAllThere = scripts.contains(data, header + (room * pairSize));
    return {.first = data + header,
            .count = static_cast<int32_t>(count),
            .room = static_cast<int32_t>(isAllThere ? room : count),
            .countAt = list + 0x10};
}

/* --- Bodies ------------------------------------------------------------------------------------ */

constexpr uint64_t models[people] = {0x6b13b6b43f959856, 0xfbf1dae41545b75d};

/* Which of the two it is, or `people` when that is not known, as with another model or before they are there. */
int32_t personIn(uintptr_t block) {
    const uintptr_t object = memory::readPointer(block + 0x8);
    const uintptr_t archetype = object != 0 ? memory::readPointer(object + values::entityArchetype.get()) : 0;
    const uint64_t model = archetype != 0 ? memory::read<uint64_t>(archetype + values::archetypeModel.get()) : 0;
    int32_t i = 0;
    while (i < people && models[i] != model) {
        i++;
    }
    return i;
}

/* The game lists both, in an order that is not certain. */
uintptr_t blockOf(Who who) {
    constexpr uint32_t leastSize = 0x138;
    constexpr uint32_t mostSize = 0x1000;
    const uintptr_t manager = memory::readPointer(menu::addresses::personStats.get());
    const uintptr_t first = manager != 0 ? memory::readPointer(manager) : 0;
    const uint32_t size = manager != 0 ? memory::read<uint32_t>(manager + 0x8) : 0;
    if (first == 0 || size < leastSize || size > mostSize) {
        return 0;
    }
    const auto wanted = static_cast<int32_t>(who);
    const int32_t inFirst = personIn(first);
    const int32_t inSecond = personIn(first + size);
    if (inFirst == inSecond) {
        return 0;
    }
    if (inFirst == wanted || (inFirst == people && inSecond != wanted)) {
        return first;
    }
    return first + size;
}

/* One value: the number itself twice, and the steps around it. */
constexpr uint64_t statOwner = 0x08;
constexpr uint64_t statWhole = 0x18;
constexpr uint64_t statMost = 0x28;
constexpr uint64_t statExact = 0x2c;
constexpr uint64_t statFrom = 0x30;
constexpr uint64_t statTo = 0x34;

/* The value and the copy that the game works with. */
constexpr uint64_t statsOf[skills][2] = {{0x30, 0x120}, {0x38, 0x128}, {0x40, 0x130}};

uintptr_t statAt(uintptr_t block, uint64_t field) {
    const uintptr_t stat = memory::readPointer(block + field);
    if (stat == 0 || memory::read<uintptr_t>(stat + statOwner) != block ||
        memory::read<int32_t>(stat + statMost) != mostBody) {
        return 0;
    }
    const auto whole = memory::read<int32_t>(stat + statWhole);
    const auto exact = memory::read<int32_t>(stat + statExact);
    const bool isSane = whole >= 0 && whole <= mostBody && exact == whole;
    return isSane ? stat : 0;
}

/* --- Relationship ------------------------------------------------------------------------------ */

/* The story keeps it between two limits, which are not always 0 and 100. */
uintptr_t bond() {
    const uintptr_t manager = memory::readPointer(menu::addresses::relationship.get());
    if (manager == 0) {
        return 0;
    }
    const auto now = memory::read<int32_t>(manager + 0x17c);
    const auto most = memory::read<int32_t>(manager + 0x188);
    const auto least = memory::read<int32_t>(manager + 0x18c);
    const bool areLimits = least >= 0 && least <= most && most <= mostRelationship;
    return areLimits && now >= 0 && now <= mostRelationship ? manager : 0; /* it may be outside of them after a change */
}

constexpr int32_t indexOf(Skill skill) {
    return static_cast<int32_t>(skill);
}

} // namespace

AppRecord AppRecord::of(Who who) {
    const auto i = static_cast<int32_t>(who);
    AppRecord result;
    const ScriptMemory scripts = areKnown(needs<appNeeds>) ? scriptMemory() : ScriptMemory{};
    if (scripts.size == 0) {
        return result;
    }
    if (recordOf(scripts, objects[i], namesOf[i]) == 0) {
        findObjects(scripts);
    }
    result.record_ = recordOf(scripts, objects[i], namesOf[i]);
    result.now_ = result ? memory::read<int32_t>(objects[i] + objectClock) : 0;
    return result;
}

int32_t AppRecord::level(Skill skill) const {
    return record_ != 0 ? memory::read<int32_t>(record_ + levelOf[indexOf(skill)]) + 1 : 0;
}

void AppRecord::clearAmounts(Skill skill) const {
    const PairList pairs = pairsAt(record_ + amountsOf[indexOf(skill)]);
    for (int32_t i = 0; i < pairs.count; i++) {
        memory::write<int32_t>(pairs.first + (i * 8) + 4, 0);
    }
}

/* So that the game knows of it at once, and can tell the player. */
static void tellLevel(uint32_t name, Skill skill, int32_t level) {
    constexpr uint32_t stats[skills] = {0xba36579a, 0x151fa137, 0xe391e9e5};
    for (const Names &names : namesOf) {
        if (names.name == name && menu::natives::fitnessLevelChanged.isKnown()) {
            menu::natives::fitnessLevelChanged.call(names.person, stats[indexOf(skill)], level - 1);
        }
    }
}

bool AppRecord::setLevel(Skill skill, int32_t level) const {
    if (record_ == 0 || level < 1 || level > mostLevel) {
        return false;
    }
    if (level == this->level(skill)) {
        return true;
    }
    if (skill != Skill::Focus) { /* the way to the next level starts again */
        memory::write<int32_t>(record_ + partOf[indexOf(skill)], 0);
        memory::write<int32_t>(record_ + weeksOf[indexOf(skill)], 0);
        clearAmounts(skill);
    }
    if (!memory::write<int32_t>(record_ + levelOf[indexOf(skill)], level - 1)) {
        return false;
    }
    tellLevel(memory::read<uint32_t>(record_), skill, level);
    return true;
}

int32_t AppRecord::weeks(Skill skill) const {
    if (record_ == 0 || skill == Skill::Focus) {
        return 0;
    }
    return clamp(memory::read<int32_t>(record_ + weeksOf[indexOf(skill)]), 0, weeksPerLevel);
}

int32_t AppRecord::points(Skill skill) const {
    return record_ != 0 ? memory::read<int32_t>(record_ + pointsOf[indexOf(skill)]) : 0;
}

bool AppRecord::finishWeek(Skill skill) const {
    if (record_ == 0 || skill == Skill::Focus) {
        return false;
    }
    const int32_t done = weeks(skill) + 1;
    if (done >= weeksPerLevel && level(skill) < mostLevel) {
        return setLevel(skill, level(skill) + 1);
    }
    memory::write<int32_t>(record_ + partOf[indexOf(skill)], 0);
    clearAmounts(skill);
    return memory::write<int32_t>(record_ + weeksOf[indexOf(skill)], clamp(done, 0, weeksPerLevel));
}

/* One more training in the list, so that the list and the sum still agree. */
bool AppRecord::addPoints(Skill skill, int32_t points) const {
    const PairList pairs = pairsAt(record_ + amountsOf[indexOf(skill)]);
    if (pairs.countAt == 0 || pairs.room == 0 || now_ <= 0) {
        return false;
    }
    if (pairs.count < pairs.room) {
        const uintptr_t added = pairs.first + (pairs.count * 8);
        memory::write<int32_t>(added, now_);
        memory::write<int32_t>(added + 4, points);
        memory::write<int32_t>(pairs.countAt, pairs.count + 1);
    } else {
        const uintptr_t last = pairs.first + ((pairs.count - 1) * 8) + 4;
        memory::write<int32_t>(last, memory::read<int32_t>(last) + points);
    }
    const uintptr_t sum = record_ + pointsOf[indexOf(skill)];
    return memory::write<int32_t>(sum, memory::read<int32_t>(sum) + points);
}

bool AppRecord::prepareLevel(Skill skill) const {
    /* More than enough. By the rings of the app a week is about 60 points, and a level of Focus about 200. */
    constexpr int32_t weekPoints = 200;
    constexpr int32_t focusPoints = 300;
    if (record_ == 0 || level(skill) >= mostLevel) {
        return false;
    }
    const int32_t wanted = skill == Skill::Focus ? focusPoints : weekPoints;
    const auto points = memory::read<int32_t>(record_ + pointsOf[indexOf(skill)]);
    if (points < wanted && !addPoints(skill, wanted - points)) {
        return false;
    }
    if (skill != Skill::Focus && weeks(skill) < weeksPerLevel - 1) {
        memory::write<int32_t>(record_ + weeksOf[indexOf(skill)], weeksPerLevel - 1);
    }
    return true;
}

template <typename Change> void AppRecord::changeTimes(int32_t first, int32_t last, Change change) const {
    if (record_ == 0 || now_ <= 0) {
        return;
    }
    const PairList pairs = pairsAt(record_ + recordTimes);
    for (int32_t i = 0; i < pairs.count; i++) {
        const uintptr_t pair = pairs.first + (i * 8);
        const auto kind = memory::read<int32_t>(pair + 4);
        const auto time = memory::read<int32_t>(pair);
        if (kind >= first && kind <= last && change(time) != time) {
            memory::write<int32_t>(pair, change(time));
        }
    }
}

void AppRecord::keepTrainingOpen() const {
    constexpr int32_t hour = 3600;
    constexpr int32_t least = 12 * hour;
    constexpr int32_t given = 24 * hour;
    const int32_t now = now_;
    changeTimes(0, 1, [now](int32_t time) { return time < now + least ? now + given : time; });
}

void AppRecord::endBreaks() const {
    constexpr int32_t minute = 60;
    const int32_t now = now_;
    changeTimes(3, 4, [now](int32_t time) { return time > now - minute ? now - minute : time; });
}

int32_t bodyOf(Who who, Skill skill) {
    const uintptr_t block = areKnown(needs<bodyNeeds>) ? blockOf(who) : 0;
    const uintptr_t stat = block != 0 ? statAt(block, statsOf[indexOf(skill)][0]) : 0;
    return stat != 0 ? memory::read<int32_t>(stat + statWhole) : -1;
}

/* The game counts four of these: health, stamina, stamina in fights and focus. It works them out again from its
 * statistics, for example after loading, so they have to agree. */
void keepBody(Who who, int32_t attribute, int32_t value) {
    constexpr int32_t secondAttributes = 30;
    constexpr uint32_t statGroups[] = {0xe118b47e, 0x87f41b44};
    constexpr uint32_t stats[] = {0x9dcaff51, 0xbce54899, 0x5370ce85, 0x3fcf821a};
    constexpr uint32_t characters[people] = {0x2fe5af54, 0x257e5bac};
    constexpr uint32_t endOfName = 0xffffffff;
    const auto i = static_cast<int32_t>(who);
    menu::natives::characterSetAttribute.call(characters[i], attribute, value);
    menu::natives::characterSetAttribute.call(characters[i], attribute + secondAttributes, value);
    for (const uint32_t group : statGroups) {
        const uint32_t name[] = {group, stats[attribute], namesOf[i].person, endOfName};
        menu::natives::statSet.call(&name, value);
    }
}

bool keepBody(Who who, Skill skill, int32_t value) {
    if (!areKnown(needs<menu::natives::characterSetAttribute, menu::natives::statSet>)) {
        return false;
    }
    keepBody(who, static_cast<int32_t>(skill), value);
    if (skill == Skill::Focus) {
        constexpr int32_t focus = 3;
        keepBody(who, focus, value);
    }
    return true;
}

bool setBody(Who who, Skill skill, int32_t value) {
    const uintptr_t block = areKnown(needs<bodyNeeds>) ? blockOf(who) : 0;
    if (block == 0 || value < 0 || value > mostBody) {
        return false;
    }
    const uintptr_t places[] = {statAt(block, statsOf[indexOf(skill)][0]), statAt(block, statsOf[indexOf(skill)][1])};
    if (places[0] == 0 || places[1] == 0) {
        return false;
    }
    for (const uintptr_t stat : places) {
        memory::write<int32_t>(stat + statWhole, value);
        memory::write<int32_t>(stat + statExact, value);
        memory::write<int32_t>(stat + statFrom, value);
        memory::write<int32_t>(stat + statTo, value < mostBody ? value + 1 : mostBody);
    }
    return true;
}

int32_t relationship() {
    const uintptr_t manager = areKnown(needs<relationshipNeeds>) ? bond() : 0;
    return manager != 0 ? memory::read<int32_t>(manager + 0x17c) : -1;
}

/* The game's own way, which it also shows at once. The story keeps the points between two limits, and sometimes does
 * not let them change; both are put back. */
bool changeRelationship(int32_t value) {
    constexpr uint64_t mostField = 0x188;
    constexpr uint64_t leastField = 0x18c;
    constexpr uint64_t lockedField = 0x191;
    const uintptr_t manager = areKnown(needs<relationshipNeeds, relationshipNatives>) ? bond() : 0;
    if (manager == 0 || value < 0 || value > mostRelationship) {
        return false;
    }
    const auto most = memory::read<int32_t>(manager + mostField);
    const auto least = memory::read<int32_t>(manager + leastField);
    const auto locked = memory::read<uint8_t>(manager + lockedField);
    const bool isOutside = value > most || value < least;
    if (isOutside) {
        menu::natives::relationshipSetMax.call(mostRelationship, 0);
        menu::natives::relationshipSetMin.call(0, 0);
    }
    memory::write<uint8_t>(manager + lockedField, 0);
    menu::natives::relationshipSetPoints.call(value, 0);
    if (isOutside) {
        menu::natives::relationshipSetMax.call(most, 0);
        menu::natives::relationshipSetMin.call(least, 0);
    }
    memory::write<uint8_t>(manager + lockedField, locked);
    return true;
}

void settleRelationship(int32_t value) {
    constexpr int32_t starts[] = {21, 61, 86}; /* of the second name of it, and the ones after that */
    constexpr uint64_t lockedField = 0x191;
    const uintptr_t manager = areKnown(needs<relationshipNeeds, relationshipNatives>) ? bond() : 0;
    if (manager == 0) {
        return;
    }
    int32_t tier = 0;
    for (const int32_t start : starts) {
        tier += value >= start ? 1 : 0;
    }
    const auto locked = memory::read<uint8_t>(manager + lockedField);
    memory::write<uint8_t>(manager + lockedField, 0);
    menu::natives::relationshipSetTier.call(tier, 0);
    memory::write<uint8_t>(manager + lockedField, locked);
}

bool setRelationship(int32_t value) {
    const uintptr_t manager = areKnown(needs<relationshipNeeds>) ? bond() : 0;
    const bool isHeld = manager != 0 && memory::read<uint16_t>(manager + 0x190) != 0;
    if (manager == 0 || isHeld || value < 0 || value > mostRelationship) {
        return false;
    }
    return memory::write<int32_t>(manager + 0x17c, value);
}

} // namespace fitness
