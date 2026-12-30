#pragma once

#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>

template <size_t size> struct FakeMemory {
    alignas(16) uint8_t bytes[size] = {};

    template <typename T> void set(size_t place, const T &value) { std::memcpy(bytes + place, &value, sizeof value); }

    /* As a number, since what the game has there is of many kinds. */
    [[nodiscard]] uintptr_t address(size_t place = 0) const { return reinterpret_cast<uintptr_t>(bytes + place); }
};

/*
 * The license plate of all vehicles, with what the game draws it from. Call it after the entities are there:
 *
 *     FakePlate::use("CC9  91A");
 *     plate::write(vehicle, "HELLO");
 *     CHECK_EQUAL(FakePlate::shown(), "_HELLO__");
 */
class FakePlate {
  public:
    using Random = ol::test::Recorded<menu::natives::vehicleRandomPlate>;

    /* The text is the one that the game chose. */
    static void use(const char *text) {
        namespace test = ol::test;
        test::put(menu::addresses::vehicleDrawing, +[](uint32_t /*number*/) { return data.address(); });
        test::put(ol::addresses::vehicleLook, +[](uint32_t /*number*/) { return look.address(); });
        test::put(ol::values::lookParts, lookParts);
        Random::use();
        look = {};
        data.set(8, owner.address() | 2U);
        owner.set(0x28, drawing.address());
        drawing.set(0x844, 1U);
        drawing.set(0x848, groups.address());
        groups.set(0, group.address());
        group.set(0x14, 1U);
        group.set(0x18, piece.address());
        piece.set(0, kind.address(0x18));
        piece.set(0x1d0, font.address());
        piece.set(glyphs, uint64_t{0});
        kind.set(4, 9);
        font.set(0x10, fontData.address());
        fontData.set(0x18, uint16_t{1});
        fontData.set(0x54, firstGlyphs);
        isThere(true);
        keep(text);
    }

    /* Whether the vehicle has a plate that is drawn. */
    static void isThere(bool isDrawn) { group.set(0x9b, static_cast<uint8_t>(isDrawn ? 2 : 0)); }

    /* What the game makes the plate from. */
    static void keep(const char *text) {
        char letters[8] = {};
        std::copy_n(text, std::min(std::strlen(text), sizeof letters), letters);
        look.set(keptText, letters);
    }

    static std::string kept() {
        char letters[9] = {};
        std::memcpy(letters, look.bytes + keptText, 8);
        return letters;
    }

    /* Whether the game was told to draw it anew. */
    static bool isNew() { return (look.bytes[keptText + 8] & 1U) != 0; }

    /* What is drawn now, with _ for a space. */
    static std::string shown() {
        std::string text;
        for (size_t half = 0; half < 2; half++) {
            uint32_t four = 0;
            std::memcpy(&four, piece.bytes + glyphs + (half * sizeof four), sizeof four);
            for (int32_t shift = 24; shift >= 0; shift -= 8) {
                text += letterOf(static_cast<uint8_t>(four >> static_cast<uint32_t>(shift)));
            }
        }
        return text;
    }

  private:
    static constexpr size_t lookParts = 0x304;
    static constexpr size_t keptText = 0x508;
    static constexpr size_t glyphs = 0x1e8;

    /* Digits from 0, letters from 10, the space, and then the signs. */
    static constexpr uint8_t firstGlyphs[] = {0, 10, 63, 36};

    static char letterOf(uint8_t glyph) {
        if (glyph < 10) {
            return static_cast<char>('0' + glyph);
        }
        if (glyph < 36) {
            return static_cast<char>('A' + glyph - 10);
        }
        return glyph == 63 ? '_' : '?';
    }

    static inline FakeMemory<0x518> look;
    static inline FakeMemory<0x10> data;
    static inline FakeMemory<0x30> owner;
    static inline FakeMemory<0x850> drawing;
    static inline FakeMemory<0x10> groups;
    static inline FakeMemory<0xa0> group;
    static inline FakeMemory<0x200> piece;
    static inline FakeMemory<0x20> kind;
    static inline FakeMemory<0x20> font;
    static inline FakeMemory<0x60> fontData;
};
