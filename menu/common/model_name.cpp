#include "common/model_name.hpp"

using namespace ol;

namespace {

/* Where a model is kept: the kind of the list, and the place in it. */
constexpr uint32_t placeBits = 22;

enum class ModelList : uint32_t {
    Drawables = 3,
    Fragments = 5, /* those that break or have loose parts */
};

/* A free place in a list has the number of the next free one instead of a pointer. */
constexpr uintptr_t lowestPointer = 0x100000000;

uintptr_t entryOf(AddressId list, uint32_t place) {
    const uintptr_t entries = memory::readPointer(list.get());
    const uintptr_t entry = entries ? memory::readPointer(entries + (place * sizeof(uintptr_t))) : 0;
    return entry >= lowestPointer ? entry : 0;
}

/* What the entity is drawn with, or 0. */
uintptr_t drawableOf(const Entity &entity) {
    const uintptr_t object = entity.object();
    const uintptr_t archetype = object ? memory::readPointer(object + values::entityArchetype.get()) : 0;
    if (!archetype) {
        return 0;
    }
    const auto number = memory::read<uint32_t>(archetype + menu::values::archetypeDrawable.get());
    const uint32_t place = number & ((1U << placeBits) - 1);
    switch (static_cast<ModelList>(number >> placeBits)) {
    case ModelList::Drawables:
        return entryOf(menu::addresses::drawables, place);
    case ModelList::Fragments: {
        const uintptr_t fragment = entryOf(menu::addresses::fragments, place);
        return fragment ? memory::readPointer(fragment + menu::values::fragmentDrawable.get()) : 0;
    }
    default:
        return 0;
    }
}

/* Up to the dot, after which comes the kind of file. */
template <size_t size> void copyName(char (&out)[size], uintptr_t address) {
    TextWriter writer(out);
    while (address != 0 && !writer.isFull()) {
        const auto character = memory::read<char>(address++);
        if (character == '\0' || character == '.') {
            return;
        }
        writer.append(character);
    }
}

/* Without the start that most names share. */
const char *withoutPrefix(const char *name) {
    constexpr const char *prefixes[] = {"prop_am_", "prop_", "prefab_am_", "prefab_"};
    for (const char *const prefix : prefixes) {
        const size_t length = textLength(prefix);
        if (textLength(name) > length && sameBytes(name, prefix, length)) {
            return name + length;
        }
    }
    return name;
}

} // namespace

bool writeModelName(TextWriter &out, const Entity &entity) {
    char name[64] = {};
    const uintptr_t drawable = areKnown(needs<modelNameNeeds>) ? drawableOf(entity) : 0;
    copyName(name, drawable ? memory::readPointer(drawable + menu::values::drawableName.get()) : 0);
    /* The name must be the one that the model's hash was made from. */
    if (name[0] == '\0' || hashOf(name) != entity.model()) {
        return false;
    }
    const char *const rest = withoutPrefix(name);
    for (const char *next = rest; *next != '\0'; next++) {
        const bool isSmall = *next >= 'a' && *next <= 'z';
        if (next == rest && isSmall) {
            out.append(static_cast<char>(*next - 'a' + 'A'));
        } else {
            out.append(*next == '_' ? ' ' : *next);
        }
    }
    return true;
}
