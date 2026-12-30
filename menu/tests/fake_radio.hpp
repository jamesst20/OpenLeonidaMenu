#pragma once

#include "fake_texts.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

/*
 * The stations of the game with their songs, and the texts for them:
 *
 *     FakeRadio radio;
 *     const uint32_t rock = radio.addStation("Rock FM");
 *     radio.addSong(0, "DREAM_WEAVER", "GARYWRIGHT");
 */
class FakeRadio {
  public:
    enum class Kind : uint8_t { Normal, Locked };

    static constexpr uint32_t songList = 0x282a1e;

    FakeRadio() {
        namespace test = ol::test;
        std::memset(manager_, 0, sizeof manager_);
        test::put(menu::addresses::radioStations, &managerPointer_);
        test::put(menu::addresses::modelData, stores_);
        test::put(menu::values::stationSettings, settingsAt);
        test::put(menu::values::stationLists, listsAt);
        test::put(menu::values::streamKeepsTime, 0x3aa);
        put(manager_, 0x8, static_cast<const void *>(tiles_));
        put(store_, 0x58, static_cast<const void *>(block_));
        put(store_, 0x60, uint16_t{1});
        put(block_, 0x10, static_cast<const void *>(data_));
        put(block_, 0x18, static_cast<uint32_t>(sizeof data_));
        put(block_, 0xf1, uint8_t{1});
    }

    FakeRadio(const FakeRadio &) = delete;
    FakeRadio &operator=(const FakeRadio &) = delete;

    /* Returns the hash of its name. */
    uint32_t addStation(const char *name, Kind kind = Kind::Normal) {
        const uint32_t id = ol::textKeyOf(name);
        Station &station = stations_.emplace_back();
        put(station.settings, 1, kind == Kind::Locked ? 0xaaaaa006U : 0xaaaaa002U);
        put(station.settings, 8, id);
        put(station.settings, 0xc, static_cast<uint32_t>(stations_.size() * 1000));
        put(station.data, settingsAt, static_cast<const void *>(station.settings));
        put(station.data, listsAt, static_cast<const void *>(&station.bucket));
        put(station.data, listsAt + 8, 1U);
        station.bucket = &station.node;
        station.node.lists = &station.lists;
        station.lists.first = static_cast<const void *>(&station.listPointer);
        station.listPointer[0] = static_cast<const void *>(station.list);
        put(station.list, 0, uint8_t{17});
        put(station.list, 8, songList);
        put(station.list, 0x44, 0xffffffffU);
        put(manager_, 0x40 + ((stations_.size() - 1) * sizeof(void *)), static_cast<const void *>(station.data));
        put(manager_, 0x840, static_cast<int32_t>(stations_.size()));
        if (*name != '\0') {
            tiles_[tileCount_++] = {.station = id, .nameKey = id, .picture = id};
            put(manager_, 0x10, tileCount_);
            put(manager_, 0x12, tileCount_);
        }
        addText(id, name);
        return id;
    }

    /* One that the game keeps for itself. The number is the one that its sounds have. */
    void addHiddenStation(uint32_t id, uint16_t number) {
        addStation("");
        Station &station = stations_.back();
        put(station.settings, 1, 0xaaaaa010U);
        put(station.settings, 8, id);
        put(station.data, 8, number);
    }

    [[nodiscard]] bool isHidden(size_t index) const { return (stations_[index].settings[1] & 0x30U) == 0x10U; }

    [[nodiscard]] uint32_t orderOf(size_t index) const {
        uint32_t order = 0;
        std::memcpy(&order, stations_[index].settings + 0xc, sizeof order);
        return order;
    }

    struct Tile {
        uint32_t station;
        uint32_t nameKey;
        uint64_t picture;
        uint64_t unknown;
    };

    /* What the radio wheel shows. */
    [[nodiscard]] std::vector<Tile> tiles() const {
        const Tile *first = nullptr;
        uint16_t count = 0;
        std::memcpy(static_cast<void *>(&first), manager_ + 0x8, sizeof first);
        std::memcpy(&count, manager_ + 0x10, sizeof count);
        return {first, first + count};
    }

