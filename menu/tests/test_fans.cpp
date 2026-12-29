#include "check.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include "world/fans.hpp"

using namespace ol;

namespace {

using Street = FakeStreet;
using WalkTo = test::Recorded<natives::pedWalkTo>;
using Do = test::Recorded<menu::natives::pedDo>;
using IgnoreEvents = test::Recorded<menu::natives::pedIgnoreEvents>;

constexpr int32_t aSecond = 30; /* frames */

Person addStranger(float east) {
    static constexpr uint32_t human = 0xf6a70676;
    constexpr size_t archetypeField = 0x20;
    constexpr size_t originField = 0xe8;
    constexpr uint32_t street = 5U << 18U;
    constexpr uint32_t outInWorld = 0x4;
    const Person person = Street::addPerson(fake::playerPosition + Vec3{.x = east});
    Street::Entities::set(Street::next - 1, originField, street | outInWorld);
    Street::Entities::set(Street::next - 1, archetypeField, &human);
    return person;
}

void openChaos() {
    test::start();
    Street::use();
    Street::Entities::listAs(EntityKind::Person);
    test::Recorded<menu::natives::pedGroup>::use();
    WalkTo::use();
    Do::use();
    IgnoreEvents::use();
    test::putRest(needs<fansNeeds>);
    test::openMenu();
    CHECK(rows::choose("World"));
    CHECK(rows::choose("Chaos"));
}

} // namespace

TEST(peopleRunToThePlayerAndCheer) {
    openChaos();
    const Person fan = addStranger(20.0F);
    CHECK(rows::choose("Fans around me"));
    test::frames(aSecond);
    CHECK_EQUAL(WalkTo::args[0].u, fan.handle().lo);
    CHECK_EQUAL(WalkTo::argument<Vec3>(2).x, fake::playerPosition.x + 2.5F);
    CHECK_EQUAL(Do::count, 0);

    Street::place(0, fake::playerPosition + Vec3{.x = 3.0F});
    test::frames(aSecond);
    CHECK_EQUAL(Do::count, 1);
    test::frames(aSecond * 3);
    CHECK_EQUAL(Do::count, 1);

    IgnoreEvents::count = 0;
    CHECK(rows::choose("Fans around me"));
    test::frame();
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 0);
    CHECK_EQUAL(Street::StopTasks::args[0].u, fan.handle().lo);
}

TEST(leavesPeopleWhoAreFarAwayAlone) {
    openChaos();
    addStranger(45.0F);
    CHECK(rows::choose("Fans around me"));
    test::frames(aSecond * 2);
    CHECK_EQUAL(WalkTo::count, 0);
    CHECK(rows::choose("Fans around me"));
}
