#include "self/self.hpp"

#include "common/spawned.hpp"

using namespace ol;

namespace {

int32_t radius; /* metres */
bool holdSquare;

/* --- Possess --------------------------------------------------------------------------------- */

Person own; /* the player's own body while they are somebody else, or empty */

Person nearestOnFoot(const Player &player) {
    static Person nearest;
    static Vec3 center;
    static float best;
    nearest = {};
    center = player.position();
    best = static_cast<float>(radius);
    eachNear(EntityKind::Person, best, [](const Entity &entity) {
        const Person person = entity.asPerson();
        const float distance = person.distanceTo(center);
        if (distance < best && !person.vehicle() && person.isAlive()) {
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

void possess() {
    const Player before = Player::current();
    const Person nearest = nearestOnFoot(before);
    if (!nearest) {
        showHelp("There is nobody on foot close enough.");
        return;
    }
    keep(before);
    keep(nearest);
    if (!become(nearest)) {
        showHelp("You cannot possess them.");
    } else if (!own.handle()) {
        own = before;
    }
}

void goBack() {
    if (!own.handle()) {
        showHelp("You are in your own body.");
    } else if (!own) {
        showHelp("Your body is gone. Load your save to get it back.");
    } else if (become(own)) {
        own = {};
    }
}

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
        .position = player.position() + (player.right().horizontal() * beside),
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
    clones.forgetAll();
    heldSeconds = 0.0F;
}

constexpr IntRange radiusRange = {.min = 5, .max = 50, .step = 5, .initial = 10};

constexpr Setting settings[] = {
    {"possess_radius", radius, radiusRange},
    {"possess_hold_square", holdSquare, false},
};

constexpr const OffsetId *possessNeeds = needs<menu::natives::playerBecome, natives::entityKeep, nearbyNeeds>;

constexpr Item items[] = {
    Section("Possess"),
    Number("Possess radius (m)", radius, radiusRange),
    Action("Possess nearest ped", possess).needs(possessNeeds),
    Action("Return to my character", goBack).needs(possessNeeds),
    Toggle("Hold Square to possess", holdSquare).needs(possessNeeds),
    Section("Clone"),
    Action("Clone yourself", clone).needs(needs<personNeeds>),
    Action("Delete clones", deleteClones).needs(needs<Entity::removeNeeds>),
};

} // namespace

const Feature possessFeature = {.settings = settings, .init = reset, .frame = frame};

const Page possessPage = {.title = "Possess and clone", .items = items};