    [[nodiscard]] bool hasItsOwnTiles() const { return tiles().size() == tileCount_; }

    /* Returns its link. Its id is one more. An empty title is something between the songs. */
    uint32_t addSong(size_t station, const char *title, const char *artist) {
        const uint32_t artistLink = addData(7, 5, artist);
        const uint32_t nameLink = *title != '\0' ? addData(12, 12, title) : 0xffffffffU;
        if (*title != '\0') {
            put(last_, 0x60, uint8_t{1});
            put(last_, 0x64, artistLink);
        }
        const uint32_t link = addData(15, 0, nullptr);
        put(last_, 8, link + 1);
        put(last_, 0x10, nameLink);
        uint8_t *const list = stations_[station].list;
        const uint16_t size = songs_[station]++;
        put(list, 0x48, songs_[station]);
        put(list, 0x4c + (size * sizeof(uint32_t)), link);
        return link;
    }

    void addSongText(uint32_t number, const char *title, const char *artist) {
        addText(ol::textKeyOf((std::to_string(number) + "S").c_str()), title);
        addText(ol::textKeyOf((std::to_string(number) + "A").c_str()), artist);
    }

    [[nodiscard]] uintptr_t station(size_t index) const { return reinterpret_cast<uintptr_t>(stations_[index].data); }

  private:
    static constexpr size_t settingsAt = 0x368;
    static constexpr size_t listsAt = 0x3c0;
    static constexpr size_t dataSize = 0x80;

    struct Lists {
        uint32_t unknown = 0;
        uint32_t size = 1;
        const void *first = nullptr;
    };

    struct Node {
        uint64_t key = 0x2be42a81;
        const Lists *lists = nullptr;
        const Node *next = nullptr;
    };

    struct Station {
        alignas(8) uint8_t data[0x700] = {};
        alignas(8) uint8_t settings[0x20] = {};
        alignas(8) uint8_t list[0x100] = {};
        const void *listPointer[2] = {};
        Lists lists;
        Node node;
        const Node *bucket = nullptr;
    };

    struct Entry {
        uint32_t name;
        uint32_t place;
        uint16_t store;
    } __attribute__((packed));

    template <typename T> static void put(uint8_t *data, size_t place, const T &value) {
        std::memcpy(data + place, &value, sizeof value);
    }

    /* Returns a link to it. */
    uint32_t addData(uint8_t kind, size_t textAt, const char *text) {
        const auto index = static_cast<uint32_t>(used_++);
        last_ = data_ + (index * dataSize);
        last_[0] = kind;
        if (text) {
            std::strcpy(reinterpret_cast<char *>(last_ + textAt), text);
        }
        entries_[index] = {.name = 1, .place = static_cast<uint32_t>(index * dataSize), .store = 0};
        put(block_, 0x94, static_cast<uint32_t>(used_));
        put(block_, 0x98, static_cast<const void *>(entries_));
        return index;
    }

    void addText(uint32_t key, const char *text) {
        auto &group = texts_.groups[ol::test::FakeTexts::groupOf(key)];
        const auto slot = static_cast<int32_t>(std::ranges::find(group.tags, 0x80) - group.tags);
        const std::string &copy = texts_.strings.emplace_back(text);
        texts_.added.push_back({.kind = &texts_.plainKind, .textOrCount = copy.c_str(), .forms = nullptr});
        group.put(slot, key, texts_.added.back());
    }

    ol::test::FakeTexts texts_;
    std::deque<Station> stations_;
    uint16_t songs_[8] = {};
    alignas(8) uint8_t manager_[0x980] = {};
    const void *managerPointer_ = static_cast<const void *>(manager_);
    alignas(8) uint8_t store_[0x80] = {};
    alignas(8) uint8_t block_[0xf8] = {};
    alignas(8) uint8_t data_[32 * dataSize] = {};
    Entry entries_[32] = {};
    uint8_t *last_ = nullptr;
    size_t used_ = 0;
    Tile tiles_[8] = {};
    uint16_t tileCount_ = 0;
    const void *stores_[10] = {static_cast<const void *>(store_)};
};
