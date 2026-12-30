#include "stats/character.hpp"

#include "self/body_rating.hpp"
#include "stats/fitness.hpp"

using namespace ol;

namespace {

/* --- What the game keeps --------------------------------------------------------------------- */

/* Its statistics have other names for the characters than the rest of the game. */
struct CharacterIds {
    uint32_t name;
    uint32_t stats;
};

constexpr CharacterIds characterIds[characterCount] = {
    {.name = 0x2fe5af54, .stats = 0xb3634b85}, /* Lucia */
    {.name = 0x257e5bac, .stats = 0x25350e5c}, /* Jason */
};

const CharacterIds &idsOf(Character who) {
    return characterIds[static_cast<int32_t>(who)];
}

struct Profile {
    int32_t tier;
    float value;
};

constexpr const char *profileNames[] = {"Psychopathic", "Ruthless", "Hardened", "Professional", nullptr};
constexpr Icon profileIcons[] = {
    {.texture = icons::skull},
    {.texture = icons::mask, .color = colors::teal, .back = icons::octagon},
    {.texture = icons::person, .color = colors::teal, .back = icons::disc},
    {.texture = icons::trophy, .color = colors::teal, .back = icons::square},
};
constexpr Profile profiles[] = {
    {.tier = 2, .value = -85.0F},
    {.tier = 4, .value = -56.0F},
    {.tier = 5, .value = -26.0F},
    {.tier = 7, .value = 0.0F},
};
static_assert(count(profileNames) == count(profiles) + 1, "one name for each profile");

constexpr int32_t unknownProfile = -1; /* between two of them */

int32_t readProfile(Character who) {
    const auto tier = menu::natives::profileTier.call<int32_t>(idsOf(who).name);
    for (int32_t i = 0; i < count(profiles); i++) {
        if (profiles[i].tier == tier) {
            return i;
        }
    }
    return unknownProfile;
}

void setProfile(Character who, float value) {
    constexpr int32_t onlyWorse = 3; /* the state of a profile that has no way back */
    const uint32_t name = idsOf(who).name;
    if (menu::natives::profileState.call<int32_t>(name) == onlyWorse) {
        menu::natives::profileSetState.call(name, 0);
    }
    menu::natives::profileSet.call(name, value);
}

/* Their numbers in the game: health, stamina, melee stamina and focus. */
constexpr int32_t attributeCount = 4;

int32_t readAttribute(Character who, int32_t attribute) {
    return menu::natives::characterAttribute.call<int32_t>(idsOf(who).name, attribute);
}

/* The game keeps each attribute twice, and also in its statistics. */
void setAttribute(Character who, int32_t attribute, int32_t value) {
    constexpr int32_t secondAttributes = 30;
    constexpr uint32_t statGroups[] = {0xe118b47e, 0x87f41b44};
    constexpr uint32_t stats[attributeCount] = {0x9dcaff51, 0xbce54899, 0x5370ce85, 0x3fcf821a};
    constexpr uint32_t endOfName = 0xffffffff;
    const CharacterIds &ids = idsOf(who);
    menu::natives::characterSetAttribute.call(ids.name, attribute, value);
    menu::natives::characterSetAttribute.call(ids.name, attribute + secondAttributes, value);
    for (const uint32_t group : statGroups) {
        const uint32_t statName[] = {group, stats[attribute], ids.stats, endOfName};
        menu::natives::statSet.call(&statName, value);
    }
}

/* --- The sheet of a character ---------------------------------------------------------------- */

constexpr IntRange attributeRange = {.min = 0, .max = 100, .step = 10};
constexpr IntRange levelRange = {.min = 1, .max = SkillState::mostLevel, .step = 1, .initial = 1};
constexpr IntRange luciaStrengthRange = {
    .min = 1,
    .max = mostLevelOf(Character::Lucia, Skill::Strength),
    .step = 1,
    .initial = 1,
};
constexpr IntRange percentRange = {.min = 0, .max = 100, .step = 10};

namespace condition {

constexpr int32_t decidedByGame = 0;
constexpr int32_t tired = 2;
constexpr int32_t hungry = 3;
constexpr int32_t tiredAndHungry = 4;
constexpr const char *names[] = {"Game's own", "Good health", "Tired", "Hungry", "Tired & hungry", nullptr};

} // namespace condition

/* What the page of one character shows and changes. */
struct Sheet {
    explicit constexpr Sheet(Character character) : who(character) {}

