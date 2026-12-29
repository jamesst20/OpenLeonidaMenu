#include "self/body_rating.hpp"

#include "self/body_sliders.hpp"
#include "self/model.hpp"

using namespace ol;

namespace {

/* --- The build of a body type ---------------------------------------------------------------- */

constexpr uint32_t buildGroupId[] = {0x1e047664};

/* The game has nine builds for each character, and uses some for more than one body type. */
constexpr int32_t buildCount = 9;

constexpr uint32_t builds[characterCount][buildCount] = {
    {
        0x9d40f390,
        0x29a6278b,
        0x0493f95d,
        0x22a15897,
        0xd3dd051d,
        0x4f23a9d1,
        0xe3213548,
        0x595dfcfc,
        0x7a9cf563,
    }, /* Lucia */
    {
        0x3d95302f,
        0xd88fe72d,
        0xbe8672b5,
        0xac77002e,
        0xbe097ca3,
        0x01b58f25,
        0x154286cd,
        0x8595c4c1,
        0xd6304f1e,
    }, /* Jason */
};

constexpr int32_t lucia = 0;
constexpr uint32_t enhancedBuild = 0x4eec8703; /* of Lucia */

/* Which build the game puts on for each body type when it loads a save: by muscle, then by fat. */
constexpr uint8_t buildOfType[BodyRating::enhancedType] = {
    0, 2, 3, 1, /* Low: Lean, Average, Heavy, Overweight */
    6, 4, 4, 4, /* Medium: Athletic, and three more with Athletic */
    7, 8, 4, 4, /* High: Ripped, Muscular, and two more with Muscular */
    5, 8, 8, 8, /* Max: Shredded, Strong, and two more with Strong */
};

uint32_t buildFor(int32_t character, int32_t type) {
    return type == BodyRating::enhancedType ? enhancedBuild : builds[character][buildOfType[type]];
}

/* --- Whose body it is ------------------------------------------------------------------------ */

/* A model that the player chose. They do not have it any more once the game made them anew. */
bool playsAsSomebodyElse() {
    return hasOtherModel() && !isPlayerNew();
}

bool hasBuildOf(int32_t character, const PartList::Parts &worn) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint32_t build : builds[character]) {
        if (worn.has(build)) {
            return true;
        }
    }
    return character == lucia && worn.has(enhancedBuild);
}

/* The game takes a moment to change a body, and calls the player by their own model in most others. So the parts have
 * to tell: another build in the character's own body is fine, unless they may still be somebody else. */
bool isOwnBody(int32_t character, const PartList::Parts &worn) {
    return hasOtherModel() ? hasBuildOf(character, worn) : !hasBuildOf(1 - character, worn);
}

/* --- Keeping the build ----------------------------------------------------------------------- */

/* Looks at the body from time to time, and puts on the build of the kept body type when it has another one. Nothing is
 * written to the body that the game saves: it puts on the same build itself when it loads the save. */
class BuildKeeper {
  public:
    void update() {
        if (isLoading_) {
            finish();
            return;
        }
        /* The ratings are for the character's own body, not for a model that the player chose. */
        if (playsAsSomebodyElse()) {
            otherModelAt_ = frameNumber();
            hadOtherModel_ = true;
        } else if (hadOtherModel_ && frameNumber() - otherModelAt_ > returnFrames) {
            hadOtherModel_ = false;
        }
        const int32_t character = hadOtherModel_ ? noCharacter : playerCharacter();
        const int32_t type = character == noCharacter ? BodyRating::noType : keptBodyTypes[character];
        if (type < 0 || type >= BodyRating::types) {
            character_ = noCharacter;
            return;
        }
        if (character != character_ || type != type_) {
            character_ = character;
            type_ = type;
            tries_ = 0;
            hasChecked_ = false;
        }
        if (tries_ <= mostTries && (!hasChecked_ || frameNumber() - checkedAt_ >= checkFrames)) {
            check();
        }
    }

  private:
    static constexpr uint32_t checkFrames = 90;
    static constexpr uint32_t loadFrames = 300;
    static constexpr uint32_t returnFrames = 120; /* to get the own body back, and then the clothes */
    static constexpr int32_t mostTries = 3;       /* in a row, without the build staying */

    /* The table of the game is long, so it is read once. False while the game does not have the build. */
    bool readBuilds(uint32_t wanted) {
        if (allBuilds_[0].isEmpty()) {
            readPartGroups(buildGroupId, allBuilds_);
        }
        return allBuilds_[0].has(wanted);
    }

    /* Whether the player still wears what the new body was made from. If not, it would undo the change. */
    [[nodiscard]] bool wearsTheSame() const {
        const PartList list = PartList::open();
        if (!list) {
            return false;
        }
        list.copyWorn(player_);
        const PartList::Parts now = list.parts();
        list.close();
        for (const uint32_t part : now) {
            if (!worn_.has(part)) {
                return false;
            }
        }
        return now.size() == worn_.size();
    }

    void check() {
        hasChecked_ = true;
        checkedAt_ = frameNumber();
        const uint32_t wanted = buildFor(character_, type_);
        player_ = Player::current();
        list_ = readBuilds(wanted) ? PartList::open() : PartList();
        if (!list_) {
            return;
        }
        list_.copyWorn(player_);
        worn_ = list_.parts();
        if (worn_.isEmpty() || worn_.has(wanted) || !isOwnBody(character_, worn_)) {
            list_.close();
            tries_ = 0;
            return;
        }
        if (tries_++ == mostTries) {
            list_.close();
            log("[body rating] the game does not keep the build, giving up");
            showProblem("The game does not keep the body of this rating.");
            return;
        }
        for (const uint32_t build : allBuilds_[0]) {
            list_.remove(build);
        }
        list_.add(wanted);
        body_ = list_.startLoading();
        loadStart_ = frameNumber();
        isLoading_ = static_cast<bool>(body_);
        if (!isLoading_) {
            list_.close();
        }
    }

    void finish() {
        if (Player::current() == player_ && !playsAsSomebodyElse()) {
            if (body_.isLoaded() && wearsTheSame()) {
                player_.wearEdited(body_);
            } else if (body_.isLoaded()) {
                tries_--; /* the game did not refuse it */
            } else if (frameNumber() - loadStart_ < loadFrames) {
                return;
            }
        }
        list_.close();
        isLoading_ = false;
        checkedAt_ = frameNumber(); /* the game needs a moment to put the body on */
    }

    PartGroup allBuilds_[1] = {};
    int32_t character_ = noCharacter;
    int32_t type_ = BodyRating::noType;
    int32_t tries_ = 0;
    Player player_;
    PartList list_;
    PartList::Parts worn_;
    Outfit body_;
    uint32_t checkedAt_ = 0;
    uint32_t loadStart_ = 0;
    uint32_t otherModelAt_ = 0;
    bool hadOtherModel_ = false;
    bool hasChecked_ = false;
    bool isLoading_ = false;
};

BuildKeeper keeper;

void reset() {
    keeper = {};
    for (int32_t &type : keptBodyTypes) {
        type = BodyRating::noType;
    }
}

} // namespace

int32_t keptBodyTypes[characterCount];

const Feature bodyRatingFeature = {.init = reset, .frame = [] { keeper.update(); }};
