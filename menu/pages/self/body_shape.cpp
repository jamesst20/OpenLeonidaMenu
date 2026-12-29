#include "self/body_shape.hpp"

#include "common/parts.hpp"
#include "common/shapes.hpp"
#include "common/slot_changes.hpp"
#include "common/slot_names.hpp"
#include "self/body_sliders.hpp"
#include "self/model.hpp"

using namespace ol;

namespace {

/* The parts of a body, by group. */
enum class BodyPart : uint8_t {
    Build,
    BodyFat,
    Muscle,
    MuscleLook,
    ChestFat,
    ChestMuscle,
    BreastSize,
    BreastVolume,
    BreastLift,
    BreastSpacing,
    ChestHeight,
    BellyFat,
    BellyMuscle,
    BellyRoundness,
    BellyShape,
    LoveHandlesFat,
    LoveHandlesMuscle,
    HipFat,
    HipMuscle,
    HipHeight,
    ButtFat,
    ButtMuscle,
    ButtVolume,
    ThighFat,
    ThighMuscle,
    ThighWidth,
    CalfFat,
    CalfMuscle,
    ShoulderFat,
    ShoulderMuscle,
    UpperArmFat,
    UpperArmMuscle,
    ArmMuscle,
    ForearmFat,
    ForearmMuscle,
    BackFat,
    BackMuscle,
    NeckFat,
    NeckMuscle,
};
constexpr int32_t bodyParts = static_cast<int32_t>(BodyPart::NeckMuscle) + 1;

/* The game's id for each group. */
struct GroupId {
    BodyPart part;
    uint32_t id;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of GroupId
constexpr GroupId groupIds[] = {
    {BodyPart::Build, 0x1e047664},
    {BodyPart::BodyFat, 0x2f4a4518},
    {BodyPart::Muscle, 0x0fb7213c},
    {BodyPart::MuscleLook, 0x17602c9c},
    {BodyPart::ChestFat, 0xa0247e2d},
    {BodyPart::ChestMuscle, 0xf40f8855},
    {BodyPart::BreastSize, 0xe52a2d00},
    {BodyPart::BreastVolume, 0x1f4b44fb},
    {BodyPart::BreastLift, 0x7bea1930},
    {BodyPart::BreastSpacing, 0xe6ddd8d7},
    {BodyPart::ChestHeight, 0xe740422f},
    {BodyPart::BellyFat, 0x79e3b7fc},
    {BodyPart::BellyMuscle, 0x8b6ed8a8},
    {BodyPart::BellyRoundness, 0x7adb761f},
    {BodyPart::BellyShape, 0x3cb669d0},
    {BodyPart::LoveHandlesFat, 0xaf401fa6},
    {BodyPart::LoveHandlesMuscle, 0xfec9c3cd},
    {BodyPart::HipFat, 0x6dd0c267},
    {BodyPart::HipMuscle, 0x19e080d1},
    {BodyPart::HipHeight, 0xfc5db08d},
    {BodyPart::ButtFat, 0x767601ee},
    {BodyPart::ButtMuscle, 0x127bfc6a},
    {BodyPart::ButtVolume, 0xc3f0ff7d},
    {BodyPart::ThighFat, 0x5cd3731a},
    {BodyPart::ThighMuscle, 0x90dcc65a},
    {BodyPart::ThighWidth, 0x1bf7abf8},
    {BodyPart::CalfFat, 0xb9cb66e9},
    {BodyPart::CalfMuscle, 0x3d021a99},
    {BodyPart::ShoulderFat, 0xbd8b3095},
    {BodyPart::ShoulderMuscle, 0x4267dd15},
    {BodyPart::UpperArmFat, 0x6a110f78},
    {BodyPart::UpperArmMuscle, 0x89082bae},
    {BodyPart::ArmMuscle, 0x1a1d2a69},
    {BodyPart::ForearmFat, 0x06ace83b},
    {BodyPart::ForearmMuscle, 0x209f6d73},
    {BodyPart::BackFat, 0x472d14af},
    {BodyPart::BackMuscle, 0xfabd7980},
    {BodyPart::NeckFat, 0x455c2057},
    {BodyPart::NeckMuscle, 0x0d1e1e17},
};
// NOLINTEND(modernize-use-designated-initializers)

constexpr bool isInOrder() {
    for (int32_t i = 0; i < count(groupIds); i++) {
        if (static_cast<int32_t>(groupIds[i].part) != i) {
            return false;
        }
    }
    return count(groupIds) == bodyParts;
}
static_assert(isInOrder(), "one id for each part");

/* --- The parts to choose from ---------------------------------------------------------------- */

constexpr int32_t build = static_cast<int32_t>(BodyPart::Build);

PartGroup groups[bodyParts] = {};
int32_t values[bodyParts];
IntRange ranges[bodyParts] = {};

/* Groups of this size go both ways from the part in the middle: the game lists what adds first, then what takes away,
 * then that one. In the other groups the part that changes nothing is the last. */
constexpr int32_t bothWays = 21;
constexpr int32_t middle = 10;

uint32_t partAt(int32_t group, int32_t value) {
    const PartGroup &parts = groups[group];
    int32_t place = value - 1;
    if (parts.size() == bothWays && value < middle) {
        place = bothWays - 2 - value;
    } else if (parts.size() == bothWays) {
        place = value == middle ? bothWays - 1 : value - middle - 1;
    } else if (value == 0) {
        place = parts.size() - 1;
    }
    return place >= 0 && place < parts.size() ? parts[place] : 0;
}

int32_t normalValue(int32_t group) {
    if (group == build) {
        return 1;
    }
    return groups[group].size() == bothWays ? middle : 0;
}

/* Keeps the builds for the same body as the one that is worn. */
void filterBuilds(const PartList::Parts &worn) {
    constexpr uint32_t bodyProperty = 0xfa177698; /* which bodies a build is for */
    PartGroup &builds = groups[build];
    uint32_t wanted = 0;
    for (const uint32_t part : builds) {
        if (worn.has(part)) {
            wanted = partProperty(part, bodyProperty);
        }
    }
    for (int32_t i = builds.size() - 1; i >= 0; i--) {
        if (wanted == 0 || partProperty(builds[i], bodyProperty) != wanted) {
            builds.remove(i);
        }
    }
}

PartList::Parts wornParts() {
    if (!isPlayerCharacter()) {
        return {};
    }
    const PartList list = PartList::open();
    if (!list) {
        return {};
    }
    list.copyWorn(Player::current());
    const PartList::Parts worn = list.parts();
    list.close();
    return worn;
}

void readBody() {
    uint32_t ids[bodyParts];
    for (int32_t i = 0; i < bodyParts; i++) {
        ids[i] = groupIds[i].id;
    }
    const PartList::Parts worn = wornParts();
    readPartGroups(ids, groups);
    filterBuilds(worn);
    for (int32_t i = 0; i < bodyParts; i++) {
        if (worn.isEmpty()) {
            groups[i].clear();
        }
        const int32_t parts = groups[i].size();
        if (parts == 0) {
            values[i] = 0;
            ranges[i] = {};
            continue;
        }
        values[i] = normalValue(i);
        ranges[i] = {.min = i == build ? 1 : 0, .max = i == build ? parts : parts - 1};
        for (int32_t value = ranges[i].min; value <= ranges[i].max; value++) {
            if (worn.has(partAt(i, value))) {
                values[i] = value;
            }
        }
    }
}

/* --- Changing the body ----------------------------------------------------------------------- */

/* Puts the changed parts on together, and saves the body a moment after the last change. */
class BodyChanger {
  public:
    void change(int32_t group) { changed_ |= bitOf(group); }

