#include "stats/fitness.hpp"

using namespace ol;

namespace {

constexpr uint32_t hour = 3600; /* seconds */
constexpr uint32_t mealLasts = 28 * hour;
constexpr uint32_t sleepLasts = 48 * hour;

/* In the object of a character. */
constexpr uintptr_t objectOwner = 0x0c;
constexpr uintptr_t objectStats = 0x14;
constexpr uintptr_t objectData = 0x50;
constexpr uintptr_t objectPauses = 0x5c;
constexpr uint32_t isNotPlayed = 0x4; /* one of the pauses */
constexpr uintptr_t objectTime = 0x60;
constexpr uintptr_t objectShownBodyType = 0x6c; /* for the fitness app */
constexpr uintptr_t objectTired = 0x80;
constexpr uintptr_t objectHungry = 0x81;
constexpr uintptr_t objectSize = 0x90;

/* In its data, which starts with the owner too. */
constexpr uintptr_t dataStart = 8;
constexpr uintptr_t dataBodyType = 0x4;
constexpr uintptr_t dataBodyFat = 0x8;
constexpr int32_t fatRatings = 4;
constexpr uintptr_t dataTimers = 0x68;

/* In the data of a skill. Focus has its points where the others have those of this session. */
constexpr uintptr_t skillPoints = 4;
constexpr uintptr_t skillSessions = 8;
constexpr int32_t sessionsForLevel = 3;

namespace timers {

constexpr uint32_t cardio = 0;
constexpr uint32_t strength = 1;
constexpr uint32_t cooldown = 3;
constexpr uint32_t otherCooldown = 4;
constexpr uint32_t sleep = 8;
constexpr uint32_t meal = 9;

} // namespace timers

struct CharacterIds {
    uint32_t owner;
    uint32_t stats;
};

constexpr CharacterIds characterIds[characterCount] = {
    {.owner = 0xd058819f, .stats = 0xb3634b85}, /* Lucia */
    {.owner = 0x072b3ff4, .stats = 0x25350e5c}, /* Jason */
};

const CharacterIds &idsOf(Character who) {
    return characterIds[static_cast<int32_t>(who)];
}

struct SkillPlace {
    uintptr_t data;
    uintptr_t log; /* the list of trainings */
    uint32_t stat;
    uint8_t kind;
    uint8_t timer;
};

constexpr SkillPlace skillPlaces[] = {
    {.data = 0x14, .log = 0x50, .stat = 0xba36579a, .kind = 1, .timer = timers::strength},
    {.data = 0x20, .log = 0x58, .stat = 0x151fa137, .kind = 0, .timer = timers::cardio},
    {.data = 0x2c, .log = 0x60, .stat = 0xe391e9e5, .kind = 3, .timer = 0},
};
static_assert(count(skillPlaces) == count(allSkills), "one place for each skill");

const SkillPlace &placeOf(Skill skill) {
    return skillPlaces[static_cast<int32_t>(skill)];
}

/* A list of the game with pairs of numbers. */
class PairList {
  public:
    explicit PairList(uintptr_t list) : list_(list) {
        constexpr uint32_t most = 0x1000;
        const uintptr_t memory = list ? memory::readPointer(list + 8) : 0;
        const uint32_t size = memory ? memory::read<uint32_t>(list + countPlace) : 0;
        const uint32_t capacity = memory ? memory::read<uint32_t>(memory + 8) : 0;
        if (size <= capacity && capacity <= most) {
            first_ = memory + 0x28;
            size_ = size;
            capacity_ = capacity;
        }
    }

    [[nodiscard]] uint32_t size() const { return size_; }

    /* Where the numbers of a pair are. */
    [[nodiscard]] uintptr_t firstOf(uint32_t index) const { return first_ + (index * sizeof(uint64_t)); }
    [[nodiscard]] uintptr_t secondOf(uint32_t index) const { return firstOf(index) + sizeof(uint32_t); }

    /* The first number of the pair with this second one, or 0. */
    [[nodiscard]] uintptr_t find(uint32_t second) const {
        for (uint32_t i = 0; i < size_; i++) {
            if (memory::read<uint32_t>(secondOf(i)) == second) {
                return firstOf(i);
            }
        }
        return 0;
    }

    void add(uint32_t first, uint32_t second) {
        if (size_ < capacity_) {
            memory::write<uint32_t>(firstOf(size_), first);
            memory::write<uint32_t>(secondOf(size_), second);
            size_++;
            memory::write<uint32_t>(list_ + countPlace, size_);
        }
    }

  private:
    static constexpr uintptr_t countPlace = 0x10;

