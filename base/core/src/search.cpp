#include "core/search.hpp"

#include "core/keyboard.hpp"
#include "core/row_id.hpp"
#include "core/translation.hpp"
#include "ol/feature.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t mostRowsFound = 100; /* with the headings */
constexpr int32_t mostPages = 400;
constexpr int32_t mostLists = 64;

const Page *start; /* where the last search started */
char searched[(longestTyped * 3) + 1];
char title[sizeof searched + 8];

/* The pages with an `opened` function on the way to a row, from the outside in. They have to be opened again before the
 * row is used, as others fill the same rows. */
struct OpenedPages {
    static constexpr int32_t most = 3;

    const Page *pages[most] = {};

    [[nodiscard]] bool isEmpty() const { return !pages[0]; }

    [[nodiscard]] bool hasList() const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Page *page : pages) {
            if (page && page->keepsRows) {
                return true;
            }
        }
        return false;
    }

    /* Returns false when there is no room for one more. */
    bool add(const Page &page) {
        for (const Page *&place : pages) {
            if (!place) {
                place = &page;
                return true;
            }
        }
        return false;
    }

    void openAll() const {
        for (const Page *page : pages) {
            if (page) {
                page->opened(*page);
            }
        }
    }
};

struct Origin {
    const Page *page = nullptr;
    int32_t row = 0;
    OpenedPages opened;
};

Item found[mostRowsFound];
Origin origins[mostRowsFound]; /* of each row. A heading has no page */
LabelRoom<96> labels[mostRowsFound];

Texture pictureOf(const Item &item) {
    const Page *const page = origins[&item - found].page;
    return page && page->picture ? page->picture(item) : Texture{};
}

const char *homeOf(const Item &item) {
    const Page *const page = origins[&item - found].page;
    return page ? page->title.text() : "";
}

void writeTitle(TextWriter &out) {
    out.write("Search: {1}", searched);
}

Page results = {.title = title, .picture = pictureOf, .writeTitle = writeTitle, .home = homeOf};

/* Whether a text starts with a word, which ends at a space. */
bool startsWithWord(const char *text, const char *word) {
    while (*word != '\0' && *word != ' ') {
        if (*text == '\0' || nextPlainLetter(text) != nextPlainLetter(word)) {
            return false;
        }
    }
    return true;
}

bool hasWord(const char *text, const char *word) {
    for (; *text != '\0'; nextPlainLetter(text)) {
        if (startsWithWord(text, word)) {
            return true;
        }
    }
    return false;
}

/* Each word is in the label, also in the language of the player, or in the words that the item is also found by. */
bool hasAllWords(const Item &item, const char *words) {
    char shown[96] = "";
    if (currentTranslation()) {
        ShownWriter(shown).append(item.labelText());
    }
    const char *const more = item.searchWords() ? item.searchWords() : "";
    while (*words != '\0') {
        if (*words != ' ' && !hasWord(item.label(), words) && !hasWord(shown, words) && !hasWord(more, words)) {
            return false;
        }
        while (*words != '\0' && *words != ' ') {
            words++;
        }
        while (*words == ' ') {
            words++;
        }
    }
    return true;
}

/* Whether a text has a word as one of its own, from its first letter to its last. */
bool hasWholeWord(const char *text, const char *word) {
    const auto isEnd = [](char letter) { return letter == '\0' || letter == ' '; };
    while (*text != '\0') {
        const char *rest = text;
        const char *wanted = word;
        while (!isEnd(*wanted) && !isEnd(*rest) && nextPlainLetter(rest) == nextPlainLetter(wanted)) {
        }
        if (isEnd(*wanted) && isEnd(*rest)) {
            return true;
        }
        while (!isEnd(*text)) {
            text++;
        }
        while (*text == ' ') {
            text++;
        }
    }
    return false;
}

/* Whether a word of the text is a whole one of those that the item is also found by, such as a make. */
bool isNamedBy(const Item &item, const char *words) {
    if (!item.searchWords()) {
        return false;
    }
    while (*words != '\0') {
        if (*words != ' ' && hasWholeWord(item.searchWords(), words)) {
            return true;
        }
        while (*words != '\0' && *words != ' ') {
            words++;
        }
        while (*words == ' ') {
            words++;
        }
    }
    return false;
}

/* Goes through a page and the ones below it. Long lists come last, so that they leave room for the other rows. */
class Finder {
  public:
    enum class Rows : uint8_t { All, WithMoreWords, Others };

    /* Adds what it finds below the rows that are there already. */
    void visitAll(const Page &first, Rows wanted) {
        wanted_ = wanted;
        seenCount_ = 0;
        listCount_ = 0;
        OpenedPages opened;
        if (first.opened && isSteady(first)) {
            opened.add(first);
        }
        visit(first, opened);
        for (int32_t i = 0; i < listCount_; i++) {
            const Page &list = *lists_[i];
            forgetOpened();
            OpenedPages listOpened;
            listOpened.add(list);
            list.opened(list);
            visit(list, listOpened);
        }
    }

    [[nodiscard]] int32_t rows() const { return rows_; }

    /* Whether the text names what a found row is also found by. */
    [[nodiscard]] bool hasNamedRow() const { return hasNamedRow_; }

  private:
    [[nodiscard]] bool isWanted(const Item &item) const {
        return wanted_ == Rows::All || (wanted_ == Rows::WithMoreWords) == (item.searchWords() != nullptr);
    }

    /* Each list goes to the pages with an `opened` function again, as they have other rows then. */
    void forgetOpened() {
        int32_t kept = 0;
        for (int32_t i = 0; i < seenCount_; i++) {
            if (!seen_[i]->opened) {
                seen_[kept++] = seen_[i];
            }
        }
        seenCount_ = kept;
    }

