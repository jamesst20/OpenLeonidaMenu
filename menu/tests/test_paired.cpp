#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <bit>
#include <cstring>
#include <vector>

/* Animations that the player does together with somebody else. */

using namespace ol;

namespace {

using Entities = test::FakeEntities<2>;
using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Place = test::Recorded<natives::entitySetPosition>;
using Stop = test::Recorded<natives::pedStopTasks>;
using Health = test::Recorded<natives::entityHealth>;
using RayStart = test::Recorded<natives::rayStart>;

constexpr size_t kindField = 0x30;
constexpr size_t forwardField = 0x50;
constexpr size_t placeField = 0x70;
constexpr size_t originField = 0xe8;

struct Played {
    uint64_t person;
    uint32_t file;
    uint32_t clip;
};

std::vector<Played> played;
bool isBlocked;
Vec3 places[2];

void answerPosition(NativeContext *context) {
    const uint64_t slot = context->args[0].u - Entities::firstHandle;
    const Vec3 &place = slot < 2 ? places[slot] : fake::playerPosition;
    std::memcpy(context->result, &place, sizeof place);
}

void animate(NativeContext *context) {
    Played one = {.person = context->args[0].u, .file = 0, .clip = 0};
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    std::memcpy(&one.file, animation + 0x8, sizeof one.file);
    std::memcpy(&one.clip, animation + 0xc, sizeof one.clip);
    played.push_back(one);
}

void addPerson(int32_t slot, const Vec3 &offset) {
    Entities::set(slot, kindField, EntityKind::Person);
    Entities::set(slot, originField, 0xffffffffU);
    places[slot] = fake::playerPosition + offset;
    Entities::set(slot, placeField, places[slot]);
}

void openPaired() {
    test::start();
    Entities::use(EntityKind::Person);
    test::put(values::entityKind, kindField);
    test::put(values::entityOrigin, originField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityForward, forwardField);
    const Vec3 north = {.y = 1.0F};
    std::memcpy(fake::playerObject + forwardField, &north, sizeof north);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    Load::use();
    Loaded::use();
    Loaded::result = 0;
    Place::use();
    Stop::use();
    Health::use();
    Health::result = 100;
    RayStart::use();
    RayStart::result = 1;
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            constexpr int32_t ready = 2;
            *static_cast<int32_t *>(context->args[1].p) = isBlocked ? 1 : 0;
            context->result[0].i = ready;
        });
    test::put(menu::natives::pedAnimate, animate);
    test::put(natives::entityPosition, answerPosition);
    test::putRest(needs<Entity::moveNeeds>);
    played.clear();
    isBlocked = false;
    test::openMenu();
    CHECK(rows::choose("Animations"));
    CHECK(rows::choose("With somebody"));
}

} // namespace

TEST(playsBothHalvesTogether) {
    openPaired();
    addPerson(0, {.x = 8.0F});
    addPerson(1, {.x = 3.0F});
    CHECK(rows::choose("Trip up"));
    test::frames(3);
    CHECK(played.empty());
    CHECK(Load::count > 0);

    Loaded::result = 1;
    test::frame();
    CHECK_EQUAL(played.size(), 2);
    CHECK_EQUAL(Place::args[0].u, Entities::handle(1).lo); /* the nearest one */
    CHECK_EQUAL(played[0].clip, textKeyOf("att_takedown_trip_v1_att"));
    CHECK_EQUAL(played[1].clip, textKeyOf("att_takedown_trip_v1_vic"));
    CHECK_EQUAL(played[0].file, textKeyOf("gameplay@melee@unarmed@chr_jason@escalation@slap"));
    CHECK_EQUAL(played[1].file, played[0].file);
    CHECK_EQUAL(played[1].person, Entities::handle(1).lo);

    test::frames(5);
    CHECK_EQUAL(played.size(), 2);
    const int32_t stops = Stop::count;
    CHECK(rows::choose("Stop animation"));
    CHECK_EQUAL(Stop::count, stops + 2);
}

TEST(theOtherOneCanBegin) {
    openPaired();
    addPerson(0, {.x = 3.0F});
    Loaded::result = 1;
    CHECK(rows::select("Who begins"));
    test::press(buttons::padRight);
    CHECK(rows::choose("Shove"));
    test::frame();
    CHECK_EQUAL(played.size(), 2);
    CHECK_EQUAL(played[0].person, Entities::handle(0).lo);
    CHECK_EQUAL(played[0].clip, textKeyOf("gym_bro_shove_front_lvl_2_v1_att"));
    CHECK(rows::select("Who begins"));
    test::press(buttons::padLeft);
}

TEST(needsSomebodyAndSomeRoom) {
    openPaired();
    Loaded::result = 1;
    CHECK(rows::choose("Shove"));
    test::frame();
    CHECK(test::game.message.find("Stand near somebody") != std::string::npos);

    addPerson(0, {.x = 3.0F});
    isBlocked = true;
    CHECK(rows::choose("Shove"));
    test::frame();
    CHECK(test::game.message.find("no room") != std::string::npos);
    CHECK(played.empty());
    CHECK_EQUAL(Place::count, 0);
}

TEST(playsCoupleScenesAndAdvancesStages) {
    using Progress = test::Recorded<menu::natives::animationProgress>;
    openPaired();
    Progress::use();
    addPerson(0, {.y = 2.0F});
    const Vec3 south = {.y = -1.0F};
    Entities::set(0, forwardField, south);
    Loaded::result = 1;
    CHECK(rows::choose("Kiss"));
    test::frame();
    CHECK_EQUAL(played.size(), 2);
    /* Male-lead (unknown/male default sex) Kiss dict. */
    CHECK_EQUAL(played[0].file, 0x4bce02bfU);
    CHECK_EQUAL(played[1].file, 0x4bce02bfU);
    CHECK_EQUAL(played[1].person, Entities::handle(0).lo);

    /* Stage 2 starts once stage 1 nears completion. */
    Progress::result = std::bit_cast<uint32_t>(0.99F);
    test::frame();
    Progress::result = std::bit_cast<uint32_t>(0.995F);
    test::frame();
    CHECK_EQUAL(played.size(), 4);
    CHECK_EQUAL(played[2].file, 0x4bce02bfU);
    CHECK_EQUAL(played[3].file, 0x4bce02bfU);
    CHECK(played[2].clip != played[0].clip);

    const int32_t stops = Stop::count;
    CHECK(rows::choose("Stop animation"));
    CHECK_EQUAL(Stop::count, stops + 2);
}
