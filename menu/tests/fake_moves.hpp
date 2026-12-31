#pragma once

#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <cstddef>
#include <map>

/*
 * What people do in a fight, as the game keeps it:
 *
 *     FakeMoves::use();
 *     FakeMoves::State blow(FakeMoves::punch, 0.4F);
 *     FakeMoves::start(boxer, blow);
 *     FakeMoves::frames(10); // the clip plays on
 */
class FakeMoves {
  public:
    static constexpr float clipSeconds = 1.5F;

    struct Action {
        uint64_t unknown;
        uint64_t kind;
    };

    static constexpr Action punch = {.unknown = 0, .kind = 0x8};
    static constexpr Action grab = {.unknown = 0, .kind = 0x40000400};

  private:
    /* Where the first tag is counts from the field that says so. */
    struct Tag {
        uint8_t unknown[0x40];
        uint32_t name;
        uint32_t unused;
        float start;
        float end;
    };

    struct Tags {
        uint8_t unknown[0x1c];
        uint32_t count;
        uint64_t first;
        uint64_t between;
        Tag tags[3];
    };

    struct Clip {
        const Tags *tags = nullptr;
        float seconds = clipSeconds;
    };

  public:
    /* One move. It can hit from the phase `hit` on, or not at all when that is negative. */
    struct State {
        explicit State(const Action &kind, float hit = -1.0F, float lasts = 0.2F) : action(&kind) {
            constexpr uint32_t atFirstHighBit = 0x80000000; /* the game uses it for something else */
            const bool hits = hit >= 0.0F;
            tags.count = 3 | atFirstHighBit;
            tags.first = offsetof(Tags, tags) - offsetof(Tags, first);
            tags.tags[0].name = ol::textKeyOf("camerashake");
            tags.tags[1].name = ol::textKeyOf(hits ? "meleecollision" : "sound");
            tags.tags[1].start = hit;
            tags.tags[1].end = hit + lasts;
            tags.tags[2].name = ol::textKeyOf(hits ? "meleecontact" : "sound");
            tags.tags[2].start = tags.tags[2].end = hit + lasts;
            ownClip.tags = &tags;
        }

        State(const State &) = delete;
        State &operator=(const State &) = delete;

        float phase = 0.0F;
        const Action *action;
        const Clip *clip = &ownClip;
        Clip ownClip;
        Tags tags = {};
    };

    static void use() {
        using ol::test::put;
        fighters.clear();
        put(menu::values::meleeState, offsetof(Fighter, state));
        put(menu::values::meleePhase, offsetof(State, phase));
        put(menu::values::meleeClip, offsetof(State, clip));
        put(menu::values::meleeAction, offsetof(State, action));
        put(menu::values::meleeActionKind, offsetof(Action, kind));
        put(menu::values::clipTags, offsetof(Clip, tags));
        put(menu::values::clipSeconds, offsetof(Clip, seconds));
        put(menu::addresses::personTasks, tasksOf);
        put(menu::addresses::taskFind, findTask);
    }

    static void start(const ol::Person &person, State &state) {
        fighters[idOf(person)] = {.state = &state, .isInMove = true};
    }

    static void rest(const ol::Person &person) { fighters[idOf(person)].isInMove = false; }

    /* The clips play on. */
    static void frames(int32_t count) {
        for (int32_t i = 0; i < count; i++) {
            for (auto &[id, fighter] : fighters) {
                if (fighter.isInMove) {
                    fighter.state->phase += ol::frameSeconds() / clipSeconds;
                }
            }
            ol::test::frame();
        }
    }

  private:
    /* The task of a fighter, which also stands for all they are doing. */
    struct Fighter {
        State *state = nullptr;
        bool isInMove = false;
    };

    static uint32_t idOf(const ol::Person &person) {
        return ol::memory::read<uint32_t>(person.object() + ol::values::entityId.get());
    }

    /* tasksOf gives the fighter; the game's lists are 0x650 and 0x660 bytes in it. */
    static uintptr_t tasksOf(uint32_t id) {
        struct Tasks {
            uint8_t unknown[0x650];
            const Fighter *first;
            uint64_t between;
            const Fighter *second;
        };
        static std::map<uint32_t, Tasks> tasks;
        Tasks &of = tasks[id];
        of.first = of.second = &fighters[id];
        return reinterpret_cast<uintptr_t>(&of);
    }

    static uintptr_t findTask(uintptr_t first, uintptr_t /*second*/, uint32_t kind, bool /*inBoth*/) {
        const auto *const fighter = reinterpret_cast<const Fighter *>(first);
        return kind == 0x8b && fighter->isInMove ? first : 0;
    }

    static inline std::map<uint32_t, Fighter> fighters; /* by the id of the person */
};
