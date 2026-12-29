#include "common/arranged.hpp"

using namespace ol;

namespace {

Item room[1024]; /* the rows of one page after the other */

} // namespace

void arrange(List<const ArrangedPages *const> all) {
    int32_t used = 0;
    for (const ArrangedPages *const pages : all) {
        for (const auto &[page, parts] : *pages) {
            const int32_t first = used;
            for (const Part &part : parts) {
                for (const Item &row : part.rows()) {
                    if (used < count(room)) {
                        room[used++] = row;
                    }
                }
            }
            page.items = {&room[first], used - first};
        }
    }
}

bool isOneOf(const Item &row, const Rows &rows) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Item &one : rows) {
        if (one.label() == row.label()) { /* the copies share their texts */
            return true;
        }
    }
    return false;
}
