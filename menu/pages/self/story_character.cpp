#include "self/story_character.hpp"

using namespace ol;

namespace {

constexpr uint32_t indexMask = 0x1ffff;
constexpr uint32_t nobody = 0x1ffff;
constexpr uint32_t modelMask = 0x3fffff; /* the place in the list of models, or all of it for none */

namespace record {
constexpr uintptr_t spawner = 0x38;
constexpr uintptr_t definition = 0x50;
} // namespace record

namespace definition {
constexpr uintptr_t name = 0x0;
constexpr uintptr_t model = 0x8;
constexpr uintptr_t modelSet = 0x10;
constexpr uintptr_t childCount = 0x138;
constexpr uintptr_t record = 0x180;
} // namespace definition

namespace spawner {
constexpr uintptr_t record = 0x20;
constexpr uintptr_t model = 0x30;
constexpr uintptr_t nextModel = 0x38;
constexpr uintptr_t body = 0x1b0;
} // namespace spawner

namespace link {
constexpr uintptr_t person = 0x8;
constexpr uintptr_t record = 0x48;
} // namespace link

constexpr uintptr_t definitionInParts = 0x58;

/* The game names what is in a pool by its place, and by how often that place was used. */
class Pool {
  public:
    explicit Pool(AddressId where) : pool_(memory::readPointer(where.get())) {}

    [[nodiscard]] uint32_t numberOf(uintptr_t object) const {
        const uintptr_t first = memory::readPointer(pool_);
        const auto size = memory::read<uint32_t>(pool_ + sizeField);
        if (first == 0 || size == 0 || object < first || (object - first) % size != 0) {
            return nobody;
        }
        const uintptr_t place = (object - first) / size;
        return place < indexMask ? (use(static_cast<uint32_t>(place)) & ~indexMask) | static_cast<uint32_t>(place)
                                 : nobody;
    }

    /* 0 when it is gone. */
    [[nodiscard]] uintptr_t find(uint32_t number) const {
        constexpr uint32_t useMask = 0x7fe0000;
        const uint32_t place = number & indexMask;
        if (pool_ == 0 || place == nobody || (use(place) & useMask) != (number & useMask)) {
            return 0;
        }
        const uintptr_t first = memory::readPointer(pool_);
        return first != 0 ? first + (uintptr_t{place} * memory::read<uint32_t>(pool_ + sizeField)) : 0;
    }

  private:
    static constexpr uintptr_t sizeField = 0x8;
    static constexpr uintptr_t usesField = 0x20;

    [[nodiscard]] uint32_t use(uint32_t place) const {
        return memory::read<uint32_t>(memory::readPointer(pool_ + usesField) + (uintptr_t{place} * sizeof(uint32_t)));
    }

    uintptr_t pool_;
};

uintptr_t linkOf(const Person &person) {
    constexpr uintptr_t tagBits = 0xf;
    const uintptr_t object = person.object();
    const uintptr_t found = dataOf(object, menu::addresses::storyLink);
    return found != 0 && (memory::read<uintptr_t>(found + link::person) & ~tagBits) == object ? found : 0;
}

uintptr_t partsOf(const Person &person) {
    return dataOf(person, menu::addresses::personParts);
}

} // namespace

StoryCharacter StoryCharacter::named(uint32_t name) {
    constexpr uintptr_t bucketsField = 0x18;
    constexpr uintptr_t countField = 0x20;
    constexpr int32_t mostInBucket = 64;
    struct Entry {
        uint32_t name;
        uintptr_t record;
        uintptr_t next;
    };
    const uintptr_t table = memory::readPointer(menu::addresses::storyCharacters.get());
    const auto count = memory::read<uint32_t>(table + countField);
    if (table == 0 || count == 0) {
        return {};
    }
    const uintptr_t buckets = memory::readPointer(table + bucketsField);
    uintptr_t place = memory::readPointer(buckets + ((name % count) * sizeof(uintptr_t)));
    for (int32_t i = 0; i < mostInBucket && place != 0; i++) {
        const auto entry = memory::read<Entry>(place);
        if (entry.name == name) {
            return StoryCharacter(entry.record);
        }
        place = entry.next;
    }
    return {};
}

