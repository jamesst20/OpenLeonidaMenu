#pragma once

#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"

#include <cstring>
#include <vector>

/*
 * The values that shape the body of the player, who is one of the story's characters:
 *
 *     FakeShapes shapes;
 *     shapes.make(FakeShapes::jason, {{biceps, 0.25F}});
 *     CHECK_EQUAL(shapes[biceps], 0.25F);
 */
class FakeShapes {
  public:
    static constexpr uint64_t lucia = 0x6b13b6b43f959856;
    static constexpr uint64_t jason = 0xfbf1dae41545b75d;

    struct Shape {
        uint32_t name;
        float value;
    };

    FakeShapes() { current_ = this; }
    FakeShapes(const FakeShapes &) = delete;
    FakeShapes &operator=(const FakeShapes &) = delete;

    /* Makes the player anew, as the game does after a change of clothes. */
    void make(uint64_t model, const std::vector<Shape> &shapes) {
        static constexpr uint8_t number = 7;
        constexpr uint8_t place = 2;
        names_.clear();
        values_.clear();
        for (const Shape &shape : shapes) {
            /* The values are in another order than the names. */
            names_.push_back({.name = shape.name,
                              .kind = shapeKind,
                              .unknown = 0,
                              .place = static_cast<uint16_t>(shapes.size() - 1 - names_.size())});
            values_.insert(values_.begin(), shape.value);
        }
        component_ = {};
        component_.names = names_.data();
        component_.count = static_cast<uint32_t>(names_.size());
        component_.values = values_.data();
        components_ = {};
        std::memset(components_.places, 0xff, sizeof components_.places);
        components_.places[number] = place;
        components_.all[place] = &component_;
        putAt(ol::fake::playerObject, archetypeField, &archetype_[0]);
        putAt(ol::fake::playerObject, 0xd8, &components_);
        putAt(archetype_, modelField, model);
        ol::test::put(ol::values::entityArchetype, archetypeField);
        ol::test::put(ol::values::archetypeModel, modelField);
        ol::test::put(menu::addresses::personShapes, &number);
        ol::test::put(menu::addresses::shapeSet, set);
    }

    float &operator[](uint32_t name) {
        for (const Name &each : names_) {
            if (each.name == name) {
                return values_[each.place];
            }
        }
        CHECK(!"a shape that the player has");
        return values_[0];
    }

    /* Leaves the player without the component. */
    void remove() { std::memset(components_.places, 0xff, sizeof components_.places); }

    int32_t writes = 0;

  private:
    static constexpr size_t archetypeField = 0x20;
    static constexpr size_t modelField = 0x60;
    static constexpr uint32_t shapeKind = 0x2deefadd;

    /* A person has components, and a table that leads from the number of a kind to one of them. */
    struct Components {
        uint8_t unknown[0x10];
        const void *all[22];
        uint8_t places[0x40];
    };

    struct Name {
        uint32_t name;
        uint32_t kind;
        uint16_t unknown;
        uint16_t place;
    };

    struct Component {
        uint8_t unknown1[0x20];
        const Name *names;
        uint8_t unknown2[0x28];
        uint32_t count;
        uint8_t unknown3[0x14];
        float *values;
    };

    static_assert(offsetof(Components, places) == 0xc0, "people must match the game");
    static_assert(offsetof(Component, count) == 0x50, "shapes must match the game");
    static_assert(offsetof(Component, values) == 0x68, "shapes must match the game");

    static void set(uintptr_t in, uint32_t name, float value) {
        CHECK(in == reinterpret_cast<uintptr_t>(&current_->component_));
        (*current_)[name] = value;
        current_->writes++;
    }

    template <typename T> static void putAt(uint8_t *object, size_t place, const T &value) {
        std::memcpy(object + place, &value, sizeof value);
    }

    static inline FakeShapes *current_ = nullptr;

    std::vector<Name> names_;
    std::vector<float> values_;
    Component component_ = {};
    Components components_ = {};
    alignas(8) uint8_t archetype_[0x80] = {};
};
