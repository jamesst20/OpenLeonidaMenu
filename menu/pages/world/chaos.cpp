#include "common/fight.hpp"
#include "teleport/teleport.hpp"
#include "world/blood.hpp"
#include "world/fans.hpp"
#include "world/ped_chaos.hpp"
#include "world/world.hpp"
#include "world/zombies.hpp"

using namespace ol;

namespace {

constexpr float safeDistance = 15.0F; /* metres; no blast closer to the player */
constexpr float farDistance = 60.0F;
constexpr float launchRadius = 80.0F;

bool isEvery(uint32_t frames) {
    return frameNumber() % frames == 0;
}

/* --- What can happen ------------------------------------------------------------------------- */

void launch(const Entity &entity) {
    constexpr Vec3 up = {.z = 1.0F};
    constexpr float speed = 35.0F; /* metres per second */
    if (entity.kind() == EntityKind::Person) {
        knockOverAt(entity.position());
    }
    entity.push(up, speed);
}

void launchAll() {
    eachNear(EntityKind::Vehicle, launchRadius, launch);
    eachNear(EntityKind::Person, launchRadius, launch);
}

/* A random one of the people around, who is not too close. */
Person findVictim() {
    static int32_t found;
    static Person victim;
    found = 0;
    victim = {};
    eachNear(EntityKind::Person, farDistance, [](const Entity &entity) {
        const Person person = entity.asPerson();
        if (person.distanceTo(Player::current()) >= safeDistance && person.isStreetLife() && person.isOut() &&
            person.isAlive()) {
            found++;
            if (randomBelow(found) == 0) {
                victim = person;
            }
        }
    });
    return victim;
}

Vec3 randomPlace() {
    return randomAround(Player::current().position(), safeDistance, farDistance);
}

/* Better at somebody than just on the street. */
Vec3 findTarget() {
    const Person victim = findVictim();
    return victim ? victim.position() : randomPlace();
}

void strike(const Vec3 &position) {
    menu::natives::lightning.call();
    explodeByNobodyAt(position, ExplosionKind::Lightning, 1.0F);
}

void strikeAim() {
    constexpr float reach = 300.0F; /* metres */
    RayEnd end;
    if (cameraRay(reach, end) && end.hit) {
        strike(end.position);
    } else {
        showProblem("Look at something closer.");
    }
}

void jumpAround() {
    constexpr float nearest = 25.0F;
    constexpr float farthest = 60.0F;
    if (!Player::isTeleporting()) {
        Player::teleport(randomAround(Player::current().position(), nearest, farthest), Arrival::Ground);
    }
}

/* --- Chaos mode ------------------------------------------------------------------------------ */

bool chaosOn;
int32_t chaosSeconds; /* between two events */

uint32_t slowUntil; /* frame */

void slowDown() {
    constexpr uint32_t slowFrames = 90;
    slowUntil = frameNumber() + slowFrames;
}

constexpr void (*events[])() = {
    launchAll,
    [] { strike(randomPlace()); },
    [] { explodeByNobodyAt(findTarget(), ExplosionKind::Rocket, 1.0F); },
    [] { explodeByNobodyAt(findTarget(), ExplosionKind::Molotov, 1.0F); },
    [] { eachNear(EntityKind::Vehicle, launchRadius, cutEngine); },
    slowDown,
};

void updateChaos() {
    constexpr uint32_t framesPerSecond = 30;
    static uint32_t nextEvent;
    const uint32_t now = frameNumber();
    if (now < slowUntil) {
        World::slowDown(0.5F);
    }
    if (!chaosOn) {
        nextEvent = now + framesPerSecond;
    } else if (now >= nextEvent) {
        nextEvent = now + (static_cast<uint32_t>(chaosSeconds) * framesPerSecond);
        events[randomBelow(count(events))]();
    }
}

/* --- Blasts at the waypoint ------------------------------------------------------------------ */

constexpr float blastRadius = 25.0F; /* metres */

/* The map has no height, so the blasts are at the player's, or above it. Returns false without a waypoint. */
bool blastWaypoint(ExplosionKind kind, float radius, float height) {
    const Vec3 player = Player::current().position();
    Vec3 waypoint;
    if (!findWaypoint(waypoint)) {
        return false;
    }
    waypoint.z = player.z + height;
    const Vec3 place = randomAround(waypoint, 0.0F, radius);
    if (place.distance(player) > safeDistance) {
        explodeByNobodyAt(place, kind, 1.0F);
    }
    return true;
}

/* A wide ring on the ground, and a column that grows out of it. */
class Nuke {
  public:
    void start() {
        if (blastWaypoint(ExplosionKind::Plane, 1.0F, 0.0F)) {
            blastsLeft_ = blasts;
        } else {
            showProblem("Set a waypoint on the map first.");
        }
    }

    void update() {
        constexpr float coreRadius = 5.0F;
        constexpr float columnHeight = 45.0F;
        constexpr uint32_t framesBetween = 3;
        if (blastsLeft_ == 0 || !isEvery(framesBetween)) {
            return;
        }
        blastsLeft_--;
        const float grown = 1.0F - (static_cast<float>(blastsLeft_) / static_cast<float>(blasts));
        blastWaypoint(ExplosionKind::Plane, blastRadius * grown, 0.0F);
        blastWaypoint(ExplosionKind::Plane, coreRadius, columnHeight * grown);
    }

