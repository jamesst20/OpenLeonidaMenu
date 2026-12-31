#include "common/tasks.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

uintptr_t findIn(uintptr_t person, uintptr_t firstList, uintptr_t secondList, TaskKind kind) {
    auto *const find =
        menu::addresses::taskFind.function<uintptr_t(uintptr_t first, uintptr_t second, TaskKind kind, bool inBoth)>();
    const uintptr_t tasks = person ? dataOf(person, menu::addresses::personTasks) : 0;
    if (!find || !tasks) {
        return 0;
    }
    return find(memory::readPointer(tasks + firstList), memory::readPointer(tasks + secondList), kind, true);
}

} // namespace

uintptr_t findTask(uintptr_t person, TaskKind kind) {
    return findIn(person, 0x650, 0x660, kind);
}

bool isDoing(const Person &person, TaskKind kind) {
    return findTask(person.object(), kind) != 0;
}

bool isUsingPhone(const Person &person) {
    constexpr uintptr_t besideTheRest = 0x658; /* the list with what somebody does while they sit, walk or drive */
    return findIn(person.object(), besideTheRest, besideTheRest, TaskKind::Phone) != 0;
}
