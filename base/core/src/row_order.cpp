#include "core/row_order.hpp"

namespace ol {

namespace {

constexpr Item pinnedHeading = Section("Pinned");
constexpr Item othersHeading = Section("Other rows");

} // namespace

/* The second heading is only there when the others do not start with one of their own. */
RowOrder::RowOrder(const Page &page, const PinnedRows &pinned) : page_(page), pinned_(pinned) {
    for (const Item &item : page.items) {
        hidden_ += item.isHidden() ? 1 : 0;
    }
    if (hidden_ > 0) {
        int32_t shown = 0;
        for (int32_t row = 0; row < page.items.size(); row++) {
            shown += isShown(row) ? 1 : 0;
        }
        hidden_ = page.items.size() - shown;
    }
    if (pinned.count == 0) {
        return;
    }
    int32_t firstOther = 0;
    while (page.items.contains(firstOther) && (pinned.contains(firstOther) || !isShown(firstOther))) {
        firstOther++;
    }
    const bool hasOthers = page.items.contains(firstOther);
    headings_ = hasOthers && page.items[firstOther].kind() != ItemKind::Section ? 2 : 1;
}

bool RowOrder::isShown(int32_t row) const {
    if (hidden_ == 0) {
        return true;
    }
    const List<const Item> items = page_.items;
    if (items[row].isHidden()) {
        return pinned_.contains(row);
    }
    if (items[row].kind() != ItemKind::Section) {
        return true;
    }
    int32_t next = row + 1;
    while (items.contains(next) && items[next].isHidden()) {
        next++;
    }
    return next == row + 1 || (items.contains(next) && items[next].kind() != ItemKind::Section);
}

int32_t RowOrder::rowAt(int32_t place) const {
    if (headings_ == 0 && hidden_ == 0) {
        return place;
    }
    if (headings_ > 0 && place == 0) {
        return heading;
    }
    if (headings_ > 0 && place <= pinned_.count) {
        return pinned_.rows[place - 1];
    }
    int32_t others = place - pinned_.count - headings_;
    if (others < 0) {
        return heading;
    }
    for (int32_t row = 0; row < page_.items.size(); row++) {
        if (!pinned_.contains(row) && isShown(row) && others-- == 0) {
            return row;
        }
    }
    return heading;
}

/* That of a hidden row is where the next one is. */
int32_t RowOrder::placeOf(int32_t row) const {
    int32_t pinnedBefore = 0;
    for (int32_t i = 0; i < pinned_.count; i++) {
        if (pinned_.rows[i] == row) {
            return i + 1;
        }
        pinnedBefore += pinned_.rows[i] < row ? 1 : 0;
    }
    int32_t hiddenBefore = 0;
    for (int32_t i = 0; hidden_ > 0 && i < row; i++) {
        hiddenBefore += isShown(i) ? 0 : 1;
    }
    return row + headings_ + pinned_.count - pinnedBefore - hiddenBefore;
}

const Item &RowOrder::itemAt(int32_t place) const {
    const int32_t row = rowAt(place);
    if (row != heading) {
        return page_.items[row];
    }
    return place == 0 ? pinnedHeading : othersHeading;
}

int32_t RowOrder::positionOf(int32_t place) const {
    int32_t position = 0;
    for (int32_t i = 0; i <= place && i < size(); i++) {
        position += isOnlyText(i) ? 0 : 1;
    }
    return position;
}

} // namespace ol
