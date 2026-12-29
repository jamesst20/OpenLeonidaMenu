#include "rows.hpp"

#include <string_view>
#include <vector>

#include "ol/feature.hpp"

using namespace ol;

namespace {

/* The rows to choose, one after the other. */
using Way = std::vector<const Item *>;

/* Leaves out what only gets its rows when it opens. */
template <typename Matches> bool find(const Page &page, Way &way, std::vector<const Page *> &seen, Matches matches) {
    for (const Page *const other : seen) {
        if (other == &page) {
            return false;
        }
    }
    seen.push_back(&page);
    for (const Item &item : page.items) {
        if (matches(page, item)) {
            way.push_back(&item);
            return true;
        }
    }
    for (const Item &item : page.items) {
        if (item.kind() != ItemKind::Submenu || (item.page().opened && !item.page().hasFixedRows)) {
            continue;
        }
        way.push_back(&item);
        if (find(item.page(), way, seen, matches)) {
            return true;
        }
        way.pop_back();
    }
    return false;
}

template <typename Matches> Way wayTo(const Page &from, Matches matches) {
    Way way;
    std::vector<const Page *> seen;
    find(from, way, seen, matches);
    return way;
}

/* nullptr for one that filled itself when it opened. */
const Page *shownPage() {
    const Item *const selected = selectedItem();
    const Page *shown = nullptr;
    wayTo(menuDefinition.firstPage, [&](const Page &page, const Item &item) {
        shown = &item == selected ? &page : shown;
        return &item == selected;
    });
    return shown;
}

bool follow(const Way &way) {
    for (const Item *const item : way) {
        if (!test::select(item->label())) {
            return false;
        }
        if (item != way.back()) {
            test::press(buttons::cross);
        }
    }
    return !way.empty();
}

} // namespace

namespace rows {

bool select(const char *label) {
    constexpr int32_t mostPages = 10;
    const auto isNamed = [label](const Page & /*page*/, const Item &item) {
        return item.kind() != ItemKind::Section && std::string_view(item.label()) == label;
    };
    const Page *page = shownPage();
    if (!page && test::select(label)) {
        return true;
    }
    for (int32_t i = 0; i < mostPages; i++) {
        if (page && follow(wayTo(*page, isNamed))) {
            return true;
        }
        if (page == &menuDefinition.firstPage) {
            return false;
        }
        test::press(buttons::circle);
        page = shownPage();
    }
    return false;
}

bool choose(const char *label) {
    if (!select(label)) {
        return false;
    }
    test::press(buttons::cross);
    return true;
}

} // namespace rows
