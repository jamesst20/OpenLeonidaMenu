#include "check.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <map>

using namespace ol;

/* Blocking in fist fights. */

namespace {

constexpr uint32_t blockInput = textKeyOf("input_melee_block");
constexpr uint32_t attackInput = textKeyOf("input_melee_attack");

constexpr float clipSeconds = 1.5F;

struct Action {
    uint64_t unknown;
    uint64_t kind;
};

/* As the game keeps them: where the first tag is counts from the field that says so. */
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

/* One blow. Nothing hits when `hit` is negative. */
struct State {
    explicit State(const Action &kind, float hit = -1.0F) : action(&kind) {
        constexpr uint32_t atFirstHighBit = 0x80000000; /* the game uses it for something else */
        tags.count = 3 | atFirstHighBit;
        tags.first = offsetof(Tags, tags) - offsetof(Tags, first);
        tags.tags[0].name = textKeyOf("camerashake");
        tags.tags[1].name = textKeyOf(hit < 0.0F ? "sound" : "meleecollision");
        tags.tags[1].start = hit;
        tags.tags[2].name = textKeyOf(hit < 0.0F ? "sound" : "meleecontact");
        tags.tags[2].start = hit + 0.2F;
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

/* The task of a fighter, which also stands for all they are doing. */
struct Fighter {
    State *state = nullptr;
    bool isInMove = false;
};

/* A street with people who fight the player. */
struct Ring {
    static inline std::map<uint32_t, Fighter> fighters; /* by the id of the person */
    static inline std::map<uint32_t, int32_t> presses;  /* by input, in frames */
    static inline std::map<uint32_t, float> held;       /* what the player presses */
    static inline Handle target;
    static inline int32_t turns;

    using HasControl = test::Recorded<menu::natives::playerHasControl>;
    using IsDown = test::Recorded<menu::natives::pedIsDown>;
    using Swims = test::Recorded<menu::natives::pedSwimming>;
    using Health = test::Recorded<natives::entityHealth>;
    using SetHealth = test::Recorded<natives::entitySetHealth>;

    Ring() {
        test::start();
        FakeStreet::use();
        FakeStreet::Entities::use(EntityKind::Person);
        fighters.clear();
        presses.clear();
        held.clear();
        turns = 0;
        turnPlayer({.y = 1.0F});
        target = Player::current().handle();
        HasControl::use();
        HasControl::result = 1;
        IsDown::use();
        Swims::use();
        Health::use();
        Health::result = 200;
        SetHealth::use();
        constexpr uint32_t playerId = 99;
        std::memcpy(fake::playerObject + 0x9c, &playerId, sizeof playerId);
        test::put(menu::values::meleeState, offsetof(Fighter, state));
        test::put(menu::values::meleePhase, offsetof(State, phase));
        test::put(menu::values::meleeClip, offsetof(State, clip));
        test::put(menu::values::meleeAction, offsetof(State, action));
        test::put(menu::values::meleeActionKind, offsetof(Action, kind));
        test::put(menu::values::clipTags, offsetof(Clip, tags));
        test::put(menu::values::clipSeconds, offsetof(Clip, seconds));
        test::put(menu::addresses::personTasks, tasksOf);
        test::put(menu::addresses::taskFind, findTask);
        test::put(
            menu::natives::pedMeleeTarget,
            +[](NativeContext *context) { std::memcpy(context->result, &target, sizeof target); });
        test::put(
            menu::natives::controlPress, +[](NativeContext *context) {
                CHECK_EQUAL(context->args[0].u, 0);
                CHECK_EQUAL(context->args[2].f, 1.0F);
                presses[static_cast<uint32_t>(context->args[1].u)]++;
            });
        test::put(
            menu::natives::controlValue,
            +[](NativeContext *context) { context->result[0].f = held[static_cast<uint32_t>(context->args[1].u)]; });
        test::put(
            natives::entityRotate, +[](NativeContext *context) {
                Vec3 rotation;
                std::memcpy(&rotation, &context->args[2], sizeof rotation);
                turnPlayer({.x = -ol::sin(rotation.z), .y = ol::cos(rotation.z)});
                turns++;
            });
        test::putRest(needs<nearbyNeeds, Person::healthNeeds>);
        test::openMenu();
        CHECK(rows::choose("Player"));
        CHECK(rows::choose("Toughness"));
    }

    static void turnPlayer(const Vec3 &forward) {
        std::memcpy(fake::playerObject + fake::forwardField, &forward, sizeof forward);
    }

    static void switchOn() { CHECK(rows::choose("Auto block")); }

    static uint32_t idOf(const Person &person) {
        return memory::read<uint32_t>(person.object() + values::entityId.get());
    }

    static void move(const Person &person, State &state) {
        fighters[idOf(person)] = {.state = &state, .isInMove = true};
    }

    /* The clips play on. */
    static void frames(int32_t count) {
        for (int32_t i = 0; i < count; i++) {
            for (auto &[id, fighter] : fighters) {
                if (fighter.isInMove) {
                    fighter.state->phase += frameSeconds() / clipSeconds;
                }
            }
            test::frame();
        }
    }

    static void rest(const Person &person) { fighters[idOf(person)].isInMove = false; }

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
};

constexpr Action punch = {.unknown = 0, .kind = 0x8};
constexpr Action grab = {.unknown = 0, .kind = 0x40000400};
constexpr Action blockedPunch = {.unknown = 0, .kind = 0x28};
constexpr Action block = {.unknown = 0, .kind = 0x10001000050};
constexpr Action thrown = {.unknown = 0, .kind = 0x10001000010};
constexpr Action stagger = {.unknown = 0, .kind = 0x10000000000};
constexpr int32_t tapFrames = 3;
constexpr float late = 0.4F; /* 0.6 seconds after the start */

} // namespace

TEST(blocksAGrabShortlyBefore) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(grab, late);
    Ring::switchOn();
    Ring::frames(5);
    CHECK_EQUAL(Ring::presses[blockInput], 0);

