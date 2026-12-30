#pragma once

#include "core/spawn_abi.hpp"

#include "core/outfit_abi.hpp"

#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>
#include <map>
#include <vector>

/*
 * A pretend street on which the menu can make people and cars, and people can sit in cars:
 *
 *     FakeStreet::use();
 *     const Vehicle car = FakeStreet::addCar();
 *     FakeStreet::sit(Player::current(), car, seats::driver);
 *
 * What the menu makes takes the next free slot.
 */
class FakeStreet {
  public:
    static constexpr int32_t size = 40;
    static constexpr int32_t seatCount = 4;

    using Entities = ol::test::FakeEntities<size>;
    using Enter = ol::test::Recorded<menu::natives::pedEnterVehicle>;
    using Follow = ol::test::Recorded<menu::natives::pedFollowVehicle>;
    using OrderState = ol::test::Recorded<menu::natives::pedOrderState>;
    using DriveTo = ol::test::Recorded<menu::natives::pedDriveTo>;
    using DriveAround = ol::test::Recorded<menu::natives::pedDriveAround>;
    using Attack = ol::test::Recorded<ol::natives::pedAttack>;
    using StopTasks = ol::test::Recorded<ol::natives::pedStopTasks>;

    static void use() {
        using ol::test::put;
        constexpr uint32_t human = 0xf6a70676;
        next = 0;
        carModels.clear();
        std::memset(archetype, 0, sizeof archetype);
        std::memcpy(archetype, &human, sizeof human);
        positions.clear();
        seated.clear();
        gone.clear();
        Enter::use();
        Follow::use();
        DriveTo::use();
        DriveAround::use();
        Attack::use();
        StopTasks::use();
        ol::test::Recorded<ol::natives::entityHealth>::use();
        ol::test::Recorded<ol::natives::entityHealth>::result = 100;
        ol::test::Recorded<ol::natives::modelLoaded>::use();
        ol::test::Recorded<ol::natives::modelLoaded>::result = 1;
        ol::test::Recorded<ol::natives::outfitLoaded>::use();
        ol::test::Recorded<ol::natives::outfitLoaded>::result = 1;
        Entities::use(ol::EntityKind::Vehicle);
        put(ol::addresses::entityObject, find);
        put(ol::addresses::entityDelete, remove);
        put(ol::addresses::vehicleDelete, remove);
        put(ol::addresses::outfitFind, findOutfit);
        put(
            ol::addresses::outfitLoad,
            +[](const ol::detail::GameOutfit *, int32_t, void *, ol::detail::OutfitLoadOptions) {});
        put(ol::addresses::outfitRelease, +[](const ol::detail::GameOutfit *) {});
        put(ol::addresses::personAdd, +[](uintptr_t, uint32_t, bool, uintptr_t, int32_t, int32_t, bool, bool, bool) {});
        put(ol::addresses::modelTable, &models.buckets);
        put(ol::addresses::outside, &outside);
        put(ol::addresses::personCreate, createPerson);
        put(ol::addresses::vehicleCreate, createCar);
        put(ol::addresses::vehicleData, dataOf);
        put(ol::addresses::vehicleRiders, ridersOf);
        put(ol::values::entityArchetype, archetypeField);
        put(ol::values::entityKind, kindField);
        put(ol::values::entityRight, 0x40);
        put(ol::values::entityForward, 0x50);
        put(ol::values::entityPlace, 0x70);
        put(ol::values::entityCell, 0x7c);
        put(ol::values::entityId, idField);
        put(ol::values::entityOrigin, originField);
        put(ol::values::archetypeModel, modelField);
        put(ol::values::archetypeSpecies, 0);
        put(ol::values::vehicleLayout, 0);
        put(ol::values::layoutSeats, 0);
        put(ol::values::vehicleSeats, 0);
        put(ol::natives::entityPosition, answerPosition);
        put(ol::natives::pedVehicle, answerVehicle);
        put(ol::natives::pedIntoVehicle, enter);
        put(menu::natives::pedLeaveVehicle, leave);
        put(menu::natives::pedSeat, answerSeat);
        put(menu::addresses::vehicleTasks, tasksOf);
        OrderState::use();
        vehicleTask.kind = follows;
    }