    [[nodiscard]] bool isBusy() const { return isLoading_ || changed_ != 0; }

    void update() {
        if (isLoading_) {
            finish();
        } else if (changed_ != 0) {
            start();
        } else if (isUnsaved_ && frameNumber() - wornSince_ >= saveFrames) {
            save();
        }
    }

  private:
    static constexpr uint32_t loadFrames = 300;
    static constexpr uint32_t saveFrames = 45;

    static uint64_t bitOf(int32_t group) { return 1ULL << static_cast<uint32_t>(group); }

    void start() {
        const uint64_t changed = changed_;
        changed_ = 0;
        player_ = Player::current();
        list_ = isPlayerCharacter() ? PartList::open() : PartList();
        if (!list_) {
            showProblem("The game cannot change the body now.");
            return;
        }
        list_.copyWorn(player_);
        for (int32_t i = 0; i < bodyParts; i++) {
            if ((changed & bitOf(i)) != 0) {
                replaceParts(i);
            }
        }
        body_ = list_.startLoading();
        loadStart_ = frameNumber();
        isLoading_ = static_cast<bool>(body_);
        if (!isLoading_) {
            list_.close();
            showProblem("The game does not have this body.");
        }
    }

    void replaceParts(int32_t group) const {
        for (const uint32_t part : groups[group]) {
            list_.remove(part);
        }
        if (const uint32_t part = partAt(group, values[group])) {
            list_.add(part);
        }
    }

