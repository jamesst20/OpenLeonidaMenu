#include "core/nav.hpp"

#include "core/button_use.hpp"
#include "core/color_picker.hpp"
#include "core/origin.hpp"
#include "core/pins.hpp"
#include "core/question.hpp"
#include "core/row_id.hpp"
#include "core/shortcuts.hpp"
#include "core/store.hpp"
#include "core/used_last.hpp"
#include "ol/icons.hpp"

namespace ol {

namespace {

/* Some pages have hundreds of rows. */
constexpr RepeatSpeed quickSpeeds[] = {
    {.after = 0.2F, .rate = 20.0F},
    {.after = 0.5F, .rate = 45.0F},
    {.after = 2.0F, .rate = 90.0F},
    {.after = 4.0F, .rate = 180.0F},
};
constexpr float hurryAfter = 0.5F; /* seconds, from when on the cursor stops at the end of the page */

/* For values that the player reads one by one. */
constexpr RepeatSpeed calmSpeeds[] = {
    {.after = 0.35F, .rate = 10.0F},
    {.after = 1.5F, .rate = 20.0F},
};

bool isCategory(const Item &item) {
    return item.kind() == ItemKind::Submenu && item.isAvailable();
}

/* Goes on at the other end. */
constexpr int32_t wrap(int32_t index, int32_t count) {
    return ((index % count) + count) % count;
}

/* FNV-1a, which goes on from the hash of what came before. */
constexpr uint32_t hashStart = 0x811c9dc5;

uint32_t hashMore(uint32_t hash, const char *text) {
    for (; *text != '\0'; text++) {
        hash = (hash ^ static_cast<uint8_t>(*text)) * 0x01000193;
    }
    return hash;
}

uint32_t hashMore(uint32_t hash, uint32_t number) {
    return (hash ^ number) * 0x01000193;
}

/* Returns the place of the cursor, which stays where it is on a page with nothing but text. */
int32_t moveCursor(Navigation::Level &level, int32_t step) {
    const RowOrder order = level.order();
    const int32_t before = order.placeOf(level.cursor);
    int32_t place = before;
    for (int32_t i = 0; i < order.size(); i++) {
        place = wrap(place + step, order.size());
        if (!order.isOnlyText(place)) {
            level.cursor = order.rowAt(place);
            return place;
        }
    }
    return before;
}

void moveCursorToStart(Navigation::Level &level) {
    const RowOrder order = level.order();
    for (int32_t place = 0; place < order.size(); place++) {
        if (!order.isOnlyText(place)) {
            level.cursor = order.rowAt(place);
            return;
        }
    }
}

/* As above, but not past the last row in this direction. */
void moveCursorToEnd(Navigation::Level &level, int32_t side, int32_t steps) {
    for (int32_t i = 0; i < steps; i++) {
        const int32_t before = level.cursor;
        const int32_t place = level.order().placeOf(before);
        if ((moveCursor(level, side) - place) * side < 0) {
            level.cursor = before;
            return;
        }
    }
}

void keepVisible(Navigation::Level &level, int32_t visible) {
    if (visible < 1) {
        visible = 1;
    }
    const RowOrder order = level.order();
    const int32_t cursor = order.placeOf(level.cursor);
    /* The headings right above the cursor come into view with it, and the notes below it. */
    int32_t first = cursor;
    while (first > 0 && order.itemAt(first - 1).kind() == ItemKind::Section) {
        first--;
    }
    int32_t last = cursor;
    while (last + 1 < order.size() && order.itemAt(last + 1).kind() == ItemKind::Note) {
        last++;
    }
    if (last >= level.scroll + visible) {
        level.scroll = last - visible + 1;
    }
    if (first < level.scroll) {
        level.scroll = first;
    }
    if (cursor >= level.scroll + visible) {
        level.scroll = cursor - visible + 1;
    }
    const int32_t mostScroll = order.size() - visible;
    level.scroll = clamp(level.scroll, 0, mostScroll > 0 ? mostScroll : 0);
}

/* A row of a page, which some pages have from another one. */
RowPath pathOfRow(const Navigation::Level &level, const Item &item) {
    if (hasRowsOfOthers(*level.page)) {
        return originPathOf(*level.page, item);
    }
    char id[rowIdCapacity];
    TextWriter out(id);
    writeRowId(out, *level.page, item);
    return level.hasPath ? level.path.with(id) : RowPath();
}

void pinRows(Navigation::Level &level) {
    level.pinned = level.isSteady ? pinnedRowsOf(level.path, *level.page) : PinnedRows{};
}

/* Opens the pages before the last one again. Pages that share the room for their rows need that, when another one used
 * it in the meantime. */
void openPagesBefore(List<const Navigation::Level> levels) {
    for (int32_t i = 0; i + 1 < levels.size(); i++) {
        const Page &page = *levels[i].page;
        openUnseen(page);
        if (const int32_t row = levels[i + 1].openedFrom; hasRowsOfOthers(page) && page.items.contains(row)) {
            openOriginOf(page, page.items[row]);
        }
    }
}

/* A page may have lost items since the last frame. */
void keepOnPage(Navigation::Level &level) {
    const int32_t count = level.page->items.size();
    if (level.cursor >= count) {
        level.cursor = count > 0 ? count - 1 : 0;
    }
    /* From a row that is hidden now, to the one that hid it. */
    const RowOrder order = level.order();
    while (level.cursor > 0 && !order.isShown(level.cursor)) {
        level.cursor--;
    }
    if (count > 0 && !order.isShown(level.cursor)) {
        moveCursorToStart(level);
    }
    if (count > 0 && level.page->items[level.cursor].isOnlyText()) {
        moveCursor(level, 1);
    }
}

/* How a value changes while a direction is held. A switch would only go on and off. */
List<const RepeatSpeed> speedsOf(const Item &item) {
    constexpr int32_t fewSteps = 20;
    bool hasFewSteps = true;
    if (item.kind() == ItemKind::Number) {
        const auto &[min, max, step, initial] = *item.number().range;
        hasFewSteps = static_cast<int64_t>(max) - min <= static_cast<int64_t>(fewSteps) * step;
    } else if (item.kind() == ItemKind::Decimal) {
        const FloatRange &range = *item.decimal().range;
        hasFewSteps = range.max - range.min <= static_cast<float>(fewSteps) * range.step;
    } else if (item.kind() != ItemKind::Choice) {
        return {};
    }
    if (hasFewSteps) {
        return calmSpeeds;
    }
    return quickSpeeds;
}

/* Changes a value by some steps to the left (below 0) or right. Returns false when it stays the same. */
bool adjust(const Item &item, int32_t steps) {
    switch (item.kind()) {
    case ItemKind::Toggle:
    case ItemKind::ToggleGroup:
        item.switchTo(item.switchState() != SwitchState::On);
        return true;
    case ItemKind::Number: {
        const auto &[value, range, unit] = item.number();
        const int32_t old = *value;
        const int64_t wanted = old + (static_cast<int64_t>(steps) * range->step);
        *value = static_cast<int32_t>(clamp<int64_t>(wanted, range->min, range->max));
        return *value != old;
    }
    case ItemKind::Decimal: {
        const auto &[value, range, unit] = item.decimal();
        const float old = *value;
        *value = clamp(old + (static_cast<float>(steps) * range->step), range->min, range->max);
        return *value != old;
    }
    case ItemKind::Choice: {
        const auto &[index, names, icons] = item.choice();
        const int32_t count = names.size();
        if (count == 0) {
            return false;
        }
        const int32_t old = *index;
        *index = wrap(old + steps, count);
        return *index != old;
    }
    default:
        return false;
    }
}

bool hasValue(const Item &item) {
    return item.isSwitch() || item.kind() == ItemKind::Number || item.kind() == ItemKind::Decimal ||
           item.kind() == ItemKind::Choice;
}

} // namespace

int32_t HeldDirection::update(const Input &input, uint32_t button, List<const RepeatSpeed> speeds, float seconds) {
    if (input.isPressed(button) || !input.isHeld(button)) {
        release();
        return input.isPressed(button) ? 1 : 0;
    }
    held_ += seconds;
    for (const RepeatSpeed &speed : speeds) {
        if (held_ >= speed.after) {
            rate_ = speed.rate;
        }
    }
    due_ += rate_ * seconds;
    const auto steps = static_cast<int32_t>(due_);
    due_ -= static_cast<float>(steps);
    return steps;
}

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
    const RowInUse inUse(item);
    if (item.confirmFunction()) {
        item.confirmFunction()(item);
        return ItemUse::Acted;
    }
    if (item.kind() == ItemKind::Action) {
        item.action()(item);
        return ItemUse::Acted;
    }
    const bool isSwitched = item.isSwitch() || item.kind() == ItemKind::Choice;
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
    : openCombo_(openCombo),
      visibleRows_{.usual = visibleRows, .besideCategories = visibleRows, .inWindow = visibleRows} {
    levels_[0] = {.page = &firstPage, .hasPath = true, .isSteady = isSteady(firstPage)};
}

void Navigation::releaseDirections() {
    for (HeldDirection &direction : held_) {
        direction.release();
    }
}

bool Navigation::move(const Input &input, Direction direction, float seconds) {
    const int32_t side = direction == Up ? -1 : 1;
    HeldDirection &held = held_[direction];
    const int32_t steps = held.update(input, direction == Up ? buttons::padUp : buttons::padDown, quickSpeeds, seconds);
    if (held.seconds() >= hurryAfter) {
        moveCursorToEnd(current(), side, steps);
    } else {
        for (int32_t i = 0; i < steps; i++) {
            moveCursor(current(), side);
        }
    }
    return steps > 0;
}

/* How many steps the value of an item changes by: below 0 for the left. */
int32_t Navigation::stepsAside(const Input &input, const Item &item, float seconds) {
    const List<const RepeatSpeed> speeds = speedsOf(item);
    const int32_t left = held_[Left].update(input, buttons::padLeft, speeds, seconds);
    const int32_t right = held_[Right].update(input, buttons::padRight, speeds, seconds);
    return left > 0 && right > 0 ? 0 : right - left;
}

void Navigation::cancelTaps() {
    searchTap_.cancel();
    addTap_.cancel();
    originTap_.cancel();
}

/* The page on top came into view and may change its items. */
void Navigation::refreshPage() {
    Level &level = current();
    if (level.page->opened) {
        level.page->opened(*level.page);
    }
    if (level.page == &quickAccessPage) {
        level.cursor = quickAccessCursor();
    }
    pinRows(levels_[0]); /* the first page may be on the screen too */
    pinRows(level);
}

void Navigation::finishFrame() {
    keepOnPage(current());
    keepVisible(current(), visibleRows());
}

/* The levels that were left stay in place, so entering the same page from the same row goes on where it was. */
void Navigation::enter(const Page &page) {
    const Level &from = current();
    const int32_t row = from.cursor;
    Level &next = levels_[depth_++];
    const bool isNew = next.page != &page || next.openedFrom != row;
    if (isNew) {
        next = {.page = &page, .openedFrom = row};
        if (depth_ < mostLevels) {
            levels_[depth_] = {};
        }
    }
    /* Now, as the page may use the same room for its rows. */
    next.path = pathOfRow(from, from.page->items[row]);
    next.hasPath = static_cast<bool>(next.path);
    next.isSteady = next.hasPath && isSteady(page) && (from.isSteady || hasRowsOfOthers(*from.page));
    refreshPage();
    if (isNew) {
        moveCursorToStart(next);
    }
}

/* Shows the category in a row of the first page, or the next one in a direction. Returns false when there is none. */
bool Navigation::enterCategory(int32_t row, int32_t direction) {
    Level &first = levels_[0];
    const RowOrder order = first.order();
    for (int32_t i = 0; i < order.size(); i++) {
        const int32_t place = wrap(order.placeOf(row) + (i * direction), order.size());
        if (isCategory(order.itemAt(place))) {
            const int32_t index = order.rowAt(place);
            first.cursor = index;
            keepVisible(first, visibleRows_.usual);
            depth_ = 1;
            enter(first.page->items[index].page());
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
    Level next = levels_[0];
    moveCursor(next, direction);
    return enterCategory(next.cursor, direction);
}

bool Navigation::canReset() const {
    const Level &level = top();
    const List<const Item> items = level.page->items;
    return isOpen_ && items.contains(level.cursor) && items[level.cursor].isUsable() &&
           ol::canReset(items[level.cursor]);
}

bool Navigation::canGoToOrigin() const {
    const Level &level = top();
    const List<const Item> items = level.page->items;
    return isOpen_ && items.contains(level.cursor) && hasOrigin(*level.page, items[level.cursor]);
}

uint32_t Navigation::usedButtons() const {
    if (isPickingColor()) {
        return colorPickerButtons();
    }
    return navigationButtons | searchButton_ | addButton_ | (canReset() ? buttons::square : 0) |
           (canGoToOrigin() ? buttons::l3 : 0) | (categories() ? buttons::l1 | buttons::r1 : 0);
}

int32_t Navigation::visibleRows() const {
    if (top().page->isWindow) {
        return visibleRows_.inWindow;
    }
    return categories() ? visibleRows_.besideCategories : visibleRows_.usual;
}

float Navigation::secondsToNextStep() const {
    for (const HeldDirection &direction : held_) {
        if (const float seconds = direction.secondsToNext(); seconds > 0.0F) {
            return seconds;
        }
    }
    return 0.0F;
}

void Navigation::open() {
    isOpen_ = true;
    isOpenForWindow_ = false;
    cancelTaps();
    releaseDirections();
    if (!wasOpened_) {
        wasOpened_ = true;
        pinRows(levels_[0]);
        moveCursorToStart(levels_[0]);
    }
    const bool startsCategories = wantsCategories_ && depth_ == 1;
    if (!startsCategories || !enterCategory(levels_[0].cursor, 1)) {
        comeBack();
    }
}

void Navigation::close() {
    isOpen_ = false;
    isOpenForWindow_ = false;
    if (depth_ > 1 && top().page == &questionPage) {
        depth_--;
    }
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
    moveCursorToStart(current());
    finishFrame();
}

void Navigation::showWindow(const Page &page, int32_t row) {
    if (!isOpen_) {
        isOpen_ = true;
        isOpenForWindow_ = true;
    }
    cancelTaps();
    releaseDirections();
    show(page);
    if (top().page == &page) {
        current().cursor = row;
        finishFrame();
    }
}

bool Navigation::endWindow(const Page &page) {
    if (isOpen_ && top().page == &page) {
        goBack();
    }
    const bool closes = isOpenForWindow_;
    if (closes) {
        close();
    }
    return closes;
}

/* Behind a question the page stayed as it was. */
void Navigation::goBack() {
    if (depth_ == 1) {
        return;
    }
    const bool isQuestion = top().page == &questionPage;
    depth_--;
    if (isQuestion) {
        finishFrame();
    } else {
        comeBack();
    }
}

void Navigation::leave(const Page &page) {
    for (int32_t i = 1; i < depth_; i++) {
        if (levels_[i].page == &page) {
            depth_ = i;
            comeBack();
            return;
        }
    }
}

void Navigation::reload() {
    if (isOpen_) {
        comeBack();
    }
}

/* To a page that was on the screen before. */
void Navigation::comeBack() {
    if (top().page->keepsRows) {
        openPagesBefore(levels());
    }
    refreshPage();
    finishFrame();
}

const Page &Navigation::searchedPage() const {
    const bool isWholeMenu = isOnFirstPage() || top().page == &quickAccessPage;
    return isWholeMenu ? *levels_[0].page : *top().page;
}

RowPath Navigation::selectedPath() const {
    const Level &level = top();
    const bool isKnown = level.isSteady || hasRowsOfOthers(*level.page);
    return isKnown && level.page->items.contains(level.cursor) ? pathOfRow(level, level.page->items[level.cursor])
                                                               : RowPath();
}

void Navigation::openAt(List<const int32_t> rows) {
    isOpen_ = true;
    isOpenForWindow_ = false;
    depth_ = 1;
    releaseDirections();
    cancelTaps();
    for (const int32_t row : rows) {
        const Page &page = *current().page;
        if (!page.items.contains(row) || depth_ == mostLevels) {
            break;
        }
        current().cursor = row;
        keepVisible(current(), visibleRows());
        if (!isCategory(page.items[row])) {
            break;
        }
        enter(openOriginOf(page, page.items[row]).item->page());
    }
    finishFrame();
}

bool Navigation::goToOrigin() {
    RowPath path;
    OpenedRow found;
    {
        const ShownRows shown(*this);
        path = selectedPath();
        found = openRow(path);
    }
    if (!found) {
        return false;
    }
    openAt({found.on.steps, found.on.stepCount});
    const Page &page = *top().page;
    const Item *const row = &page == found.on.page ? findRowById(page, path.name()) : nullptr;
    if (row) {
        current().cursor = static_cast<int32_t>(row - page.items.begin());
        finishFrame();
    }
    return row != nullptr;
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
    if (item.kind() == ItemKind::Color && !item.confirmFunction()) {
        events.colored = &item;
        return;
    }
    const ItemUse use = useItem(item);
    events.acted = use == ItemUse::Acted;
    events.changed = events.changed || use == ItemUse::Changed;
}

/* Tells once when a value cannot go on, and again for every press. */
void Navigation::change(const Input &input, const Item &item, int32_t steps, NavigationEvents &events) {
    if (adjust(item, steps)) {
        isAtEnd_ = false;
        item.changeFunction()(item);
        events.changed = true;
        return;
    }
    if (hasValue(item) && (!isAtEnd_ || input.isPressed(buttons::padLeft | buttons::padRight))) {
        events.stoppedAt = steps < 0 ? -1 : 1;
    }
    isAtEnd_ = true;
}

void Navigation::handlePage(const Input &input, NavigationEvents &events, float seconds) {
    Level &level = current();
    keepOnPage(level);
    if (level.page->items.size() == 0) {
        return;
    }
    const bool up = move(input, Up, seconds);
    const bool down = move(input, Down, seconds);
    events.moved = events.moved || up || down;

    const int32_t steps = stepsAside(input, level.page->items[level.cursor], seconds);
    if (steps == 0 && !input.isPressed(buttons::square | buttons::cross)) {
        return;
    }
    events.page = level.page;
    events.row = level.cursor;
    const RowPath path = selectedPath(); /* before the row's own page is opened, as this may open others */
    /* A page may work out which of its rows it is from the address, so it gets its own and not the one found. */
    const PageRow origin = openOriginOf(*level.page, level.page->items[level.cursor]);
    const Item &item = *origin.item;
    if (!item.isUsable()) {
        if (input.isPressed(buttons::cross | buttons::padLeft | buttons::padRight)) {
            events.refused = &item;
        }
        return;
    }
    events.path = usedPathOf(path, origin);
    events.isSwitch = item.isSwitch();
    events.valueBefore = hashOfValue(item);
    if (steps != 0) {
        change(input, item, steps, events);
    }
    if (input.isPressed(buttons::square) && ol::canReset(item)) {
        resetItem(item);
        item.changeFunction()(item);
        events.changed = true;
    }
    if (input.isPressed(buttons::cross)) {
        activate(item, events);
    }
    if (events.changed) {
        events.valueAfter = hashOfValue(item);
    }
}

NavigationEvents Navigation::update(const Input &input, float seconds) {
    NavigationEvents events;
    if (isCompleted(input, openCombo_) && !areAllHeld(input.held, hotkeyGuard_)) {
        events.opened = !isOpen_;
        events.closed = isOpen_;
        if (isOpen_) {
            close();
        } else {
            open();
        }
        return events;
    }
    if (!isOpen_) {
        return events;
    }
    if (isPickingColor()) {
        releaseDirections();
        cancelTaps();
        return updateColorPicker(input, seconds);
    }
    if (changesCategory(input)) {
        releaseDirections();
        cancelTaps();
        events.moved = true;
        return events;
    }
    if (!input.isPressed(buttons::circle)) {
        handlePage(input, events, seconds);
        finishFrame();
        events.searched = searchTap_.update(input, searchButton_) && top().page != &questionPage;
        events.added = addTap_.update(input, addButton_);
        events.located = originTap_.update(input, canGoToOrigin() ? buttons::l3 : 0);
        return events;
    }

    releaseDirections();
    if (!isOnFirstPage()) {
        goBack();
        events.moved = true;
    } else {
        isOpen_ = false;
        events.closed = true;
    }
    return events;
}

ShownRows::ShownRows(const Navigation &navigation)
    : navigation_(navigation), before_(hashOfRows(*navigation.top().page)) {}

ShownRows::~ShownRows() {
    const Page &page = *navigation_.top().page;
    if (page.keepsRows || hashOfRows(page) != before_) {
        openPagesBefore(navigation_.levels());
        openUnseen(page);
    }
}

uint32_t hashOfRows(const Page &page) {
    uint32_t hash = hashMore(hashMore(hashStart, page.title.text()), static_cast<uint32_t>(page.items.size()));
    for (const Item &item : page.items) {
        hash = hashMore(hashMore(hash, item.label()), static_cast<uint32_t>(item.kind()));
    }
    return hash;
}

uint32_t hashOfValue(const Item &item) {
    switch (item.kind()) {
    case ItemKind::Toggle:
    case ItemKind::ToggleGroup:
        return static_cast<uint32_t>(item.switchState());
    case ItemKind::Number:
        return static_cast<uint32_t>(*item.number().value);
    case ItemKind::Decimal:
        return __builtin_bit_cast(uint32_t, *item.decimal().value);
    case ItemKind::Choice:
        return static_cast<uint32_t>(*item.choice().index);
    case ItemKind::Color:
        return item.pickedColor();
    default:
        return 0;
    }
}

const char *nameOf(SwitchState state) {
    switch (state) {
    case SwitchState::Off:
        return "Off";
    case SwitchState::Partial:
        return "Partial";
    case SwitchState::On:
        return "On";
    }
    return "";
}

void writeItemValue(const Item &item, TextWriter &out) {
    if (!item.isAvailable()) {
        out.write("Unavailable");
        return;
    }
    if (item.shownText()) {
        item.shownText()(out, item);
        return;
    }
    switch (item.kind()) {
    case ItemKind::ToggleGroup:
        if (item.switchState() == SwitchState::Partial) { /* the switch itself shows the others */
            out.write(nameOf(SwitchState::Partial));
        }
        break;
    case ItemKind::Number:
        out.append(*item.number().value, MenuText{item.number().unit});
        break;
    case ItemKind::Decimal:
        out.appendFixed(*item.decimal().value, item.decimal().range->decimals).append(MenuText{item.decimal().unit});
        break;
    case ItemKind::Choice: {
        const auto &[index, names, icons] = item.choice();
        if (names.contains(*index)) {
            out.append(textAt(names, *index));
        }
        break;
    }
    case ItemKind::Info:
        if (item.text()) {
            item.text()(out);
        }
        break;
    case ItemKind::Color:
        if (item.pickedColor() == noColor) {
            out.write("None");
        } else {
            out.append(HexColor{item.pickedColor()});
        }
        break;
    default:
        break;
    }
}

void writeLabelAndValue(const Item &item, TextWriter &out) {
    out.append(item.labelText(), ": ");
    if (item.isSwitch()) {
        out.write(nameOf(item.switchState()));
    } else {
        writeItemValue(item, out);
    }
}

Icon Item::currentIcon() const {
    if (isChecked_ && isChecked_(*this)) {
        return {.texture = icons::check, .color = colors::green};
    }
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
