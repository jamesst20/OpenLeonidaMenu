#include "common/fixed_list.hpp"
#include "self/face_editor.hpp"
#include "self/wardrobe.hpp"
#include "settings/settings.hpp"

#include "tree/tree.hpp"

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
    constexpr const char *offNames[] = {"Off", "Normal", "Game", "Game's own", "Natural", "Auto"};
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

/* Calls the function with each row and its page: first those of this page, then those of the pages below it. */
// NOLINTNEXTLINE(misc-no-recursion): never deeper than mostLevels
template <typename Function> void eachRow(const Page &page, int32_t level, Function function) {
    for (const Item &item : page.items) {
        if (item.kind() != ItemKind::Submenu) {
            function(page, item);
        }
    }
    for (const Item &item : page.items) {
        const bool isPage = item.kind() == ItemKind::Submenu;
        if (isPage && &item.page() != &settingsTree && level < mostLevels) { /* those are no mods */
            eachRow(item.page(), level + 1, function);
        }
    }
}

/* A changed face is no mod to list among the active ones, but it changes the game, and comes back each time the menu
 * loads. Only the rows that are saved: the skin tone is a piece of clothing. */
bool isChangedFace(const Page &page, const Item &item) {
    if (&page != &faceEditorPage || item.kind() != ItemKind::Number || *item.number().value == 0) {
        return false;
    }
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (setting.isFor(item.number().value)) {
                return !setting.isNormal();
            }
        }
    }
    return false;
}

template <typename Function> void eachActive(Function function) {
    eachRow(menuDefinition.firstPage, 1, [&function](const Page &page, const Item &item) {
        if (isActive(item)) {
            function(page, item);
        }
    });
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

/* The variable of a toggle, a choice or a number without a decimal point, or nullptr for any other row. */
void *variableOf(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
        return &item.toggle();
    case ItemKind::Choice:
        return item.choice().index;
    case ItemKind::Number:
        return item.number().value;
    default:
        return nullptr;
    }
}

/* What the last switchAllOff did. A copy of each row would need much more memory. */
struct SwitchedOff {
    void *variable = nullptr;
    int32_t before = 0;
    bool isToggle = false;
};

FixedList<SwitchedOff, 200> switchedOff;

/* --- The page -------------------------------------------------------------------------------- */

constexpr int32_t mostRows = 100;
FixedList<Item, mostRows> rows;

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
    constexpr int32_t mostAtOnce = 3; /* a heading, a row, and the note at the end */
    const Page *last = nullptr;
    bool areAll = true;
    rows.clear();
    eachActive([&](const Page &page, const Item &item) {
        if (isListed(item)) {
            return;
        }
        if (rows.size() + mostAtOnce > mostRows) {
            areAll = false;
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
    if (!areAll) {
        rows.add(Info("There are more: switch some off first", nullptr));
    }
    activeModsPage.items = rows;
}

/* Tells the function what each one was before. */
template <typename Remember> void switchOff(Remember remember) {
    eachActive([&](const Page & /*page*/, const Item &item) {
        remember({
            .variable = variableOf(item),
            .before = valueOf(item),
            .isToggle = item.kind() == ItemKind::Toggle,
        });
        change(item, 0);
    });
    eachRow(menuDefinition.firstPage, 1, [&](const Page &page, const Item &item) {
        if (isChangedFace(page, item)) {
            remember({.variable = variableOf(item), .before = valueOf(item), .isToggle = false});
            change(item, 0);
        }
    });
    /* A tie from a saved outfit is on no page yet. */
    if (int32_t *const tie = lentTie(); tie && *tie != 0) {
        remember({.variable = tie, .before = *tie, .isToggle = false});
        *tie = 0;
    }
    /* Those on pages that were never opened. */
    eachSavedToggle([&](const Setting &setting) {
        if (*setting.toggle() && !setting.isOnAtFirst()) {
            remember({.variable = setting.toggle(), .before = 1, .isToggle = true});
            *setting.toggle() = false;
        }
    });
}

bool isStopped; /* for the next build of the menu */

bool stop() {
    if (!isStopped) {
        switchOff([](const SwitchedOff & /*one*/) {});
    }
    isStopped = true;
    return true;
}

} // namespace

void switchAllOff() {
    bool isFirst = true;
    switchOff([&isFirst](const SwitchedOff &one) {
        if (isFirst) { /* when all is off already, the last time can still be undone */
            switchedOff.clear();
        }
        isFirst = false;
        switchedOff.add(one);
    });
    showHelp("All mods are off.");
}

void undoAllOff() {
    if (switchedOff.isEmpty()) {
        showProblem("There is nothing to undo.");
        return;
    }
    /* What the user changed since stays as it is. */
    eachRow(menuDefinition.firstPage, 1, [](const Page & /*page*/, const Item &item) {
        void *const variable = variableOf(item);
        for (SwitchedOff &one : switchedOff) {
            if (variable && one.variable == variable) {
                one.variable = nullptr; /* it may be on another page too */
                if (valueOf(item) == 0) {
                    change(item, one.before);
                }
            }
        }
    });
    /* Those without a row now, as their page was never opened or has other rows. */
    for (const SwitchedOff &one : switchedOff) {
        if (one.variable && one.isToggle) {
            *static_cast<bool *>(one.variable) = true;
        } else if (auto *const value = static_cast<int32_t *>(one.variable); value && *value == 0) {
            *value = one.before;
        }
    }
    switchedOff.clear();
    showHelp("Your mods are on again.");
}

const Feature allOffFeature = {.init = [] { isStopped = false; }, .stop = stop};

Page activeModsPage = {.title = "Active mods", .opened = openActive};