    void finish() {
        if (Player::current() == player_) {
            if (body_.isLoaded()) {
                player_.wearEdited(body_);
                wornSince_ = frameNumber();
                isUnsaved_ = !hasOtherModel(); /* the body of somebody else does not belong into the story */
            } else if (frameNumber() - loadStart_ < loadFrames) {
                return;
            } else {
                showProblem("The body did not load. Try again.");
            }
        }
        list_.close();
        isLoading_ = false;
    }

    void save() {
        isUnsaved_ = false;
        const PartList list = Player::current() == player_ ? PartList::open() : PartList();
        if (!list) {
            return;
        }
        if (list.copyBody(player_)) {
            list.saveAsBody();
        }
        list.close();
    }

    uint64_t changed_ = 0; /* one bit for each group */
    Player player_;
    PartList list_;
    Outfit body_;
    uint32_t loadStart_ = 0;
    uint32_t wornSince_ = 0;
    bool isLoading_ = false;
    bool isUnsaved_ = false;
};

BodyChanger changer;

void changePart(const Item &item) {
    changer.change(static_cast<int32_t>(item.number().value - values));
}

void resetBody() {
    bodyNow = {};
    for (int32_t i = 0; i < bodyParts; i++) {
        if (!groups[i].isEmpty() && values[i] != normalValue(i)) {
            values[i] = normalValue(i);
            changer.change(i);
        }
    }
}

/* --- Saved bodies ---------------------------------------------------------------------------- */

/* A body as numbers for the settings. The parts are kept by id, as their places can differ between game versions. */
class SavedBody {
  public:
    constexpr List<uint32_t> numbers() { return numbers_; }

    [[nodiscard]] bool isEmpty() const { return numbers_[owner] == 0 || numbers_[owner] > characterCount; }

    /* Whose body it is. */
    [[nodiscard]] int32_t character() const { return static_cast<int32_t>(numbers_[owner]) - 1; }

    void clear() {
        for (uint32_t &number : numbers_) {
            number = 0;
        }
    }

    void save(int32_t character) {
        numbers_[owner] = static_cast<uint32_t>(character + 1);
        for (int32_t i = 0; i < bodyParts; i++) {
            numbers_[firstPart + i] = partAt(i, values[i]);
        }
        for (int32_t i = 0; i < bodySliderCount; i++) {
            numbers_[firstSlider + i] = static_cast<uint32_t>(bodyNow.sliders[i]);
        }
        numbers_[fat] = static_cast<uint32_t>(bodyNow.fat);
        numbers_[muscle] = static_cast<uint32_t>(bodyNow.muscle);
        numbers_[size] = static_cast<uint32_t>(bodyNow.size);
    }

