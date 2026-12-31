#include "self/self.hpp"

#include "common/open_place.hpp"
#include "common/spawned.hpp"
#include "common/topple.hpp"
#include "self/wardrobe.hpp"

using namespace ol;

namespace {

int32_t radius; /* metres */
bool holdSquare;
bool attacksAsAnimal;

/* --- Possess --------------------------------------------------------------------------------- */

Person own;    /* the player's own body while they are somebody else, or empty */
Person became; /* whom they took over last; when they are not that one, such as after loading a save, they are
                  themselves */

enum class Wanted : uint8_t { Anybody, Animal };

Person nearestOnFoot(const Player &player, Wanted wanted, float within) {
    static Wanted kind;
    static Person nearest;
    static Vec3 center;
    static float best;
    kind = wanted;
    nearest = {};
    center = player.position();
    best = within;
    eachNear(EntityKind::Person, best, [](const Entity &entity) {
        const Person person = entity.asPerson();
        const float distance = person.distanceTo(center);
        const bool isWanted = kind == Wanted::Anybody || person.isAnimal();
        if (isWanted && distance < best && !person.vehicle() && person.isAlive()) {
            nearest = person;
            best = distance;
        }
    });
    return nearest;
}

bool become(const Person &person) {
    return menu::natives::playerBecome.call<bool>(0, person, 0, 0, 0);
}

/* Somebody, or an animal, who was made for the player. */
Person madeBody;
uint64_t madeModel;
bool isInMadeBody;
void (*beforeBecoming)();
Person loadingFor; /* who gets the body that still loads, or empty */
uint64_t loadingModel;
Person leftBody; /* the one that goes away in a moment */

void removeLeftBody() {
    if (leftBody && Player::current() != leftBody) {
        leftBody.remove();
    }
    leftBody = {};
}

void leaveMadeBody() {
    constexpr uint32_t settleFrames = 30;
    removeLeftBody();
    isInMadeBody = false;
    leftBody = madeBody;
    madeBody = {};
    Scheduler::later({.frames = settleFrames}, removeLeftBody);
}

/* The game may give the player yet another body, such as for a save or the other character. Then nobody needs the made
 * one any more. It gets some time, because a scene may do so just for a moment. */
class Abandoned {
  public:
    void update(const Player &player) {
        constexpr uint32_t settleFrames = 300;
        if (!isInMadeBody || !player || player == madeBody) {
            since_ = frameNumber();
        } else if (frameNumber() - since_ > settleFrames) {
            if (madeBody.model() != madeModel) {
                madeBody = {}; /* gone since the save was loaded, and somebody else has its handle */
            }
            leaveMadeBody();
            own = {};
            became = {};
        }
    }

  private:
    uint32_t since_ = 0;
};

Abandoned abandoned;

bool moveInto(const Person &person) {
    const Player before = Player::current();
    before.keep();
    person.keep();
    if (!become(person)) {
        showProblem("You cannot possess them.");
        return false;
    }
    if (isInMadeBody) {
        leaveMadeBody();
    }
    if (before != became || !own.handle()) {
        own = before;
    }
    became = person;
    if (person == own) {
        own = {};
        became = {};
    }
    allowNewOutfit();
    return true;
}

void possess() {
    const Person nearest = nearestOnFoot(Player::current(), Wanted::Anybody, static_cast<float>(radius));
    if (nearest) {
        moveInto(nearest);
    } else {
        showProblem("There is nobody on foot close enough.");
    }
}

void possessAnimal() {
    constexpr float within = 50.0F; /* metres; animals keep their distance */
    const Person nearest = nearestOnFoot(Player::current(), Wanted::Animal, within);
    if (nearest) {
        moveInto(nearest);
    } else {
        showProblem("There is no animal within 50 m.");
    }
}

/* An own body that was on the way home walks on when the player is back in it. The game does not say so, and it is no
 * use to stop them right away: they go on a moment later. So whoever walks without the player's doing has to stop. */
class Freeing {
  public:
    void start(const Person &person) {
        person_ = person;
        startedAt_ = frameNumber();
        place_ = person.position();
        isSteered_ = false;
    }

