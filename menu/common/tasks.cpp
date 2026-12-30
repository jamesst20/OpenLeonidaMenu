#include "common/tasks.hpp"

#include "common/entity_data.hpp"

using namespace ol;

uintptr_t findTask(uintptr_t person, TaskKind kind) {
    constexpr uintptr_t firstList = 0x650;
    constexpr uintptr_t secondList = 0x660;
    auto *const find =
        menu::addresses::taskFind.function<uintptr_t(uintptr_t first, uintptr_t second, TaskKind kind, bool inBoth)>();
    const uintptr_t tasks = person ? dataOf(person, menu::addresses::personTasks) : 0;
    if (!find || !tasks) {
        return 0;
    }
    return find(memory::readPointer(tasks + firstList), memory::readPointer(tasks + secondList), kind, true);
}

bool isDoing(const Person &person, TaskKind kind) {
    return findTask(person.object(), kind) != 0;
}