    static ol::Vehicle addCar(const ol::Vec3 &position = ol::fake::playerPosition) {
        const int32_t slot = add(ol::EntityKind::Vehicle);
        place(slot, position);
        return ol::Vehicle(Entities::handle(slot));
    }

    /* A car that belongs to the street, like the parked ones. */
    static ol::Vehicle addParkedCar(const ol::Vec3 &position) {
        constexpr uint32_t ofStreet = 1U << 18U;
        const ol::Vehicle car = addCar(position);
        Entities::set(next - 1, originField, ofStreet);
        return car;
    }

    static ol::Person addPerson(const ol::Vec3 &position = ol::fake::playerPosition) {
        constexpr uint32_t outInWorld = 0x4;
        const int32_t slot = add(ol::EntityKind::Person);
        Entities::set(slot, originField, outInWorld);
        place(slot, position);
        return person(slot);
    }

    /* Everything on the street is of the model that was made last, or of this one. */
    static void useModel(ol::VehicleModel model) { std::memcpy(archetype + modelField, &model, sizeof model); }

    static ol::Person person(int32_t slot) { return ol::Person(Entities::handle(slot)); }

    static void place(int32_t slot, const ol::Vec3 &position) {
        positions[Entities::handle(slot).lo] = position;
        Entities::set(slot, 0x70, position);
    }

    static void sit(const ol::Person &person, const ol::Vehicle &car, int32_t seat) {
        seated[person.handle().lo] = {.car = car.handle().lo, .seat = seat};
    }

    static void getOut(const ol::Person &person) { seated.erase(person.handle().lo); }

    static bool isIn(const ol::Person &person, const ol::Vehicle &car, int32_t seat) {
        const auto found = seated.find(person.handle().lo);
        return found != seated.end() && found->second.car == car.handle().lo && found->second.seat == seat;
    }

    static bool isGone(const ol::Entity &entity) { return gone.contains(entity.handle().lo); }

    /* Whether drivers do what they are told. */
    static void setObedient(bool on) { vehicleTask.kind = on ? follows : standsStill; }

    /* How many the street has had. */
    static inline int32_t next;

    /* Of the cars that the menu made, in turn. */
    static inline std::vector<uint64_t> carModels;

    static ol::detail::GameOutfit findOutfit(uint64_t model, uint32_t variant) {
        wanted = model;
        return {.id = 1, .variant = variant};
    }

    /* What all of them are made from, unless a test gives one its own. */
    static uint8_t *archetypeOfNew() { return archetype; }

  private:
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t kindField = 0x30;
    static constexpr size_t idField = 0x9c;
    static constexpr size_t originField = 0xe8;
    static constexpr size_t modelField = 0x60;
    static constexpr uint32_t nobody = 0x1ffff;

    static constexpr uint32_t follows = 0x1d6;
    static constexpr uint32_t standsStill = 0x1ff;

    /* What every vehicle does. */
    struct VehicleTask {
        uint8_t unknown[0xd0];
        uint32_t kind;
    };

    struct VehicleTasks {
        uint8_t unknown[0x10];
        int32_t current;
        uint32_t unused;
        uint64_t unknown2;
        const VehicleTask *all[8];
    };

    struct Seat {
        uint64_t car;
        int32_t seat;
    };

    /* The game's hash table of models, where every model that is asked for has a place. */
    struct ModelTable {
        uint32_t unknown1;
        uint32_t buckets; /* the table starts here */
        uint32_t unknown2;
        uint32_t count;
        const uint64_t *models;
        uint64_t unknown3;
        const uint32_t *places;
        uint8_t unknown4[0x38];
    };

    static int32_t add(ol::EntityKind kind) {
        const int32_t slot = next++;
        Entities::set(slot, kindField, kind);
        Entities::set(slot, idField, static_cast<uint32_t>(slot));
        Entities::set(slot, archetypeField, static_cast<const uint8_t *>(archetype));
        Entities::set(slot, 0x40, ol::Vec3{.x = 1.0F});
        Entities::set(slot, 0x50, ol::Vec3{.y = 1.0F});
        place(slot, ol::fake::playerPosition);
        return slot;
    }