    void use() const {
        for (int32_t i = 0; i < bodyParts; i++) {
            const int32_t value = valueOf(i, numbers_[firstPart + i]);
            if (value != values[i]) {
                values[i] = value;
                changer.change(i);
            }
        }
        for (int32_t i = 0; i < bodySliderCount; i++) {
            bodyNow.sliders[i] = static_cast<int32_t>(numbers_[firstSlider + i]);
        }
        bodyNow.fat = static_cast<int32_t>(numbers_[fat]);
        bodyNow.muscle = static_cast<int32_t>(numbers_[muscle]);
        bodyNow.size = static_cast<int32_t>(numbers_[size]);
    }

  private:
    /* The place of each number. */
    static constexpr int32_t owner = 0;
    static constexpr int32_t firstPart = owner + 1;
    static constexpr int32_t firstSlider = firstPart + bodyParts;
    static constexpr int32_t fat = firstSlider + bodySliderCount;
    static constexpr int32_t muscle = fat + 1;
    static constexpr int32_t size = muscle + 1;

    /* What the row of this group has to be for a part. It stays the same for a part the game does not have. */
    static int32_t valueOf(int32_t group, uint32_t part) {
        for (int32_t value = ranges[group].min; value <= ranges[group].max; value++) {
            if (part != 0 && partAt(group, value) == part) {
                return value;
            }
        }
        return values[group];
    }

