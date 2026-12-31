#pragma once

#include "fake_street.hpp"

#include "self/story_character.hpp"

/* What the game keeps about Jason and Lucia, and whose bodies are theirs. The bodies are people of FakeStreet. */
class FakeStory {
  public:
    static constexpr uint32_t lucia = 0xd058819f;
    static constexpr uint32_t usualSet = 0xf11066bf;

    static inline int32_t asked; /* how often somebody asked for the missing body */

    /* The person in this slot is Lucia. */
    static void use(int32_t slot) {
        using ol::test::put;
        using Entities = FakeStreet::Entities;
        for (int32_t i = 0; i < FakeStreet::size; i++) {
            uses_[i] = firstUse;
            parts_[i] = {};
            links_[i] = {.person = Entities::object(i) | tag, .record = nobody};
            Entities::set(i, idField, static_cast<uint32_t>(i));
        }
        record_ = {.spawner = &spawner_, .definition = &definition_};
        asked = 0;
        spawner_ = {.record = &record_, .model = usualModel, .nextModel = noModel, .body = nobody};
        definition_ = {.name = lucia, .set = usualSet, .record = &record_};
        entry_ = {.name = lucia, .record = &record_};
        bucket_ = &entry_;
        table_ = {.buckets = &bucket_, .count = 1};
        people_ = {.first = Entities::object(0), .size = objectSize, .uses = uses_};
        records_ = {.first = reinterpret_cast<uintptr_t>(&record_), .size = sizeof record_, .uses = &recordUse_};
        put(menu::addresses::storyCharacters, &tablePointer_);
        put(menu::addresses::storyCharacterPool, &recordsPointer_);
        put(menu::addresses::personPool, &peoplePointer_);
        put(menu::addresses::storyLink, +[](uint32_t id) { return reinterpret_cast<uintptr_t>(&links_[id]); });
        put(menu::addresses::personParts, +[](uint32_t id) { return reinterpret_cast<uintptr_t>(&parts_[id]); });
        put(menu::addresses::storyModelRefresh, +[](uintptr_t) { spawner_.nextModel = modelNumber(); });
        put(
            menu::addresses::storyModelUse, +[](uintptr_t) {
                spawner_.model = spawner_.nextModel;
                spawner_.nextModel = noModel;
            });
        put(menu::addresses::storyBodyAsk, +[](uintptr_t) { asked++; });
        put(
            menu::natives::storyCharacterModel, +[](NativeContext *context) {
                definition_.model = context->args[1].u;
                definition_.set = 0;
                spawner_.nextModel = modelNumber();
            });
        parts_[slot].definition = &definition_;
        links_[slot].record = firstUse;
        spawner_.body = firstUse | static_cast<uint32_t>(slot);
    }

    /* Which slot has the body of Lucia, or -1 when the links do not agree. */
    static int32_t body() {
        const uint32_t slot = spawner_.body & nobody;
        const bool agrees =
            slot < FakeStreet::size && links_[slot].record == firstUse && parts_[slot].definition == &definition_;
        return agrees ? static_cast<int32_t>(slot) : -1;
    }

    /* The game makes the missing body, as this person of the street. */
    static void makeBody(int32_t slot) {
        parts_[slot].definition = &definition_;
        links_[slot].record = firstUse;
        spawner_.body = firstUse | static_cast<uint32_t>(slot);
    }

    /* As if the maker used the usual model or another one. */
    static bool usesUsualModel() { return spawner_.model == usualModel; }

    /* A load reads the character anew. */
    static void load() {
        definition_.model = 0;
        definition_.set = usualSet;
        spawner_.model = usualModel;
        spawner_.nextModel = noModel;
    }

    /* The game ends the link of who goes away. */
    static void remove(int32_t slot) {
        if (spawner_.body == (firstUse | static_cast<uint32_t>(slot))) {
            spawner_.body = nobody;
        }
        links_[slot].record = nobody;
        parts_[slot] = {};
        uses_[slot] += firstUse;
        FakeStreet::person(slot).remove();
    }

  private:
    using NativeContext = ol::NativeContext;

    static constexpr uint32_t nobody = 0x1ffff;
    static constexpr uint32_t noModel = 0x3fffff;
    static constexpr uint32_t usualModel = 0xb00122d;
    static constexpr uint32_t firstUse = 0x20000;
    static constexpr uintptr_t tag = 0x2;
    static constexpr size_t idField = 0x9c;
    static constexpr uint32_t objectSize = 0x200;

    struct Definition;
    struct Spawner;
    struct Record {
        uint8_t unknown1[0x38];
        Spawner *spawner;
        uint8_t unknown2[0x10];
        Definition *definition;
    };
    struct Spawner {
        uint8_t unknown1[0x20];
        Record *record;
        uint8_t unknown2[0x8];
        uint32_t model;
        uint32_t unknown3;
        uint32_t nextModel;
        uint8_t unknown4[0x174];
        uint32_t body;
    };
    struct Definition {
        uint32_t name;
        uint64_t model;
        uint32_t set;
        uint8_t unknown[0x168];
        Record *record;
    };
    static_assert(offsetof(Spawner, model) == 0x30 && offsetof(Spawner, nextModel) == 0x38);
    static_assert(offsetof(Spawner, body) == 0x1b0 && offsetof(Definition, record) == 0x180);

    struct Link {
        uint64_t unknown1;
        uintptr_t person;
        uint8_t unknown2[0x38];
        uint32_t record;
    };
    struct Parts {
        uint8_t unknown[0x58];
        Definition *definition;
    };
    struct Entry {
        uint32_t name;
        Record *record;
        Entry *next;
    };
    struct Table {
        uint8_t unknown[0x18];
        Entry **buckets;
        uint32_t count;
    };
    struct Pool {
        uintptr_t first;
        uint32_t size;
        uint8_t unknown[0x10];
        const uint32_t *uses;
    };

    static uint32_t modelNumber() { return definition_.model != 0 ? usualModel + 1 : usualModel; }

    static inline Record record_;
    static inline Spawner spawner_;
    static inline Definition definition_;
    static inline Entry entry_;
    static inline Entry *bucket_;
    static inline Table table_;
    static inline const Table *tablePointer_ = &table_;
    static inline Pool people_;
    static inline const Pool *peoplePointer_ = &people_;
    static inline Pool records_;
    static inline const Pool *recordsPointer_ = &records_;
    static inline const uint32_t recordUse_ = firstUse;
    static inline uint32_t uses_[FakeStreet::size];
    static inline Link links_[FakeStreet::size];
    static inline Parts parts_[FakeStreet::size];
};
