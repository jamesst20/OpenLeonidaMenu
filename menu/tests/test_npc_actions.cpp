#include "adult/npc_actions.hpp"
#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_script.hpp"
#include "fake_street.hpp"
#include "fake_wardrobe.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

/* In-game L2 NPC actions: focus detection, prompt registration, gesture clips and actions. */

using namespace ol;

namespace {

using Burn = test::Recorded<menu::natives::entityBurn>;
using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using PedDown = test::Recorded<menu::natives::pedIsDown>;
using Bone = test::Recorded<natives::entityBone>;

template <size_t size> class Block {
  public:
    template <typename T> void set(size_t offset, T value) { std::memcpy(&bytes_[offset], &value, sizeof value); }

    [[nodiscard]] uintptr_t address() const { return reinterpret_cast<uintptr_t>(bytes_.data()); }

  private:
    alignas(16) std::array<uint8_t, size> bytes_ = {};
};

struct OptionState {
    uint32_t group = 0;
    uint32_t verb = 0;
    std::string label;
    bool enabled = false;
    bool exists = true;
    bool done = false;
};

struct AnimatedGesture {
    uint64_t person = 0;
    uint32_t file = 0;
    uint32_t clip = 0;
};

struct FakePrompts {
    int32_t locks = 0;
    uint32_t nextGroup = 100;
    uint32_t nextOption = 1000;
    uint32_t lastGroupPedLo = 0;
    uint32_t lastGroupType = 0;
    uint32_t lastGroupFlag = 0;
    uint32_t lastGroupBone = 0;
    std::vector<uint32_t> removedGroups;
    std::map<uint32_t, OptionState> options;
    std::vector<AnimatedGesture> gestures;
};

FakePrompts *activePrompts;

void registerGroup(NativeContext *context) {
    activePrompts->lastGroupType = static_cast<uint32_t>(context->args[0].u);
    activePrompts->lastGroupPedLo = static_cast<uint32_t>(context->args[3].u);
    activePrompts->lastGroupFlag = static_cast<uint32_t>(context->args[7].u);
    activePrompts->lastGroupBone = static_cast<uint32_t>(context->args[9].u);
    context->result[0].u = activePrompts->nextGroup++;
}

void unregisterGroup(NativeContext *context) {
    const auto group = static_cast<uint32_t>(context->args[0].u);
    activePrompts->removedGroups.push_back(group);
    for (auto &[id, state] : activePrompts->options) {
        if (state.group == group) {
            state.exists = false;
        }
    }
}

void addOption(NativeContext *context) {
    const auto group = static_cast<uint32_t>(context->args[0].u);
    const auto verb = static_cast<uint32_t>(context->args[1].u);
    const uint32_t id = activePrompts->nextOption++;
    activePrompts->options[id] = {.group = group, .verb = verb};
    context->result[0].u = id;
}

void setOptionText(NativeContext *context) {
    const auto id = static_cast<uint32_t>(context->args[0].u);
    const auto *holder = static_cast<const uint8_t *>(context->args[1].p);
    uintptr_t providerAddress = 0;
    std::memcpy(&providerAddress, holder + 24, sizeof providerAddress);
    using GetText = const char *(*)(uintptr_t, int32_t);
    uintptr_t vtableAddress = 0;
    std::memcpy(&vtableAddress, reinterpret_cast<const void *>(providerAddress), sizeof vtableAddress);
    GetText getText = nullptr;
    std::memcpy(&getText, reinterpret_cast<const uint8_t *>(vtableAddress) + 64, sizeof getText);
    activePrompts->options[id].label = getText(providerAddress, 1);
}

void enableOption(NativeContext *context) {
    const auto id = static_cast<uint32_t>(context->args[0].u);
    activePrompts->options[id].enabled = true;
}

void optionExists(NativeContext *context) {
    const auto id = static_cast<uint32_t>(context->args[0].u);
    const auto found = activePrompts->options.find(id);
    context->result[0].u = found != activePrompts->options.end() && found->second.exists ? 1U : 0U;
}

void optionDone(NativeContext *context) {
    const auto id = static_cast<uint32_t>(context->args[0].u);
    const auto found = activePrompts->options.find(id);
    context->result[0].u = found != activePrompts->options.end() && found->second.done ? 1U : 0U;
}

void recordGesture(NativeContext *context) {
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    AnimatedGesture gesture = {.person = context->args[0].u};
    std::memcpy(&gesture.file, animation + 0x8, sizeof gesture.file);
    std::memcpy(&gesture.clip, animation + 0xc, sizeof gesture.clip);
    activePrompts->gestures.push_back(gesture);
}

class Harness {
  public:
    Harness() : sticks_(std::make_unique<Block<0x40200>>()) {
        test::start();
        FakeStreet::use();
        activePrompts = &prompts;

        Load::use();
        Loaded::use();
        Loaded::result = 1;
        Burn::use();
        PedDown::use();
        Bone::use();
        Bone::result = 7;

        sticksPointer_ = sticks_->address();
        entryList_[0] = entry_.address();
        sticks_->set(0xbf0, 4U);
        sticks_->set(0xbf4, 0U);
        sticks_->set(0xbf8, reinterpret_cast<uintptr_t>(entryList_.data()));

        test::put(menu::addresses::stickPrompts, &sticksPointer_);
        test::put(addresses::lockEnter, +[](uintptr_t /*lock*/) { activePrompts->locks++; });
        test::put(addresses::lockLeave, +[](uintptr_t /*lock*/) { activePrompts->locks--; });
        test::put(menu::natives::interactionGroupAdd, registerGroup);
        test::put(menu::natives::interactionGroupRemove, unregisterGroup);
        test::put(menu::natives::interactionOptionAdd, addOption);
        test::put(menu::natives::interactionOptionText, setOptionText);
        test::put(menu::natives::interactionOptionEnable, enableOption);
        test::put(menu::natives::interactionOptionExists, optionExists);
        test::put(menu::natives::interactionOptionDone, optionDone);
        test::put(menu::natives::pedAnimate, recordGesture);
        fake::MainScript::use();
        std::memset(fake::playerObject + 0xe8, 0xff, sizeof(uint32_t));
    }