    void update() {
        constexpr uint32_t framesBetween = 15;
        constexpr uint32_t steeredFrames = 60;
        constexpr uint32_t mostFrames = 150;
        constexpr float step = 0.3F; /* metres; a walk is about 0.8 in that time */
        if (!person_.handle()) {
            return;
        }
        const uint32_t waited = frameNumber() - startedAt_;
        if (waited > mostFrames || Player::current() != person_) {
            person_ = {};
            return;
        }
        isSteered_ = isSteered_ || isStickMoved();
        if (waited == 0 || waited % framesBetween != 0) {
            return;
        }
        const Vec3 place = person_.position();
        const bool isMoving = (place - place_).horizontalLength() > step;
        /* With the stick moved nobody knows who does it, so that is only for once. */
        if (isMoving && (!isSteered_ || waited == steeredFrames) && !person_.vehicle()) {
            person_.stop();
        }
        place_ = place;
        isSteered_ = false;
    }

    void forget() { person_ = {}; }

    static constexpr auto needs = listOf<natives::pedStopTasks>;

  private:
    static bool isStickMoved() {
        constexpr int32_t deadZone = 20;
        const Stick stick = padInput().leftStick;
        return stick.x > deadZone || stick.x < -deadZone || stick.y > deadZone || stick.y < -deadZone;
    }

    Person person_; /* or empty when there is nothing to do */
    uint32_t startedAt_ = 0;
    Vec3 place_;
    bool isSteered_ = false; /* since the last look */
};

Freeing freeing;

/* The game sends the character home once they are not the player. So they come to where the player is as somebody else,
 * but not to an animal: that may be in the sea or in the air. */
void bringOwnBody() {
    const Player player = Player::current();
    const float beside = player.vehicle() ? 3.0F : 1.0F; /* metres */
    if (isInMadeBody && player == madeBody && !player.isAnimal()) {
        own.setPosition(openPlaceAlong(player, player.right().horizontal() * beside));
    }
}

void goBack() {
    const bool isCancelled = cancelBody();
    const char *const reason = isPlayingAsWhole() ? reasonToStay() : nullptr;
    if (reason) {
        showProblem(reason);
    } else if (isInAnotherBody()) {
        returnToOwnBody();
    } else {
        showHelp(isCancelled ? "The change is cancelled." : "You are in your own body.");
    }
}

void bodyAppeared(const Person &person) {
    const Person wanting = loadingFor;
    loadingFor = {};
    if (!wanting.handle()) { /* cancelled */
        person.remove();
        return;
    }
    if (!person) {
        showProblem("It did not load. Try again.");
        return;
    }
    const char *const reason = reasonToStay();
    if (reason || Player::current() != wanting) {
        person.remove();
        showProblem(reason ? reason : "You are somebody else now. Choose again.");
        return;
    }
    if (beforeBecoming) {
        beforeBecoming();
    }
    if (moveInto(person)) {
        madeBody = person;
        madeModel = loadingModel;
        isInMadeBody = true;
    } else {
        person.remove();
    }
}

/* --- Attack as an animal --------------------------------------------------------------------- */

/* An animal has no attack of its own on the pad. So as long as R2 is held it runs at whoever is in front, and bites
 * them once it is close. */
class AnimalAttack {
  public:
    static constexpr auto needs = listOf<natives::pedAttack, natives::pedWalkTo, natives::pedStopTasks,
                                         Person::healthNeeds, Topple::needs, nearbyNeeds, values::archetypeSpecies>;

    void update(const Player &player) {
        const bool isHeld = attacksAsAnimal && padInput().isHeld(buttons::r2);
        const bool isPressed = isHeld && !wasHeld_;
        wasHeld_ = isHeld;
        topple_.update();
        if (attacker_.handle()) {
            if (isHeld && player == attacker_ && target_ && target_.isAlive()) {
                goOn();
            } else {
                stop();
            }
        } else if (isPressed && player && player.isAlive() && player.isAnimal()) {
            start(player);
        }
    }

