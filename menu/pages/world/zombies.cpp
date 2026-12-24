#include "world/zombies.hpp"

#include "common/open_place.hpp"
#include "common/spawned.hpp"

using namespace ol;

namespace zombies {

namespace {

constexpr uint64_t models[] = {0xfbc06c02c6060292, 0xcf33e8150110e5c8, 0x45ab7e764ce674a0};

constexpr uint32_t spawnFrames[] = {30, 10, 2}; /* between two of them */

struct Difficulty {
    uint32_t walk;
    int32_t health; /* 0 for the game's own */
};

constexpr uint32_t slowWalk = 0xb4de951e;
constexpr uint32_t fastWalk = 0x49ffcfdb;
constexpr Difficulty difficulties[] = {
    {.walk = slowWalk, .health = 0},
    {.walk = slowWalk, .health = 300},
    {.walk = fastWalk, .health = 600},
};

Spawned<Person, mostRange.max> spawned;

void appeared(const Person &zombie) {
    if (!zombie) {
        return;
    }
    if (!isOn) {
        zombie.remove();
        return;
    }
    const Difficulty &chosen = difficulties[difficulty];
    spawned.add(zombie);
    setGroup(zombie, PersonGroup::Zombies);
    makeBrave(zombie);
    menu::natives::pedWalkStyle.call(zombie, chosen.walk);
    if (chosen.health != 0) {
        zombie.setHealth(chosen.health);
    }
    zombie.attack(Player::current());
}

/* On the ground somewhere around the player. */
void spawn() {
    constexpr float nearest = 18.0F; /* metres */
    constexpr float farthest = 40.0F;
    constexpr Vec3 searchUp = {.z = 15.0F};
    constexpr Vec3 searchDown = {.z = -30.0F};
    constexpr Vec3 middle = {.z = 1.0F}; /* of a person, above the ground */
    const Player player = Player::current();
    const Vec3 place = openPlaceAround(player, nearest, farthest);
    RayEnd ground;
    if (!castRay(place + searchUp, place + searchDown, RayKind::World, player, ground) || !ground.hit) {
        return;
    }
    const PersonRequest request = {
        .model = models[randomBelow(count(models))],
        .position = ground.position + middle,
        .forward = (player.position() - place).horizontal(),
    };
    requestPerson(request, appeared);
}

/* Dead ones make room for others, and those that lost the player's track are sent again. */
void think() {
    constexpr float tooFar = 90.0F; /* metres */
    const Player player = Player::current();
    spawned.forgetGone();
    for (int32_t i = spawned.size() - 1; i >= 0; i--) {
        const Person &zombie = spawned[i];
        const bool isAlive = zombie.isAlive();
        if (zombie.distanceTo(player) > tooFar || (!isAlive && spawned.size() >= most)) {
            spawned.remove(i);
        } else if (isAlive) {
            zombie.attack(player);
        }
    }
}

void frame() {
    constexpr uint32_t thinkFrames = 60;
    if (!isOn) {
        spawned.removeAll();
        return;
    }
    if (frameNumber() % thinkFrames == 0) {
        think();
    }
    if (spawned.size() < most && frameNumber() % spawnFrames[spawnSpeed] == 0) {
        spawn();
    }
}

} // namespace

bool isOn;
int32_t most;

int32_t spawnSpeed;
const char *const spawnSpeedNames[] = {"Normal", "Fast", "Horde", nullptr};
static_assert(count(spawnSpeedNames) == count(spawnFrames) + 1, "one name for each speed");

int32_t difficulty;
const char *const difficultyNames[] = {"Normal", "Hard", "Nightmare", nullptr};
static_assert(count(difficultyNames) == count(difficulties) + 1, "one name for each difficulty");

} // namespace zombies

namespace {

const Setting settings[] = {
    {"zombies", zombies::most, zombies::mostRange},
};

} // namespace

const Feature zombiesFeature = {
    .settings = settings,
    .init = [] { zombies::spawned.forgetAll(); },
    .frame = zombies::frame,
};
