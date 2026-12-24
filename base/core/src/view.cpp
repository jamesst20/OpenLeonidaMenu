#include "core/view.hpp"

#include "core/preview.hpp"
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
        row.choices = item.choice().names.size();
        break;
    default:
        break;
    }
}

void fillRow(ViewRow &row, const Item &item, bool selected) {
    TextWriter value(row.value);
    TextWriter(row.label).append(item.label());
    writeItemValue(item, value);
    row.icon = item.currentIcon();
    row.selected = selected;
    row.section = item.kind() == ItemKind::Section;
    row.disabled = !item.isAvailable();
    if (!row.disabled) {
        fillControl(row, item);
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
    view.rowCount = clamp(view.total - level.scroll, 0, clamp(navigation.visibleRows(), 0, mostRows));
    for (int32_t i = 0; i < view.rowCount; i++) {
        const int32_t index = level.scroll + i;
        fillRow(view.rows[i], page.items[index], index == level.cursor);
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