    constexpr SkillState &operator[](Skill skill) { return skills[static_cast<int32_t>(skill)]; }

    [[nodiscard]] bool isChanged() const {
        return lockProfile || lockFitness || noCooldown || condition != condition::decidedByGame ||
               body != BodyRating{};
    }

    void refresh() {
        refreshProfile();
        refreshFitness();
        for (int32_t i = 0; i < attributeCount; i++) {
            attributes[i] = readAttribute(who, i);
        }
    }

    void changeProfile() {
        isProfileKnown = true;
        setProfile(who, profiles[profile].value);
    }

    void resetProfile() {
        constexpr float usual = -25.0F;
        lockProfile = false;
        setProfile(who, usual);
    }

    void changeAttribute(int32_t attribute) { setAttribute(who, attribute, attributes[attribute]); }

    /* A new level starts without progress, so that is given again. */
    void changeLevel(Skill skill) {
        const Fitness fitness = Fitness::of(who);
        fitness.setLevel(skill, (*this)[skill].level);
        fitness.setProgress(skill, (*this)[skill].progress);
    }

    void changeProgress(Skill skill) { Fitness::of(who).setProgress(skill, (*this)[skill].progress); }
    void changeWindow(Skill skill) { Fitness::of(who).setWindow(skill, (*this)[skill].window); }

    /* Leaves the fifth level of strength to who asks for it, but does not take it away. */
    void maxAll() {
        for (int32_t i = 0; i < attributeCount; i++) {
            attributes[i] = attributeRange.max;
            changeAttribute(i);
        }
        if (!isFitnessKnown) {
            showProblem("The game has no fitness to change yet.");
            return;
        }
        for (const Skill skill : allSkills) {
            const int32_t level = (*this)[skill].level;
            (*this)[skill] = {
                .level = level > SkillState::mostLevel ? level : SkillState::mostLevel,
                .progress = percentRange.max,
                .window = percentRange.max,
            };
            changeLevel(skill);
            if (hasWindow(skill)) {
                changeWindow(skill);
            }
        }
    }

    Character who;
    int32_t profile = 0;
    int32_t attributes[attributeCount] = {};
    SkillState skills[count(allSkills)];
    int32_t condition = condition::decidedByGame;
    BodyRating body;
    int32_t gameBodyType = BodyRating::noType; /* as last read */
    bool lockProfile = false;
    bool lockFitness = false;
    bool noCooldown = false;

    /* Whether they were read from the game yet. */
    bool isProfileKnown = false;
    bool isFitnessKnown = false;

    void refreshProfile() {
        const int32_t now = readProfile(who);
        if (lockProfile && isProfileKnown) {
            if (now != profile) {
                setProfile(who, profiles[profile].value);
            }
        } else if (now != unknownProfile) {
            profile = now;
            isProfileKnown = true;
        }
    }

    void refreshFitness() {
        const Fitness fitness = Fitness::of(who);
        if (!fitness) {
            return;
        }
        for (const Skill skill : allSkills) {
            if (lockFitness && isFitnessKnown) {
                keepSkill(skill, fitness.read(skill));
            } else {
                (*this)[skill] = fitness.read(skill);
            }
        }
        isFitnessKnown = true;
        if (noCooldown) {
            fitness.skipTrainingCooldown();
        }
        if (condition != condition::decidedByGame) {
            const bool isBoth = condition == condition::tiredAndHungry;
            fitness.setCondition(isBoth || condition == condition::tired, isBoth || condition == condition::hungry);
        }
        /* The game works the body type out again once a day. A rating that was not chosen is the game's, so what is
         * read stays right for it. */
        gameBodyType = fitness.bodyType();
        fitness.setBodyType(body.typeWith(gameBodyType));
    }

    /* Whether the game changed a percentage by more than rounding. */
    static bool hasMoved(int32_t now, int32_t kept) { return now > kept + 1 || now < kept - 1; }