    uintptr_t list_;
    uintptr_t first_ = 0;
    uint32_t size_ = 0;
    uint32_t capacity_ = 0;
};

int32_t percentOf(int64_t part, int64_t whole) {
    if (part <= 0 || whole <= 0) {
        return 0;
    }
    return part < whole ? static_cast<int32_t>(part * 100 / whole) : 100;
}

/* What the game asks for on a level, counted from 0. */
struct LevelRules {
    int32_t unknown[2];
    int32_t points;
    int32_t hours;
};

/* All zeros when there is no such level. */
LevelRules rulesOf(Character who, Skill skill, int32_t level) {
    bool isFound = false; // NOLINT(misc-const-correctness): the native writes it
    const auto rules =
        menu::natives::fitnessLevel.call<uintptr_t>(idsOf(who).owner, placeOf(skill).kind, level, &isFound);
    return isFound ? memory::read<LevelRules>(rules) : LevelRules{};
}

uintptr_t objects[characterCount]; /* 0 before they are found */
uint64_t searched;                 /* how much of the memory */

bool isObjectOf(Character who, uintptr_t object) {
    return memory::read<uint32_t>(object + objectOwner) == idsOf(who).owner &&
           memory::read<uint32_t>(object + objectStats) == idsOf(who).stats;
}

} // namespace

/* The game moves the data when it loads a save. */
Fitness Fitness::of(Character who) {
    uintptr_t &object = objects[static_cast<int32_t>(who)];
    const uintptr_t data = object && isObjectOf(who, object) ? memory::readPointer(object + objectData) : 0;
    if (!data || memory::read<uint32_t>(data + dataStart) != idsOf(who).owner) {
        object = 0;
        return {who, 0, 0};
    }
    return {who, object, data + dataStart};
}

Fitness Fitness::ofPlayed() {
    static Character last;
    for (const Character who : allCharacters) {
        const Fitness fitness = of(who);
        if (fitness && (memory::read<uint32_t>(fitness.object_ + objectPauses) & isNotPlayed) == 0) {
            last = who;
        }
    }
    return of(last);
}

void Fitness::forget() {
    for (uintptr_t &object : objects) {
        object = 0;
    }
    searched = 0;
}

void Fitness::search() {
    constexpr uintptr_t memorySize = 0x38;
    constexpr uint64_t smallestMemory = 0x10000;
    constexpr uint64_t largestMemory = 0x8000000;
    constexpr uint64_t searchedAtOnce = 0x100000;
    constexpr uint64_t alignment = 16;
    if (of(Character::Lucia) && of(Character::Jason)) {
        return;
    }
    const uintptr_t memory = memory::readPointer(menu::addresses::fitnessMemory.get());
    const auto size = memory::read<uint64_t>(menu::addresses::fitnessMemory.get() + memorySize);
    if (!memory || size < smallestMemory || size > largestMemory) {
        return;
    }
    const uint64_t last = size - objectSize;
    const uint64_t end = searched + searchedAtOnce < last ? searched + searchedAtOnce : last;
    for (uint64_t at = searched; at <= end; at += alignment) {
        for (const Character who : allCharacters) {
            uintptr_t &object = objects[static_cast<int32_t>(who)];
            if (!object && isObjectOf(who, memory + at)) {
                object = memory + at;
            }
        }
    }
    searched = end == last ? 0 : end;
}

uint32_t Fitness::now() const {
    return memory::read<uint32_t>(object_ + objectTime);
}

int32_t Fitness::levelOf(Skill skill) const {
    return memory::read<int32_t>(data_ + placeOf(skill).data);
}

int32_t Fitness::windowSeconds(Skill skill) const {
    return rulesOf(who_, skill, levelOf(skill)).hours * static_cast<int32_t>(hour);
}

int32_t Fitness::readProgress(Skill skill) const {
    const int64_t points = rulesOf(who_, skill, levelOf(skill)).points;
    if (points <= 0) {
        return 100; /* there is no next level */
    }
    const uintptr_t own = data_ + placeOf(skill).data;
    const auto scored = memory::read<int32_t>(own + skillPoints);
    if (skill == Skill::Focus) {
        return percentOf(scored, points);
    }
    const auto sessions = memory::read<int32_t>(own + skillSessions);
    return percentOf((sessions * points) + scored, points * sessionsForLevel);
}

int32_t Fitness::readWindow(Skill skill) const {
    const PairList list(memory::readPointer(data_ + dataTimers));
    const uintptr_t end = list.find(placeOf(skill).timer);
    const int32_t length = windowSeconds(skill);
    const int64_t left = end ? static_cast<int64_t>(memory::read<uint32_t>(end)) - now() : 0;
    return percentOf(left + (length / 200), length); /* to the nearest percent */
}

SkillState Fitness::read(Skill skill) const {
    return {
        .level = levelOf(skill) + 1,
        .progress = readProgress(skill),
        .window = hasWindow(skill) ? readWindow(skill) : 0,
    };
}