StoryCharacter StoryCharacter::of(const Person &person) {
    const uintptr_t found = linkOf(person);
    if (found == 0) {
        return {};
    }
    return StoryCharacter(Pool(menu::addresses::storyCharacterPool).find(memory::read<uint32_t>(found + link::record)));
}

StoryCharacter::operator bool() const {
    const uintptr_t described = definition();
    const uintptr_t makes = spawner();
    return described != 0 && makes != 0 && name() != 0 &&
           memory::readPointer(described + definition::record) == record_ &&
           memory::readPointer(makes + spawner::record) == record_ && named(name()) == *this;
}

uintptr_t StoryCharacter::definition() const {
    return record_ != 0 ? memory::readPointer(record_ + record::definition) : 0;
}

uintptr_t StoryCharacter::spawner() const {
    return record_ != 0 ? memory::readPointer(record_ + record::spawner) : 0;
}

uint32_t StoryCharacter::name() const {
    const uintptr_t described = definition();
    return described != 0 ? memory::read<uint32_t>(described + definition::name) : 0;
}

uint32_t StoryCharacter::bodyNumber() const {
    const uintptr_t makes = spawner();
    return makes != 0 ? memory::read<uint32_t>(makes + spawner::body) : nobody;
}

bool StoryCharacter::hasBody() const {
    return Pool(menu::addresses::personPool).find(bodyNumber()) != 0;
}

bool StoryCharacter::names(const Person &person) const {
    const uintptr_t object = person.object();
    return *this && object != 0 && bodyNumber() == Pool(menu::addresses::personPool).numberOf(object);
}

bool StoryCharacter::isBody(const Person &person) const {
    const uintptr_t parts = partsOf(person);
    return names(person) && parts != 0 && of(person) == *this &&
           memory::readPointer(parts + definitionInParts) == definition();
}

StoryCharacter::Source StoryCharacter::source() const {
    const uintptr_t described = definition();
    return {
        .model = memory::read<uint64_t>(described + definition::model),
        .set = memory::read<uint32_t>(described + definition::modelSet),
    };
}

bool StoryCharacter::setModel(uint64_t model) const {
    /* The game would change those too, and nobody could tell what they had. */
    if (!*this || memory::read<uint16_t>(definition() + definition::childCount) != 0) {
        return false;
    }
    menu::natives::storyCharacterModel.call<void>(name(), model);
    return source().model == model;
}

bool StoryCharacter::setSource(const Source &source) const {
    if (!*this) {
        return false;
    }
    memory::write<uint64_t>(definition() + definition::model, source.model);
    memory::write<uint32_t>(definition() + definition::modelSet, source.set);
    menu::addresses::storyModelRefresh.function<void(uintptr_t spawner)>()(spawner());
    return true;
}

StoryCharacter::Making StoryCharacter::making() const {
    const uintptr_t makes = spawner();
    if (makes == 0) {
        return {};
    }
    return {
        .model = memory::read<uint32_t>(makes + spawner::model),
        .nextModel = memory::read<uint32_t>(makes + spawner::nextModel),
        .body = memory::read<uint32_t>(makes + spawner::body),
    };
}

bool StoryCharacter::useNextModel() const {
    if (!*this) {
        return false;
    }
    const uint32_t next = making().nextModel & modelMask;
    if (next == modelMask) {
        return (making().model & modelMask) != modelMask; /* the game uses it already */
    }
    menu::addresses::storyModelUse.function<void(uintptr_t spawner)>()(spawner());
    return (making().model & modelMask) == next;
}

void StoryCharacter::askForBody() const {
    if (*this && !hasBody()) {
        menu::addresses::storyBodyAsk.function<void(uintptr_t record)>()(record_);
    }
}

Person StoryCharacter::body() const {
    return Person(Entity::of(Pool(menu::addresses::personPool).find(bodyNumber())).handle());
}
