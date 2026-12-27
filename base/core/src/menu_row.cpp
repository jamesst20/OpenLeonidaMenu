#include "ol/menu_row.hpp"

#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/page_tree.hpp"
#include "core/row_picker.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"

namespace ol {

namespace {

void (*pickedFunction)(const MenuRow &row); /* or nullptr while nothing is picked */
const Page *startedOn;                      /* the page where that began, once it is known */

FoundRow find(const MenuRow &row) {
    return findRow(menuDefinition.firstPage, {.page = row.page, .row = row.row});
}

/* Why a row cannot be picked, or nullptr. */
const char *refusalOf(const PageRow &row) {
    const ItemKind kind = row.item->kind();
    const bool isUsable =
        kind == ItemKind::Action || kind == ItemKind::Toggle || kind == ItemKind::Choice || row.item->confirmFunction();
    if (!isUsable) {
        return "Cross does nothing on this row, so choose another one";
    }
    return hasSameRows(*row.page) ? nullptr : "The rows here change, so choose one of another page";
}

} // namespace

void pickRow(void (*picked)(const MenuRow &row)) {
    pickedFunction = picked;
    startedOn = nullptr;
    showNotice("Now go to any row and press Cross");
}

bool isPickingRow() {
    return pickedFunction != nullptr;
}

void stopPicking() {
    pickedFunction = nullptr;
}

void notePickingPage(const Page &shown) {
    if (isPickingRow() && !startedOn) {
        startedOn = &shown;
    }
}

void offerRow(const PageRow &row, const Page &shown) {
    if (&shown == startedOn) {
        stopPicking();
        showNotice("Nothing was changed");
        return;
    }
    const RowKey key = keyOf(*row.page, *row.item);
    const char *const refusal = refusalOf(row);
    if (refusal || !findRow(menuDefinition.firstPage, key)) {
        showNotice(refusal ? refusal : "This row cannot be found again, so choose another one");
        return;
    }
    void (*const picked)(const MenuRow &row) = pickedFunction;
    stopPicking();
    picked({.page = key.page, .row = key.row});
}

const char *labelOf(const MenuRow &row) {
    const FoundRow found = find(row);
    return found ? found.item->label() : nullptr;
}

void useRow(const MenuRow &row) {
    const FoundRow found = find(row);
    if (!found) {
        showHelp("The menu no longer has this row.");
        return;
    }
    if (found.page->opened) {
        found.page->opened(*found.page);
    }
    if (!found.item->isAvailable()) {
        showHelp("This does not work in this version of the game.");
        return;
    }
    if (useItem(*found.item) != ItemUse::Changed) {
        return;
    }
    char text[128];
    TextWriter out(text);
    out.append(found.item->label(), ": ");
    if (found.item->kind() == ItemKind::Toggle) {
        out.append(found.item->toggle() ? "on" : "off");
    } else {
        writeItemValue(*found.item, out);
    }
    showHelp(out.text());
}

} // namespace ol