void Fitness::setLevel(Skill skill, int32_t level) const {
    if (!*this) {
        return;
    }
    const uintptr_t own = data_ + placeOf(skill).data;
    memory::write<int32_t>(own, level - 1);
    if (skill != Skill::Focus) {
        memory::write<int32_t>(own + skillPoints, 0);
        memory::write<int32_t>(own + skillSessions, 0);
    }
    menu::natives::fitnessLevelChanged.call(idsOf(who_).stats, placeOf(skill).stat, level - 1);
}

/* The game adds up the points of the trainings, so the last one gets all of them. */
void Fitness::logTraining(Skill skill, int32_t points) const {
    PairList log(memory::readPointer(data_ + placeOf(skill).log));
    if (log.size() == 0 && points > 0) {
        log.add(now(), static_cast<uint32_t>(points));
        return;
    }
    for (uint32_t i = 0; i < log.size(); i++) {
        memory::write<int32_t>(log.secondOf(i), i + 1 == log.size() ? points : 0);
    }
}

void Fitness::setProgress(Skill skill, int32_t percent) const {
    const int32_t points = *this ? rulesOf(who_, skill, levelOf(skill)).points : 0;
    if (points <= 0) {
        return;
    }
    const uintptr_t own = data_ + placeOf(skill).data;
    const int32_t sessions = skill == Skill::Focus ? 1 : sessionsForLevel;
    int32_t scored = ((points * sessions * percent) + 99) / 100;
    if (skill != Skill::Focus) {
        memory::write<int32_t>(own + skillSessions, scored / points);
        scored %= points;
    }
    memory::write<int32_t>(own + skillPoints, scored);
    logTraining(skill, scored);
}

void Fitness::setWindow(Skill skill, int32_t percent) const {
    const int32_t length = *this ? windowSeconds(skill) : 0;
    if (length <= 0) {
        return;
    }
    const uint32_t end = now() + static_cast<uint32_t>(static_cast<int64_t>(length) * percent / 100);
    PairList list(memory::readPointer(data_ + dataTimers));
    if (const uintptr_t timer = list.find(placeOf(skill).timer)) {
        memory::write<uint32_t>(timer, end);
    } else {
        list.add(end, placeOf(skill).timer);
    }
}

void Fitness::setTimer(uint32_t timer, uint32_t time) const {
    const PairList list(memory::readPointer(data_ + dataTimers));
    if (const uintptr_t found = list.find(timer)) {
        memory::write<uint32_t>(found, time);
    }
}

int32_t Fitness::leftOf(uint32_t timer, uint32_t seconds) const {
    const uintptr_t time = *this ? PairList(memory::readPointer(data_ + dataTimers)).find(timer) : 0;
    const int64_t passed = time ? static_cast<int64_t>(now()) - memory::read<uint32_t>(time) : 0;
    return percentOf(seconds - passed + (seconds / 200), seconds); /* to the nearest percent */
}

void Fitness::setLeft(uint32_t timer, uint32_t seconds, int32_t percent) const {
    if (*this) {
        setTimer(timer, now() - (seconds / 100 * static_cast<uint32_t>(100 - percent)));
    }
}

int32_t Fitness::food() const {
    return leftOf(timers::meal, mealLasts);
}

int32_t Fitness::rest() const {
    return leftOf(timers::sleep, sleepLasts);
}

void Fitness::setFood(int32_t percent) const {
    setLeft(timers::meal, mealLasts, percent);
}

void Fitness::setRest(int32_t percent) const {
    setLeft(timers::sleep, sleepLasts, percent);
}

int32_t Fitness::bodyType() const {
    return *this ? memory::read<int32_t>(data_ + dataBodyType) : -1;
}

void Fitness::setBodyType(int32_t type) const {
    if (!*this || type < 0) {
        return;
    }
    const int32_t numbers[] = {type, type % fatRatings, type};
    const uintptr_t places[] = {data_ + dataBodyType, data_ + dataBodyFat, object_ + objectShownBodyType};
    for (int32_t i = 0; i < count(places); i++) {
        if (memory::read<int32_t>(places[i]) != numbers[i]) {
            memory::write<int32_t>(places[i], numbers[i]);
        }
    }
}

void Fitness::setCondition(bool isTired, bool isHungry) const {
    constexpr uint32_t longAgo = 192 * hour;
    if (!*this) {
        return;
    }
    setTimer(timers::sleep, isTired ? now() - longAgo : now());
    setTimer(timers::meal, isHungry ? now() - longAgo : now());
    memory::write<uint8_t>(object_ + objectTired, isTired ? 1 : 0);
    memory::write<uint8_t>(object_ + objectHungry, isHungry ? 1 : 0);
}

void Fitness::skipTrainingCooldown() const {
    constexpr uint32_t secondsAgo = 60;
    if (*this) {
        setTimer(timers::cooldown, now() - secondsAgo);
        setTimer(timers::otherCooldown, now() - secondsAgo);
    }
}
