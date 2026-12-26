#pragma once

#include "fake_texts.hpp"
#include "game.hpp"

#include <cstring>
#include <deque>
#include <map>
#include <vector>

/* The game's lists of missions and their scripts, with only what the tests put in them. */
class FakeMissions {
  public:
    static constexpr uint32_t story = 0xbd255b9f;
    static constexpr uint32_t race = 0x4455e100;

    /* The bits of what is open and done. */
    static constexpr uint32_t open = 0x1;
    static constexpr uint32_t heldBack = 0x4;
    static constexpr uint32_t done = 0x80;
    static constexpr uint32_t seen = 0x100;

    struct Script {
        uint64_t id[2];
        uint32_t record;
        uint32_t unknown[7];
        float start[3];
    };

    FakeMissions() { update(); }

    FakeMissions(const FakeMissions &) = delete;
    FakeMissions &operator=(const FakeMissions &) = delete;

    /* Adds a mission and its script, and returns the number of its record. */
    uint32_t add(const char *title, uint32_t kind, uint32_t flags, const ol::Vec3 &start = {.x = 1.0F}) {
        const uint32_t record = texts_.add(title);
        kinds_.push_back(kind);
        Record slot = {.key = record, .unknown1 = {}, .parent = &kinds_.back(), .flags = flags, .unknown2 = {}};
        records_.slots[record] = slot;
        scripts_.push_back({
            .id = {record, 7},
            .record = record,
            .unknown = {},
            .start = {start.x, start.y, start.z},
        });
        known_.slots[scriptOf(record)] = {.key = scriptOf(record), .pointer = &scripts_.back()};
        update();
        return record;
    }

    /* A title that only the list of the story has. */
    uint32_t addTitle(const char *title) { return texts_.add(title); }

    void addToStory(uint32_t number, uint32_t record, uint32_t summary) {
        entries_.push_back({.unknown = 0, .number = number, .record = record, .summary = summary});
        update();
    }

    uint32_t &flags(uint32_t record) { return *flagsOf(record); }

    [[nodiscard]] bool isOffered(uint32_t record) const { return on_.slots.contains(scriptOf(record)); }

    void offer(uint32_t record, bool on) {
        if (on) {
            on_.slots[scriptOf(record)] = scriptOf(record);
        } else {
            on_.slots.erase(scriptOf(record));
        }
        update();
    }

    /* 0 while it waits for the player, 1 when it runs, and nothing at -1. */
    void setState(uint32_t record, int32_t state) {
        ready_.slots.erase(scriptOf(record));
        if (state >= 0) {
            states_.push_back(state);
            ready_.slots[scriptOf(record)] = {.key = scriptOf(record), .pointer = &states_.back()};
        }
        update();
    }

    [[nodiscard]] int32_t locks() const { return lock_; }

  private:
    struct Record {
        uint32_t key;
        uint32_t unknown1[3];
        const uint32_t *parent;
        uint32_t flags;
        uint32_t unknown2[0x2d];
    };

    struct Pointer {
        uint64_t key;
        const void *pointer;
    };

    struct Entry {
        uint64_t unknown;
        uint32_t number;
        uint32_t record;
        uint32_t summary;
    };

    struct Catalogue {
        uint8_t unknown[0x20];
        const Entry *const *list;
        uint16_t count;
    };

    /* Two groups of 16. The low 7 bits of a key are its tag, and the next one chooses the group. */
    template <typename Slot> struct Table {
        struct Group {
            uint8_t tags[16];
            Slot slots[16];
        };

        struct {
            uint32_t groups = 2;
            uint32_t slots = 0;
            const Group *first = nullptr;
        } header;

        std::map<uint64_t, Slot> slots;
        Group groups[2] = {};

        void update() {
            int32_t used[2] = {};
            memset(groups[0].tags, 0x80, sizeof groups[0].tags);
            memset(groups[1].tags, 0x80, sizeof groups[1].tags);
            for (const auto &[key, slot] : slots) {
                const auto group = static_cast<size_t>((key >> 7U) & 1U);
                const int32_t place = used[group]++;
                groups[group].tags[place] = key & 0x7fU;
                groups[group].slots[place] = slot;
            }
            header.first = static_cast<const Group *>(groups);
        }
    };

    static uint64_t scriptOf(uint32_t record) { return 0x7700000000ULL + (record * 77ULL); }

    uint32_t *flagsOf(uint32_t record) {
        for (auto &group : records_.groups) {
            for (auto &slot : group.slots) {
                if (slot.key == record) {
                    return &slot.flags;
                }
            }
        }
        return nullptr;
    }

    void update() {
        for (const auto &[key, slot] : records_.slots) {
            if (const uint32_t *flags = flagsOf(slot.key)) {
                records_.slots[key].flags = *flags;
            }
        }
        records_.update();
        known_.update();
        on_.update();
        ready_.update();
        pointers_.clear();
        for (const Entry &entry : entries_) {
            pointers_.push_back(&entry);
        }
        catalogue_.list = pointers_.data();
        catalogue_.count = static_cast<uint16_t>(pointers_.size());
        ol::test::put(ol::addresses::inventoryLock, &lock_);
        ol::test::put(ol::addresses::lockEnter, +[](uintptr_t lock) { ++*reinterpret_cast<int32_t *>(lock); });
        ol::test::put(ol::addresses::lockLeave, +[](uintptr_t lock) { --*reinterpret_cast<int32_t *>(lock); });
        ol::test::put(menu::addresses::missionRecords, &records_.header);
        ol::test::put(menu::addresses::missionScripts, &known_.header);
        ol::test::put(menu::addresses::missionScriptsOn, &on_.header);
        ol::test::put(menu::addresses::missionScriptsReady, &ready_.header);
        ol::test::put(menu::addresses::missionCatalogue, &cataloguePointer_);
    }

    ol::test::FakeTexts texts_;
    std::deque<uint32_t> kinds_;
    std::deque<int32_t> states_;
    std::deque<Script> scripts_;
    std::deque<Entry> entries_;
    std::vector<const Entry *> pointers_;
    Table<Record> records_;
    Table<Pointer> known_;
    Table<uint64_t> on_;
    Table<Pointer> ready_;
    Catalogue catalogue_ = {};
    const Catalogue *cataloguePointer_ = &catalogue_;
    int32_t lock_ = 0;
};