    Ring::move(boxer, blow);
    Ring::frames(9); /* too early */
    CHECK_EQUAL(Ring::presses[blockInput], 0);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], tapFrames);

    blow.phase = 0.0F; /* the same one again */
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 2 * tapFrames);
    CHECK_EQUAL(Ring::presses[attackInput], 0);
}

TEST(blocksAStrikeUntilItHasLanded) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(punch, late);
    Ring::switchOn();
    Ring::move(boxer, blow);
    Ring::frames(1);
    CHECK_EQUAL(Ring::presses[blockInput], 1);
    Ring::frames(17); /* the moment of the hit */
    CHECK_EQUAL(Ring::presses[blockInput], 18);
    Ring::frames(5);
    const int32_t after = Ring::presses[blockInput];
    CHECK(after <= 18 + tapFrames);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], after);

    State next(grab, late); /* wants a new press */
    Ring::move(boxer, next);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], after + tapFrames);
}

TEST(waitsUntilTheClipOfABlowPlays) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(punch, 0.1F);
    Ring::switchOn();
    Ring::move(boxer, blow);
    for (int32_t i = 0; i < 10; i++) {
        blow.phase = -1.0F;
        test::frame();
    }
    CHECK_EQUAL(Ring::presses[blockInput], 0);
    blow.phase = 0.0F;
    Ring::frames(1);
    CHECK_EQUAL(Ring::presses[blockInput], 1);
}

TEST(facesWhoStrikes) {
    Ring ring;
    const Vec3 behind = {.x = 0.2F, .y = -1.5F};
    const Person boxer = FakeStreet::addPerson(fake::playerPosition + behind);
    const auto isFacing = [&] { return Player::current().forward().dot(behind.normalized()) > 0.99F; };
    State blow(punch, late);
    Ring::switchOn();
    Ring::move(boxer, blow);
    Ring::frames(1);
    CHECK(!isFacing()); /* not at once */
    Ring::frames(6);
    CHECK(isFacing());
    const int32_t turns = Ring::turns;
    Ring::frames(30);
    CHECK_EQUAL(Ring::turns, turns);
}

