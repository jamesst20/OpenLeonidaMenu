#include "teleport/found.hpp"

using namespace ol;

namespace found {

namespace {

/* How a value in the save is called. */
struct SaveName {
    uint32_t value = 0;
    uint32_t part = 0;
    uint32_t story = 0x5b5eeffe;
};

constexpr uint32_t jumpState = 0x9164bfef;
constexpr uint32_t weaponCollected = 0xbb8d6a51;
constexpr uint32_t percentDone = 0xd3526971;

State readCard(uint32_t id) {
    if (!areKnown(needs<menu::natives::collectibleFound>)) {
        return State::Unknown;
    }
    return menu::natives::collectibleFound.call<int32_t>(id) > 0 ? State::Found : State::Missing;
}

/* The lowest bit of both kinds says that it is done. For a jump, the next one is for its challenge. */
State readSave(uint32_t value, uint32_t id) {
    const SaveName name = {.value = value, .part = id};
    uint32_t state = 0; // NOLINT(misc-const-correctness): the native writes it
    if (!menu::natives::saveBits.call<bool>(&name, &state)) {
        return State::Unknown;
    }
    return (state & 1U) != 0 ? State::Found : State::Missing;
}

State readThing(FoundIn place, uint32_t id) {
    switch (place) {
    case FoundIn::Cards:
        return readCard(id);
    case FoundIn::Jumps:
        return readSave(jumpState, id);
    case FoundIn::Weapons:
        return readSave(weaponCollected, id);
    }
    return State::Unknown;
}

class Finds {
  public:
    /* The things of a list, which have the same index in it. Empty for a list that is not known. */
    List<State> statesOf(List<const CatalogEntry> places) {
        int32_t first = 0;
        for (const FoundList &list : foundLists) {
            if (list.places.begin() == places.begin()) {
                return {&states_[first], list.places.size()};
            }
            first += list.places.size();
        }
        return {};
    }

    struct Thing {
        State *state = nullptr; /* nullptr for one that is in none of the lists */
        FoundIn place = FoundIn::Cards;
        uint32_t id = 0;
    };

    Thing find(const CatalogEntry &entry) {
        int32_t first = 0;
        for (const FoundList &list : foundLists) {
            if (&entry >= list.places.begin() && &entry < list.places.end()) {
                const auto index = static_cast<int32_t>(&entry - list.places.begin());
                return {.state = &states_[first + index], .place = list.place, .id = list.ids[index]};
            }
            first += list.places.size();
        }
        return {};
    }

    void wasAsked() { lastAsked_ = frameNumber(); }

    /* 0 of 0 for one that is not known. */
    [[nodiscard]] Progress countOf(List<const CatalogEntry> places) const {
        for (int32_t i = 0; i < countedLists.size(); i++) {
            if (countedLists[i].places.begin() == places.begin()) {
                return counts_[i];
            }
        }
        return {};
    }

    [[nodiscard]] float percent() const { return percent_; }

    void update() {
        constexpr uint32_t framesAfterLast = 30;
        if (lastAsked_ == 0 || frameNumber() - lastAsked_ > framesAfterLast) {
            return;
        }
        constexpr int32_t mostInFrame = 16;
        for (int32_t i = 0; i < mostInFrame; i++) {
            readNext();
        }
    }

  private:
    /* One round after the other through all lists. */
    void readNext() {
        if (list_ == 0 && index_ == 0) {
            readCounts();
            first_ = 0;
        }
        const FoundList &list = foundLists[list_];
        states_[first_ + index_] = readThing(list.place, list.ids[index_]);
        if (++index_ == list.places.size()) {
            index_ = 0;
            first_ += list.places.size();
            list_ = (list_ + 1) % foundLists.size();
        }
    }

    void readCounts() {
        for (int32_t i = 0; i < countedLists.size(); i++) {
            const uint32_t kind = countedLists[i].kind;
            counts_[i] = {
                .count = menu::natives::collectibleKindFound.call<int32_t>(kind, 0),
                .total = menu::natives::collectibleKindTotal.call<int32_t>(kind, 0),
            };
        }
        const SaveName name = {.value = percentDone, .part = 0};
        float percent = 0.0F; // NOLINT(misc-const-correctness): the native writes it
        percent_ = menu::natives::saveNumber.call<bool>(&name, &percent) ? percent : unknownPercent;
    }

    static constexpr float unknownPercent = -1.0F;

    State states_[mostFound] = {};
    Progress counts_[mostCounted];
    float percent_ = unknownPercent;
    uint32_t lastAsked_ = 0; /* frame */

    /* What is read next. */
    int32_t list_ = 0;
    int32_t index_ = 0;
    int32_t first_ = 0; /* the place of the list in `states_` */
};

constinit Finds finds;

} // namespace

State stateOf(const CatalogEntry &entry) {
    finds.wasAsked();
    const Finds::Thing thing = finds.find(entry);
    return thing.state ? *thing.state : State::Unknown;
}

State readState(const CatalogEntry &entry) {
    const Finds::Thing thing = finds.find(entry);
    if (!thing.state) {
        return State::Unknown;
    }
    return *thing.state = readThing(thing.place, thing.id);
}

bool isKnown(const CatalogEntry &entry) {
    return finds.find(entry).state != nullptr;
}

bool isKnownFor(const CatalogGroup &group) {
    return finds.statesOf(group.entries).size() > 0;
}

bool isCountedFor(const CatalogGroup &group) {
    for (const CountedList &list : countedLists) {
        if (list.places.begin() == group.entries.begin()) {
            return true;
        }
    }
    return isKnownFor(group);
}

Progress progressOf(List<const CatalogGroup> groups) {
    finds.wasAsked();
    Progress all;
    for (const CatalogGroup &group : groups) {
        const List<State> states = finds.statesOf(group.entries);
        Progress own = finds.countOf(group.entries);
        for (const State state : states) {
            if (state == State::Unknown) {
                return {};
            }
            own.count += state == State::Found ? 1 : 0;
            own.total++;
        }
        all.count += own.count;
        all.total += own.total;
    }
    return all;
}

const CatalogEntry *nearestMissing(List<const CatalogGroup> groups, const Vec3 &place) {
    finds.wasAsked();
    const CatalogEntry *nearest = nullptr;
    float shortest = 0.0F;
    for (const CatalogGroup &group : groups) {
        const List<State> states = finds.statesOf(group.entries);
        for (int32_t i = 0; i < states.size(); i++) {
            if (states[i] == State::Found) {
                continue;
            }
            const CatalogEntry &entry = group.entries[i];
            const float distance = (positionOf(entry) - place).horizontal().length();
            if (!nearest || distance < shortest) {
                nearest = &entry;
                shortest = distance;
            }
        }
    }
    return nearest;
}

float wholeGame() {
    finds.wasAsked();
    return finds.percent();
}

const Feature feature = {.frame = [] { finds.update(); }};

} // namespace found
