#include "core/outfit_keeper.hpp"

#include "ol/player.hpp"

namespace ol {

namespace {

struct Kept {
    Person person;
    Outfit original;
    Outfit edited;
};

constexpr int32_t mostKept = 64;

Kept kept[mostKept];
int32_t oldest;

Kept *keptFor(const Person &person) {
    for (Kept &entry : kept) {
        if (entry.original && entry.person == person) {
            return &entry;
        }
    }
    return nullptr;
}

void release(Kept &entry) {
    if (entry.original) {
        entry.original.release();
    }
    entry = {};
}

/* The player keeps theirs, however many others are dressed. */
Kept &freeEntry() {
    for (Kept &entry : kept) {
        if (!entry.original) {
            return entry;
        }
    }
    const List<Kept> all = kept;
    if (all[oldest].person == Player::current()) {
        oldest = (oldest + 1) % mostKept;
    }
    Kept &entry = all[oldest];
    oldest = (oldest + 1) % mostKept;
    release(entry);
    return entry;
}

} // namespace

void keepOutfitOf(const Person &person, const Outfit &edited) {
    const Outfit worn = person.outfit();
    if (Kept *const entry = keptFor(person)) {
        if (!worn || worn == entry->edited) {
            entry->edited = edited;
            return;
        }
        release(*entry); /* the game dressed them in the meantime */
    }
    if (worn) {
        worn.load();
        freeEntry() = {.person = person, .original = worn, .edited = edited};
    }
}

void releaseOutfitOf(const Person &person) {
    if (Kept *const entry = keptFor(person)) {
        release(*entry);
    }
}

Outfit keptOutfitOf(const Person &person) {
    const Kept *const entry = keptFor(person);
    return entry && entry->edited == person.outfit() ? entry->original : Outfit();
}

void updateOutfits() {
    for (Kept &entry : kept) {
        if (entry.original && !entry.person) {
            release(entry);
        }
    }
}

/* The game has unloaded everything by itself. */
void resetOutfits() {
    for (Kept &entry : kept) {
        entry = {};
    }
    oldest = 0;
}

} // namespace ol
