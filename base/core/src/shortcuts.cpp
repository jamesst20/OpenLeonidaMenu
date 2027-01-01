#include "core/shortcuts.hpp"

#include "core/color_picker.hpp"
#include "core/notice.hpp"
#include "core/pins.hpp"
#include "core/question.hpp"
#include "core/row_id.hpp"
#include "core/search.hpp"
#include "core/used_last.hpp"
#include "core/wheel.hpp"
#include "core/wheel_rows.hpp"

namespace ol {

bool isInMenu(const Feature &feature) {
    for (const Feature *each : menuDefinition.features) {
        if (each == &feature) {
            return true;
        }
    }
    return false;
}

namespace {

void discardGoneRowsOf(RowPaths &paths) {
    for (int32_t i = paths.size() - 1; i >= 0; i--) {
        if (isGone(paths.at(i))) {
            paths.remove(i);
        }
    }
}

} // namespace

void discardGoneRows() {
    discardGoneRowsOf(quickAccessPaths());
    discardGoneRowsOf(usedPaths());
    discardGoneRowsOf(pinnedPaths());
    for (int32_t page = 0; page < wheelPageCount; page++) {
        discardGoneRowsOf(wheelRows.on(page));
    }
    for (int32_t i = 0; i < hotkeyButtons.size(); i++) {
        if (const RowPath path = hotkeyPath(i); path && isGone(path)) {
            setHotkey(i, {});
        }
    }
}

/* --- Rows in another place ------------------------------------------------------------------- */

namespace {

/* For a row that is missing, only its id is known: "get_griddy" becomes "Get griddy". */
void writeMissing(TextWriter &out, const RowPath &path) {
    char name[rowIdCapacity];
    TextWriter(name).append(path.name());
    name[0] = static_cast<char>(name[0] >= 'a' && name[0] <= 'z' ? name[0] - 'a' + 'A' : name[0]);
    for (char &letter : name) {
        letter = letter == '_' ? ' ' : letter;
    }
    out.write(isGone(path) ? "{1} (gone)" : "{1} (not there now)", name);
}

} // namespace

void RowCopy::update(const RowPath &from) {
    if (isThere && path == from) {
        if (looksUp) {
            openUnseen(*looksUp);
        }
        if (own.item && !sameText(item.label(), own.item->label())) {
            item = item.named(label.copy(own.item->labelText())); /* such as the name of a slot */
        }
        return;
    }
    path = from;
    const OpenedRow found = openRow(path);
    isThere = found && found.on.isSteady;
    looksUp = nullptr;
    own = {};
    if (!isThere) {
        item = Info(label.write([&](TextWriter &out) { writeMissing(out, path); }), nullptr);
        picture = {};
        home = nullptr;
        return;
    }
    const Page &page = *found.on.page;
    item = found.item->named(label.copy(found.item->labelText()))
               .thereWhile(nullptr); /* the player can only take off what is shown */
    picture = page.picture ? page.picture(*found.item) : Texture{};
    home = page.title;
    looksUp = page.hasFixedRows ? &page : nullptr;
    if (!found.on.isShared) {
        own = {.page = &page, .item = found.item};
    }
}

bool isUsedAtOnce(const Item &item) {
    const ItemKind kind = item.kind();
    return kind == ItemKind::Action || item.isSwitch() || kind == ItemKind::Choice || kind == ItemKind::Submenu ||
           kind == ItemKind::Color || item.confirmFunction();
}

bool isKindToAdd(const Item &item) {
    return item.kind() == ItemKind::Number || item.kind() == ItemKind::Decimal || isUsedAtOnce(item);
}

namespace {

UsedRow resultOf(ItemUse use) {
    switch (use) {
    case ItemUse::Changed:
        return UsedRow::Changed;
    case ItemUse::Acted:
        return UsedRow::Acted;
    case ItemUse::Nothing:
        return UsedRow::Nothing;
    }
    return UsedRow::Nothing;
}

/* The way to the page, and on to the row itself. */
FoundPage withRow(const OpenedRow &found) {
    FoundPage way = found.on;
    const List<const Item> items = way.page->items;
    if (const auto row = static_cast<int32_t>(found.item - items.begin());
        items.contains(row) && way.stepCount < FoundPage::mostSteps) {
        way.steps[way.stepCount++] = row;
    }
    return way;
}

} // namespace

RowUse useRowAt(const RowPath &path) {
    const OpenedRow found = openRow(path);
    if (!found) {
        return {};
    }
    if (!found.item->isAvailable()) {
        return {.result = UsedRow::Unavailable};
    }
    if (found.item->kind() == ItemKind::Submenu && !found.item->confirmFunction()) {
        const FoundPage page = openPage(path.text);
        return {.result = page.page ? UsedRow::Opens : UsedRow::Gone, .page = page};
    }
    if (found.item->kind() == ItemKind::Color && !found.item->confirmFunction()) {
        requestColorPicker(path);
        return {.result = UsedRow::Opens, .page = withRow(found)};
    }
    const RowPath used = usedPathOf(path, {.page = found.on.page, .item = found.item});
    const UsedRow result = resultOf(useItem(*found.item));
    if (result != UsedRow::Nothing) {
        noteUse(used);
    }
    return {.result = result, .item = found.item};
}

/* --- Adding a row ---------------------------------------------------------------------------- */

namespace {

RowPath added; /* the row that the page is about */
bool isAtOnce;
bool isOnQuickAccess;
bool isPinned;
LabelRoom<64> addedLabel;
RowText addedText; /* in it */
char title[80];
LabelRoom<96> pinLabel;
RowText pinText;

const Page *requestedPage;
const Page *leftPage; /* to go to the page before it */
bool isBackRequested;
bool isCloseRequested;

constexpr const char *notForNumbers = "Not for a number";

void writeTitle(TextWriter &out) {
    out.write("Add to: {1}", addedText);
}

void changeList(RowPaths &paths, bool isOn, const char *full) {
    if (!isOn) {
        paths.remove(paths.find(added));
    } else if (!paths.add(added)) {
        showNotice(full);
    }
}

/* Some rows have another one added in their place. */
OpenedRow openAddedRow() {
    const OpenedRow row = openRow(added);
    const TextFunction writeWay = row ? row.item->addedItem() : TextFunction();
    if (!writeWay) {
        return row;
    }
    char way[RowPath::capacity];
    TextWriter out(way);
    writeWay(out, *row.item);
    const RowPath path = added.parent().with(way);
    const OpenedRow other = openRow(path);
    if (!other || !other.on.isSteady) {
        return openRow(added);
    }
    added = path;
    return other;
}

void showsHotkey(TextWriter &out) {
    const int32_t index = findHotkey(added);
    if (!isAtOnce) {
        out.write(notForNumbers);
    } else if (index < 0) {
        out.write("None");
    } else if (whyNoHotkey(index)) {
        out.write("{1} (paused)", hotkeyText(index));
    } else {
        out.append(hotkeyText(index));
    }
}

void showsWheel(TextWriter &out) {
    if (!isAtOnce) {
        out.write(notForNumbers);
        return;
    }
    out.write("{1}, {2} of {3} used", MenuText{wheelRows.find(added) ? "On" : "Off"}, wheelRows.size(), mostOnWheel);
}

Item items[4];
void openAddTo(const Page &page);
Page addToPage = {.title = title, .opened = openAddTo, .isWindow = true, .writeTitle = writeTitle};

void openAddTo(const Page & /*page*/) {
    int32_t size = 0;
    isOnQuickAccess = quickAccessPaths().find(added) >= 0;
    isPinned = pinnedPaths().find(added) >= 0;
    if (isInMenu(quickAccessFeature)) {
        items[size++] = Toggle("Quick access", isOnQuickAccess)
                            .onChange([] {
                                changeList(quickAccessPaths(), isOnQuickAccess, "Quick access is full");
                                isOnQuickAccess = quickAccessPaths().find(added) >= 0;
                            })
                            .about("One page with your own rows, first in the main menu");
    }
    if (isInMenu(hotkeysFeature)) {
        const Item row = Info("Hotkey", showsHotkey).about("Buttons that use the row while the menu is closed");
        items[size++] = isAtOnce ? row.onConfirm([] { pickHotkeyFor(added, addedText); }) : row;
    }
    if (isInMenu(quickWheelFeature)) {
        const Item row = Info("Quick wheel", showsWheel).about("Puts the row on the wheel and lets you arrange it");
        items[size++] = isAtOnce ? row.onConfirm([] { arrangeWheel(added); }) : row;
    }
    if (isInMenu(pinsFeature)) {
        items[size++] = Toggle(pinText, isPinned)
                            .id("pin")
                            .onChange([] {
                                changeList(pinnedPaths(), isPinned, "There is no room for more pinned rows");
                                isPinned = pinnedPaths().find(added) >= 0;
                            })
                            .about("Shows the row first on its own page");
    }
    addToPage.items = {items, size};
}

} // namespace

uint32_t addRowButton() {
    const bool hasAny = isInMenu(quickAccessFeature) || isInMenu(hotkeysFeature) || isInMenu(quickWheelFeature) ||
                        isInMenu(pinsFeature);
    return hasAny ? buttons::triangle : 0;
}

bool canAddRow(const Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    const List<const Item> rows = level.page->items;
    if (!rows.contains(level.cursor)) {
        return false;
    }
    if (level.page == &quickAccessPage) {
        return static_cast<bool>(quickAccessPathOf(rows[level.cursor]));
    }
    return (level.isSteady || isSearchPage(*level.page)) && isKindToAdd(rows[level.cursor]);
}

void showAddTo(Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    const bool isOurs = level.page == &addToPage || level.page == &hotkeyPickPage || level.page == &questionPage;
    if (isOurs || !level.page->items.contains(level.cursor)) {
        return;
    }
    if (!canAddRow(navigation)) {
        showNotice(level.isSteady ? "This row only shows something" : "The rows here change, so they cannot be added");
        return;
    }
    {
        const ShownRows shown(navigation);
        added = navigation.selectedPath();
        const OpenedRow row = openAddedRow();
        if (!row) {
            /* One on quick access that the menu no longer has can still be taken off. */
            if (const int32_t place = quickAccessPaths().find(added); added && place >= 0) {
                quickAccessPaths().remove(place);
                navigation.reload();
                showNotice("This row is not there, so it is off quick access");
            } else {
                showNotice("This row cannot be added");
            }
            return;
        }
        isAtOnce = isUsedAtOnce(*row.item);
        addedText = addedLabel.copy(row.item->labelText());
        TextWriter english(title);
        writeTitle(english);
        pinText = pinLabel.write("Pin to top of {1}", row.on.page->title);
    }
    navigation.show(addToPage);
}

void requestPage(const Page &page) {
    requestedPage = &page;
}

void requestBack() {
    isBackRequested = true;
}

void closePage() {
    requestBack();
}

void closePage(const Page &page) {
    leftPage = &page;
}

void closeMenu() {
    isCloseRequested = true;
}

void followRequests(Navigation &navigation) {
    const Page *const page = requestedPage;
    const Page *const left = leftPage;
    const bool goesBack = isBackRequested;
    const bool closes = isCloseRequested;
    requestedPage = nullptr;
    leftPage = nullptr;
    isBackRequested = false;
    isCloseRequested = false;
    if (!navigation.isOpen()) {
        return;
    }
    if (closes) {
        navigation.close();
    } else if (page) {
        navigation.show(*page);
    } else if (left) {
        navigation.leave(*left);
    } else if (goesBack) {
        navigation.goBack();
    }
}

void resetShortcuts() {
    added = {};
    requestedPage = nullptr;
    leftPage = nullptr;
    isBackRequested = false;
    isCloseRequested = false;
    resetQuickAccess();
    resetUses();
}

} // namespace ol
