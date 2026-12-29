#include "self/self.hpp"

#include "common/open_place.hpp"
#include "common/spawned.hpp"
#include "common/topple.hpp"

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

void keep(const Person &person) {
    natives::entityKeep.call(person, true, 0);
}

bool become(const Person &person) {
    return menu::natives::playerBecome.call<bool>(0, person, 0, 0, 0);
}

/* Somebody, or an animal, who was made for the player. */
Person madeBody;
bool isInMadeBody;
void (*beforeBecoming)();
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

bool moveInto(const Person &person) {
    const Player before = Player::current();
    keep(before);
    keep(person);
    if (!become(person)) {
        showHelp("You cannot possess them.");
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
    return true;
}

void possess() {
    const Person nearest = nearestOnFoot(Player::current(), Wanted::Anybody, static_cast<float>(radius));
    if (nearest) {
        moveInto(nearest);
    } else {
        showHelp("There is nobody on foot close enough.");
    }
}

void possessAnimal() {
    constexpr float within = 50.0F; /* metres; animals keep their distance */
    const Person nearest = nearestOnFoot(Player::current(), Wanted::Animal, within);
    if (nearest) {
        moveInto(nearest);
    } else {
        showHelp("There is no animal within 50 m.");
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
    constexpr float beside = 1.0F; /* metres */
    const Player player = Player::current();
    if (isInMadeBody && player == madeBody && !player.isAnimal()) {
        own.setPosition(openPlaceAlong(player, player.right().horizontal() * beside));
    }
}

void goBack() {
    if (!own.handle() || Player::current() != became) {
        showHelp("You are in your own body.");
    } else if (!own) {
        showHelp("Your body is gone. Load your save to get it back.");
    } else {
        bringOwnBody();
        if (!become(own)) {
            return;
        }
        if (areKnown(needs<Freeing::needs>)) {
            freeing.start(own);
        }
        own = {};
        became = {};
        if (isInMadeBody) {
            leaveMadeBody();
        }
    }
}

void bodyAppeared(const Person &person) {
    if (!person) {
        showHelp("It did not load. Try again.");
        return;
    }
    if (beforeBecoming) {
        beforeBecoming();
    }
    if (moveInto(person)) {
        madeBody = person;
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
        showHelp("Your clone did not load. Try again.");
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

void deleteClones() {
    if (!clones.removeAll()) {
        showHelp("There are no clones.");
    }
}

/* --- The page -------------------------------------------------------------------------------- */

float heldSeconds; /* how long Square is held */

void frame() {
    constexpr float holdSeconds = 1.0F;
    animalAttack.update(Player::current());
    freeing.update();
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
    leftBody = {};
    isInMadeBody = false;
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

constexpr Item items[] = {
    Section("Possess"),
    Number("Possess radius (m)", radius, radiusRange).about("How far away the person may be"),
    Action("Possess nearest ped", possess)
        .needs(possessNeeds)
        .about("You become the nearest person on foot; your own body stays where it is"),
    Action("Become the nearest animal", possessAnimal)
        .needs(needs<menu::natives::playerBecome, natives::entityKeep, nearbyNeeds, values::archetypeSpecies>)
        .about("Takes over the nearest animal within 50 m"),
    Action("Return to my character", goBack)
        .needs(possessNeeds)
        .about("If your body is gone, load your save to get it back"),
    Toggle("Hold Square to possess", holdSquare)
        .needs(possessNeeds)
        .about("Hold it for one second to become the nearest person or animal"),
    Toggle("Attack with R2 as an animal", attacksAsAnimal)
        .needs(needs<AnimalAttack::needs>)
        .about("Hold R2 to run at whoever is in front of you and bite them"),
    Section("Clone"),
    Action("Clone yourself", clone)
        .needs(needs<personNeeds>)
        .about("Puts somebody with your model beside you, maybe in other clothes"),
    Action("Delete clones", deleteClones).needs(needs<Entity::removeNeeds>),
};

} // namespace

bool isInAnotherBody() {
    return own && Player::current() == became;
}

Person ownBody() {
    return isInAnotherBody() ? own : Player::current();
}

void playAsWhole(uint64_t model, void (*before)()) {
    constexpr float distance = 2.0F; /* metres */
    const Player player = Player::current();
    if (player.vehicle()) {
        showHelp("Get out of the vehicle first.");
        return;
    }
    const Vec3 forward = player.forward().horizontal();
    const PersonRequest request = {
        .model = model,
        .position = openPlaceAlong(player, forward * distance),
        .forward = forward,
    };
    if (requestPerson(request, bodyAppeared)) {
        beforeBecoming = before;
    } else {
        showHelp("Wait for the last one to appear.");
    }
}

bool isPlayingAsWhole() {
    return isInMadeBody && Player::current() == madeBody; /* it is over when they load a save */
}

void returnToOwnBody() {
    goBack();
}

const OffsetId *const playAsWholeNeeds =
    needs<menu::natives::playerBecome, natives::entityKeep, personNeeds, Entity::removeNeeds, Entity::moveNeeds>;

const Feature possessFeature = {
    .settings = settings,
    .init = reset,
    .frame = frame,
    .stop = [] { return !leftBody.handle(); }, /* the page for the models brings the player back */
};

const Page possessPage = {.title = "Possess and clone", .items = items};
