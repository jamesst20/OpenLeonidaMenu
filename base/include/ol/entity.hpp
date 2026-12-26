#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

/* People, vehicles and objects. The game calls all of them entities. */

namespace ol {

class Person;
class Vehicle;

enum class EntityKind : uint8_t {
    None = 0,
    Vehicle = 2,
    Person = 3, /* animals too */
    Object = 4,
};

/*
 * Something in the world. It is only a name for it, so copy it freely and keep it as long as you like:
 *
 *     if (car) {              // it is still there
 *         car.push(up, 10.0F);
 *     }
 *
 * What is not there any more ignores what you do to it, and answers with zeros.
 */
class Entity {
  public:
    constexpr Entity() = default;
    explicit constexpr Entity(const Handle &handle) : handle_(handle) {}

    /* From the game's object. This may use up a handle, see eachObjectNear in nearby.hpp. */
    static Entity of(uintptr_t object);

    explicit operator bool() const { return object() != 0; }
    friend constexpr bool operator==(const Entity &a, const Entity &b) = default;

    [[nodiscard]] EntityKind kind() const;

    /* The hash of the model it was made from. */
    [[nodiscard]] uint64_t model() const;

    /* The same one as a person or a vehicle, or an empty one when it is something else. */
    [[nodiscard]] Person asPerson() const;
    [[nodiscard]] Vehicle asVehicle() const;

    [[nodiscard]] Vec3 position() const;
    [[nodiscard]] float distanceTo(const Vec3 &place) const { return position().distance(place); }
    [[nodiscard]] float distanceTo(const Entity &other) const { return distanceTo(other.position()); }

    /* Metres to the ground: about 1 for a person who stands on it. */
    [[nodiscard]] float height() const;

    /* Where its front and its right side point, one metre long. */
    [[nodiscard]] Vec3 forward() const;
    [[nodiscard]] Vec3 right() const;

    /* Moves it there at once, also through walls. For a place far away, use Player::teleport. */
    void setPosition(const Vec3 &position) const;

    /* Turns it to look that way, without the height. */
    void turnTo(const Vec3 &way) const;

    /* Moves it by some metres. Returns false when there is something in the way. */
    bool moveBy(const Vec3 &step) const;
    [[nodiscard]] bool canMoveBy(const Vec3 &step) const;

    /* Metres per second. */
    [[nodiscard]] Vec3 velocity() const;
    [[nodiscard]] float speed() const { return velocity().length(); }
    void setVelocity(const Vec3 &velocity) const;

    /* Adds to the velocity it has. */
    void push(const Vec3 &direction, float speed) const { setVelocity(velocity() + (direction * speed)); }

    /* Radians per second around its own right side and nose, and around the world's up. */
    void setSpin(float pitch, float roll, float yaw) const;

    /* In the game's points. 0 for who is dead. */
    [[nodiscard]] int32_t health() const;

    /* Nothing hurts it. A person also stays in the seat in a crash. The game forgets this now and then, so use an
     * EntitySwitch for something that should stay on. */
    void setInvincible(bool on) const;

    void setFrozen(bool on) const;
    void setVisible(bool on) const;

    /* Whether it belongs to the life on the streets, or was made by a mission or a menu. */
    [[nodiscard]] bool isStreetLife() const;
    [[nodiscard]] bool isFromMission() const;

    /* Takes it out of the world. Returns false for the player, the vehicle they are in, and what is already gone. */
    bool remove() const;

    /* What natives want. */
    [[nodiscard]] constexpr const Handle &handle() const { return handle_; }

    /* The game's object, or 0 when it is gone. Use it within the same frame only. */
    [[nodiscard]] uintptr_t object() const;

    /* For the `needs` of a menu item that uses these. */
    static constexpr auto moveNeeds = listOf<natives::entityMove, natives::rayStart, natives::rayResult>;
    static constexpr auto velocityNeeds = listOf<natives::entityVelocity, natives::entitySetVelocity>;
    static constexpr auto invincibleNeeds =
        listOf<natives::entityInvincible, natives::pedKeepSeat, natives::pedDamageScale>;
    static constexpr auto removeNeeds =
        listOf<addresses::entityDelete, addresses::vehicleDelete, addresses::entityObject>;

  private:
    Handle handle_;
};

/* A switch that has to be applied to a person or vehicle again and again to stay on:
 *
 *     bool frozen;
 *     EntitySwitch freeze(frozen, [](const Entity &entity, bool on) { entity.setFrozen(on); });
 *
 *     freeze.update(Player::current()); // in every frame
 */
class EntitySwitch {
  public:
    using Apply = void (*)(const Entity &entity, bool on);

    constexpr EntitySwitch(const bool &on, Apply apply) : on_(on), apply_(apply) {}

    /* Call every frame with the entity that should have it, or an empty one. */
    void update(const Entity &entity);

  private:
    const bool &on_;
    Apply apply_;
    Entity entity_; /* the one it is applied to */
    uint32_t applied_ = 0;
};

} // namespace ol
