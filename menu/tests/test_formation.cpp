#include "bodyguard/formation.hpp"

#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include <cmath>

using namespace ol;

namespace {

/* With 2 metres between people. */
bool isPlace(Formation formation, int32_t index, int32_t count, const FormationPlace &expected) {
    constexpr float almost = 0.01F;
    const FormationPlace place = placeIn(formation, index, count, 2.0F);
    return std::abs(place.right - expected.right) < almost && std::abs(place.ahead - expected.ahead) < almost;
}

} // namespace

TEST(givesEverybodyTheirPlace) {
    CHECK(isPlace(Formation::Line, 0, 3, {.right = -2.0F, .ahead = -2.0F}));
    CHECK(isPlace(Formation::Line, 1, 3, {.right = 0.0F, .ahead = -2.0F}));
    CHECK(isPlace(Formation::File, 2, 3, {.right = 0.0F, .ahead = -6.0F}));
    CHECK(isPlace(Formation::Wedge, 0, 4, {.right = 2.0F, .ahead = -2.0F}));
    CHECK(isPlace(Formation::Wedge, 3, 4, {.right = -4.0F, .ahead = -4.0F}));
    CHECK(isPlace(Formation::Circle, 0, 4, {.right = 0.0F, .ahead = 2.0F}));
    CHECK(isPlace(Formation::Circle, 1, 4, {.right = 2.0F, .ahead = 0.0F}));
    CHECK(isPlace(Formation::Beside, 1, 2, {.right = -2.0F, .ahead = 0.0F}));
}

TEST(aBigCircleHasRoomForEverybody) {
    constexpr float reach = 0.7F;
    const FormationPlace first = placeIn(Formation::Circle, 0, FormationOrders::most, 2.0F);
    const FormationPlace second = placeIn(Formation::Circle, 1, FormationOrders::most, 2.0F);
    CHECK(std::hypot(first.right - second.right, first.ahead - second.ahead) > reach);
}

TEST(repeatsAnOrderOnlyWhenItChanges) {
    using WalkTo = test::Recorded<natives::pedWalkTo>;
    using StopTasks = test::Recorded<natives::pedStopTasks>;
    using People = test::FakeEntities<2>;
    const Person people[] = {Person(People::handle(0)), Person(People::handle(1))};
    FormationOrders orders;
    test::start();
    People::use(EntityKind::Person);
    WalkTo::use();
    StopTasks::use();
    orders.update(people, Formation::File, 2.0F);
    CHECK_EQUAL(WalkTo::count, 2);
    orders.update(people, Formation::File, 2.0F);
    CHECK_EQUAL(WalkTo::count, 2);
    orders.update(people, Formation::File, 3.0F);
    CHECK_EQUAL(WalkTo::count, 4);
    orders.update(people, Formation::Loose, 3.0F);
    orders.update(people, Formation::Loose, 3.0F);
    CHECK_EQUAL(StopTasks::count, 2);
}
