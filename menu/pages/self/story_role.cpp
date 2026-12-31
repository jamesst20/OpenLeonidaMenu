#include "self/story_role.hpp"

#include "common/saved_model.hpp"
#include "self/body_sliders.hpp"
#include "self/kept_look.hpp"
#include "self/model.hpp"
#include "self/self.hpp"
#include "self/wardrobe.hpp"

using namespace ol;

bool playsMissions;

namespace {

/* What a character of the story is made from now, and what it takes to make them as before. */
struct Role {
    uint64_t model = 0; /* or 0 while they are as usual */
    uint64_t usualModel = 0;
    StoryCharacter::Source before;
    WornClothes clothes;
    WornClothes traits;
    bool hasRemembered = false; /* they wore another model, and the wardrobe knows their own clothes */
    KeptLook look;

    void forget() {
        look.forget();
        *this = {};
    }
};

Role roles[characterCount];

/* In the settings, so that the next menu knows a body that this one had to leave behind. */
uint32_t savedModels[characterCount * 2];

CharacterRemake remake;
int32_t changing = noCharacter; /* whom the game makes */

Role &roleOf(int32_t character) {
    return List<Role>(roles)[character];
}

StoryCharacter recordOf(int32_t character) {
    constexpr uint32_t names[characterCount] = {StoryCharacter::lucia, StoryCharacter::jason};
    return StoryCharacter::named(List<const uint32_t>(names)[character]);
}

/* Whose body it is, or noCharacter. */
int32_t ownerOf(const Person &body) {
    for (int32_t i = 0; i < characterCount && body; i++) {
        if (recordOf(i).isBody(body)) {
            return i;
        }
    }
    return noCharacter;
}

int32_t ownRole() {
    const Person own = ownBody();
    for (int32_t i = 0; i < characterCount && own; i++) {
        if (roleOf(i).model != 0 && recordOf(i).body() == own) {
            return i;
        }
    }
    return noCharacter;
}

/* A mission that begins while there is no body goes on with the other character. */
bool isMissionRunning() {
    return areKnown(needs<scriptDataNeeds>) && isInMission();
}

bool isFree() {
    return !reasonToStay() && !isMissionRunning() && menu::natives::playerHasControl.call<bool>(0);
}

void take(int32_t character) {
    const StoryCharacter record = recordOf(character);
    const Person own = ownBody();
    const uint64_t model = Player::current().model();
    Role &role = roleOf(character);
    if (role.model == 0) {
        role.before = record.source();
        role.usualModel = characterModel();
        role.hasRemembered = isWearingAnother();
        role.clothes = role.hasRemembered ? WornClothes() : wardrobePiecesOf(own);
        role.traits = role.hasRemembered ? WornClothes() : traitsOf(own);
    }
    if (const char *const problem =
            remake.start({.name = record.name(), .source = {.model = model}, .clothes = role.clothes})) {
        log(problem);
        return;
    }
    role.model = model;
    changing = character;
}

bool give(int32_t character) {
    const Role &role = roleOf(character);
    const CharacterRemake::Order order = {
        .name = recordOf(character).name(),
        .source = role.before,
        .clothes = role.clothes,
    };
    if (const char *const problem = remake.start(order)) {
        showProblem(problem);
        return false;
    }
    changing = character;
    return true;
}

/* While the player is somebody else, the game makes the body by itself. */
void giveToOther(int32_t character) {
    const StoryCharacter record = recordOf(character);
    if (record.setSource(roleOf(character).before) && record.useNextModel()) {
        record.body().remove();
    }
    roleOf(character).forget();
}

void finishChange() {
    if (changing == noCharacter || remake.isBusy()) {
        return;
    }
    Role &role = roleOf(changing);
    const StoryCharacter record = recordOf(changing);
    changing = noCharacter;
    if (remake.hasFailed() && record.source().model == 0) {
        role.forget();
        return;
    }
    if (record.source().model != 0) {
        role.model = record.source().model;
        role.look.start(record.body(), role.traits);
    } else {
        if (role.hasRemembered) {
            constexpr uint32_t settleFrames = 31;
            Scheduler::later({.frames = settleFrames}, wearRememberedClothes);
        }
        role.forget();
    }
    forgetWornModel();
}

/* A load reads the characters anew. */
void keepRoles() {
    for (int32_t i = 0; i < characterCount; i++) {
        Role &role = roleOf(i);
        const StoryCharacter record = role.model != 0 && i != changing ? recordOf(i) : StoryCharacter();
        if (!record) {
            continue;
        }
        if (record.source().model != role.model) {
            role.forget();
        } else if (!remake.isWorking()) {
            role.look.update(record.body());
        }
    }
}

/* Makes the player's character anew as soon as the player is somebody and has a quiet moment. */
class Taking {
  public:
    void update() {
        constexpr uint32_t settleFrames = 30;
        const Player player = Player::current();
        const bool isWanted = playsMissions && isPlayingAsWhole() && !player.isAnimal() && player != tried_;
        if (!isWanted || remake.isWorking() || !isFree()) {
            since_ = frameNumber();
        } else if (frameNumber() - since_ > settleFrames) {
            tried_ = player; /* in this body it does not work a second time either */
            if (const int32_t character = ownerOf(ownBody()); character != noCharacter) {
                take(character);
            }
        }
    }

