#include "core/page_tree.hpp"

#include "ol/hash.hpp"

namespace ol {

namespace {

class RowFinder {
  public:
    explicit RowFinder(const RowKey &key) : key_(key) {}

    // NOLINTNEXTLINE(misc-no-recursion): never deeper than mostSteps
    bool visit(const Page &page, int32_t depth) {
        path_[depth] = &page;
        found_.stepCount = depth;
        if (textKeyOf(page.title) == key_.page && isOn(page)) {
            return true;
        }
        for (int32_t row = 0; row < page.items.size(); row++) {
            const Item &item = page.items[row];
            if (depth == FoundRow::mostSteps || item.kind() != ItemKind::Submenu || !item.isAvailable() ||
                !hasSameRows(item.page()) || isOnPath(item.page(), depth)) {
                continue;
            }
            found_.steps[depth] = static_cast<int16_t>(row);
            if (visit(item.page(), depth + 1)) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] const FoundRow &found() const { return found_; }

  private:
    bool isOn(const Page &page) {
        for (const Item &item : page.items) {
            if (keyOf(page, item) == key_) {
                found_.page = &page;
                found_.item = &item;
                return true;
            }
        }
        return false;
    }

    /* Some pages lead back to others. */
    [[nodiscard]] bool isOnPath(const Page &page, int32_t depth) const {
        for (int32_t i = 0; i <= depth; i++) {
            if (path_[i] == &page) {
                return true;
            }
        }
        return false;
    }

    RowKey key_;
    FoundRow found_;
    const Page *path_[FoundRow::mostSteps + 1] = {};
};

} // namespace

/* Rows of a page may share a label. The later ones get another number. */
RowKey keyOf(const Page &page, const Item &item) {
    const uint32_t label = textKeyOf(item.label());
    uint32_t sameBefore = 0;
    for (const Item *other = page.items.begin(); other != &item && other != page.items.end(); other++) {
        sameBefore += textKeyOf(other->label()) == label ? 1 : 0;
    }
    return {.page = textKeyOf(page.title), .row = label + sameBefore};
}

FoundRow findRow(const Page &first, const RowKey &key) {
    RowFinder finder(key);
    return key && finder.visit(first, 0) ? finder.found() : FoundRow{};
}

} // namespace ol
