#include "fitness/fitness.hpp"

#include "common/common.hpp"
#include "fitness/records.hpp"

using namespace ol;
using fitness::AppRecord;
using fitness::Skill;
using fitness::Who;

namespace {

int32_t person;
int32_t bondLevel;
int32_t levels[fitness::skills]; /* from 0 */
int32_t bodies[fitness::skills];
bool keepsTraining;
bool hasNoBreaks;
bool keepsBody;
uint32_t wantedBodies[fitness::people * fitness::skills]; /* what was set, plus 1; 0 is left to the game */

constexpr const char *personNames[] = {"Lucia", "Jason", nullptr};
constexpr const char *levelNames[] = {"Level 1", "Level 2", "Level 3", "Level 4", nullptr};
constexpr IntRange percent = {.min = 0, .max = 100, .step = 5, .initial = 100};
constexpr Skill allSkills[] = {Skill::Strength, Skill::Stamina, Skill::Focus};
constexpr Who everyone[] = {Who::Lucia, Who::Jason};

uint32_t &wantedBody(Who who, Skill skill) {
    return wantedBodies[(static_cast<int32_t>(who) * fitness::skills) + static_cast<int32_t>(skill)];
}

/* Also when the game does not have the person now: it is set as soon as it does. */
bool putBody(Who who, Skill skill, int32_t value) {
    wantedBody(who, skill) = static_cast<uint32_t>(value) + 1;
    fitness::keepBody(who, skill, value);
    return fitness::setBody(who, skill, value);
}

/* The game goes back to its own numbers after a while and after loading. */
void holdBodies() {
    for (const Who who : everyone) {
        for (const Skill skill : allSkills) {
            const uint32_t wanted = wantedBody(who, skill);
            if (wanted == 0 || wanted > fitness::mostBody + 1U) {
                continue;
            }
            const auto value = static_cast<int32_t>(wanted) - 1;
            const int32_t now = fitness::bodyOf(who, skill);
            if (now >= 0 && now != value) {
                fitness::setBody(who, skill, value);
            }
        }
    }
}

void leaveBodies() {
    for (uint32_t &wanted : wantedBodies) {
        wanted = 0;
    }
    showHelp("Strength, stamina and focus are the game's again.");
}

Who chosen() {
    return static_cast<Who>(person);
}

/* What the game has now. */
void look() {
    const AppRecord record = AppRecord::of(chosen());
    for (const Skill skill : allSkills) {
        const auto i = static_cast<int32_t>(skill);
        levels[i] = record ? record.level(skill) - 1 : 0;
        const int32_t body = fitness::bodyOf(chosen(), skill);
        bodies[i] = body >= 0 ? body : 0;
    }
    const int32_t bond = fitness::relationship();
    bondLevel = bond >= 0 ? bond : 0;
}

void open(const Page & /*page*/) {
    look();
}

/* Says so when it did not work, and shows again what the game has. */
void finish(bool worked, const char *done) {
    showHelp(worked ? done : "The game does not have it now. Try again while you walk around.");
    look();
}

void applyBond() {
    static Task settling;
    static int32_t wanted;
    wanted = bondLevel;
    bool worked = fitness::changeRelationship(wanted);
    if (worked) {
        settling.cancel();
        settling = Scheduler::later({.frames = 10}, [] { fitness::settleRelationship(wanted); });
    } else {
        worked = fitness::setRelationship(wanted);
    }
    showHelp(worked ? "Relationship changed. If the game does not show it, save and load that save."
                    : "The game does not let it change now. Try again later.");
    look();
}

template <Skill skill> void applyLevel() {
    finish(AppRecord::of(chosen()).setLevel(skill, levels[static_cast<int32_t>(skill)] + 1), "Level changed.");
}

template <Skill skill> void applyBody() {
    finish(putBody(chosen(), skill, bodies[static_cast<int32_t>(skill)]),
           keepsBody ? "Changed, and kept there." : "Changed, until the game changes it back.");
}

void finishWeeks() {
    const AppRecord record = AppRecord::of(chosen());
    const bool strength = record.finishWeek(Skill::Strength);
    const bool stamina = record.finishWeek(Skill::Stamina);
    finish(strength && stamina, "This week's training is done.");
}

void prepareLevels() {
    constexpr const char *names[] = {"strength", "stamina", "focus"};
    const AppRecord record = AppRecord::of(chosen());
    char text[128];
    TextWriter out(text);
    out.append("Ready for the next level: ");
    int32_t ready = 0;
    bool isAtTop = static_cast<bool>(record);
    for (const Skill skill : allSkills) {
        isAtTop = isAtTop && record.level(skill) == fitness::mostLevel;
        if (record.prepareLevel(skill)) {
            out.append(ready++ > 0 ? ", " : "", names[static_cast<int32_t>(skill)]);
        }
    }
    record.keepTrainingOpen();
    record.endBreaks();
    out.append(". Now train once.");
    finish(ready > 0 || isAtTop, isAtTop ? "All levels are at 4 already." : text);
}

template <Skill skill> void writePoints(TextWriter &out) {
    const AppRecord record = AppRecord::of(chosen());
    if (record) {
        out.append(record.points(skill));
    } else {
        out.append("-");
    }
}

void maxOut() {
    bool worked = true;
    for (const Who who : everyone) {
        const AppRecord record = AppRecord::of(who);
        for (const Skill skill : allSkills) {
            worked = record.setLevel(skill, fitness::mostLevel) && worked;
            worked = putBody(who, skill, fitness::mostBody) && worked;
        }
    }
    finish(worked, "Lucia and Jason are at their best.");
}

template <Skill skill> void writeWeeks(TextWriter &out) {
    const AppRecord record = AppRecord::of(chosen());
    if (record) {
        out.append(record.weeks(skill), " of ", fitness::weeksPerLevel);
    } else {
        out.append("-");
    }
}

void frame() {
    constexpr uint32_t often = 30; /* frames */
    if (!isEvery(often)) {
        return;
    }
    if (keepsBody) {
        holdBodies();
    }
    if (!keepsTraining && !hasNoBreaks) {
        return;
    }
    for (const Who who : everyone) {
        const AppRecord record = AppRecord::of(who);
        if (keepsTraining) {
            record.keepTrainingOpen();
        }
        if (hasNoBreaks) {
            record.endBreaks();
        }
    }
}

constexpr Setting settings[] = {
    {"fitness_person", person, personNames, 0},
    {"fitness_keeps_training", keepsTraining, false},
    {"fitness_no_breaks", hasNoBreaks, false},
    {"fitness_keeps_body", keepsBody, true},
    {"fitness_bodies", wantedBodies},
};

constexpr auto allNeeds = listOf<fitness::appNeeds, fitness::bodyNeeds>;

constexpr Item items[] = {
    Action("Max out Lucia and Jason", maxOut)
        .icon(icons::star)
        .about("All fitness levels to 4, and strength, stamina and focus to 100.")
        .needs(needs<allNeeds>),
    Section("Together"),
    Number("Relationship", bondLevel, percent, "%")
        .icon(icons::heart)
        .about("Press Cross to use it. It is part of the story, and of your save.")
        .onConfirm(applyBond)
        .needs(needs<fitness::relationshipNeeds>),
    Section("Person"),
    Choice("Person", person, personNames).icon(icons::person).about("For the rows below.").onChange(look),
    Section("Fitness app"),
    Choice("Strength level", levels[0], levelNames)
        .withoutPosition()
        .about("Press Cross to use it.")
        .onConfirm(applyLevel<Skill::Strength>)
        .needs(needs<fitness::appNeeds>),
    Choice("Stamina level", levels[1], levelNames)
        .withoutPosition()
        .about("The app calls it cardio. Press Cross to use it.")
        .onConfirm(applyLevel<Skill::Stamina>)
        .needs(needs<fitness::appNeeds>),
    Choice("Focus level", levels[2], levelNames)
        .withoutPosition()
        .about("Press Cross to use it.")
        .onConfirm(applyLevel<Skill::Focus>)
        .needs(needs<fitness::appNeeds>),
    Info("Strength weeks done", writeWeeks<Skill::Strength>).needs(needs<fitness::appNeeds>),
    Info("Stamina weeks done", writeWeeks<Skill::Stamina>).needs(needs<fitness::appNeeds>),
    Info("Focus points", writePoints<Skill::Focus>).needs(needs<fitness::appNeeds>),
    Action("Next training levels up", prepareLevels)
        .about("Gives the points for the next level. Then do a workout, or something for focus, and the game raises it.")
        .needs(needs<fitness::appNeeds>),
    Action("Finish this week's training", finishWeeks)
        .about("Counts a full week of strength and stamina. The third one raises the level.")
        .needs(needs<fitness::appNeeds>),
    Toggle("Keep the training time open", keepsTraining)
        .about("The time to train again does not run out, for both.")
        .needs(needs<fitness::appNeeds>),
    Toggle("No break between trainings", hasNoBreaks).about("For both.").needs(needs<fitness::appNeeds>),
    Section("Body"),
    Toggle("Keep what I set", keepsBody)
        .about("Holds the rows below where you put them, also after loading. The game changes them back otherwise.")
        .needs(needs<fitness::bodyNeeds>),
    Number("Strength", bodies[0], percent, "%")
        .about("What the body can do now. Press Cross to use it.")
        .onConfirm(applyBody<Skill::Strength>)
        .needs(needs<fitness::bodyNeeds>),
    Number("Stamina", bodies[1], percent, "%")
        .about("What the body can do now. Press Cross to use it.")
        .onConfirm(applyBody<Skill::Stamina>)
        .needs(needs<fitness::bodyNeeds>),
    Number("Focus", bodies[2], percent, "%")
        .about("What the body can do now. Press Cross to use it.")
        .onConfirm(applyBody<Skill::Focus>)
        .needs(needs<fitness::bodyNeeds>),
    Action("Leave them to the game again", leaveBodies).about("For both. Forgets what you set.").needs(needs<fitness::bodyNeeds>),
};

} // namespace

const Feature fitnessFeature = {.settings = settings, .frame = frame};

const Page fitnessPage = {.title = "Fitness and relationship", .items = items, .opened = open, .hasFixedRows = true};
