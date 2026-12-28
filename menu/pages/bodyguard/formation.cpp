#include "bodyguard/formation.hpp"

using namespace ol;

namespace {

Pace paceFor(float distance) {
    constexpr float nearby = 5.0F; /* metres */
    constexpr float far = 20.0F;
    if (distance > far) {
        return Pace::Sprint;
    }
    return distance > nearby ? Pace::Run : Pace::Walk;
}

Vec3 positionOf(const FormationPlace &place) {
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    const Vec3 right = {.x = forward.y, .y = -forward.x};
    Vec3 position = player.position();
    const float height = position.z;
    position += (forward * place.ahead) + (right * place.right);
    position.z = height;
    return position;
}

} // namespace

const char *const formationNames[] = {
    "Loose", "Line behind", "Single file", "V / wedge", "Circle around me", "Side by side", nullptr,
};

FormationPlace placeIn(Formation formation, int32_t index, int32_t count, float spacing) {
    const float side = index % 2 == 0 ? 1.0F : -1.0F;
    const int32_t pairNumber = (index / 2) + 1;
    const auto pair = static_cast<float>(pairNumber);
    switch (formation) {
    case Formation::Line: {
        const float fromMiddle = static_cast<float>(index) - (static_cast<float>(count - 1) / 2.0F);
        return {.right = fromMiddle * spacing, .ahead = -spacing};
    }
    case Formation::File:
        return {.ahead = -spacing * static_cast<float>(index + 1)};
    case Formation::Wedge:
        return {.right = side * pair * spacing, .ahead = -pair * spacing};
    case Formation::Circle: {
        constexpr float elbowRoom = 0.8F; /* metres between two people in a big circle */
        const auto people = static_cast<float>(count);
        const float needed = people * elbowRoom / fullTurn;
        const float radius = needed > spacing ? needed : spacing;
        const float angle = fullTurn * static_cast<float>(index) / people;
        return {.right = ol::sin(angle) * radius, .ahead = ol::cos(angle) * radius};
    }
    case Formation::Beside:
        return {.right = side * pair * spacing};
    case Formation::Loose:
        break;
    }
    return {};
}

bool FormationOrders::Order::isLike(const Order &other) const {
    constexpr float smallStep = 0.5F; /* metres */
    return person == other.person && pace == other.pace && place.distance(other.place) < smallStep;
}

void FormationOrders::forget() {
    for (Order &order : orders_) {
        order = {};
    }
}

void FormationOrders::update(List<const Person> people, Formation formation, float spacing) {
    for (int32_t i = 0; i < people.size() && i < most; i++) {
        const Person &person = people[i];
        Order &last = orders_[i];
        if (formation == Formation::Loose) {
            if (last.person) {
                person.stop();
                last = {};
            }
            continue;
        }
        const Vec3 place = positionOf(placeIn(formation, i, people.size(), spacing));
        const Order next = {.person = person, .place = place, .pace = paceFor(person.distanceTo(place))};
        if (!next.isLike(last)) {
            last = next;
            person.walkTo(next.place, next.pace);
        }
    }
}
