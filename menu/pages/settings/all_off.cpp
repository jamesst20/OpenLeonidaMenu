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

/* The way the user would do it, so that the item undoes what it did. */
bool switchOff(const Item &item) {
    if (item.kind() == ItemKind::Toggle && item.toggle() && isMod(item.toggle())) {
        item.toggle() = false;
    } else if (item.kind() == ItemKind::Choice && *item.choice().index != 0 && canBeOff(item.choice())) {
        *item.choice().index = 0;
    } else if (item.kind() == ItemKind::Number && *item.number().value != 0 && canBeZero(item)) {
        *item.number().value = 0;
    } else {
        return false;
    }
    item.changeFunction()(item);
    return true;
}

void switchOff(const Page &page, int32_t level) {
    for (const Item &item : page.items) {
        if (item.kind() != ItemKind::Submenu) {
            switchOff(item);
        } else if (&item.page() != &settingsPage && level < mostLevels) { /* those are no mods */
            switchOff(item.page(), level + 1);
        }
    }
}

} // namespace

void switchAllOff() {
    switchOff(menuDefinition.firstPage, 1);
    /* Those on pages that were never opened. */
    eachSavedToggle([](const Setting &setting) { *setting.toggle() = *setting.toggle() && setting.isOnAtFirst(); });
    showHelp("All mods are off.");
}