TEST(doesNotTurnThePlayerForNothing) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson(fake::playerPosition + Vec3{.y = -1.5F});
    const Person other = FakeStreet::addPerson();
    State blow(punch, late);
    Ring::switchOn();
    Ring::target = other.handle();
    Ring::move(boxer, blow);
    Ring::frames(20);
    Ring::target = Player::current().handle();

    State together(thrown); /* the game moves both of them */
    Ring::move(Player::current(), together);
    blow.phase = 0.0F;
    Ring::frames(20);
    CHECK_EQUAL(Ring::turns, 0);

    State hurt(stagger);
    Ring::move(Player::current(), hurt);
    blow.phase = 0.0F;
    Ring::frames(20);
    CHECK(Ring::turns > 0);
}

TEST(onlyTapsWhileThePlayerMoves) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson(fake::playerPosition + Vec3{.y = -1.5F});
    State blow(punch, late);
    Ring::switchOn();
    test::game.leftStick = {.x = 0, .y = -100};
    Ring::move(boxer, blow);
    Ring::frames(9);
    CHECK_EQUAL(Ring::presses[blockInput], 0);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], tapFrames);
    CHECK_EQUAL(Ring::turns, 0);

    test::game.leftStick = {};
    blow.phase = 0.0F;
    Ring::frames(2);
    CHECK_EQUAL(Ring::presses[blockInput], tapFrames + 2);
    test::game.leftStick = {.x = 100, .y = 0}; /* starts to walk in the middle of a block */
    Ring::frames(20);
    CHECK(Ring::presses[blockInput] <= (2 * tapFrames) + 2);
    test::game.leftStick = {};
}

TEST(comesTooLateForABlowThatHasHit) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(punch, late);
    blow.phase = 0.5F;
    Ring::switchOn();
    Ring::move(boxer, blow);
    Ring::frames(10);
    CHECK_EQUAL(Ring::presses[blockInput], 0);
}

TEST(blocksOnlyBlowsAtThePlayer) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    const Person other = FakeStreet::addPerson();
    Ring::switchOn();

    State harmless(blockedPunch, late);
    Ring::move(boxer, harmless);
    Ring::frames(20);
    State hurt(stagger, late);
    Ring::move(boxer, hurt);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 0);

    State blow(punch, late);
    Ring::target = other.handle();
    Ring::move(boxer, blow);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 0);

    Ring::target = Player::current().handle();
    constexpr Vec3 away = {.x = 10.0F};
    FakeStreet::place(0, fake::playerPosition + away);
    blow.phase = 0.0F;
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 0);
}

TEST(blowsAtTheSameTimeTakeOneBlock) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    const Person other = FakeStreet::addPerson();
    State first(punch, late);
    State second(punch, late + 0.02F);
    Ring::switchOn();
    Ring::move(boxer, first);
    Ring::move(other, second);
    Ring::frames(60);
    CHECK(Ring::presses[blockInput] >= 18);
    CHECK(Ring::presses[blockInput] <= 19 + tapFrames);
}

TEST(theButtonsOfThePlayerComeFirst) {
    for (const uint32_t input : {attackInput, blockInput, textKeyOf("input_melee_grapple"), textKeyOf("input_aim")}) {
        Ring ring;
        const Person boxer = FakeStreet::addPerson();
        State blow(punch, late);
        Ring::switchOn();
        Ring::held[input] = 1.0F;
        Ring::move(boxer, blow);
        Ring::frames(20);
        Ring::held.clear(); /* after the hit */
        Ring::frames(5);
        CHECK_EQUAL(Ring::presses[blockInput], 0);
        CHECK(rows::choose("Auto block"));
    }
}

