#include "ol/game_text.hpp"

#include "core/host.hpp"
#include "ol/memory.hpp"
#include "ol/offsets.hpp"

namespace ol {

namespace {

constexpr uint32_t slotsPerGroup = 16;
constexpr uint32_t mostGroups = 0x10000;
constexpr uint32_t mostFiles = 0x10000;

struct FileList {
    uintptr_t entries;
    uint64_t unknown;
    uint32_t count;
};

struct FileEntry {
    uintptr_t file; /* 0 while it is not loaded */
    uint64_t key;
};

/* A hash table. The low 7 bits of a key are its tag, and the bits above choose the group it is in. */
struct Table {
    uint32_t groups; /* a power of two */
    uint32_t texts;
    uintptr_t first;
};

struct Slot {
    uint64_t key;
    uintptr_t text;
};

struct Group {
    static constexpr uint8_t empty = 0x80;

    uint8_t tags[slotsPerGroup];
    Slot slots[slotsPerGroup];
};

static_assert(sizeof(Group) == 0x110, "a group must match the game");

/* The game has two kinds of texts: a plain one, and one with several forms, such as with an article. */
struct Text {
    uint64_t kind;
    uint64_t textOrCount;
    uintptr_t forms;
};

/* The table comes after a list of the blocks of memory that the file has. */
Table tableOf(uintptr_t file) {
    const uintptr_t header = memory::readPointer(file + 0x8);
    const auto blocks = memory::read<uint32_t>(header + 0x8);
    if (header == 0 || blocks == 0 || blocks > 8) {
        return {};
    }
    const auto table = memory::read<Table>(header + 0x10 + (blocks * sizeof(uintptr_t)));
    const bool isPowerOfTwo = (table.groups & (table.groups - 1)) == 0;
    const bool isTable = isPowerOfTwo && table.groups <= mostGroups && table.texts <= table.groups * slotsPerGroup;
    return isTable ? table : Table{};
}

/* Where the pointer to its characters is. */
uintptr_t charactersOf(uintptr_t address) {
    const auto text = memory::read<Text>(address);
    if (text.kind == addresses::textPlain.get()) {
        return address + offsetof(Text, textOrCount);
    }
    if (text.kind == addresses::textForms.get() && text.textOrCount != 0) {
        return text.forms;
    }
    return 0;
}

} // namespace

uintptr_t TextFile::placeOf(uint32_t key) const {
    for (uint32_t i = 0; i < groups_; i++) {
        const uint32_t index = ((key >> 7U) + i) & (groups_ - 1);
        const auto group = memory::read<Group>(first_ + (index * sizeof(Group)));
        bool isFull = true;
        for (uint32_t slot = 0; slot < slotsPerGroup; slot++) {
            if (group.tags[slot] == (key & 0x7fU) && group.slots[slot].key == key) {
                return charactersOf(group.slots[slot].text);
            }
            isFull = isFull && group.tags[slot] != Group::empty;
        }
        if (!isFull) {
            return 0;
        }
    }
    return 0;
}

const char *TextFile::text(uint32_t key) const {
    const uintptr_t place = placeOf(key);
    return place != 0 ? reinterpret_cast<const char *>(memory::readPointer(place)) : nullptr;
}

TextFile TextFile::with(uint32_t key) {
    if (key == 0 || !areKnown(needs<addresses::textFiles, addresses::textPlain, addresses::textForms>)) {
        return {};
    }
    const auto files = memory::read<FileList>(addresses::textFiles.get());
    for (uint32_t i = 0; i < files.count && i < mostFiles; i++) {
        const auto entry = memory::read<FileEntry>(files.entries + (i * sizeof(FileEntry)));
        if (entry.file == 0) {
            continue;
        }
        const Table table = tableOf(memory::readPointer(entry.file + 0x10));
        const TextFile file(table.first, table.groups);
        if (file.text(key)) {
            return file;
        }
    }
    return {};
}

const char *gameText(uint32_t key) {
    return TextFile::with(key).text(key);
}

void TextReplacement::show(uint32_t key, const char *text) {
    if (key == key_ && text == text_) {
        return;
    }
    undo();
    const uintptr_t place = TextFile::with(key).placeOf(key);
    const uintptr_t before = place != 0 ? memory::readPointer(place) : 0;
    if (before != 0 && memory::write<uintptr_t>(place, reinterpret_cast<uintptr_t>(text))) {
        before_ = before;
    }
    key_ = key;
    text_ = text;
}

/* The game may have loaded its texts again since, and then there is nothing to undo. */
void TextReplacement::undo() {
    if (before_ != 0) {
        const uintptr_t place = TextFile::with(key_).placeOf(key_);
        if (place != 0 && memory::readPointer(place) == reinterpret_cast<uintptr_t>(text_)) {
            memory::write<uintptr_t>(place, before_);
        }
    }
    *this = {};
}

} // namespace ol