    ~Harness() { CHECK_EQUAL(prompts.locks, 0); }

    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;

    Person addFocusedNpc(uint32_t boneHash = 0x1234U) {
        const Person npc = FakeStreet::addPerson(fake::playerPosition + Vec3{.x = 2.0F});
        FakeStreet::Entities::listAs(EntityKind::Person);
        const uint32_t slot = static_cast<uint32_t>(FakeStreet::next - 1);
        const uint32_t pedId = (1U << 17U) | slot;
        FakeStreet::Entities::set(static_cast<int32_t>(slot), 0x9c, pedId);
        focusPed(pedId, boneHash);
        return npc;
    }

    void focusPed(uint32_t pedId, uint32_t boneHash = 0x1234U) {
        entry_ = {};
        sub_ = {};
        entry_.set(0x24, 0xd1e3a38cU);
        entry_.set(0x40, uint8_t{3});
        entry_.set(0x58, pedId);
        entry_.set(0x60, boneHash);
        entry_.set(0x70, 1U);
        entry_.set(0x84, 1U);
        entry_.set(0x1f0, sub_.address());
        entry_.set(0x240, uint8_t{0});
        sub_.set(0xbd8, 0U);
        sticks_->set(0xbf4, 1U);
    }

    void clearFocus() { sticks_->set(0xbf4, 0U); }

    void enableFeature() {
        test::putRest(needs<npcActionsNeeds>);
        test::openMenu();
        CHECK(rows::choose("Clothes & looks"));
        CHECK(rows::choose("Adult"));
        CHECK(rows::choose("Downed NPC prompts"));
        test::press(test::openCombo); /* close menu */
    }

    uint32_t findOptionByVerb(uint32_t verb) const {
        for (const auto &[id, state] : prompts.options) {
            if (state.verb == verb && state.exists) {
                return id;
            }
        }
        return 0;
    }

    FakePrompts prompts;

  private:
    std::unique_ptr<Block<0x40200>> sticks_;
    uintptr_t sticksPointer_ = 0;
    std::array<uintptr_t, 4> entryList_ = {};
    Block<0x300> entry_;
    Block<0xc00> sub_;
};

TEST(registersPromptsOnFocusedNpcAndUnregistersWhenMenuOpens) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    const Person npc = harness.addFocusedNpc(0x9999U);
    wardrobe.wear({1});
    wardrobe.wear(npc, {1, 2});

    harness.enableFeature();
    test::frame();

    CHECK_EQUAL(harness.prompts.lastGroupType, 0xaf7c55a7U);
    CHECK_EQUAL(harness.prompts.lastGroupPedLo, static_cast<uint32_t>(npc.handle().lo));
    CHECK_EQUAL(harness.prompts.lastGroupFlag, 1U);
    CHECK_EQUAL(harness.prompts.lastGroupBone, 7U);
    CHECK_EQUAL(harness.prompts.options.size(), 3U);

    const uint32_t copyOpt = harness.findOptionByVerb(0x8c955209U);
    const uint32_t fireOpt = harness.findOptionByVerb(0xa5a66c8fU);
    const uint32_t undressOpt = harness.findOptionByVerb(0x40a687abU);
    CHECK(copyOpt != 0);
    CHECK(fireOpt != 0);
    CHECK(undressOpt != 0);
    CHECK_EQUAL(harness.prompts.options[copyOpt].label, "Take their clothes");
    CHECK_EQUAL(harness.prompts.options[fireOpt].label, "Set on fire");
    CHECK_EQUAL(harness.prompts.options[undressOpt].label, "Undress");
    CHECK(harness.prompts.options[copyOpt].enabled);
    CHECK(harness.prompts.options[fireOpt].enabled);
    CHECK(harness.prompts.options[undressOpt].enabled);

