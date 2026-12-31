#include "self/known_body.hpp"

using namespace ol;

int32_t KnownBody::countOn(const Person &person) const {
    int32_t same = 0;
    for (const uint32_t part : partsOf(person)) {
        same += parts_.has(part) ? 1 : 0;
    }
    return same;
}

PartList::Parts KnownBody::partsOf(const Person &person) {
    if (!areKnown(needs<partListNeeds>)) {
        return {};
    }
    const PartList list = PartList::open();
    if (!list) {
        return {};
    }
    list.copyBody(person);
    const PartList::Parts parts = list.parts();
    list.close();
    return parts;
}