    uint32_t numbers_[size + 1] = {};
};

constexpr IntRange savedRange = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t savedNumber;
SavedBody savedBodies[savedRange.max];
SlotName bodyNames[count(savedBodies)];

SavedBody &chosenBody() {
    return savedBodies[savedNumber - 1];
}

void writeSavedBody(TextWriter &out) {
    constexpr const char *owners[characterCount] = {"For women", "For men"};
    const SavedBody &body = chosenBody();
    const char *const name = bodyNames[savedNumber - 1];
    if (body.isEmpty()) {
        out.append("Empty");
    } else {
        out.append(*name != '\0' ? name : owners[body.character()]);
    }
}

/* Reads the body again, as the page may not have been opened. Returns false when the game does not tell. */
bool canReadBody() {
    if (!changer.isBusy()) {
        readBody();
    }
    for (const PartGroup &group : groups) {
        if (!group.isEmpty()) {
            return true;
        }
    }
    showProblem("The game cannot change the body now.");
    return false;
}

SlotChanges changes;

void saveBody() {
    if (canReadBody() && changes.canSave(chosenBody().isEmpty(), savedNumber)) {
        chosenBody().save(playerCharacter());
        showHelp("Body saved.");
    }
}

void clearBody() {
    if (changes.canClear(chosenBody().isEmpty(), savedNumber)) {
        chosenBody().clear();
        bodyNames[savedNumber - 1][0] = '\0';
        showHelp("The slot is empty now.");
    }
}

void useSavedBody() {
    const SavedBody &body = chosenBody();
    if (body.isEmpty()) {
        showProblem("This slot is empty.");
    } else if (body.character() != playerCharacter()) {
        showProblem("This body does not fit this character.");
    } else if (canReadBody()) {
        body.use();
    }
}

const Setting settings[] = {
    {"body_slot", savedNumber, savedRange}, {"body1", savedBodies[0].numbers()},  {"body2", savedBodies[1].numbers()},
    {"body3", savedBodies[2].numbers()},    {"body4", savedBodies[3].numbers()},  {"body5", savedBodies[4].numbers()},
    {"body6", savedBodies[5].numbers()},    {"body7", savedBodies[6].numbers()},  {"body8", savedBodies[7].numbers()},
    {"body9", savedBodies[8].numbers()},    {"body10", savedBodies[9].numbers()}, {"body_name1", bodyNames[0]},
    {"body_name2", bodyNames[1]},           {"body_name3", bodyNames[2]},         {"body_name4", bodyNames[3]},
    {"body_name5", bodyNames[4]},           {"body_name6", bodyNames[5]},         {"body_name7", bodyNames[6]},
    {"body_name8", bodyNames[7]},           {"body_name9", bodyNames[8]},         {"body_name10", bodyNames[9]},
};
static_assert(count(settings) == (count(savedBodies) * 2) + 1, "two settings for each body");

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange fatRange = {.min = -100, .max = 150, .step = 5, .initial = 0}; /* also what goes either way */
constexpr IntRange muscleRange = {.min = -50, .max = 150, .step = 5, .initial = 0};
constexpr IntRange allFatRange = {.min = -100, .max = 120, .step = 5, .initial = 0};
constexpr IntRange allMuscleRange = {.min = -40, .max = 120, .step = 5, .initial = 0};
constexpr IntRange sizeRange = {.min = 100, .max = 200, .step = 5, .initial = 100};

/* The icon tells whether the game keeps a change in its save. */
constexpr Item saved(const Item &item) {
    return item.icon(icons::check, colors::green);
}

constexpr Item lost(const Item &item) {
    return item.icon(icons::cross, colors::red);
}

constexpr const OffsetId *partNeeds = needs<outfitNeeds, partListNeeds>;

constexpr Item part(const char *label, BodyPart which) {
    const auto group = static_cast<int32_t>(which);
    const Item item = Number(label, values[group], ranges[group]).onChange(changePart).needs(partNeeds);
    /* The game saves the build too, but does not use it when it loads. */
    return which == BodyPart::Build ? lost(item) : saved(item);
}

constexpr Item slider(const char *label, int32_t &value, const IntRange &range) {
    return lost(Number(label, value, range).needs(needs<shapeNeeds>));
}

void showControls();

constexpr const char *controlNames[] = {"Classic", "Fine sliders", nullptr};
int32_t controls;

constexpr Item controlsItem =
    Choice("Controls", controls, controlNames)
        .icon(icons::dumbbell)
        .onChange(showControls)
        .about("The rows of Classic can stay in your save, Fine sliders last until a restart");
constexpr Item resetItem = Action("Reset body", resetBody).icon(icons::hanger).needs(partNeeds);
constexpr Item savedItem = saved(Info("Kept in your save", nullptr).about("Rows with this mark stay in your save"));
constexpr Item lostItem =
    lost(Info("Until game restart", nullptr).about("Rows with this mark are normal again after a restart of the game"));

constexpr const OffsetId *bodyNeeds = needs<outfitNeeds, partListNeeds, shapeNeeds>;

constexpr Item savedSection = Section("Saved bodies");
constexpr Item slotItem =
    Number("Slot", savedNumber, savedRange).about("10 places for bodies, kept in the settings of the menu");
constexpr Item inSlotItem = Info("In this slot", writeSavedBody);
constexpr Item saveItem =
    Action("Save current body here", saveBody).needs(bodyNeeds).about("Asks before it replaces another body");
constexpr Item useItem = Action("Use saved body", useSavedBody)
                             .needs(bodyNeeds)
                             .about("Also brings back what is lost after a restart of the game");
constexpr Item nameItem = Action("Name this slot", [] { typeSlotName(bodyNames[savedNumber - 1]); })
                              .needs(needs<typingNeeds>)
                              .about("The slot shows this name as long as there is a body in it");
constexpr Item clearItem = Action("Clear this slot", clearBody);

constexpr Item partItems[] = {
    controlsItem,
    resetItem,
    savedItem,
    lostItem,
    Section("Whole body"),
    part("Build", BodyPart::Build).about("A muscle or body fat rating under Story & progress goes before this one"),
    slider("Body size (%)", bodyNow.size, sizeRange),
    part("Body fat", BodyPart::BodyFat),
    part("Muscle", BodyPart::Muscle),
    part("Muscle look", BodyPart::MuscleLook),
    Section("Chest"),
    part("Chest fat", BodyPart::ChestFat),
    part("Chest muscle", BodyPart::ChestMuscle),
    part("Breast size", BodyPart::BreastSize),
    part("Breast cosmetic volume", BodyPart::BreastVolume),
    part("Breast lift", BodyPart::BreastLift),
    part("Breast spacing", BodyPart::BreastSpacing),
    part("Chest height", BodyPart::ChestHeight),
    slider("Cleavage", bodyNow[BodySlider::Cleavage], fatRange),
    Section("Belly & waist"),
    part("Belly fat", BodyPart::BellyFat),
    part("Belly muscle", BodyPart::BellyMuscle),
    part("Belly roundness", BodyPart::BellyRoundness),
    part("Belly shape (extra)", BodyPart::BellyShape),
    part("Love handles fat", BodyPart::LoveHandlesFat),
    part("Love handles muscle", BodyPart::LoveHandlesMuscle),
    Section("Hips & butt"),
    part("Hip fat", BodyPart::HipFat),
    part("Hip muscle", BodyPart::HipMuscle),
    part("Hip height", BodyPart::HipHeight),
    part("Butt fat", BodyPart::ButtFat),
    part("Butt muscle", BodyPart::ButtMuscle),
    part("Butt volume", BodyPart::ButtVolume),
    Section("Legs"),
    part("Thigh fat", BodyPart::ThighFat),
    part("Thigh muscle", BodyPart::ThighMuscle),
    part("Upper thigh width", BodyPart::ThighWidth),
    part("Calf fat", BodyPart::CalfFat),
    part("Calf muscle", BodyPart::CalfMuscle),
    Section("Arms & shoulders"),
    part("Shoulder fat", BodyPart::ShoulderFat),
    part("Shoulder muscle", BodyPart::ShoulderMuscle),
    part("Upper arm fat", BodyPart::UpperArmFat),
    part("Upper arm muscle", BodyPart::UpperArmMuscle),
    slider("Biceps", bodyNow[BodySlider::Biceps], muscleRange),
    slider("Triceps", bodyNow[BodySlider::Triceps], muscleRange),
    part("Arm muscle (extra)", BodyPart::ArmMuscle),
    part("Forearm fat", BodyPart::ForearmFat),
    part("Forearm muscle", BodyPart::ForearmMuscle),
    Section("Back & neck"),
    part("Back fat", BodyPart::BackFat),
    part("Back muscle", BodyPart::BackMuscle),
    part("Neck fat", BodyPart::NeckFat),
    part("Neck muscle", BodyPart::NeckMuscle),
    savedSection,
    slotItem,
    inSlotItem,
    saveItem,
    useItem,
    nameItem,
    clearItem,
};

constexpr Item sliderItems[] = {
    controlsItem,
    resetItem,
    lostItem,
    Section("Whole body"),
    slider("Body fat (%)", bodyNow.fat, allFatRange),
    slider("Body muscle (%)", bodyNow.muscle, allMuscleRange),
    slider("Body size (%)", bodyNow.size, sizeRange),
    Section("Chest"),
    slider("Chest fat (%)", bodyNow[BodySlider::ChestFat], fatRange),
    slider("Chest muscle (%)", bodyNow[BodySlider::ChestMuscle], muscleRange),
    slider("Breast size (%)", bodyNow[BodySlider::BreastSize], fatRange),
    slider("Breast height (%)", bodyNow[BodySlider::BreastHeight], fatRange),
    slider("Breast spacing (%)", bodyNow[BodySlider::BreastSpacing], fatRange),
    slider("Breast roundness (%)", bodyNow[BodySlider::BreastRoundness], fatRange),
    slider("Cleavage (%)", bodyNow[BodySlider::Cleavage], fatRange),
    slider("Chest height (%)", bodyNow[BodySlider::ChestHeight], fatRange),
    Section("Belly & waist"),
    slider("Belly fat (%)", bodyNow[BodySlider::BellyFat], fatRange),
    slider("Belly muscle (%)", bodyNow[BodySlider::BellyMuscle], muscleRange),
    slider("Belly roundness (%)", bodyNow[BodySlider::BellyRoundness], muscleRange),
    slider("Love handles (%)", bodyNow[BodySlider::LoveHandles], fatRange),
    slider("Love handles muscle (%)", bodyNow[BodySlider::LoveHandlesMuscle], muscleRange),
    Section("Hips & butt"),
    slider("Hip fat (%)", bodyNow[BodySlider::HipFat], fatRange),
    slider("Hip muscle (%)", bodyNow[BodySlider::HipMuscle], muscleRange),
    slider("Hip width (%)", bodyNow[BodySlider::HipWidth], muscleRange),
    slider("Hip height (%)", bodyNow[BodySlider::HipHeight], fatRange),
    slider("Butt fat (%)", bodyNow[BodySlider::ButtFat], fatRange),
    slider("Butt muscle (%)", bodyNow[BodySlider::ButtMuscle], muscleRange),
    slider("Butt size (%)", bodyNow[BodySlider::ButtSize], muscleRange),
    Section("Legs"),
    slider("Thigh fat (%)", bodyNow[BodySlider::ThighFat], fatRange),
    slider("Thigh muscle (%)", bodyNow[BodySlider::ThighMuscle], muscleRange),
    slider("Calf fat (%)", bodyNow[BodySlider::CalfFat], fatRange),
    slider("Calf muscle (%)", bodyNow[BodySlider::CalfMuscle], muscleRange),
    Section("Arms & shoulders"),
    slider("Shoulder fat (%)", bodyNow[BodySlider::ShoulderFat], fatRange),
    slider("Shoulder muscle (%)", bodyNow[BodySlider::ShoulderMuscle], muscleRange),
    slider("Upper arm fat (%)", bodyNow[BodySlider::UpperArmFat], fatRange),
    slider("Upper arm muscle (%)", bodyNow[BodySlider::UpperArmMuscle], muscleRange),
    slider("Biceps (%)", bodyNow[BodySlider::Biceps], muscleRange),
    slider("Triceps (%)", bodyNow[BodySlider::Triceps], muscleRange),
    slider("Forearm fat (%)", bodyNow[BodySlider::ForearmFat], fatRange),
    slider("Forearm muscle (%)", bodyNow[BodySlider::ForearmMuscle], muscleRange),
    Section("Back & neck"),
    slider("Back fat (%)", bodyNow[BodySlider::BackFat], fatRange),
    slider("Back muscle (%)", bodyNow[BodySlider::BackMuscle], muscleRange),
    slider("Neck fat (%)", bodyNow[BodySlider::NeckFat], fatRange),
    slider("Neck muscle (%)", bodyNow[BodySlider::NeckMuscle], muscleRange),
    savedSection,
    slotItem,
    inSlotItem,
    saveItem,
    useItem,
    nameItem,
    clearItem,
};

void showControls() {
    if (controls == 0) {
        bodyShapePage.items = partItems;
    } else {
        bodyShapePage.items = sliderItems;
    }
}

void openPage(const Page & /*page*/) {
    if (!changer.isBusy()) {
        readBody();
    }
}

void reset() {
    changer = {};
    for (IntRange &range : ranges) {
        range = {};
    }
}

} // namespace

const Feature bodyShapeFeature = {.settings = settings, .init = reset, .frame = [] { changer.update(); }};

Page bodyShapePage = {.title = "Body shape", .items = partItems, .opened = openPage};