    /* Opening the menu immediately unregisters the active group. */
    test::openMenu();
    CHECK_EQUAL(harness.prompts.removedGroups.size(), 1U);
    CHECK_EQUAL(harness.prompts.removedGroups[0], 100U);
}

TEST(skipsChangeClothesPromptWhenNpcHasNoCompatibleGarments) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear(npc, {});

    harness.enableFeature();
    test::frame();

    CHECK_EQUAL(harness.prompts.options.size(), 2U);
    CHECK_EQUAL(harness.findOptionByVerb(0x8c955209U), 0U);
    CHECK(harness.findOptionByVerb(0xa5a66c8fU) != 0);
    CHECK(harness.findOptionByVerb(0x40a687abU) != 0);
}

TEST(undressPromptPlaysGestureAndStripsNpc) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear({1});
    wardrobe.wear(npc, {1, 2});

    harness.enableFeature();
    test::frame();
    const uint32_t undressOpt = harness.findOptionByVerb(0x40a687abU);
    CHECK(undressOpt != 0);

    /* First poll sees done == 0 (clears initial mask), then done == 1 triggers. */
    test::frame();
    harness.prompts.options[undressOpt].done = true;
    test::frame();

    CHECK_EQUAL(harness.prompts.removedGroups.size(), 1U);
    /* Gesture loads and starts on the player. */
    test::frame();
    CHECK_EQUAL(harness.prompts.gestures.size(), 1U);
    CHECK_EQUAL(harness.prompts.gestures[0].person, fake::player.lo);
    CHECK_EQUAL(harness.prompts.gestures[0].clip, textKeyOf("base"));

    /* After fallback trigger (~0.9 s) + outfit frames, NPC is stripped. */
    test::frames(65);
    CHECK(wardrobe.worn(npc).empty());
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{1}));

    /* After maxSeconds (~1.6 s), player gesture stops. */
    test::frames(50);
    CHECK(FakeStreet::StopTasks::count > 0);
}

TEST(setOnFirePromptIgnitesNpc) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear(npc, {});

    harness.enableFeature();
    test::frame();
    const uint32_t fireOpt = harness.findOptionByVerb(0xa5a66c8fU);
    CHECK(fireOpt != 0);

    test::frame();
    harness.prompts.options[fireOpt].done = true;
    test::frame();
    test::frame();
    CHECK_EQUAL(harness.prompts.gestures.size(), 1U);
    CHECK_EQUAL(harness.prompts.gestures[0].file, 0x2cdabc6dU);
    CHECK_EQUAL(harness.prompts.gestures[0].clip, 0xda8f5f53U);

    test::frames(32);
    CHECK_EQUAL(Burn::count, 1);
    CHECK_EQUAL(Burn::args[0].u, npc.handle().lo);
}

TEST(changeClothesPromptCopiesOutfitToPlayerAndStripsNpc) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    wardrobe.sell(1, ClothesSlot::TShirts, test::FakeWardrobe::men);
    wardrobe.sell(2, ClothesSlot::Trousers, test::FakeWardrobe::men);
    wardrobe.sell(3, ClothesSlot::Jackets, test::FakeWardrobe::men);
    wardrobe.sell(4, ClothesSlot::Shorts, test::FakeWardrobe::men);
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear({1, 2});
    wardrobe.wear(npc, {3, 4});

    harness.enableFeature();
    test::frame();
    const uint32_t copyOpt = harness.findOptionByVerb(0x8c955209U);
    CHECK(copyOpt != 0);

    test::frame();
    harness.prompts.options[copyOpt].done = true;
    test::frame();
    test::frame();
    CHECK_EQUAL(harness.prompts.gestures.size(), 1U);

    /* Wait past fallback trigger (~1.1 s) plus outfit change frames for player + follow-up NPC strip. */
    test::frames(80);
    CHECK(wardrobe.worn() == (std::vector<uint32_t>{3, 4}));
    CHECK(wardrobe.worn(npc).empty());
}

TEST(losingFocusUnregistersPromptsAfterHysteresis) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear(npc, {});

    harness.enableFeature();
    test::frame();
    CHECK_EQUAL(harness.prompts.removedGroups.size(), 0U);

    harness.clearFocus();
    test::frame();
    CHECK_EQUAL(harness.prompts.removedGroups.size(), 1U);
}

TEST(togglingOffStopsRegisteringPrompts) {
    Harness harness;
    test::FakeWardrobe wardrobe;
    const Person npc = harness.addFocusedNpc();
    wardrobe.wear(npc, {});

    harness.enableFeature();
    test::frame();
    CHECK_EQUAL(harness.prompts.options.size(), 2U);

    /* Open menu (unregisters), turn off NPC actions, close menu: stays unregistered. */
    test::openMenu();
    CHECK_EQUAL(harness.prompts.removedGroups.size(), 1U);
    CHECK(rows::choose("Downed NPC prompts"));
    test::press(test::openCombo);
    test::frames(5);
    CHECK_EQUAL(harness.prompts.options.size(), 2U);
}

} // namespace