  private:
    static constexpr int32_t blasts = 24;
    int32_t blastsLeft_ = 0;
};

Nuke nuke;

/* --- The page -------------------------------------------------------------------------------- */

bool massacre;
bool jumping;
bool waypointBlasts;
bool launching;
bool storm;

void frame() {
    updateChaos();
    nuke.update();
    if (massacre && isEvery(15)) {
        if (const Person victim = findVictim()) {
            killEntity(victim);
        }
    }
    if (jumping && isEvery(90)) {
        jumpAround();
    }
    if (waypointBlasts && isEvery(20)) {
        blastWaypoint(ExplosionKind::Rocket, blastRadius, 0.0F);
    }
    if (launching && isEvery(60)) {
        launchAll();
    }
    if (storm && isEvery(90)) {
        strike(findTarget());
    }
}

constexpr IntRange chaosRange = {.min = 5, .max = 120, .step = 5, .initial = 20};

constexpr Setting settings[] = {
    {"chaos_every", chaosSeconds, chaosRange},
};

constexpr auto launchNeeds = listOf<nearbyNeeds, Entity::velocityNeeds, natives::explosion>;
constexpr auto strikeNeeds = listOf<menu::natives::lightning, natives::explosion>;
constexpr const OffsetId *waypointNeeds = needs<natives::explosion, menu::addresses::waypoint>;

constexpr Item lightningItems[] = {
    Action("Lightning strike", strikeAim)
        .needs(needs<strikeNeeds, cameraRayNeeds>)
        .about("Hits the place you look at, up to 300 m away"),
    Toggle("Lightning storm", storm)
        .needs(needs<strikeNeeds, nearbyNeeds>)
        .about("Lightning hits people around you every 3 seconds"),
};

constexpr Item chaosItems[] = {
    Toggle("Chaos mode", chaosOn)
        .needs(needs<launchNeeds, strikeNeeds, natives::vehicleStartEngine>)
        .about("Something bad happens again and again, such as lightning or explosions"),
    Number("Chaos every", chaosSeconds, chaosRange, " s").partOf(chaosOn).about("The time between two events"),
    Choice("Wild people", pedChaos::choice, pedChaos::names)
        .foundBy("ped chaos riot")
        .needs(needs<nearbyNeeds, fightNeeds>)
        .about("Riot: people fight each other; Aggressive: they attack you; Purge: both"),
    Action("Arm people nearby", pedChaos::armNearby)
        .foundBy("peds weapons")
        .needs(needs<nearbyNeeds, Inventory::weaponNeeds>)
        .about("Everybody on foot within 60 m gets a gun"),
    Choice("Blood", blood::amount, blood::names)
        .needs(needs<bloodNeeds>)
        .about("How much of it there is when somebody gets hurt"),
    Toggle("Massacre", massacre)
        .needs(needs<nearbyNeeds, natives::entitySetHealth>)
        .about("People within 60 m die one after another, but not those close to you"),
    Toggle("Random teleports", jumping)
        .foundBy("jump around")
        .needs(needs<Player::teleportNeeds>)
        .about("Takes you to a random place 25 to 60 m away every 3 seconds"),
    Toggle("Fans around me", fansOn).needs(needs<fansNeeds>).about("People nearby run to you and cheer"),
};

constexpr Item bigBangItems[] = {
    Action("Launch everything into the sky", launchAll)
        .needs(needs<launchNeeds>)
        .about("All vehicles and people within 80 m, once"),
    Toggle("Keep launching everything", launching)
        .needs(needs<launchNeeds>)
        .about("Everything within 80 m flies up again every 2 seconds"),
    Action("Nuke the waypoint", [] { nuke.start(); })
        .needs(waypointNeeds)
        .about("A big explosion at your waypoint on the map"),
    Toggle("Waypoint blasts", waypointBlasts).needs(waypointNeeds).about("Rockets keep exploding around your waypoint"),
};

constexpr Item zombieItems[] = {
    Toggle("Zombie mode", zombies::isOn).needs(needs<zombieNeeds>).about("Zombies come from all sides and attack you"),
    Number("Most zombies", zombies::most, zombies::mostRange)
        .partOf(zombies::isOn)
        .about("How many there can be at the same time"),
    Choice("Speed of new zombies", zombies::spawnSpeed, zombies::spawnSpeedNames)
        .partOf(zombies::isOn)
        .about("How fast new ones come"),
    Choice("Difficulty", zombies::difficulty, zombies::difficultyNames)
        .partOf(zombies::isOn)
        .about("Harder zombies have more health; Nightmare ones are also faster"),
};

} // namespace

const Feature chaosFeature = {.settings = settings, .frame = frame};

const Rows lightningRows = lightningItems;
const Rows chaosRows = chaosItems;
const Rows bigBangRows = bigBangItems;
const Rows zombieRows = zombieItems;
