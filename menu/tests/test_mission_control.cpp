#include "check.hpp"
#include "fake_missions.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <vector>

using namespace ol;

namespace {

/* What the scripts tell the pause menu, and what they hear from it. */
class FakePauseMenu {
  public:
    static constexpr uint32_t menuName = textKeyOf("pause_menu");

    struct Sent {
        uint32_t event;
        int32_t index;
        uint32_t action;
        uint32_t unknown;
        uint64_t data;
    };

    static inline std::vector<Sent> sent;
    static inline uint32_t menu = 0;

    FakePauseMenu() {
        sent.clear();
        addField(0, "_restartStageEnabled");
        addField(1, "_restartMissionEnabled");
        addField(2, "_skipStageEnabled");
        addField(3, "_quitMissionEnabled");
        put(classes_, 0, ClassSlot{.key = className, .pointer = &fields_.header});
        classes_.header.first = &classes_.group;
        fields_.header.first = &fields_.group;

        table_[handlePlace] = reinterpret_cast<uintptr_t>(&object_) | (0x5aULL << 56U);
        kind().table = static_cast<uintptr_t *>(table_);
        kind().stride = sizeof(uintptr_t);

        *reinterpret_cast<uint32_t *>(&provider_[0x4c0]) = 0x80000000 | (handlePlace << 4U) | handleKind;
        *reinterpret_cast<uint32_t *>(&provider_[0x4c8]) = className;
        memset(data_.group.tags, 0x80, sizeof data_.group.tags);
        data_.header.first = &data_.group;

        listen(true);
        test::put(menu::addresses::menuEvents, &eventsPointer_);
        test::put(
            menu::addresses::menuEventSend, +[](uintptr_t, uint32_t name, const Sent &event) {
                menu = name;
                sent.push_back(event);
            });
        test::put(menu::addresses::scriptData, &data_.header);
        test::put(menu::addresses::scriptClasses, &classes_.header);
        test::put(menu::addresses::scriptObjects, &objectsPointer_);
    }

    FakePauseMenu(const FakePauseMenu &) = delete;
    FakePauseMenu &operator=(const FakePauseMenu &) = delete;

    /* A mission that says what can be done in it. */
    void offer(bool checkpoint, bool restart, bool skip, bool quit) {
        object_ = {.header = 0, .values = {checkpoint, restart, skip, quit}};
        data_.group.tags[0] = 0x11; /* not made from the name itself */
        data_.group.slots[0] = {.key = scriptNameOf("QuitInstancedMission"), .pointer = provider_, .unknown = 0};
    }

    void listen(bool on) {
        memset(events_.listeners.tags, 0x80, sizeof events_.listeners.tags);
        if (on) {
            events_.listeners.tags[0] = menuName & 0x7fU;
            events_.listeners.slots[0] = {.key = menuName, .function = 1, .thread = 7};
        }
        events_.groups = 1;
        events_.first = &events_.listeners;
    }

  private:
    static constexpr uint32_t className = 0x12345678;
    static constexpr uint32_t handlePlace = 3;
    static constexpr uint32_t handleKind = 2;

    template <typename Slot, size_t firstField> struct Table {
        struct Group {
            uint8_t tags[16];
            Slot slots[16];
        };
        struct {
            uint32_t groups = 1;
            uint8_t unknown[firstField - 4] = {};
            const Group *first = nullptr;
        } header;
        Group group = {};

        Table() { memset(group.tags, 0x80, sizeof group.tags); }
    };

    struct ClassSlot {
        uint32_t key;
        const void *pointer;
    };

    struct FieldSlot {
        uint32_t key;
        const void *unknown1;
        uint32_t offset;
        uint32_t unknown2;
        uint32_t type;
        uint32_t flags;
    };

    struct DataSlot {
        uint32_t key;
        const void *pointer;
        uint64_t unknown;
    };

    struct Listener {
        uint32_t key;
        uint32_t function;
        uint32_t thread;
    };

    struct Events {
        uint8_t unknown[0x40];
        uint32_t groups;
        uint32_t count;
        const void *first;
        struct {
            uint8_t tags[16];
            Listener slots[16];
        } listeners;
    };

    struct Kind {
        uintptr_t *table;
        uint32_t unknown;
        uint32_t stride;
        uint8_t rest[0x30];
    };

    struct Object {
        uint64_t header;
        bool values[4];
    };

    template <typename Slot, size_t field> static void put(Table<Slot, field> &table, int32_t place, const Slot &slot) {
        table.group.tags[place] = slot.key & 0x7fU;
        table.group.slots[place] = slot;
    }

    void addField(int32_t place, const char *name) {
        const FieldSlot slot = {
            .key = scriptNameOf(name),
            .unknown1 = nullptr,
            .offset = static_cast<uint32_t>(place),
            .unknown2 = 0,
            .type = 0x7edc69db,
            .flags = 0,
        };
        put(fields_, place, slot);
    }

