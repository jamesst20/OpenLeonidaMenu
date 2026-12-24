#include "animations/people.hpp"

#include "bodyguard/bodyguard.hpp"
#include "common/fixed_list.hpp"

using namespace ol;

namespace animated {

int32_t playOn;
int32_t radius;

namespace {

FixedList<Person, 32> people; /* who plays one */

void addPerson(const Person &person) {
    if (person.isOut() && !person.vehicle() && !person.isAnimal() && person.isAlive()) {
        people.add(person);
    }
}

void addNear(float distance) {
    eachNear(EntityKind::Person, distance, [](const Entity &entity) { addPerson(entity.asPerson()); });
}

void keepNearest() {
    const Vec3 center = Player::current().position();
    Person nearest;
    float best = 0.0F;
    for (const Person &person : people) {
        const float distance = center.distanceSquared(person.position());
        if (!nearest || distance < best) {
            nearest = person;
            best = distance;
        }
    }
    people.clear();
    if (nearest) {
        people.add(nearest);
    }
}

} // namespace

void stopPeople() {
    for (const Person &person : people) {
        if (person) {
            person.stop();
        }
    }
    people.clear();
}

List<const Person> choosePeople() {
    constexpr float nearestRadius = 50.0F;
    stopPeople();
    switch (playOn) {
    case target::me:
        addPerson(Player::current());
        break;
    case target::nearest:
        addNear(nearestRadius);
        keepNearest();
        break;
    case target::everybody:
        addNear(static_cast<float>(radius));
        break;
    case target::guards:
        eachGuard(addPerson);
        break;
    default:
        break;
    }
    return {people.begin(), people.size()};
}

List<const Person> choosePair() {
    constexpr float pairRadius = 15.0F;
    stopPeople();
    addNear(pairRadius);
    keepNearest();
    const Person player = Player::current();
    if (people.isEmpty() || player.vehicle()) {
        people.clear();
        return {};
    }
    const Person partner = people[0];
    people.clear();
    addPerson(player);
    addPerson(partner);
    return {people.begin(), people.size()};
}

Person firstOfPeople() {
    return people.isEmpty() ? Person() : people[0];
}

void forgetPeople() {
    people.clear();
}

} // namespace animated