    void forget() { *this = {}; }

  private:
    void start(const Player &player) {
        target_ = inFrontOf(player);
        if (target_) {
            attacker_ = player;
            since_ = frameNumber();
            isClose_ = false;
            goOn();
        }
    }

    void goOn() {
        constexpr uint32_t framesBetween = 30; /* from one bite to the next */
        constexpr float biteReach = 2.2F;      /* metres */
        if ((frameNumber() - since_) % framesBetween != 0) {
            return;
        }
        const bool wasClose = isClose_;
        isClose_ = attacker_.distanceTo(target_.position()) < biteReach;
        if (!isClose_) {
            attacker_.walkTo(target_.position(), Pace::Run);
        } else if (!wasClose) {
            attacker_.attack(target_); /* makes it bark and jump */
        } else {
            bite();
        }
    }

    void bite() {
        constexpr int32_t harm = 40;
        const int32_t left = target_.health() - harm;
        if (left > 0) {
            target_.setHealth(left);
            topple_.pullDown(target_);
        } else {
            target_.kill();
        }
    }

    void stop() {
        if (attacker_ && attacker_.isAlive()) {
            attacker_.stop();
        }
        attacker_ = {};
        target_ = {};
    }

    static Person inFrontOf(const Player &player) {
        constexpr float reach = 12.0F; /* metres */
        static Person nearest;
        static Vec3 center;
        static Vec3 ahead;
        static float best;
        nearest = {};
        center = player.position();
        ahead = player.forward();
        best = reach;
        eachNear(EntityKind::Person, reach, [](const Entity &entity) {
            const Person person = entity.asPerson();
            const float distance = person.distanceTo(center);
            const bool isAhead = (person.position() - center).dot(ahead) > 0.0F;
            if (isAhead && distance < best && person != own && !person.vehicle() && person.isAlive()) {
                nearest = person;
                best = distance;
            }
        });
        return nearest;
    }

    Person attacker_;
    Person target_;
    Topple topple_;
    uint32_t since_ = 0;
    bool isClose_ = false;
    bool wasHeld_ = false;
};

AnimalAttack animalAttack;

/* --- Clones ---------------------------------------------------------------------------------- */

Spawned<Person, 8> clones;

void cloned(const Person &person) {
    if (person) {
        clones.add(person);
    } else {
        showProblem("Your clone did not load. Try again.");
    }
}

void clone() {
    constexpr float beside = 1.5F; /* metres */
    const Player player = Player::current();
    const PersonRequest request = {
        .model = player.model(),
        .position = openPlaceAlong(player, player.right().horizontal() * beside),
        .forward = player.forward(),
    };
    requestPerson(request, cloned);
}

/* --- The page -------------------------------------------------------------------------------- */

float heldSeconds; /* how long Square is held */

void frame() {
    constexpr float holdSeconds = 1.0F;
    animalAttack.update(Player::current());
    freeing.update();
    abandoned.update(Player::current());
    if (!holdSquare || !padInput().isHeld(buttons::square)) {
        heldSeconds = 0.0F;
        return;
    }
    const float before = heldSeconds;
    heldSeconds += frameSeconds();
    if (before < holdSeconds && heldSeconds >= holdSeconds) {
        possess();
    }
}

void reset() {
    own = {};
    became = {};
    madeBody = {};
    loadingFor = {};
    leftBody = {};
    isInMadeBody = false;
    abandoned = {};
    animalAttack.forget();
    freeing.forget();
    clones.forgetAll();
    heldSeconds = 0.0F;
}

constexpr IntRange radiusRange = {.min = 5, .max = 50, .step = 5, .initial = 10};

constexpr Setting settings[] = {
    {"possess_radius", radius, radiusRange},
    {"possess_hold_square", holdSquare, false},
    {"possess_animal_attack", attacksAsAnimal, false},
};

constexpr const OffsetId *possessNeeds = needs<menu::natives::playerBecome, natives::entityKeep, nearbyNeeds>;

constexpr Item cloneMyselfItems[] = {
    Action("Somebody like me", clone)
        .foundBy("clone yourself")
        .needs(needs<personNeeds>)
        .about("Puts another of your character beside you, maybe in other clothes"),
};

constexpr Item possessItems[] = {
    Number("Possess range", radius, radiusRange, " m").about("How far away the person may be"),
    Action("Possess the nearest person", possess)
        .foundBy("ped become")
        .needs(possessNeeds)
        .about("You become whoever is nearest on foot; your own body stays where it is"),
    Action("Possess the nearest animal", possessAnimal)
        .foundBy("become")
        .needs(needs<menu::natives::playerBecome, natives::entityKeep, nearbyNeeds, values::archetypeSpecies>)
        .about("You become the nearest animal within 50 m"),
    Action("Return to my character", goBack)
        .needs(possessNeeds)
        .about("If your body is gone, load your save to get it back"),
    Toggle("Hold Square to possess", holdSquare)
        .needs(possessNeeds)
        .about("Hold it for one second to become the nearest person or animal"),
    Toggle("Attack as an animal", attacksAsAnimal)
        .needs(needs<AnimalAttack::needs>)
        .about("Hold R2 to run at whoever is in front of you and bite them"),
};

} // namespace

