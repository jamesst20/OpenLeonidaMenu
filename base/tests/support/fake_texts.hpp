#pragma once

#include "game.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <deque>
#include <string>

namespace ol::test {

/* The game's text files: one that is not loaded, and one with two groups. */
struct FakeTexts {
    struct Text {
        const void *kind;
        const void *textOrCount;
        const void *forms;
    };

    struct Group {
        uint8_t tags[16];
        struct {
            uint64_t key;
            const Text *text;
        } slots[16];

        void clear() { memset(tags, 0x80, sizeof tags); }

        void put(int32_t slot, uint32_t key, const Text &text) {
            tags[slot] = key & 0x7fU;
            slots[slot] = {.key = key, .text = &text};
        }
    };

    int plainKind = 0;
    int formsKind = 0;
    const char *forms[4] = {"Pied-de-biche", nullptr, nullptr, nullptr};
    Text plain = {.kind = &plainKind, .textOrCount = "Buffalo (2007)", .forms = nullptr};
    Text withForms = {.kind = &formsKind,
                      .textOrCount = reinterpret_cast<const void *>(2),
                      .forms = static_cast<const void *>(forms)};
    Group groups[2] = {};

    struct {
        uint64_t unknown = 0;
        uint32_t blocks = 2;
        uint32_t padding = 0;
        const void *block[2] = {};
        uint32_t groups = 2;
        uint32_t texts = 18;
        const Group *first = nullptr;
    } header;

    const void *file[2] = {nullptr, &header};
    const void *handle[3] = {nullptr, nullptr, static_cast<const void *>(file)};

    struct {
        const void *handle;
        uint64_t key;
    } entries[2] = {{nullptr, 1}, {static_cast<const void *>(handle), 2}};

    struct {
        const void *entries;
        uint64_t unknown;
        uint32_t count;
    } list = {.entries = static_cast<const void *>(entries), .unknown = 0, .count = 2};

    FakeTexts() {
        groups[0].clear();
        groups[1].clear();
        header.first = static_cast<const Group *>(groups);
        test::put(addresses::textFiles, &list);
        test::put(addresses::textPlain, &plainKind);
        test::put(addresses::textForms, &formsKind);
    }

    FakeTexts(const FakeTexts &) = delete;
    FakeTexts &operator=(const FakeTexts &) = delete;

    static int32_t groupOf(uint32_t key) { return static_cast<int32_t>((key >> 7U) & 1U); }

    /* Gives the text a key of its own. */
    uint32_t add(const std::string &text) {
        const auto key = static_cast<uint32_t>(added.size()) + 1;
        const std::string &copy = strings.emplace_back(text);
        added.push_back({.kind = &plainKind, .textOrCount = copy.c_str(), .forms = nullptr});
        groups[groupOf(key)].put(static_cast<int32_t>(key % 16), key, added.back());
        return key;
    }

    std::deque<std::string> strings;
    std::deque<Text> added;
};

} // namespace ol::test