TEST(doesNotBlockWhenThePlayerCannot) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(punch, late);
    Ring::switchOn();
    Ring::move(boxer, blow);

    Ring::HasControl::result = 0;
    Ring::frames(20);
    Ring::HasControl::result = 1;
    Ring::IsDown::result = 1;
    blow.phase = 0.0F;
    Ring::frames(20);
    Ring::IsDown::result = 0;
    Ring::Swims::result = 1;
    blow.phase = 0.0F;
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 0);
}

TEST(doesNothingWhileAutoBlockIsOff) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    State blow(punch, late);
    Ring::move(boxer, blow);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], 0);
    CHECK(!rows::select("Hit back"));

    Ring::switchOn();
    blow.phase = 0.25F;
    Ring::frames(1);
    CHECK_EQUAL(Ring::presses[blockInput], 1);
    CHECK(rows::choose("Auto block")); /* in the middle of a tap */
    const int32_t after = Ring::presses[blockInput];
    CHECK(after <= tapFrames);
    Ring::frames(20);
    CHECK_EQUAL(Ring::presses[blockInput], after);
}

TEST(hitsBackOnlyAfterABlock) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson();
    const Player player = Player::current();
    State blow(punch, late);
    State hurt(thrown);
    State blocking(block);
    State punching(punch);
    Ring::switchOn();
    CHECK(rows::choose("Hit back"));
    Ring::move(player, hurt);
    Ring::move(boxer, blow);
    Ring::frames(15);
    CHECK(Ring::presses[blockInput] > 0);
    CHECK_EQUAL(Ring::presses[attackInput], 0);

    Ring::move(player, blocking);
    Ring::frames(2);
    CHECK(Ring::presses[attackInput] > 0);
    Ring::move(player, punching);
    Ring::frames(1);
    const int32_t attacks = Ring::presses[attackInput];
    Ring::frames(60);
    CHECK_EQUAL(Ring::presses[attackInput], attacks);

    Ring::move(player, blocking); /* one that the player did long after */
    Ring::frames(10);
    CHECK_EQUAL(Ring::presses[attackInput], attacks);
    CHECK(rows::choose("Hit back"));
    CHECK(rows::choose("Auto block"));
}

TEST(givesBackWhatABlowHasCost) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson(fake::playerPosition + Vec3{.y = 1.5F});
    State blow(punch, late);
    State hurt(stagger);
    Ring::switchOn();
    Ring::move(boxer, blow);
    Ring::frames(5);
    Ring::Health::result = 180; /* a bullet, long before the hit */
    Ring::frames(16);
    CHECK_EQUAL(Ring::SetHealth::count, 0);

    Ring::Health::result = 170; /* another one: the player does not reel */
    Ring::frames(1);
    CHECK_EQUAL(Ring::SetHealth::count, 0);

    Ring::move(Player::current(), hurt);
    Ring::Health::result = 155;
    Ring::frames(1);
    CHECK_EQUAL(Ring::SetHealth::count, 1);
    CHECK_EQUAL(Ring::SetHealth::args[2].i, 170);

    Ring::Health::result = 150; /* a blow hits only once */
    Ring::frames(1);
    CHECK_EQUAL(Ring::SetHealth::count, 1);
}

TEST(doesNotGiveBackWhatSomethingElseHasCost) {
    Ring ring;
    const Person boxer = FakeStreet::addPerson(fake::playerPosition + Vec3{.y = 1.5F});
    State blow(punch, late);
    State hurt(stagger);
    Ring::switchOn();
    Ring::move(Player::current(), hurt);
    Ring::Health::result = 185; /* nobody strikes */
    Ring::frames(1);
    Ring::move(boxer, blow);
    Ring::frames(20);
    Ring::Health::result = 100; /* more than a fist does */
    Ring::frames(1);
    Ring::frames(20);
    Ring::Health::result = 90; /* long after the hit */
    Ring::frames(1);
    CHECK_EQUAL(Ring::SetHealth::count, 0);
}