bool isInAnotherBody() {
    return own.handle() && Player::current() == became;
}

Person ownBody() {
    return isInAnotherBody() ? own : Player::current();
}

const char *reasonToStay() {
    const Player player = Player::current();
    if (!player.isAlive()) {
        return "Wait until you are alive again.";
    }
    if (player.vehicle()) {
        return "Get out of the vehicle first.";
    }
    return Player::isTeleporting() ? "Wait until you are there." : nullptr;
}

bool returnToOwnBody() {
    if (!own) {
        showProblem("Your body is gone. Load your save to get it back.");
        return false;
    }
    if (areKnown(needs<Person::reviveNeeds>)) {
        own.revive(); /* somebody may have killed it meanwhile */
    }
    bringOwnBody();
    if (!become(own)) {
        showProblem("You cannot go back now. Try again.");
        return false;
    }
    if (areKnown(needs<Freeing::needs>)) {
        freeing.start(own);
    }
    own = {};
    became = {};
    if (isInMadeBody) {
        leaveMadeBody();
    }
    allowNewOutfit();
    return true;
}

void replaceOwnBody(const Person &person) {
    if (isInAnotherBody()) {
        own = person;
    }
}

bool playAsWhole(uint64_t model, void (*before)()) {
    constexpr float distance = 2.0F; /* metres */
    const Player player = Player::current();
    if (const char *const reason = reasonToStay()) {
        showProblem(reason);
        return false;
    }
    const Vec3 forward = player.forward().horizontal();
    const PersonRequest request = {
        .model = model,
        .position = openPlaceAlong(player, forward * distance),
        .forward = forward,
    };
    if (!requestPerson(request, bodyAppeared)) {
        showProblem("Wait for the last one to appear.");
        return false;
    }
    beforeBecoming = before;
    loadingFor = player;
    loadingModel = model;
    return true;
}

bool isPlayingAsWhole() {
    return isInMadeBody && Player::current() == madeBody; /* it is over when they load a save */
}

bool isBodyLoading() {
    return static_cast<bool>(loadingFor.handle());
}

bool cancelBody() {
    const bool wasLoading = isBodyLoading();
    loadingFor = {};
    return wasLoading;
}

constexpr Events events = {.playEnded = [] { cancelBody(); }};

bool deleteCloneOfMyself() {
    return clones.removeAll();
}

const Feature possessFeature = {
    .settings = settings,
    .init = reset,
    .frame = frame,
    .events = &events,
    .stop = [] { return !leftBody.handle(); }, /* the page for the models brings the player back */
};

const Rows cloneMyselfRows = cloneMyselfItems;
const Rows possessRows = possessItems;
