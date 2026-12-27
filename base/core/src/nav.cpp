#include "core/nav.hpp"

#include "core/search.hpp"
#include "core/store.hpp"

namespace ol {

namespace {

constexpr int32_t repeatDelay = 12; /* frames a direction is held before it repeats */
constexpr int32_t repeatRate = 3;   /* frames between repeats */

/* Some pages have hundreds of rows. */
constexpr int32_t hurryAfter = 60; /* frames a direction is held before it repeats in every frame */
constexpr int32_t rushAfter = 120; /* and before the cursor skips rows */
constexpr int32_t rushRows = 3;    /* in each frame */

bool isSection(const Page &page, int32_t index) {
    return page.items[index].kind() == ItemKind::Section;
}

bool isCategory(const Item &item) {
    return item.kind() == ItemKind::Submenu && item.isAvailable();
}

/* Goes on at the other end. */
constexpr int32_t wrap(int32_t index, int32_t count) {
    return ((index % count) + count) % count;
}

void moveCursor(Navigation::Level &level, int32_t step) {
    const int32_t count = level.page->items.size();
    for (int32_t i = 0; i < count; i++) {
        level.cursor = wrap(level.cursor + step, count);
        if (!isSection(*level.page, level.cursor)) {
            return;
        }
    }
}

/* As above, but not past the last row in this direction. */
void moveCursorToEnd(Navigation::Level &level, int32_t step, int32_t rows) {
    for (int32_t i = 0; i < rows; i++) {
        const int32_t before = level.cursor;
        moveCursor(level, step);
        if ((level.cursor - before) * step < 0) {
            level.cursor = before;
            return;
        }
    }
}

void keepVisible(Navigation::Level &level, int32_t visible) {
    if (visible < 1) {
        visible = 1;
    }
    /* The headings right above the cursor come into view with it. */
    int32_t first = level.cursor;
    while (first > 0 && isSection(*level.page, first - 1)) {
        first--;
    }
    if (first < level.scroll) {
        level.scroll = first;
    }
    if (level.cursor >= level.scroll + visible) {
        level.scroll = level.cursor - visible + 1;
    }
    const int32_t mostScroll = level.page->items.size() - visible;
    level.scroll = clamp(level.scroll, 0, mostScroll > 0 ? mostScroll : 0);
}

/* A page may have lost items since the last frame. */
void keepOnPage(Navigation::Level &level) {
    const int32_t count = level.page->items.size();
    if (level.cursor >= count) {
        level.cursor = count > 0 ? count - 1 : 0;
    }
    if (count > 0 && isSection(*level.page, level.cursor)) {
        moveCursor(level, 1);
    }
}

/* Changes a value by one step to the left (-1) or right (+1). Returns false when it stays the same. */
bool adjust(const Item &item, int32_t direction) {
    switch (item.kind()) {
    case ItemKind::Toggle:
        item.toggle() = !item.toggle();
        return true;
    case ItemKind::Number: {
        const auto &[value, range, unit] = item.number();
        const int32_t old = *value;
        *value = clamp(old + (direction * range->step), range->min, range->max);
        return *value != old;
    }
    case ItemKind::Decimal: {
        const auto &[value, range, unit] = item.decimal();
        const float old = *value;
        *value = clamp(old + (static_cast<float>(direction) * range->step), range->min, range->max);
        return *value != old;
    }
    case ItemKind::Choice: {
        const auto &[index, names, icons] = item.choice();
        const int32_t count = names.size();
        if (count == 0) {
            return false;
        }
        *index = wrap(*index + direction, count);
        return true;
    }
    default:
        return false;
    }
}

} // namespace

bool ButtonTap::update(const Input &input, uint32_t button) {
    constexpr int32_t longestTap = 20; /* frames */
    if (input.isPressed(button)) {
        frames_ = longestTap;
    }
    if (frames_ == 0) {
        return false;
    }
    frames_ = input.isPressed(~button) ? 0 : frames_ - 1;
    if (frames_ == 0 || input.isHeld(button)) {
        return false;
    }
    frames_ = 0;
    return true;
}

ItemUse useItem(const Item &item) {
    if (item.confirmFunction()) {
        item.confirmFunction()(item);
        return ItemUse::Acted;
    }
    if (item.kind() == ItemKind::Action) {
        item.action()(item);
        return ItemUse::Acted;
    }
    const bool isSwitched = item.kind() == ItemKind::Toggle || item.kind() == ItemKind::Choice;
    if (!isSwitched || !adjust(item, 1)) {
        return ItemUse::Nothing;
    }
    item.changeFunction()(item);
    return ItemUse::Changed;
}

bool canType(const Item &item) {
    return (item.kind() == ItemKind::Number || item.kind() == ItemKind::Decimal) && !item.confirmFunction();
}

void writeTyped(const Item &item, TextWriter &out) {
    if (item.kind() == ItemKind::Number) {
        out.append(*item.number().value);
    } else if (item.kind() == ItemKind::Decimal) {
        out.appendFixed(*item.decimal().value, item.decimal().range->decimals);
    }
}

bool setTyped(const Item &item, const char *text) {
    char number[20]; /* so few that they fit into 64 bits */
    TextWriter out(number);
    for (; *text != '\0'; text++) {
        if (*text != ' ') {
            out.append(*text == ',' ? '.' : *text); /* as some languages write it */
        }
    }
    if (out.isFull()) {
        return false;
    }
    if (item.kind() == ItemKind::Number) {
        const auto &[value, range, unit] = item.number();
        int64_t typed = 0;
        if (!parseInteger(number, out.length(), typed)) {
            return false;
        }
        *value = static_cast<int32_t>(clamp<int64_t>(typed, range->min, range->max));
    } else {
        const auto &[value, range, unit] = item.decimal();
        float typed = 0.0F;
        if (!parseFloat(number, out.length(), typed)) {
            return false;
        }
        *value = clamp(typed, range->min, range->max);
    }
    item.changeFunction()(item);
    return true;
}

Navigation::Navigation(const Page &firstPage, int32_t visibleRows, uint32_t openCombo)
    : openCombo_(openCombo), visibleRows_(visibleRows), rowsBeside_(visibleRows) {
    levels_[0] = {.page = &firstPage};
}

void Navigation::releaseDirections() {
    for (uint16_t &frames : heldFrames_) {
        frames = 0;
    }
}

/* A direction fires when pressed, then repeats while held, and faster after a while. */
bool Navigation::fires(const Input &input, Direction direction) {
    constexpr uint32_t directionButtons[DirectionCount] = {
        buttons::padUp,
        buttons::padDown,
        buttons::padLeft,
        buttons::padRight,
    };
    const uint32_t button = directionButtons[direction];
    uint16_t &frames = heldFrames_[direction];
    if (input.isPressed(button) || !input.isHeld(button)) {
        frames = 0;
        return input.isPressed(button);
    }
    if (frames < UINT16_MAX) {
        frames++;
    }
    return frames >= hurryAfter || (frames >= repeatDelay && (frames - repeatDelay) % repeatRate == 0);
}

bool Navigation::move(const Input &input, Direction direction, int32_t step) {
    if (!fires(input, direction)) {
        return false;
    }
    const uint16_t frames = heldFrames_[direction];
    if (frames < hurryAfter) {
        moveCursor(current(), step);
    } else {
        moveCursorToEnd(current(), step, frames < rushAfter ? 1 : rushRows);
    }
    return true;
}

void Navigation::cancelTaps() {
    searchTap_.cancel();
    wheelTap_.cancel();
}

/* The page on top came into view and may change its items. */
void Navigation::refreshPage() const {
    const Page &page = *top().page;
    if (page.opened) {
        page.opened(page);
    }
}

void Navigation::finishFrame() {
    keepOnPage(current());
    keepVisible(current(), visibleRows());
}

/* The levels that were left stay in place, so entering the same page from the same row goes on where it was. */
void Navigation::enter(const Page &page) {
    const int32_t row = current().cursor;
    Level &next = levels_[depth_++];
    if (next.page != &page || next.openedFrom != row) {
        next = {.page = &page, .openedFrom = row};
        if (depth_ < mostLevels) {
            levels_[depth_] = {};
        }
    }
    refreshPage();
}

/* Shows the category in a row of the first page, or the next one in a direction. Returns false when there is none. */
bool Navigation::enterCategory(int32_t row, int32_t direction) {
    Level &first = levels_[0];
    const List<const Item> items = first.page->items;
    for (int32_t i = 0; i < items.size(); i++) {
        const int32_t index = wrap(row + (i * direction), items.size());
        if (isCategory(items[index])) {
            first.cursor = index;
            keepVisible(first, visibleRows_);
            depth_ = 1;
            enter(items[index].page());
            finishFrame();
            return true;
        }
    }
    return false;
}

bool Navigation::changesCategory(const Input &input) {
    if (!wantsCategories_) {
        return false;
    }
    const int32_t row = levels_[0].cursor;
    if (depth_ == 1) {
        return enterCategory(row, 1);
    }
    const bool back = input.isPressed(buttons::l1);
    const bool forward = input.isPressed(buttons::r1);
    if (back == forward) {
        return false;
    }
    const int32_t direction = forward ? 1 : -1;
    return enterCategory(row + direction, direction);
}

const char *Navigation::squareAction() const {
    const Level &level = top();
    const List<const Item> items = level.page->items;
    if (!isOpen_ || !items.contains(level.cursor) || !items[level.cursor].isAvailable()) {
        return nullptr;
    }
    if (settingFor(items[level.cursor])) {
        return "Reset";
    }
    return level.page->squareAction ? level.page->squareAction(items[level.cursor]) : nullptr;
}

uint32_t Navigation::usedButtons() const {
    return navigationButtons | searchButton_ | wheelButton_ | (squareAction() ? buttons::square : 0) |
           (categories() ? buttons::l1 | buttons::r1 : 0);
}

void Navigation::show(const Page &page) {
    if (top().page != &page) {
        if (depth_ == mostLevels) {
            return;
        }
        depth_++;
    }
    current() = {.page = &page, .openedFrom = depth_ > 1 ? levels_[depth_ - 2].cursor : 0};
    if (depth_ < mostLevels) {
        levels_[depth_] = {};
    }
    refreshPage();
    finishFrame();
}

void Navigation::openAt(List<const int32_t> rows) {
    isOpen_ = true;
    depth_ = 1;
    releaseDirections();
    cancelTaps();
    for (const int32_t row : rows) {
        const List<const Item> items = current().page->items;
        if (!items.contains(row) || !isCategory(items[row]) || depth_ == mostLevels) {
            break;
        }
        current().cursor = row;
        keepVisible(current(), visibleRows());
        enter(items[row].page());
    }
    finishFrame();
}

void Navigation::activate(const Item &item, NavigationEvents &events) {
    if (item.kind() == ItemKind::Submenu && !item.confirmFunction()) {
        if (depth_ < mostLevels) {
            enter(item.page());
            events.moved = true;
        }
        return;
    }
    if (canType_ && canType(item)) {
        events.typed = &item;
        return;
    }
    const ItemUse use = useItem(item);
    events.acted = use == ItemUse::Acted;
    events.changed = events.changed || use == ItemUse::Changed;
}

void Navigation::handlePage(const Input &input, NavigationEvents &events) {
    Level &level = current();
    keepOnPage(level);
    if (level.page->items.size() == 0) {
        return;
    }
    const bool up = move(input, Up, -1);
    const bool down = move(input, Down, 1);
    events.moved = events.moved || up || down;

    const bool left = fires(input, Left);
    const bool right = fires(input, Right);
    if (!left && !right && !input.isPressed(buttons::square | buttons::cross)) {
        return;
    }
    /* A page may work out which of its rows it is from the address, so it gets its own and not the one found. */
    const Item &item = *openOriginOf(*level.page, level.page->items[level.cursor]).item;
    if (!item.isAvailable()) {
        return;
    }
    if (left != right && adjust(item, right ? 1 : -1)) {
        item.changeFunction()(item);
        events.changed = true;
    }
    const Setting *const setting = input.isPressed(buttons::square) ? settingFor(item) : nullptr;
    if (setting) {
        setting->reset();
        item.changeFunction()(item);
        events.changed = true;
    } else if (input.isPressed(buttons::square) && level.page->squareAction && level.page->squareAction(item)) {
        level.page->onSquare(item);
        events.acted = true;
        return; /* the page may have other rows now */
    }
    if (input.isPressed(buttons::cross)) {
        activate(item, events);
    }
}

NavigationEvents Navigation::update(const Input &input) {
    NavigationEvents events;
    if (openCombo_ != 0 && (input.held & openCombo_) == openCombo_ && input.isPressed(openCombo_)) {
        isOpen_ = !isOpen_;
        cancelTaps();
        releaseDirections();
        const bool startsCategories = isOpen_ && wantsCategories_ && depth_ == 1;
        const bool hasCategory = startsCategories && enterCategory(levels_[0].cursor, 1);
        if (isOpen_ && !hasCategory) {
            refreshPage();
            finishFrame();
        }
        events.opened = isOpen_;
        events.closed = !isOpen_;
        return events;
    }
    if (!isOpen_) {
        return events;
    }
    if (changesCategory(input)) {
        releaseDirections();
        cancelTaps();
        events.moved = true;
        return events;
    }
    if (!input.isPressed(buttons::circle)) {
        handlePage(input, events);
        finishFrame();
        events.searched = searchTap_.update(input, searchButton_);
        events.wheeled = wheelTap_.update(input, wheelButton_);
        return events;
    }

    releaseDirections();
    if (!isOnFirstPage()) {
        depth_--;
        refreshPage();
        finishFrame();
        events.moved = true;
    } else {
        isOpen_ = false;
        events.closed = true;
    }
    return events;
}

int32_t pagePosition(const Page &page, int32_t index) {
    int32_t position = 0;
    for (int32_t i = 0; i <= index && i < page.items.size(); i++) {
        position += isSection(page, i) ? 0 : 1;
    }
    return position;
}

void writeItemValue(const Item &item, TextWriter &out) {
    if (!item.isAvailable()) {
        out.append("Unavailable");
        return;
    }
    switch (item.kind()) {
    case ItemKind::Number:
        out.append(*item.number().value, item.number().unit);
        break;
    case ItemKind::Decimal:
        out.appendFixed(*item.decimal().value, item.decimal().range->decimals).append(item.decimal().unit);
        break;
    case ItemKind::Choice: {
        const auto &[index, names, icons] = item.choice();
        if (names.contains(*index)) {
            out.append(names[*index]);
        }
        break;
    }
    case ItemKind::Info:
        if (item.text()) {
            item.text()(out);
        }
        break;
    default:
        break;
    }
}

Icon Item::currentIcon() const {
    if (kind_ == ItemKind::Choice && choice_.icons && choice_.names.contains(*choice_.index)) {
        return choice_.icons[*choice_.index];
    }
    return icon_;
}

Input nextInput(const Input &previous, uint32_t held, uint32_t pressed, Stick leftStick, Stick rightStick) {
    return {
        .held = held,
        .pressed = pressed,
        .released = previous.held & ~held,
        .leftStick = leftStick,
        .rightStick = rightStick,
    };
}

} // namespace ol
