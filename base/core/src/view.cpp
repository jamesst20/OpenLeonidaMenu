#include "core/view.hpp"

#include "core/notice.hpp"
#include "core/preview.hpp"
#include "core/store.hpp"
#include "core/wheel.hpp"
#include "ol_version.hpp"

namespace ol {

namespace {

uint32_t sequence; /* odd while the tick is writing `shown` */
View shown = {};
View next = {};

float fraction(float value, float min, float max) {
    if (value <= min || max <= min) {
        return 0.0F;
    }
    return value < max ? (value - min) / (max - min) : 1.0F;
}

void fillControl(ViewRow &row, const Item &item) {
    switch (item.kind()) {
    case ItemKind::Submenu:
        row.control = Control::Submenu;
        break;
    case ItemKind::Toggle:
        row.control = Control::Switch;
        row.on = item.toggle();
        break;
    case ItemKind::Number: {
        const auto &[value, range, unit] = item.number();
        row.control = Control::Slider;
        row.fill = fraction(static_cast<float>(*value), static_cast<float>(range->min), static_cast<float>(range->max));
        break;
    }
    case ItemKind::Decimal: {
        const auto &[value, range, unit] = item.decimal();
        row.control = Control::Slider;
        row.fill = fraction(*value, range->min, range->max);
        break;
    }
    case ItemKind::Choice:
        row.control = Control::Choice;
        row.position = *item.choice().index + 1;
        row.choices = item.showsPosition() ? item.choice().names.size() : 0;
        break;
    default:
        break;
    }
}

void addHint(Hints &hints, gfx::ButtonPicture picture, const char *button, const char *action) {
    hints.list[hints.count++] = {.picture = picture, .button = button, .action = action};
}

/* What Cross does with an item, or nullptr. */
const char *crossActionOf(const Item &item) {
    if (item.confirmFunction()) {
        return "Choose";
    }
    switch (item.kind()) {
    case ItemKind::Action:
        return "Choose";
    case ItemKind::Submenu:
        return "Open";
    case ItemKind::Toggle:
        return "Switch";
    case ItemKind::Choice:
        return "Next";
    default:
        return nullptr;
    }
}

void addWheelHint(Hints &hints, const Navigation &navigation) {
    const auto &[page, cursor, scroll, openedFrom] = navigation.top();
    if (navigation.wheelButton() == 0 || !page->items.contains(cursor)) {
        return;
    }
    if (const char *action = wheelActionOf(originOf(*page, page->items[cursor]))) {
        addHint(hints, gfx::ButtonPicture::Triangle, "Triangle", action);
    }
}

void fillHints(Hints &hints, const Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    const List<const Item> items = level.page->items;
    if (items.contains(level.cursor) && items[level.cursor].isAvailable()) {
        const Item &item = items[level.cursor];
        const ItemKind kind = item.kind();
        if (kind == ItemKind::Number || kind == ItemKind::Decimal || kind == ItemKind::Choice) {
            addHint(hints, gfx::ButtonPicture::PadLeftRight, "Left / Right", "Change");
        }
        const bool isTyped = navigation.hasTyping() && !navigation.isPicking() && canType(item);
        if (const char *action = isTyped ? "Type" : crossActionOf(item)) {
            const bool isPicked = navigation.isPicking() && kind != ItemKind::Submenu;
            addHint(hints, gfx::ButtonPicture::Cross, "Cross", isPicked ? "Pick" : action);
        }
    }
    if (navigation.canReset()) {
        addHint(hints, gfx::ButtonPicture::Square, "Square", "Reset");
    }
    addHint(hints, gfx::ButtonPicture::Circle, "Circle", navigation.isOnFirstPage() ? "Close" : "Back");
    if (navigation.searchButton() != 0) {
        addHint(hints, gfx::ButtonPicture::R3, "R3", "Search");
    }
    addWheelHint(hints, navigation);
}

void fillRow(ViewRow &row, const Item &item, bool selected) {
    TextWriter value(row.value);
    TextWriter(row.label).append(item.label());
    writeItemValue(item, value);
    row.selected = selected;
    row.section = item.kind() == ItemKind::Section;
    row.disabled = !item.isAvailable();
    if (!row.disabled) {
        fillControl(row, item);
        const Setting *const setting = settingFor(item);
        row.changed = setting && !setting->isNormal();
    }
}

/* An icon keeps the color that its item gives it. */
void colorIcon(Icon &icon, const Theme &theme) {
    constexpr uint32_t darkest = 0x010101; /* 0 is for no color */
    const uint32_t color = theme.colors[static_cast<int32_t>(ColoredPart::Icons)];
    if (icon.color == 0 && color != noColor) {
        icon.color = color > 0 ? color : darkest;
    }
}

/* The part of a page that is in sight. Returns how many rows that is. */
int32_t fillRows(ViewRow (&rows)[mostRows], const Navigation::Level &level, int32_t visibleRows, const Theme &theme) {
    const List<const Item> items = level.page->items;
    const int32_t rowCount = clamp(items.size() - level.scroll, 0, clamp(visibleRows, 0, mostRows));
    for (int32_t i = 0; i < rowCount; i++) {
        const int32_t index = level.scroll + i;
        fillRow(rows[i], items[index], index == level.cursor);
        if (theme.showsIcons) {
            rows[i].icon = items[index].currentIcon();
            colorIcon(rows[i].icon, theme);
        }
    }
    return rowCount;
}

/* Only the names, as nothing but a page can be chosen there. */
void fillCategories(View &view, const Navigation &navigation) {
    const Navigation::Level &level = *navigation.categories();
    view.categoryCount = fillRows(view.categories, level, navigation.firstPageRows(), view.theme);
    for (int32_t i = 0; i < view.categoryCount; i++) {
        const Item &item = level.page->items[level.scroll + i];
        const bool hasPage = item.kind() == ItemKind::Submenu;
        ViewRow &row = view.categories[i];
        row.disabled = row.disabled || (!row.section && !hasPage);
        row.control = Control::None;
        __builtin_memset(row.value, 0, sizeof row.value);
        if (hasPage && item.page().note) {
            TextWriter note(row.value);
            item.page().note(note);
        }
    }
}

void fillExplanation(View &view, const Navigation::Level &level) {
    const List<const Item> items = level.page->items;
    const char *const notice = currentNotice();
    const bool isExplained = view.theme.showsExplanations && items.contains(level.cursor);
    const char *const text = isExplained ? items[level.cursor].explanation() : nullptr;
    if (notice || text) {
        TextWriter(view.explanation).append(notice ? notice : text);
    }
}

void fillMenu(View &view, const Navigation &navigation) {
    const Navigation::Level &level = navigation.top();
    const Page &page = *level.page;
    view.menuOpen = true;
    view.card = isPreviewVisible();
    view.hasPicture = lastPreviewDrawing(view.picture);
    TextWriter(view.title).append(page.title);
    TextWriter(view.version).append("v", version::menu);
    TextWriter(view.position).append(pagePosition(page, level.cursor), "/", pagePosition(page, page.items.size() - 1));

    view.scroll = level.scroll;
    view.total = page.items.size();
    view.rowCount = fillRows(view.rows, level, navigation.visibleRows(), view.theme);
    fillExplanation(view, level);
    if (navigation.categories()) {
        fillCategories(view, navigation);
    }
    if (view.theme.hints != static_cast<int32_t>(HintPlace::Off)) {
        fillHints(view.hints, navigation);
    }
}

} // namespace

void resetView() {
    __atomic_store_n(&sequence, 0U, __ATOMIC_RELAXED);
    __builtin_memset(&shown, 0, sizeof shown);
    clearOverlay();
}

void publishView(const Navigation &navigation, const Theme &theme) {
    /* Not `next = {}`, which leaves the gaps between fields as they are. They are compared below. */
    __builtin_memset(&next, 0, sizeof next);
    next.theme = theme;
    if (navigation.isOpen()) {
        fillMenu(next, navigation);
    }
    next.overlay = currentOverlay();
    if (__builtin_memcmp(&next, &shown, sizeof next) == 0) {
        return;
    }
    __atomic_fetch_add(&sequence, 1U, __ATOMIC_ACQ_REL);
    __builtin_memcpy(&shown, &next, sizeof shown);
    __atomic_fetch_add(&sequence, 1U, __ATOMIC_RELEASE);
}

bool copyView(View &out) {
    for (int32_t tries = 0; tries < 4; tries++) {
        const uint32_t before = __atomic_load_n(&sequence, __ATOMIC_ACQUIRE);
        if ((before & 1U) != 0) {
            continue;
        }
        __builtin_memcpy(&out, &shown, sizeof out);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&sequence, __ATOMIC_ACQUIRE) == before) {
            return true;
        }
    }
    return false;
}

} // namespace ol