    // NOLINTNEXTLINE(misc-no-recursion): it goes to each page once for a list
    void visit(const Page &page, const OpenedPages &opened) {
        if (!isNew(page)) {
            return;
        }
        addRowsOf(page, opened);
        for (int32_t row = 0; row < page.items.size(); row++) {
            const Item &item = page.items[row];
            if (item.kind() != ItemKind::Submenu || !item.isAvailable()) {
                continue;
            }
            const bool isList = item.page().keepsRows;
            visitBelow(item.page(), opened);
            if (isList && page.keepsRows && page.opened) {
                page.opened(page); /* a list below another one takes its place, also that of its pages */
                forgetOpened();
            }
        }
    }

    // NOLINTNEXTLINE(misc-no-recursion): as above
    void visitBelow(const Page &page, OpenedPages opened) {
        if (!page.opened) {
            visit(page, opened);
        } else if (!isSteady(page)) {
            return;
        } else if (page.keepsRows && !opened.hasList()) {
            if (listCount_ < mostLists) {
                lists_[listCount_++] = &page;
            }
        } else if (opened.add(page)) {
            page.opened(page);
            visit(page, opened);
        }
    }

    void addRowsOf(const Page &page, const OpenedPages &opened) {
        bool hasHeading = &page == start && rows_ == 0;
        for (int32_t row = 0; row < page.items.size(); row++) {
            const Item &item = page.items[row];
            if (item.isOnlyText() || !item.isThere() || item.isCopy() || !isWanted(item) ||
                !hasAllWords(item, searched)) {
                continue;
            }
            hasNamedRow_ = hasNamedRow_ || isNamedBy(item, searched);
            constexpr int32_t mostAtOnce = 3; /* a heading, a row, and the note at the end */
            if (rows_ + mostAtOnce > mostRowsFound) {
                if (!isFull_) {
                    add(Info("There is more: add a word", nullptr), {});
                }
                isFull_ = true;
                return;
            }
            if (!hasHeading) {
                addHeading(page, opened);
                hasHeading = true;
            }
            add(item, {.page = &page, .row = row, .opened = opened});
        }
    }

    /* Several lists have groups with the same names. */
    void addHeading(const Page &page, const OpenedPages &opened) {
        const Page *const list = opened.pages[0];
        const RowText heading = labels[rows_].write([&](TextWriter &out) {
            if (list && list != &page && list != start) {
                out.append(list->title, ": ");
            }
            out.append(page.title);
        });
        add(Section(heading), {});
    }

    void add(const Item &item, const Origin &origin) {
        const bool isShared = !origin.opened.isEmpty();
        found[rows_] = isShared ? item.named(labels[rows_].copy(item.labelText())) : item;
        origins[rows_++] = origin;
    }

    bool isNew(const Page &page) {
        for (int32_t i = 0; i < seenCount_; i++) {
            if (seen_[i] == &page) {
                return false;
            }
        }
        if (seenCount_ == mostPages) {
            return false;
        }
        seen_[seenCount_++] = &page;
        return true;
    }

    static inline const Page *seen_[mostPages];
    static inline const Page *lists_[mostLists];
    int32_t seenCount_ = 0;
    int32_t listCount_ = 0;
    bool isFull_ = false;
    Rows wanted_ = Rows::All;
    bool hasNamedRow_ = false;
    int32_t rows_ = 0;
};

} // namespace

bool isSearchPage(const Page &page) {
    return &page == &results;
}

PageRow openFound(const Item &item) {
    const Origin &origin = origins[&item - found];
    origin.opened.openAll();
    if (!origin.page || !origin.page->items.contains(origin.row)) {
        return {.page = &results, .item = &item};
    }
    return {.page = origin.page, .item = &origin.page->items[origin.row]};
}

/* From one opened page to the next, and then to the row. */
RowPath pathOfFound(const Item &item) {
    const PageRow row = openFound(item);
    if (row.page == &results || !isSteady(*row.page)) {
        return {};
    }
    const Page *from = &menuDefinition.firstPage;
    RowPath path;
    for (const Page *const page : origins[&item - found].opened.pages) {
        if (page && !appendWay(*from, *page, path)) {
            return {};
        }
        from = page ? page : from;
    }
    if (!appendWay(*from, *row.page, path)) {
        return {};
    }
    char id[rowIdCapacity];
    TextWriter out(id);
    writeRowId(out, *row.page, *row.item);
    return path.with(id);
}

bool canBeLocated(const Item &item) {
    const Page *const page = origins[&item - found].page;
    return page && isSteady(*page);
}

const char *lastSearch() {
    return searched;
}

const Page &search(const Page &page, const char *text) {
    if (&page != &results) {
        start = &page;
    } else if (start->opened) {
        start->opened(*start); /* its rows may have changed since */
    }
    TextWriter(searched).append(text);
    TextWriter english(title);
    writeTitle(english);
    Finder finder;
    finder.visitAll(*start, Finder::Rows::All);
    if (finder.hasNamedRow()) {
        /* The text names a make or the like: what it stands for goes above the other rows with that word. */
        finder = {};
        finder.visitAll(*start, Finder::Rows::WithMoreWords);
        finder.visitAll(*start, Finder::Rows::Others);
    }
    if (finder.rows() == 0) {
        found[0] = Info("Nothing found", nullptr);
        origins[0] = {};
        results.items = {found, 1};
    } else {
        results.items = {found, finder.rows()};
    }
    return results;
}

} // namespace ol
