#include "misc/police_call.hpp"

#include "common/people.hpp"

using namespace ol;

namespace {

/* What the game's scripts hand over about a crime. What is 0 is left to the game. */
struct CrimeRecord {
    uint32_t unknown1[6];
    float place[4];
    uint32_t crime;
    uint32_t suspect[4]; /* a handle */
    uint32_t unknown2[20];
    int32_t unknown3; /* -1 for the usual */
    uint8_t unknown4[7];
    bool isSeen; /* by somebody who tells the police */
    uint8_t unknown5[2];
    bool hasVehicle; /* the police look for what the suspect drives, too */
    uint8_t unknown6[2];
    bool isCertain; /* nobody has to recognize the suspect first */
    uint8_t unknown7[18];
};
static_assert(offsetof(CrimeRecord, crime) == 0x28);
static_assert(offsetof(CrimeRecord, unknown3) == 0x8c);
static_assert(offsetof(CrimeRecord, isSeen) == 0x97);
static_assert(offsetof(CrimeRecord, hasVehicle) == 0x9a);
static_assert(offsetof(CrimeRecord, isCertain) == 0x9d);
static_assert(sizeof(CrimeRecord) == 176, "the record must match the game");

/* With 2 they come by car and try to arrest first. */
constexpr int32_t stars = 2;

int32_t mostStars() {
    return natives::wantedMax.call<int32_t>(0);
}

/* A kidnapping needs no victim, vehicle or stolen thing. */
void reportCrime(const Person &person) {
    const Vec3 place = person.position();
    CrimeRecord record = {};
    record.crime = textKeyOf("crime_kidnapping");
    record.unknown3 = -1;
    record.isSeen = true;
    record.hasVehicle = true;
    record.isCertain = true;
    __builtin_memcpy(record.place, &place, sizeof record.place);
    __builtin_memcpy(record.suspect, &person.handle(), sizeof record.suspect);
    menu::natives::crimeReport.call(&record);
}

/* Not above the highest level, which the game would raise, and never 0, which ends all chases, also the player's. */
void makeWanted(const Person &person) {
    const int32_t most = mostStars();
    if (most > 0) {
        natives::wantedSet.call(person, most < stars ? most : stars);
    }
}

/* The level alone is 0 during some chases. */
bool isWanted(const Person &person) {
    return natives::wantedLevel.call<int32_t>(person) > 0 || menu::natives::policeActive.call<bool>(person, 0, 1);
}

} // namespace

/* --- One call -------------------------------------------------------------------------------- */

bool PoliceCalls::Call::update() {
    if (!person || !person.isAlive()) {
        return false;
    }
    return number < 0 ? open() : follow();
}

/* The game may need some frames before it accepts them as a suspect. */
bool PoliceCalls::Call::open() {
    constexpr uint32_t mostFrames = 30;
    number = menu::natives::policeCaseOpen.call<int32_t>(person, person.position(), 0, 0, 0, 0, false);
    if (number >= 0) {
        makeWanted(person);
        menu::natives::policeCaseSeen.call(number);
        showHelp("The police are on their way.");
        return true;
    }
    if (frameNumber() - since < mostFrames) {
        showWorking();
        return true;
    }
    showProblem("The police cannot come here now.");
    cancel();
    return false;
}

bool PoliceCalls::Call::follow() {
    constexpr uint32_t framesBetween = 60;
    constexpr uint32_t startFrames = 300; /* until they have to be wanted */
    constexpr uint32_t tipFrames = 2700;  /* the caller tells the police that long where they are */
    const uint32_t age = frameNumber() - since;
    if (age % framesBetween != 0) {
        return true;
    }
    if (isWanted(person)) {
        wasWanted = true;
        if (age < tipFrames) {
            menu::natives::policeCaseSeen.call(number);
        }
        return true;
    }
    if (!wasWanted && age < startFrames) {
        makeWanted(person);
        return true;
    }
    leaveAlone();
    return false;
}

void PoliceCalls::Call::leaveAlone() const {
    if (groupOf(person) != PersonGroup::Police) {
        setGroup(person, group);
    }
}

/* The crime is forgotten too, or the police might still come later. */
void PoliceCalls::Call::cancel() const {
    constexpr uint32_t usualPolice = 0x11ca4541;
    natives::wantedEndChase.call(person, usualPolice, 0, 0);
    natives::wantedForgetCrimes.call(person);
    natives::wantedEndSearch.call(person);
    natives::wantedClear.call(person, 0);
    leaveAlone();
}

/* --- All of them ----------------------------------------------------------------------------- */

const char *PoliceCalls::whyNot() {
    if (isAnyMissionRunning()) {
        return "Not during a mission.";
    }
    return mostStars() <= 0 ? "Set \"Max wanted level\" above 0 first." : nullptr;
}

const char *PoliceCalls::whyNot(const Person &person) const {
    const uint64_t model = person.model();
    for (const Call &call : calls_) {
        if (call.person == person) {
            return "The police are already after them.";
        }
    }
    if (calls_.isFull()) {
        return "The police are busy with your other calls.";
    }
    if (!person.isAlive()) {
        return "They are dead.";
    }
    if (person.isAnimal()) {
        return "The police do not arrest animals.";
    }
    if (person == Player::current() || isFriend(person)) {
        return "They are on your side.";
    }
    if (groupOf(person) == PersonGroup::Police || isOfficer(model)) {
        return "They are officers themselves.";
    }
    return isFromStory(model) || isYoung(model) ? "The police leave this one alone." : nullptr;
}

void PoliceCalls::report(const Person &person) {
    const Call call = {.person = person, .group = groupOf(person), .since = frameNumber()};
    if (calls_.add(call)) {
        menu::natives::pedIgnoreEvents.call(person, false); /* or they would not notice the officers */
        reportCrime(person);
    }
}

void PoliceCalls::update() {
    for (int32_t i = calls_.size() - 1; i >= 0; i--) {
        if (!calls_[i].update()) {
            calls_.remove(i);
        }
    }
}

void PoliceCalls::callOff() {
    for (const Call &call : calls_) {
        if (call.person) {
            call.cancel();
        }
    }
    calls_.clear();
}
