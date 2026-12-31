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
        /* The copies share their texts. A row of another page may have the same name, but not the same explanation. */
        if (one.label() == row.label() && one.explanation() == row.explanation()) {
            return true;
        }
    }
    return false;
}
