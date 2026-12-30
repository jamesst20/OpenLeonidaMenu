#pragma once

#include "fake_entities.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

/*
 * A car whose parts can be changed. The game knows only the parts that it was given:
 *
 *     FakeCar::use({{.id = 10, .slot = PartSlot::Engine}}, {10});
 *     test::choose("Vehicle Menu");
 */
class FakeCar {
  public:
    static constexpr uint64_t model = 7;

    /* Which parts there are, and the ids of the ones that the car wears. Call it after test::start(). */
    static void use(std::vector<ol::VehiclePart> known, const std::vector<uint32_t> &worn) {
        namespace test = ol::test;
        Entities::use(ol::EntityKind::Vehicle);
        test::put(ol::values::entityKind, kindField);
        test::put(ol::values::entityId, idField);
        test::put(ol::values::lookParts, lookParts);
        test::put(ol::values::entityArchetype, archetypeField);
        test::put(ol::values::archetypeModel, modelField);
        test::put(ol::addresses::vehicleParts, &tablePointer);
        test::put(ol::addresses::vehicleVariants, &variantsPointer);
        test::put(ol::addresses::assetMemory, &assetMemory);
        test::put(ol::addresses::vehicleLook, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(look); });
        test::put(ol::natives::vehiclePartAdd, add);
        test::put(ol::natives::vehiclePartRemove, remove);
        test::put(ol::natives::lastVehicle, answerCar);
        test::put(ol::natives::pedVehicle, answerCar);
        std::ranges::sort(known, {}, &ol::VehiclePart::id);
        parts.resize(known.size());
        assets.resize(known.size());
        places.resize(known.size());
        for (size_t i = 0; i < known.size(); i++) {
            parts[i] = {.unknown = {}, .slot = known[i].slot, .item = known[i].item};
            assets[i] = {.unknown1 = {}, .data = &parts[i], .unknown2 = 0, .isLoaded = 1, .unknown3 = {}};
            assets[i].id = known[i].id;
            places[i] = static_cast<uint32_t>(i * sizeof(Asset));
        }
        table = {.unknown = {}, .count = static_cast<uint32_t>(places.size()), .places = places.data()};
        assetMemory = reinterpret_cast<uintptr_t>(assets.data());
        wornIds = worn;
        writeLook();
        Entities::set(0, kindField, ol::EntityKind::Vehicle);
        Entities::set(0, idField, 3U);
        std::memcpy(archetype + modelField, &model, sizeof model);
        Entities::set(0, archetypeField, static_cast<const uint8_t *>(archetype));
    }

    static bool wears(uint32_t part) { return std::ranges::find(wornIds, part) != wornIds.end(); }
    static size_t wornParts() { return wornIds.size(); }

  private:
    using Entities = ol::test::FakeEntities<1>;

    static constexpr size_t kindField = 0x30;
    static constexpr size_t idField = 0x9c;
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t modelField = 0x60;
    static constexpr size_t lookParts = 0x304;
    static constexpr size_t plateText = 0x508;

    struct PartData {
        uint8_t unknown[0xc];
        ol::PartSlot slot;
        uint32_t item;
        uint8_t unknown2[0x2c] = {};
        uint64_t kinds = 0;
    };

    struct Asset {
        uint8_t unknown1[0x10];
        const void *data;
        uint8_t unknown2;
        uint8_t isLoaded;
        uint8_t unknown3[2];
        uint32_t id = 0;
    };

    struct Table {
        uint8_t unknown[0x14];
        uint32_t count;
        const uint32_t *places;
    };

    static void add(ol::NativeContext *context) {
        const auto id = static_cast<uint32_t>(context->args[2].u);
        if (std::ranges::find(assets, id, &Asset::id) != assets.end()) {
            wornIds.push_back(id);
            writeLook();
        }
    }

    static void remove(ol::NativeContext *context) {
        std::erase(wornIds, static_cast<uint32_t>(context->args[2].u));
        writeLook();
    }

    static void answerCar(ol::NativeContext *context) {
        const ol::Handle car = Entities::handle(0);
        std::memcpy(context->result, &car, sizeof car);
    }

    static void writeLook() {
        wornAssets.clear();
        for (const Asset &asset : assets) {
            if (wears(asset.id)) {
                wornAssets.push_back(&asset);
            }
        }
        const auto count = static_cast<uint32_t>(wornAssets.size());
        const void *list = static_cast<const void *>(wornAssets.data());
        std::memcpy(look + lookParts, &count, sizeof count);
        std::memcpy(look + lookParts + 4, &list, sizeof list);
    }

    static inline std::vector<PartData> parts;
    static inline std::vector<Asset> assets;
    static inline std::vector<uint32_t> places;
    static inline std::vector<const Asset *> wornAssets;
    static inline std::vector<uint32_t> wornIds;
    static inline Table table;
    static inline const Table *tablePointer = &table;
    static inline const Table noVariants = {.unknown = {}, .count = 0, .places = nullptr};
    static inline const Table *variantsPointer = &noVariants;
    static inline uintptr_t assetMemory;
    alignas(8) static inline uint8_t archetype[modelField + sizeof model];
    alignas(8) static inline uint8_t look[plateText + 0x10];
};
