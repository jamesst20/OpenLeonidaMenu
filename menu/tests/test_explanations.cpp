#include "check.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <iostream>
#include <set>
#include <string_view>

using namespace ol;

namespace {

/* About two lines of the box under the menu. */
constexpr size_t longest = 95;

int32_t explained;
std::set<const Page *> visited;

bool isFine(const Item &item) {
    const std::string_view text = item.explanation();
    return !text.empty() && text.size() <= longest && text.back() != '.' && text != item.label();
}

/* A search and the paths of the rows need the names. The rows of a list may be named alike, such as two cars. */
void checkNames(const Page &page) {
    std::set<std::string_view> names;
    for (const Item &item : page.items) {
        if (item.kind() != ItemKind::Section && !names.insert(item.label()).second) {
            std::cout << page.title << " has two rows named " << item.label() << "\n";
            CHECK(false);
        }
    }
}

void checkPage(const Page &page) {
    if (!visited.insert(&page).second) {
        return;
    }
    if (!page.opened) {
        checkNames(page);
    }
    for (const Item &item : page.items) {
        if (item.explanation()) {
            explained++;
            if (!isFine(item)) {
                std::cout << "Look at the explanation of " << item.label() << "\n";
            }
            CHECK(isFine(item));
        }
        if (item.kind() == ItemKind::Submenu) {
            checkPage(item.page());
        }
    }
}

} // namespace

TEST(explanationsAndNamesAreFine) {
    test::start();
    explained = 0;
    visited.clear();
    checkPage(menuDefinition.firstPage);
    CHECK(explained > 200);
}
