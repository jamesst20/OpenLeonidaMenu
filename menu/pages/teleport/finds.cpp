#include "teleport/finds.hpp"

using namespace ol;

namespace {

constexpr uint32_t mostBuckets = 0x10000;
constexpr int32_t mostInBucket = 64;

/* The game's hash table: a record is in the bucket of its number modulo the number of buckets. */
struct Table {
    uintptr_t buckets;
    uint32_t count;
};

struct Node {
    uint32_t record;
    uint32_t unknown;
    uintptr_t state;
    uintptr_t next;
};

static_assert(sizeof(Node) == 0x18, "finds must match the game");

Table table() {
    constexpr uintptr_t bucketsAt = 0x48;
    constexpr uintptr_t countAt = 0x50;
    if (!areKnown(needs<menu::addresses::discoverables>)) {
        return {};
    }
    const uintptr_t manager = memory::readPointer(menu::addresses::discoverables.get());
    const uintptr_t buckets = manager != 0 ? memory::readPointer(manager + bucketsAt) : 0;
    const uint32_t count = buckets != 0 ? memory::read<uint32_t>(manager + countAt) : 0;
    return count <= mostBuckets ? Table{.buckets = buckets, .count = count} : Table{};
}

/* Calls `visit` for each in a bucket until it returns true. */
template <typename Visit> void visitBucket(const Table &all, uint32_t bucket, Visit visit) {
    uintptr_t at = memory::readPointer(all.buckets + (bucket * sizeof(uintptr_t)));
    for (int32_t i = 0; at != 0 && i < mostInBucket; i++) {
        const auto node = memory::read<Node>(at);
        if (node.record % all.count != bucket || visit(node)) {
            return;
        }
        at = memory::isReadable(node.next, sizeof(Node)) ? node.next : 0;
    }
}

bool isFound(const Node &node) {
    constexpr uintptr_t stateAt = 0x20;
    constexpr uint8_t found = 5;
    return memory::read<uint8_t>(node.state + stateAt) == found;
}

/* 0 when it has none. */
uint32_t recordOf(const CatalogEntry &entry) {
    int32_t first = 0;
    int32_t end = allFinds.size();
    while (first < end) {
        const int32_t middle = first + ((end - first) / 2);
        const Find &find = allFinds[middle];
        if (find.entry == entry.id) {
            return find.record;
        }
        if (find.entry < entry.id) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return 0;
}

/* False when the game has none. */
bool findNode(const CatalogEntry &entry, Node &found) {
    const uint32_t record = recordOf(entry);
    const Table all = record != 0 ? table() : Table{};
    bool result = false;
    if (all.count != 0) {
        visitBucket(all, record % all.count, [&](const Node &node) {
            result = node.record == record;
            found = result ? node : found;
            return result;
        });
    }
    return result;
}

} // namespace

bool isFound(const CatalogEntry &entry) {
    Node node = {};
    return findNode(entry, node) && isFound(node);
}

bool hasFind(const CatalogEntry &entry) {
    return recordOf(entry) != 0;
}

FindCount countFinds() {
    const Table all = table();
    FindCount count;
    for (uint32_t bucket = 0; bucket < all.count; bucket++) {
        visitBucket(all, bucket, [&](const Node &node) {
            count.all++;
            count.found += isFound(node) ? 1 : 0;
            return false;
        });
    }
    return count;
}

Unlock unlockFind(const CatalogEntry &entry, bool showsMessage) {
    using IsHidden = bool(uintptr_t state);
    using Mark = void(uintptr_t state, uint32_t amount, uint32_t showsMessage);
    constexpr uintptr_t hiddenAt = 2 * sizeof(uintptr_t); /* in its class's table of functions */
    constexpr uintptr_t markAt = 16 * sizeof(uintptr_t);
    constexpr uintptr_t statusAt = 0x20;
    constexpr uint8_t foundBit = 1;
    Node node = {};
    if (!areKnown(needs<unlockNeeds>)) {
        return Unlock::Failed;
    }
    if (!findNode(entry, node)) {
        return Unlock::Already;
    }
    if (!memory::isReadable(node.state, statusAt + 1)) {
        return Unlock::Failed;
    }
    if ((memory::read<uint8_t>(node.state + statusAt) & foundBit) != 0) {
        return Unlock::Already;
    }
    /* Only a function that is known to be the right one is called. */
    const uintptr_t functions = memory::readPointer(node.state);
    const uintptr_t mark = functions != 0 ? memory::readPointer(functions + markAt) : 0;
    if (mark == 0 || (mark != menu::addresses::findMark.get() && mark != menu::addresses::findMarkCounted.get())) {
        return Unlock::Failed;
    }
    if (reinterpret_cast<IsHidden *>(memory::readPointer(functions + hiddenAt))(node.state)) {
        return Unlock::Hidden;
    }
    reinterpret_cast<Mark *>(mark)(node.state, 1, showsMessage ? 1 : 0);
    return (memory::read<uint8_t>(node.state + statusAt) & foundBit) != 0 ? Unlock::Done : Unlock::Failed;
}
