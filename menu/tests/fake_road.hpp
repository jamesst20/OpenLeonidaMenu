#pragma once

#include "fake_street.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

/*
 * The street with flat ground, on which cars also move and have a size:
 *
 *     FakeRoad::use();
 *     const Vehicle car = FakeRoad::addCar(VehicleModel::Baller, FakeRoad::car);
 *     FakeRoad::speeds[car.handle().lo] = {.y = 20.0F};
 *
 * All of them point to the north.
 */
class FakeRoad {
  public:
    using Street = FakeStreet;
    using OnGround = ol::test::Recorded<ol::natives::vehicleOnGround>;
    using Move = ol::test::Recorded<ol::natives::entityMove>;

    static constexpr float groundHeight = 29.5F;

    /* Half of its width, half of its length, and its height. The middle is 0.5 m above the ground. */
    struct Size {
        float width;
        float length;
        float height;
    };
    static constexpr Size car = {.width = 1.0F, .length = 2.3F, .height = 1.5F};
    static constexpr Size bus = {.width = 1.4F, .length = 6.0F, .height = 3.2F};

    /* Something solid. */
    struct Wall {
        ol::Vec3 min;
        ol::Vec3 max;
    };

    static inline std::map<uint64_t, ol::Vec3> speeds;
    static inline std::set<uint64_t> hidden;
    static inline std::set<uint64_t> passable;
    static inline std::set<uint64_t> frozen;
    static inline std::vector<Wall> walls;
    static inline int32_t seatsOfNew;
    static inline bool hasGround;

    static void use() {
        using ol::test::put;
        Street::use();
        Street::Entities::listAs(ol::EntityKind::Person);
        speeds.clear();
        hidden.clear();
        passable.clear();
        frozen.clear();
        walls.clear();
        seatsOfNew = Street::seatCount;
        hasGround = true;
        sizeOfNew(car);
        OnGround::use();
        put(ol::natives::entityMove, move);
        put(ol::natives::entityVelocity, answerSpeed);
        put(ol::natives::entitySetVelocity, setSpeed);
        put(ol::natives::entityVisible, remember<hidden, false>);
        put(menu::natives::entityCollision, remember<passable, false>);
        put(ol::natives::entityFreeze, remember<frozen, true>);
        put(ol::natives::vehicleInsideSeats, answerSeats);
        put(ol::natives::rayStart, startRay);
        put(ol::natives::rayResult, answerRay);
    }

    static ol::Vehicle addCar(ol::VehicleModel model, const Size &size) {
        const ol::Vehicle vehicle = Street::addParkedCar(ol::fake::playerPosition);
        auto &archetype = archetypes.at(static_cast<size_t>(slotOf(vehicle)));
        std::memcpy(archetype.data() + modelField, &model, sizeof model);
        writeSize(archetype.data(), size);
        Street::Entities::set(slotOf(vehicle), archetypeField, static_cast<const uint8_t *>(archetype.data()));
        return vehicle;
    }

    /* For what the menu makes. */
    static void sizeOfNew(const Size &size) { writeSize(Street::archetypeOfNew(), size); }

    static int32_t slotOf(const ol::Entity &entity) {
        return static_cast<int32_t>(entity.handle().lo - Street::Entities::firstHandle);
    }

    static void setOrigin(const ol::Entity &entity, uint32_t origin) {
        constexpr uint32_t outInWorld = 0x4;
        Street::Entities::set(slotOf(entity), originField, (origin << 18U) | outInWorld);
    }

    static ol::Vec3 speedOf(const ol::Entity &entity) { return speeds[entity.handle().lo]; }

    /* Whether everybody can see and touch it, and it moves freely. */
    static bool isThere(const ol::Entity &entity) {
        const uint64_t number = entity.handle().lo;
        return entity && !hidden.contains(number) && !passable.contains(number) && !frozen.contains(number);
    }

  private:
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t originField = 0xe8;
    static constexpr size_t boundsField = 0x30;
    static constexpr size_t modelField = 0x60;
    static constexpr float belowMiddle = 0.5F;

