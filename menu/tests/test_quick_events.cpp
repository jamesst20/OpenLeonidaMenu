#include "check.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

using namespace ol;

namespace {

constexpr uint32_t jump = 0x1111;
constexpr uint32_t run = 0x2222;
constexpr uint32_t trigger = 0x3333;

constexpr uint32_t pressOnce = 0x718961e6;
constexpr uint32_t pressFast = 0xbec4a148;
constexpr uint32_t holdDown = 0x31f37d21;

std::map<uint32_t, float> held; /* in this frame */
int32_t locks;

template <uint32_t kind> uint32_t kindOf() {
    return kind;
}

template <uint32_t kind> constexpr std::array<uint32_t (*)(), 3> rule = {nullptr, nullptr, kindOf<kind>};

/* Something in the game of which only a few fields matter. */
template <size_t size> class Block {
  public:
    template <typename T> void set(size_t offset, T value) { memcpy(&bytes_[offset], &value, sizeof value); }

    /* What a pointer to its start would be. */
    [[nodiscard]] uintptr_t address() const { return reinterpret_cast<uintptr_t>(bytes_.data()); }

  private:
    alignas(16) std::array<uint8_t, size> bytes_ = {};
};

/* A game that asks for buttons and sticks. */
class FakeEvents {
  public:
    FakeEvents() {
        test::start();
        locks = 0;
        names_.set(0, 0x80808080'80808080ULL);
        names_.set(8, 0x80808080'80808080ULL);
        addName(0, jump, 0x20015);
        addName(1, run, 0x20016);
        addName(2, trigger, 0x20017);
        table_ = {.groups = 1, .slots = 3, .first = names_.address()};

        list_ = prompt.address();
        buttons_.set(0x120, &list_);
        buttons_.set(0x128, uint16_t{1});
        buttons_.set(0xf70, uint16_t{9});
        prompt.set(0, &scene_);
        prompt.set(0x30, 0x20015U);
        prompt.set(0x34, 0x20016U);
        prompt.set(0x40, 2U);
        prompt.set(0xc38, behaviour.address());
        prompt.set(0xc70, uint16_t{9});
        prompt.set(0xc74, uint16_t{0x28});
        behaviour.set(8, prompt.address() + 0x30);

        sticks_->set(0xb0, stick.address());
        sticks_->set(0xac, 1U);

        buttonsPointer_ = buttons_.address();
        sticksPointer_ = sticks_->address();
        test::put(addresses::inventoryLock, &lock_);
        test::put(addresses::lockEnter, +[](uintptr_t /*lock*/) { locks++; });
        test::put(addresses::lockLeave, +[](uintptr_t /*lock*/) { locks--; });
        test::put(menu::addresses::buttonPrompts, &buttonsPointer_);
        test::put(menu::addresses::scenePrompt, &scene_);
        test::put(menu::addresses::stickPrompts, &sticksPointer_);
        test::put(menu::addresses::buttonNames, &table_);
        test::put(menu::addresses::buttonNamesLock, &lock_);
        test::put(
            menu::natives::buttonHold, +[](NativeContext *context) {
                CHECK_EQUAL(context->args[0].i, 0);
                held[static_cast<uint32_t>(context->args[1].u)] = context->args[2].f;
            });
        test::openMenu();
        CHECK(rows::choose("Screen & sound"));
        CHECK(rows::choose("QTE assist (buttons & sticks)"));
    }

    ~FakeEvents() {
        CHECK_EQUAL(locks, 0);
        CHECK(rows::choose("QTE assist (buttons & sticks)"));
        nextFrame();
        CHECK(held.empty());
    }

    FakeEvents(const FakeEvents &) = delete;
    FakeEvents &operator=(const FakeEvents &) = delete;

    void askForButton(const std::array<uint32_t (*)(), 3> &rule) {
        behaviour.set(0, rule.data());
        prompt.set(0xc0, uint64_t{1});
    }

    void askForStick(uint32_t kind) {
        stick.set(0x24, kind);
        stick.set(0x70, 1U);
    }

    static void nextFrame() {
        held.clear();
        test::frames(1);
    }

    Block<0xd00> prompt;
    Block<0x80> behaviour;
    Block<0xb00> stick;

  private:
    struct Table {
        uint32_t groups;
        uint32_t slots;
        uintptr_t first;
    };

    void addName(size_t slot, uint32_t name, uint32_t id) {
        names_.set(slot, static_cast<uint8_t>(name & 0x7fU));
        names_.set(16 + (slot * 8), name);
        names_.set(20 + (slot * 8), id);
    }

    int32_t scene_ = 0;
    int32_t lock_ = 0;
    uintptr_t list_ = 0;
    uintptr_t buttonsPointer_ = 0;
    uintptr_t sticksPointer_ = 0;
    Table table_ = {};
    Block<0x90> names_;
    Block<0x1000> buttons_;
    std::vector<Block<0x40200>> sticksStorage_ = std::vector<Block<0x40200>>(1);
    Block<0x40200> *sticks_ = sticksStorage_.data();
};

bool isNear(uint32_t name, double strength) {
    return held.contains(name) && std::abs(held[name] - strength) < 0.001;
}

} // namespace

TEST(assistPressesAButtonAgainAndAgain) {
    FakeEvents events;
    FakeEvents::nextFrame();
    CHECK(held.empty());

    events.askForButton(rule<pressFast>);
    FakeEvents::nextFrame();
    CHECK_EQUAL(held.size(), size_t{1});
    CHECK(isNear(jump, 1.0));

    events.behaviour.set(0x10, uint8_t{0x11}); /* the game saw it */
    FakeEvents::nextFrame();
    CHECK(held.empty());
    events.behaviour.set(0x10, uint8_t{0});
    FakeEvents::nextFrame();
    CHECK(isNear(jump, 1.0));
}

TEST(assistTakesTurnsWithTwoButtons) {
    FakeEvents events;
    events.askForButton(rule<pressFast>);
    events.prompt.set(0xc0, uint64_t{1} | (1ULL << 53U));
    events.behaviour.set(0x38, 1U);
    events.behaviour.set(0x10, uint8_t{0x01}); /* the other one is still down */
    FakeEvents::nextFrame();
    CHECK_EQUAL(held.size(), size_t{1});
    CHECK(isNear(run, 1.0));
}

TEST(assistLeavesOtherPromptsAlone) {
    const int32_t ordinary = 0;
    FakeEvents events;
    events.askForButton(rule<holdDown>);
    FakeEvents::nextFrame();
    CHECK(held.empty());

    events.askForButton(rule<pressOnce>);
    events.prompt.set(0xc70, uint16_t{8}); /* was there before, but is no more */
    FakeEvents::nextFrame();
    CHECK(held.empty());

    events.prompt.set(0xc70, uint16_t{9});
    events.prompt.set(0, &ordinary);
    FakeEvents::nextFrame();
    CHECK(held.empty());
}

TEST(assistPointsAStick) {
    FakeEvents events;
    events.askForStick(0x86e1231d);
    events.stick.set(0x9a4, pi / 2.0F);
    FakeEvents::nextFrame();
    CHECK(isNear(0x91b52a34, 1.0));
    CHECK(isNear(0x2732ade4, 0.0));

    events.stick.set(0x9b4, uint8_t{3});
    FakeEvents::nextFrame();
    CHECK(held.empty());
}

TEST(assistSqueezesATrigger) {
    FakeEvents events;
    events.askForStick(0xd225ebf6);
    events.stick.set(0x2f0, 0x20017U);
    events.stick.set(0x9a8, 0.5F);
    FakeEvents::nextFrame();
    CHECK(isNear(trigger, 0.5675));

    events.stick.set(0x70, 20U); /* over */
    FakeEvents::nextFrame();
    CHECK(held.empty());
}

TEST(assistFollowsTheStepsOfBothSticks) {
    const std::array<float, 2> left = {0.0F, pi / 2.0F};
    const std::array<float, 2> right = {0.0F, pi};
    FakeEvents events;
    events.askForStick(0xf556f2b6);
    events.stick.set(0x988, 1U);
    events.stick.set(0x9d8, 2U);
    events.stick.set(0x9fc, 2U);
    events.stick.set(0xac4, 2U);
    events.stick.set(0xac8, left.data());
    events.stick.set(0xad8, right.data());
    FakeEvents::nextFrame();
    CHECK_EQUAL(held.size(), size_t{4});
    CHECK(isNear(0xf742c141, -1.0));
    CHECK(isNear(0xd155cccb, 0.0));
    CHECK(isNear(0xbd2044f6, 0.0));
    CHECK(isNear(0x1aaae62a, 1.0));

    events.stick.set(0x9b0, uint8_t{1}); /* a step is done */
    FakeEvents::nextFrame();
    CHECK(held.empty());

    events.stick.set(0x9b0, uint8_t{0});
    events.stick.set(0x988, 2U); /* and that was the last */
    FakeEvents::nextFrame();
    CHECK(held.empty());
}

TEST(assistUsesTheRightStickAlone) {
    const std::array<float, 1> angles = {pi};
    FakeEvents events;
    events.askForStick(0x18476421);
    events.stick.set(0x9d8, 1U);
    events.stick.set(0x9fc, 1U);
    events.stick.set(0xac4, 1U);
    events.stick.set(0xac8, angles.data());
    FakeEvents::nextFrame();
    CHECK_EQUAL(held.size(), size_t{2});
    CHECK(isNear(0x8ca2e22a, 0.0));
    CHECK(isNear(0xbba2a415, 1.0));
}
