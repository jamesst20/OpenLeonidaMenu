#include "bodyguard/bodyguard.hpp"

#include "common/people.hpp"
#include "teleport/teleport.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

namespace walk {

constexpr int32_t off = 0;
constexpr int32_t slow = 1;
constexpr int32_t wander = 3;
constexpr const char *names[] = {"Off", "Walk", "Run", "Wander", nullptr};

} // namespace walk

int32_t choice;
bool isWalking;
Vec3 destination;

void stop() {
    if (isWalking) {
        Player::current().stop();
    }
    isWalking = false;
    choice = walk::off;
}

void wander() {
    walkAround(Player::current());
    isWalking = true;
}

void walkToWaypoint() {
    const Player player = Player::current();
    if (!findWaypoint(destination)) {
        stop();
        showProblem("Set a waypoint on the map first.");
        return;
    }
    destination.z = player.position().z;
    player.walkTo(destination, choice == walk::slow ? Pace::Walk : Pace::Run);
    isWalking = true;
}

void changeWalk() {
    if (choice == walk::off) {
        stop();
    } else if (Player::current().vehicle()) {
        stop();
        showProblem("Get out of the vehicle first.");
    } else if (choice == walk::wander) {
        wander();
    } else {
        walkToWaypoint();
    }
}

void frame() {
    constexpr uint32_t checkFrames = 30;
    constexpr float arrived = 5.0F; /* metres */
    if (!isWalking || choice == walk::wander || frameNumber() % checkFrames != 0) {
        return;
    }
    if ((Player::current().position() - destination).horizontalLength() < arrived) {
        stop();
        showHelp("You have arrived.");
    }
}

void reset() {
    isWalking = false;
    choice = walk::off;
}

constexpr Item walkToWaypointItems[] = {
    who::forPlayer(
        Choice("Walk me to waypoint", choice, walk::names)
            .onChange(changeWalk)
            .needs(
                needs<natives::pedWalkTo, menu::natives::pedWander, natives::pedStopTasks, menu::addresses::waypoint>)
            .about("Your character goes there without you; Wander just walks around")),
};

} // namespace

const Feature playerActionsFeature = {.init = reset, .frame = frame};

const Rows walkToWaypointRows = walkToWaypointItems;