    static void writeSize(uint8_t *archetype, const Size &size) {
        const ol::Vec3 bounds[] = {
            {.x = -size.width, .y = -size.length, .z = -belowMiddle},
            {.x = size.width, .y = size.length, .z = size.height - belowMiddle},
        };
        std::memcpy(archetype + boundsField, bounds, sizeof bounds);
    }

    static void move(ol::NativeContext *context) {
        ol::Vec3 place;
        std::memcpy(&place, &context->args[2], sizeof place);
        Street::place(static_cast<int32_t>(context->args[0].u - Street::Entities::firstHandle), place);
    }

    static void answerSpeed(ol::NativeContext *context) {
        const ol::Vec3 speed = speeds[context->args[0].u];
        std::memcpy(context->result, &speed, sizeof speed);
    }

    static void setSpeed(ol::NativeContext *context) {
        std::memcpy(&speeds[context->args[0].u], &context->args[2], sizeof(ol::Vec3));
    }

    /* Keeps the ones for which the last answer was this. */
    template <std::set<uint64_t> &those, bool on> static void remember(ol::NativeContext *context) {
        if ((context->args[2].u != 0) == on) {
            those.insert(context->args[0].u);
        } else {
            those.erase(context->args[0].u);
        }
    }

    static void answerSeats(ol::NativeContext *context) {
        const bool isNew = context->args[0].u != Street::Entities::firstHandle;
        context->result[0].i = isNew ? seatsOfNew : Street::seatCount;
    }

    static void startRay(ol::NativeContext *context) {
        std::memcpy(&from, &context->args[0], sizeof from);
        std::memcpy(&to, &context->args[2], sizeof to);
        ignored = context->args[5].u;
        meetsWalls = static_cast<ol::RayKind>(context->args[4].i) != ol::RayKind::World;
        context->result[0].i = 1;
    }

    static bool isHit(const Wall &wall) {
        float first = 0.0F;
        float last = 1.0F;
        const auto cut = [&first, &last](float start, float end, float min, float max) {
            const float way = end - start;
            if (std::abs(way) < 1e-6F) {
                if (start < min || start > max) {
                    last = -1.0F;
                }
                return;
            }
            const float in = (min - start) / way;
            const float out = (max - start) / way;
            first = std::max(first, std::min(in, out));
            last = std::min(last, std::max(in, out));
        };
        cut(from.x, to.x, wall.min.x, wall.max.x);
        cut(from.y, to.y, wall.min.y, wall.max.y);
        cut(from.z, to.z, wall.min.z, wall.max.z);
        return first <= last;
    }

    static bool isVehicleHit() {
        for (int32_t slot = 0; slot < Street::next; slot++) {
            const ol::Vehicle vehicle = Street::person(slot).asVehicle();
            const uint64_t number = vehicle.handle().lo;
            if (!vehicle || number == ignored || passable.contains(number)) {
                continue;
            }
            const ol::Bounds bounds = ol::propBounds(vehicle);
            const ol::Vec3 place = vehicle.position();
            if (isHit({.min = place + bounds.min, .max = place + bounds.max})) {
                return true;
            }
        }
        return false;
    }

    static void answerRay(ol::NativeContext *context) {
        const bool isGroundHit = hasGround && from.z >= groundHeight && to.z <= groundHeight;
        const bool isWallHit = meetsWalls && (std::ranges::any_of(walls, isHit) || isVehicleHit());
        *static_cast<int32_t *>(context->args[1].p) = isGroundHit || isWallHit ? 1 : 0;
        *static_cast<ol::Vec3 *>(context->args[2].p) = {.x = to.x, .y = to.y, .z = isGroundHit ? groundHeight : to.z};
        context->result[0].i = 2;
    }

    static inline ol::Vec3 from;
    static inline ol::Vec3 to;
    static inline bool meetsWalls;
    static inline uint64_t ignored;
    alignas(8) static inline std::array<std::array<uint8_t, modelField + sizeof(uint64_t)>, Street::size> archetypes;
};