    static uintptr_t find(const ol::Handle *entity) {
        const uint64_t slot = entity->lo - Entities::firstHandle;
        if (gone.contains(entity->lo)) {
            return 0;
        }
        return slot < static_cast<uint64_t>(size) ? Entities::object(static_cast<int32_t>(slot))
                                                  : ol::fake::entityObject(entity);
    }

    static void remove(uintptr_t object) {
        for (int32_t slot = 0; slot < size; slot++) {
            if (Entities::object(slot) == object) {
                gone[Entities::handle(slot).lo] = true;
                getOut(person(slot));
            }
        }
    }

    static uintptr_t createPerson(const ol::detail::PersonOptions * /*options*/) {
        return Entities::object(add(ol::EntityKind::Person));
    }

    static int32_t createCar(const ol::detail::VehicleOptions *options, const void * /*extras*/,
                             ol::detail::VehicleAnswer *answer) {
        constexpr int32_t queued = 5;
        ol::Vec3 position;
        std::memcpy(archetype + modelField, options, sizeof(uint64_t));
        std::memcpy(&carModels.emplace_back(), options, sizeof(uint64_t));
        std::memcpy(&position, reinterpret_cast<const uint8_t *>(options) + 0x20, 3 * sizeof(float));
        addCar(position);
        *answer = static_cast<ol::detail::VehicleAnswer>(queued);
        return 1;
    }

    static uintptr_t dataOf(uint32_t /*number*/) {
        static const uint8_t layout = seatCount;
        static const void *const data[] = {&layout, nullptr};
        return reinterpret_cast<uintptr_t>(data);
    }

    static uintptr_t tasksOf(uint32_t /*number*/) {
        static const VehicleTasks tasks = {
            .unknown = {}, .current = 0, .unused = 0, .unknown2 = 0, .all = {&vehicleTask}};
        static const void *data[0x10];
        data[0xf] = &tasks;
        return reinterpret_cast<uintptr_t>(data);
    }

    static uintptr_t ridersOf(uint32_t number) {
        static std::array<uint32_t, 16> riders;
        riders.fill(nobody);
        for (const auto &[person, seat] : seated) {
            if (seat.car == Entities::handle(static_cast<int32_t>(number)).lo) {
                riders.at(static_cast<size_t>(seat.seat - ol::seats::driver)) = 1;
            }
        }
        return reinterpret_cast<uintptr_t>(riders.data());
    }

    static void answerPosition(ol::NativeContext *context) {
        const auto found = positions.find(context->args[0].u);
        const ol::Vec3 position = found == positions.end() ? ol::fake::playerPosition : found->second;
        std::memcpy(context->result, &position, sizeof position);
    }

    static void answerVehicle(ol::NativeContext *context) {
        const auto found = seated.find(context->args[0].u);
        const ol::Handle car = found == seated.end() ? ol::Handle{} : ol::Handle{.lo = found->second.car, .hi = 1};
        std::memcpy(context->result, &car, sizeof car);
    }

    static void answerSeat(ol::NativeContext *context) {
        const auto found = seated.find(context->args[0].u);
        context->result[0].i = found == seated.end() ? -2 : found->second.seat;
    }

    static void enter(ol::NativeContext *context) {
        const int32_t seat = context->args[4].i;
        seated[context->args[0].u] = {.car = context->args[2].u, .seat = seat};
    }

    static void leave(ol::NativeContext *context) { seated.erase(context->args[0].u); }

    static inline std::map<uint64_t, ol::Vec3> positions;
    static inline std::map<uint64_t, Seat> seated;
    static inline std::map<uint64_t, bool> gone;
    static inline uint64_t wanted;
    static inline const uint32_t wantedPlace = 7;
    static inline const ModelTable models = {.unknown1 = 0,
                                             .buckets = 1,
                                             .unknown2 = 0,
                                             .count = 1,
                                             .models = &wanted,
                                             .unknown3 = 0,
                                             .places = &wantedPlace,
                                             .unknown4 = {}};
    static inline VehicleTask vehicleTask;
    static inline uint32_t outside;
    alignas(8) static inline uint8_t archetype[modelField + sizeof(uint64_t)];
};