  private:
    uint32_t since_ = 0;
    Person tried_;
};

Taking taking;

/* A menu from before may have had no time to make the usual body again. The game does so for the next one, which
 * comes with a load at the latest. */
class Leftover {
  public:
    void start() {
        isPending_ = true;
        since_ = frameNumber();
    }

    void update() {
        constexpr uint32_t framesBetween = 30;
        constexpr uint32_t settleFrames = 90;
        if (!isPending_ || changing != noCharacter || frameNumber() % framesBetween != 0) {
            return;
        }
        if (!isFree()) {
            since_ = frameNumber();
        } else if (frameNumber() - since_ > settleFrames) {
            isPending_ = false;
            for (int32_t i = 0; i < characterCount; i++) {
                putBack(i);
            }
        }
    }

    [[nodiscard]] bool isPending() const { return isPending_; }

  private:
    void putBack(int32_t character) {
        const StoryCharacter record = recordOf(character);
        const uint64_t left = modelAt(savedModels, character);
        if (left == 0 || !record || record.body().model() != left) {
            return;
        }
        Role &role = roleOf(character);
        role.before = {.set = record.source().set};
        if (record.body() != ownBody()) {
            giveToOther(character);
        } else if (!give(character)) {
            isPending_ = true;
        }
    }

    bool isPending_ = false;
    uint32_t since_ = 0;
};

Leftover leftover;

void saveModels() {
    for (int32_t i = 0; i < characterCount && !leftover.isPending(); i++) {
        putModel(savedModels, i, roleOf(i).model);
    }
}

/* The next menu does not know what the characters were like. */
class Stopping {
  public:
    bool update() {
        constexpr uint32_t patientFrames = 60;
        if (since_ == 0) {
            since_ = frameNumber();
        }
        if (remake.isWorking()) {
            return waited() > mostFrames && giveUp();
        }
        for (int32_t i = 0; i < characterCount; i++) {
            if (roleOf(i).model == 0) {
                continue;
            }
            if (i != ownRole()) {
                giveToOther(i);
            } else if (isFree()) {
                static_cast<void>(give(i));
                return false;
            } else {
                return waited() > patientFrames && giveUp();
            }
        }
        return true;
    }

    void reset() { since_ = 0; }
    [[nodiscard]] bool hasBegun() const { return since_ != 0; }

  private:
    static constexpr uint32_t mostFrames = 780; /* the menu leaves after 900 in any case */

    [[nodiscard]] uint32_t waited() const { return frameNumber() - since_; }

    /* The bodies stay, but the game makes the next ones as usual. */
    static bool giveUp() {
        log("[role] no time to make the usual body again");
        for (int32_t i = 0; i < characterCount; i++) {
            const StoryCharacter record = recordOf(i);
            if (roleOf(i).model != 0 && record.setSource(roleOf(i).before)) {
                static_cast<void>(record.useNextModel());
            }
            roleOf(i).forget();
        }
        remake.forget();
        changing = noCharacter;
        return true;
    }

    uint32_t since_ = 0;
};

Stopping stopping;

void reset() {
    remake.forget();
    for (Role &role : roles) {
        role = {};
    }
    changing = noCharacter;
    taking = {};
    stopping.reset();
    leftover.start();
}

void frame() {
    if (!areKnown(storyRoleNeeds)) {
        return;
    }
    remake.update();
    finishChange();
    keepRoles();
    if (!stopping.hasBegun()) {
        taking.update();
        leftover.update();
        saveModels();
    }
}

const Setting settings[] = {
    {"play_missions_as_them", playsMissions, true},
    {"story_models", savedModels},
};

} // namespace

bool isRoleChanging() {
    return changing != noCharacter;
}

bool hasRole() {
    return ownRole() != noCharacter;
}

uint64_t storyModelOf(const Person &person) {
    for (int32_t i = 0; i < characterCount; i++) {
        if (roleOf(i).model != 0 && recordOf(i).body() == person) {
            return roleOf(i).usualModel;
        }
    }
    return person.model();
}

const char *reasonToKeepRole() {
    if (isRoleChanging()) {
        return "Wait until your character is made.";
    }
    return isMissionRunning() ? "Finish or quit the mission first." : reasonToStay();
}

bool endRole() {
    if (const char *const reason = reasonToKeepRole()) {
        showProblem(reason);
        return false;
    }
    return give(ownRole());
}

const Feature storyRoleFeature = {
    .settings = settings,
    .init = reset,
    .frame = frame,
    .stop = [] { return !areKnown(storyRoleNeeds) || stopping.update(); },
};
