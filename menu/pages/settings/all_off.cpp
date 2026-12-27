#include "common/fixed_list.hpp"
#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr int32_t mostLevels = 8; /* of pages; some lead back to others */

/* Calls the function with each toggle that is saved. */
template <typename Function> void eachSavedToggle(Function function) {
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (setting.toggle()) {
                function(setting);
            }
        }
    }
}

/* One that is on at first is about how something works, not a mod. */
bool isMod(const bool &toggle) {
    bool answer = true;
    eachSavedToggle([&](const Setting &setting) {
        if (setting.toggle() == &toggle && setting.isOnAtFirst()) {
            answer = false;
        }
    });
    return answer;
}

/* Whether the first choice is to leave the game as it is. */
bool canBeOff(const Item::ChoiceValue &choice) {
    constexpr const char *offNames[] = {"Off", "Normal", "Game"};
    const char *const first = choice.names[0];
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const char *name : offNames) {
        if (first && sameText(first, name)) {
            return true;
        }
    }
    return false;
}

/* Whether 0 switches it off, which its label tells. */
bool canBeZero(const Item &item) {
    constexpr const char *note = "0 = off)";
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const char *rest = item.label(); *rest != '\0'; rest++) {
        if (sameText(rest, note)) {
            return true;
        }
    }
    return false;
}

/* A value that is not off at first is about how something works too, until the user changes it. */
bool isNormal(const int32_t *value) {
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (setting.isFor(value)) {
                return setting.isNormal();
            }
        }
    }
    return false;
}

/* Whether it changes the game now. */
bool isActive(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
        return item.toggle() && isMod(item.toggle());
    case ItemKind::Choice:
        return *item.choice().index != 0 && canBeOff(item.choice()) && !isNormal(item.choice().index);
    case ItemKind::Number:
        return *item.number().value != 0 && canBeZero(item) && !isNormal(item.number().value);
    default:
        return false;
    }
}

/* Calls the function with each active row and its page: first those of this page, then those of the pages below it. */
// NOLINTNEXTLINE(misc-no-recursion): never deeper than mostLevels
template <typename Function> void eachActive(const Page &page, int32_t level, Function function) {
    for (const Item &item : page.items) {
        if (isActive(item)) {
            function(page, item);
        }
    }
    for (const Item &item : page.items) {
        const bool isPage = item.kind() == ItemKind::Submenu;
        if (isPage && &item.page() != &settingsPage && level < mostLevels) { /* those are no mods */
            eachActive(item.page(), level + 1, function);
        }
    }
}

/* --- Switching off, and on again ------------------------------------------------------------- */

int32_t valueOf(const Item &item) {
    if (item.kind() == ItemKind::Toggle) {
        return item.toggle() ? 1 : 0;
    }
    return item.kind() == ItemKind::Choice ? *item.choice().index : *item.number().value;
}

/* The way the user would do it, so that the item does what belongs to it. */
void change(const Item &item, int32_t value) {
    if (item.kind() == ItemKind::Toggle) {
        item.toggle() = value != 0;
    } else {
        *(item.kind() == ItemKind::Choice ? item.choice().index : item.number().value) = value;
    }
    item.changeFunction()(item);
}

/* What the last switchAllOff did. */
struct SwitchedOff {
    Item item;
    int32_t before = 0;
};

FixedList<SwitchedOff, 150> switchedOff;
FixedList<bool *, 50> switchedOffAlone; /* those on pages that were never opened */

/* --- The page -------------------------------------------------------------------------------- */

FixedList<Item, 200> rows;

const void *variableOf(const Item &item) {
    if (item.kind() == ItemKind::Toggle) {
        return &item.toggle();
    }
    return item.kind() == ItemKind::Choice ? item.choice().index : item.number().value;
}

/* Some rows are on several pages. */
bool isListed(const Item &item) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Item &row : rows) {
        if (row.kind() != ItemKind::Section && variableOf(row) == variableOf(item)) {
            return true;
        }
    }
    return false;
}

void openActive(const Page & /*page*/) {
    const Page *last = nullptr;
    rows.clear();
    eachActive(menuDefinition.firstPage, 1, [&last](const Page &page, const Item &item) {
        if (isListed(item)) {
            return;
        }
        if (&page != last) {
            rows.add(Section(page.title));
            last = &page;
        }
        rows.add(item);
    });
    if (rows.isEmpty()) {
        rows.add(Info("No mod is on", nullptr));
    }
    activeModsPage.items = rows;
}

} // namespace

void switchAllOff() {
    bool isFirst = true;
    const auto forgetEarlier = [&isFirst] {
        if (isFirst) { /* when all is off already, the last time can still be undone */
            switchedOff.clear();
            switchedOffAlone.clear();
        }
        isFirst = false;
    };
    eachActive(menuDefinition.firstPage, 1, [&](const Page & /*page*/, const Item &item) {
        forgetEarlier();
        switchedOff.add({.item = item, .before = valueOf(item)});
        change(item, 0);
    });
    eachSavedToggle([&](const Setting &setting) {
        if (*setting.toggle() && !setting.isOnAtFirst()) {
            forgetEarlier();
            switchedOffAlone.add(setting.toggle());
            *setting.toggle() = false;
        }
    });
    showHelp("All mods are off.");
}

void undoAllOff() {
    if (switchedOff.isEmpty() && switchedOffAlone.isEmpty()) {
        showHelp("There is nothing to undo.");
        return;
    }
    for (const SwitchedOff &one : switchedOff) {
        if (valueOf(one.item) == 0) { /* or else the user changed it since */
            change(one.item, one.before);
        }
    }
    for (bool *toggle : switchedOffAlone) {
        *toggle = true;
    }
    switchedOff.clear();
    switchedOffAlone.clear();
    showHelp("Your mods are on again.");
}

Page activeModsPage = {.title = "Active mods", .opened = openActive};
