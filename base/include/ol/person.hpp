#pragma once

#include "ol/clothes.hpp"
#include "ol/entity.hpp"
#include "ol/inventory.hpp"
#include "ol/model.hpp"
#include "ol/outfit.hpp"

/* People and animals. */

namespace ol {

enum class Pace : uint8_t { Walk = 1, Run = 2, Sprint = 3 };

/* The seats of a vehicle. The ones behind follow after the passenger: 1, 2 and so on. */
namespace seats {

inline constexpr int32_t driver = -1;
inline constexpr int32_t passenger = 0;

} // namespace seats

class Person : public Entity {
  public:
    constexpr Person() = default;
    explicit constexpr Person(const Handle &handle) : Entity(handle) {}

    [[nodiscard]] bool isAlive() const { return health() > 0; }
    [[nodiscard]] bool isAnimal() const;

    /* Whether they are out in the world. The game prepares some people before they get there. */
    [[nodiscard]] bool isOut() const;

    /* In the game's points, like health(). */
    [[nodiscard]] int32_t maxHealth() const;
    void setHealth(int32_t points) const;

    void heal() const { setHealth(maxHealth()); }
    /* Returns false when they wear none. */
    bool refillArmour() const;

    /* Also when nothing else can hurt them. */
    void kill() const;

    /* Brings a dead person back, with full health. */
    void revive() const;

    [[nodiscard]] Inventory inventory() const { return Inventory(*this); }

    /* What they wear, piece by piece. */
    [[nodiscard]] Clothes clothes() const { return Clothes(*this); }

    /* Puts loaded clothes on them. They get another model when the clothes are for that one. */
    void wear(const Outfit &outfit) const;

    /* The vehicle they are in, or an empty one. */
    [[nodiscard]] Vehicle vehicle() const;

    /* Puts them in a seat at once. On firmware where the game hides its code, a player on foot sits two
     * frames later. */
    void enter(const Vehicle &vehicle, int32_t seat = seats::driver) const;

    /* A passenger moves over to a free driver's seat, unless this is on. enter() decides it for the new seat. */
    void setStaysInSeat(bool on) const;

    /* What they do next. They need some time to begin, so do not repeat it in every frame. */
    void walkTo(const Vec3 &place, Pace pace = Pace::Walk) const;
    void attack(const Person &target) const;
    void stop() const;

    /* Walks behind the player and gets into the same vehicle. */
    void followPlayer() const;
    void stopFollowing() const;

    /* How often they hit something: 0 to 100. */
    void setAccuracy(int32_t percent) const;

    static constexpr auto healthNeeds =
        listOf<natives::entityHealth, natives::entitySetHealth, natives::pedMaxHealth, addresses::entityObject>;
    static constexpr auto armourNeeds = listOf<natives::pedMaxArmour, natives::pedSetArmour>;
    static constexpr auto reviveNeeds = listOf<healthNeeds, natives::pedResurrect, natives::pedStopTasks>;
    static constexpr auto enterNeeds =
        listOf<natives::pedIntoVehicle, natives::pedSetFlag, natives::pedStopTasks, natives::pedVehicle>;
    static constexpr auto followNeeds = listOf<natives::playerCrew, natives::pedJoinCrew, natives::pedNeverLeavesCrew,
                                               natives::pedSetGroup, natives::pedLeaveCrew, natives::pedStopTasks>;
};

/* --- New people ------------------------------------------------------------------------------ */

struct PersonRequest {
    uint64_t model = 0;
    Vec3 position; /* of the middle, a metre above the ground */
    Vec3 forward;
};

/* Gets an empty person when it did not work. */
using PersonReady = void (*)(const Person &person);

/* Loads the model with its clothes and makes the person, which takes some frames. Returns false while it still
 * works on another one. */
bool requestPerson(const PersonRequest &request, PersonReady ready);

inline constexpr auto personNeeds =
    listOf<modelNeeds, natives::outfitLoaded, addresses::outfitFind, addresses::outfitLoad, addresses::outfitRelease,
           addresses::modelTable, addresses::personCreate, addresses::personAdd, addresses::outside,
           addresses::entityHandle>;

} // namespace ol
