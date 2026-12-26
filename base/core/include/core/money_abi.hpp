#pragma once
#include "ol/types.hpp"
namespace ol::detail {
struct Reward {
    uint32_t item;
    float amount;
    uint32_t unknown;
};

struct Deposit {
    uintptr_t type;
    uint64_t unknown1;
    uint64_t reason;
    uint64_t source;
    uint32_t count;
    uint32_t capacity;
    const Reward *rewards;
    uint64_t unknown2[2];
};

static_assert(sizeof(Deposit) == 0x40, "deposits must match the game");

/* A stack of money in the inventory, and how much to take of it. */
struct Stack {
    uint64_t unknown1[2];
    uint64_t id[2];
    int64_t amount;
    uint64_t unknown2;
    uint32_t used;
    uint32_t unknown3;
};

static_assert(sizeof(Stack) == 0x38, "stacks must match the game");

/* What to take from which stacks. The game moves the list to its own memory when there are more than fit in here. */
struct Plan {
    static constexpr uint32_t room = 4;

    uint32_t capacity;
    uint32_t count;
    Stack *stacks;
    Stack first[room];
};

static_assert(offsetof(Plan, first) == 0x10, "plans must match the game");

struct Withdrawal {
    uintptr_t type;
    uint64_t unknown;
    uint64_t reason;
    uint64_t id[2];
    int64_t amount;
    uint64_t kind;
};

static_assert(sizeof(Withdrawal) == 0x38, "withdrawals must match the game");

} // namespace ol::detail