    Kind &kind() { return *reinterpret_cast<Kind *>(&objects_[0x15a8 + (handleKind * sizeof(Kind))]); }

    Table<ClassSlot, 0x10> classes_;
    Table<FieldSlot, 0x10> fields_;
    Table<DataSlot, 0x8> data_;
    Events events_ = {};
    Events *eventsPointer_ = &events_;
    Object object_ = {};
    uintptr_t table_[8] = {};
    alignas(8) uint8_t provider_[0x500] = {};
    alignas(8) uint8_t objects_[0x2000] = {};
    uint8_t *objectsPointer_ = static_cast<uint8_t *>(objects_);
};

constexpr int32_t readFrames = 20;

/* On the page, in the middle of a mission or not. */
void open(FakeMissions &missions, bool isRunning) {
    missions.setState(missions.add("First", FakeMissions::story, FakeMissions::open), isRunning ? 1 : 0);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Missions"));
    test::frames(readFrames);
}

} // namespace

TEST(missionControlNeedsAMission) {
    test::start();
    FakeMissions missions;
    const FakePauseMenu pauseMenu;
    open(missions, false);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows("No mission is running"));
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    CHECK_EQUAL(missions.locks(), 0);
}

TEST(missionControlAsksBeforeItTellsTheGame) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, false, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows(">Quit this mission?<"));
    CHECK(test::choose("No"));
    CHECK(rows::choose("Restart mission"));
    test::frames(2);
    CHECK(test::shows(">Restart this mission?<"));
    CHECK(FakePauseMenu::sent.empty());
    CHECK(test::choose("Yes"));
    test::frames(readFrames);
    CHECK_EQUAL(FakePauseMenu::sent.size(), 1U);
    CHECK_EQUAL(FakePauseMenu::menu, 0x01c46ad2U);
    CHECK_EQUAL(FakePauseMenu::sent[0].event, 0xb841988cU);
    CHECK_EQUAL(FakePauseMenu::sent[0].action, 0x686063b4U);
}

TEST(missionControlFollowsWhatTheMissionOffers) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(false, true, false, true);
    open(missions, true);
    CHECK(rows::choose("Restart from checkpoint"));
    test::frames(2);
    CHECK(test::shows("The game does not offer this now"));
    CHECK(rows::choose("Skip this section"));
    CHECK(rows::choose("Skip this section"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    pauseMenu.offer(true, true, true, true);
    test::frames(readFrames);
    CHECK(rows::choose("Skip this section"));
    CHECK(test::choose("Yes"));
    test::frames(2);
    CHECK_EQUAL(FakePauseMenu::sent.size(), 1U);
    CHECK_EQUAL(FakePauseMenu::sent[0].action, 0xb0d1f534U);
}

TEST(aMissionThatOffersNothingIsLeftAlone) {
    test::start();
    FakeMissions missions;
    const FakePauseMenu pauseMenu;
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(test::shows("The game does not offer this in this mission"));
    CHECK(!test::shows(">Quit this mission?<"));
    CHECK(FakePauseMenu::sent.empty());
}

TEST(saysWhenTheGameDoesNotReact) {
    constexpr int32_t mostFrames = 320;
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    const auto quit = [] {
        CHECK(rows::choose("Quit mission"));
        CHECK(test::choose("Yes"));
        test::frames(readFrames);
    };
    const auto isTold = [] { return test::game.message.find("did not react") != std::string::npos; };
    quit();
    pauseMenu.offer(false, false, false, false);
    test::frames(mostFrames);
    CHECK(!isTold());
    pauseMenu.offer(true, true, true, true);
    test::frames(readFrames);
    quit();
    CHECK(!isTold());
    test::frames(mostFrames);
    CHECK(isTold());
    CHECK_EQUAL(FakePauseMenu::sent.size(), 2U);
}

TEST(missionControlSendsNothingThatNobodyHears) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    pauseMenu.listen(false);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(rows::choose("Quit mission"));
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
}

TEST(missionControlGivesUpWithoutAHud) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(test::select("Yes"));
    test::game.isHudVisible = false;
    test::press(buttons::cross);
    test::frames(100);
    test::game.isHudVisible = true;
    test::frames(5);
    CHECK(FakePauseMenu::sent.empty());
    CHECK(test::game.message.find("did not take it") != std::string::npos);
}

TEST(aMissionThatEndsMeanwhileIsNotQuit) {
    test::start();
    FakeMissions missions;
    FakePauseMenu pauseMenu;
    pauseMenu.offer(true, true, true, true);
    open(missions, true);
    CHECK(rows::choose("Quit mission"));
    CHECK(test::select("Yes"));
    pauseMenu.offer(true, true, true, false);
    test::frames(readFrames);
    test::press(buttons::cross);
    test::frames(2);
    CHECK(FakePauseMenu::sent.empty());
    CHECK(!test::shows(">Quit this mission?<"));
    CHECK(test::shows("The game does not offer this now"));
}