    void keepSkill(Skill skill, const SkillState &now) {
        const SkillState &kept = (*this)[skill];
        if (now.level != kept.level) {
            changeLevel(skill);
        } else if (hasMoved(now.progress, kept.progress)) {
            changeProgress(skill);
        }
        if (hasWindow(skill) && hasMoved(now.window, kept.window)) {
            changeWindow(skill);
        }
    }
};

Sheet lucia(Character::Lucia);
Sheet jason(Character::Jason);

bool wasOpened; /* nothing has to be read before that */

void frame() {
    constexpr uint32_t refreshFrames = 30;
    keptBodyTypes[static_cast<int32_t>(Character::Lucia)] = lucia.body.typeWith(lucia.gameBodyType);
    keptBodyTypes[static_cast<int32_t>(Character::Jason)] = jason.body.typeWith(jason.gameBodyType);
    const bool isShown = wasOpened && isMenuOpen();
    if (!isShown && !lucia.isChanged() && !jason.isChanged()) {
        return;
    }
    Fitness::search();
    if (frameNumber() % refreshFrames == 0) {
        lucia.refresh();
        jason.refresh();
    }
}

constexpr Setting settings[] = {
    {"lock_profile_lucia", lucia.lockProfile, false},
    {"lock_fitness_lucia", lucia.lockFitness, false},
    {"no_training_cooldown_lucia", lucia.noCooldown, false},
    {"condition_lucia", lucia.condition, condition::names, condition::decidedByGame},
    {"muscle_rating_lucia", lucia.body.muscle, luciaMuscleNames, 0},
    {"fat_rating_lucia", lucia.body.fat, bodyRatingNames, 0},
    {"lock_profile_jason", jason.lockProfile, false},
    {"lock_fitness_jason", jason.lockFitness, false},
    {"no_training_cooldown_jason", jason.noCooldown, false},
    {"condition_jason", jason.condition, condition::names, condition::decidedByGame},
    {"muscle_rating_jason", jason.body.muscle, bodyRatingNames, 0},
    {"fat_rating_jason", jason.body.fat, bodyRatingNames, 0},
};

/* --- The pages ------------------------------------------------------------------------------- */

constexpr const OffsetId *profileNeeds = needs<menu::natives::profileTier, menu::natives::profileState,
                                               menu::natives::profileSetState, menu::natives::profileSet>;
constexpr const OffsetId *attributeNeeds =
    needs<menu::natives::characterAttribute, menu::natives::characterSetAttribute, menu::natives::statSet>;
constexpr const OffsetId *skillNeeds = needs<fitnessNeeds>;

constexpr Item badge(const Item &item, uint32_t texture, uint32_t color) {
    return item.icon(texture, color, icons::discDark);
}

constexpr Item healthBadge(const Item &item) {
    return badge(item, icons::heartPlain, colors::pink);
}

constexpr Item staminaBadge(const Item &item) {
    return badge(item, icons::bolt, colors::teal);
}

constexpr Item focusBadge(const Item &item) {
    return badge(item, icons::eye, colors::violet);
}

constexpr Item skillBadge(const Item &item, Skill skill) {
    if (skill == Skill::Strength) {
        return item.icon(icons::weights);
    }
    return skill == Skill::Cardio ? staminaBadge(item) : focusBadge(item);
}

// NOLINTBEGIN(readability-redundant-parentheses): a false alarm about items in templates
template <Sheet &sheet, int32_t index> constexpr Item attribute(const char *label) {
    return Number(label, sheet.attributes[index], attributeRange)
        .onChange([] { sheet.changeAttribute(index); })
        .needs(attributeNeeds);
}

template <Sheet &sheet, Skill skill> constexpr Item level(const char *label) {
    constexpr bool hasFifth = &sheet == &lucia && skill == Skill::Strength;
    const Item item = Number(label, sheet[skill].level, hasFifth ? luciaStrengthRange : levelRange);
    return skillBadge(item.onChange([] { sheet.changeLevel(skill); }).needs(skillNeeds), skill);
}

template <Sheet &sheet, Skill skill> constexpr Item progress(const char *label) {
    const Item item = Number(label, sheet[skill].progress, percentRange, "%");
    return skillBadge(item.onChange([] { sheet.changeProgress(skill); }).needs(skillNeeds), skill);
}

template <Sheet &sheet, Skill skill> constexpr Item window(const char *label) {
    const Item item = Number(label, sheet[skill].window, percentRange, "%");
    return skillBadge(item.onChange([] { sheet.changeWindow(skill); }).needs(skillNeeds), skill);
}

template <Sheet &sheet> constexpr Item muscleRating() {
    if constexpr (&sheet == &lucia) {
        return Choice("Muscle rating", sheet.body.muscle, luciaMuscleNames)
            .about("Keeps this rating and its body; Max Enhanced always has a low body fat rating");
    } else {
        return Choice("Muscle rating", sheet.body.muscle, bodyRatingNames)
            .about("Keeps this rating and its body; with Game's own, training can change it again");
    }
}

template <Sheet &sheet>
constexpr Item sheetItems[] = {
    Section("Profile"),
    Choice("Criminal profile", sheet.profile, profileNames)
        .icons(profileIcons)
        .onChange([] { sheet.changeProfile(); })
        .needs(profileNeeds)
        .about("What the game thinks of how this character plays"),
    Toggle("Lock profile", sheet.lockProfile)
        .foundBy("freeze")
        .icon(icons::lock)
        .needs(profileNeeds)
        .about("The game cannot change the criminal profile"),
    Action("Reset profile", [] { sheet.resetProfile(); })
        .icon(icons::person, colors::teal, icons::disc)
        .needs(profileNeeds)
        .about("Gives back the usual profile and switches Lock profile off"),
    Section("Attributes"),
    healthBadge(attribute<sheet, 0>("Max health").about("The most health this character can have")),
    staminaBadge(attribute<sheet, 1>("Max stamina").about("The most stamina this character can have")),
    staminaBadge(attribute<sheet, 2>("Max fighting stamina")
                     .foundBy("melee")
                     .about("The most stamina this character can have in fights without a gun")),
    focusBadge(attribute<sheet, 3>("Max focus").about("The most focus this character can have")),
    Section("Fitness"),
    level<sheet, Skill::Strength>("Strength level").about("Only Lucia can have level 5"),
    progress<sheet, Skill::Strength>("Strength progress").about("How much of the way to the next level is done"),
    window<sheet, Skill::Strength>("Strength time left")
        .about("How long you can wait with training before you lose progress"),
    level<sheet, Skill::Cardio>("Cardio level").about("From 1 to 4"),
    progress<sheet, Skill::Cardio>("Cardio progress").about("How much of the way to the next level is done"),
    window<sheet, Skill::Cardio>("Cardio time left")
        .about("How long you can wait with training before you lose progress"),
    level<sheet, Skill::Focus>("Focus level").about("From 1 to 4"),
    progress<sheet, Skill::Focus>("Focus progress").about("How much of the way to the next level is done"),
    Section("Body & nutrition"),
    muscleRating<sheet>().icon(icons::weights).needs(skillNeeds),
    Choice("Body fat rating", sheet.body.fat, bodyRatingNames)
        .icon(icons::weights)
        .needs(skillNeeds)
        .about("Keeps this rating and its body; with Game's own, meals can change it again"),
    Section("Training"),
    Toggle("Lock fitness", sheet.lockFitness)
        .icon(icons::lock)
        .needs(skillNeeds)
        .about("The levels, progress and time left above stay as they are"),
    Toggle("No training cooldown", sheet.noCooldown)
        .icon(icons::weights)
        .needs(skillNeeds)
        .about("You can train again at once"),
    healthBadge(Choice("Condition", sheet.condition, condition::names)
                    .needs(skillNeeds)
                    .about("Good health: never tired or hungry")),
    Action("Max out everything", [] { sheet.maxAll(); })
        .foundBy("all")
        .icon(icons::arrowUp)
        .needs(attributeNeeds)
        .about("All attributes and fitness of this character"),
};

template <Sheet &sheet> void openSheet(const Page & /*page*/) {
    wasOpened = true;
    sheet.refresh();
}
// NOLINTEND(readability-redundant-parentheses)

} // namespace

const Feature characterFeature = {.settings = settings, .frame = frame};

const Page luciaPage = {.title = "Lucia", .items = sheetItems<lucia>, .opened = openSheet<lucia>};
const Page jasonPage = {.title = "Jason", .items = sheetItems<jason>, .opened = openSheet<jason>};
